#pragma once

// Issue #86 (round 178a): the tempo at a song position, with FL's pattern Tempo events (docs/analise/REA_rodada178a.md
// §3, FL's time map FUN_012c9e20). A pattern can hold a Tempo event lane (PatternEvents with the tempo target, values
// 0..1 = 10..522 BPM like the tempo automation):
// - pattern mode: the current pattern's Tempo events, looped with the pattern; before its first event, the project tempo;
// - song mode: the pattern clips' Tempo events and the tempo automation clips. Inside a tempo automation clip the clip
//   wins; elsewhere the latest write holds (a pattern clip's event, or the value a tempo clip ended with). Nothing is
//   restored when a pattern clip ends. Before any write, the project tempo (or the first tempo clip's value, as LYNX's
//   tempo automation already did).
// JUCE-free, header-only and allocation-free: the audio thread calls it once per block when a song has tempo events.
//
// Round 190xg (0.1.35, E-tempoMap; Song::tempoRev 2; docs/analise/REA_rodada190xg.md): how FL reads a tempo automation
// clip, fitted on FL's own renders of 42 test ramps (every curve mode, PPQ 72 / 96 / 960, a clip that starts late,
// Ookay - Thief's own clip at beat 544) to the sample:
// - the clip's time runs on (double) (float) (1 / PPQ) beats per FL tick from the clip's start: at 96 PPQ 1 + 2.98e-8 of
//   the song's (FL's tick in single precision). A Stairs or Pulse tie therefore falls just past the tie (FL's next
//   stair), and Thief's ramp 217 s into the song lands where FL plays it (the song's own tick: up to 1 sample early);
// - the tempo FL sets is an integer of 0.001 BPM: the clip's value as FL hands it (× 2^30, rounded) scaled onto
//   10 000…522 000, rounded to even (FL's global control setter for the tempo, REA FUN_01046a70).

#include <algorithm>
#include <cmath>
#include <limits>

#include "core/Song.h"

namespace lynx::tempomap
{
// The pattern's Tempo lane with events, or nullptr.
inline const PatternEvents* tempoLane (const Pattern& p) noexcept
{
    for (const auto& lane : p.events)
        if (lane.target.kind == AutomationTargetKind::tempo && ! lane.events.empty())
            return &lane;
    return nullptr;
}

inline bool hasTempoEvents (const Song& song) noexcept
{
    return std::any_of (song.patterns.begin(), song.patterns.end(), [] (const Pattern& p) { return tempoLane (p) != nullptr; });
}

// The last tempo automation (the one that holds the slot; all of them play by the clip rule, issue #97), or −1.
inline int tempoAutomation (const Song& song) noexcept
{
    for (int i = (int) song.automations.size() - 1; i >= 0; --i)
        if (song.automations[(std::size_t) i].target.kind == AutomationTargetKind::tempo && ! song.automations[(std::size_t) i].isLive())
            return i;
    return -1;
}

// Whether the tempo can move while the song plays (song mode: tempo clips or pattern Tempo events; pattern mode: the
// current pattern's Tempo events).
inline bool active (const Song& song) noexcept
{
    if (song.mode != PlayMode::song)
        return song.currentPattern >= 0 && song.currentPattern < (int) song.patterns.size()
               && tempoLane (song.patterns[(std::size_t) song.currentPattern]) != nullptr;
    return tempoAutomation (song) >= 0 || hasTempoEvents (song);
}

// Round 190xg (tempoRev 2): the tempo FL sets for a clip / event value 0..1 (an integer of 0.001 BPM, see the top)
inline double flTempoFromValue (float v) noexcept
{
    const auto clip = std::nearbyint ((double) std::clamp (v, 0.0f, 1.0f) * 1073741824.0); // (FL's clip value × 2^30)
    return (10000.0 + std::nearbyint (clip * (512000.0 / 1073741824.0))) / 1000.0;
}

// The tempo of a value: FL's integer 0.001 BPM from tempoRev 2, LYNX's continuous range before
inline double tempoOf (const Song& song, float v) noexcept
{
    return song.tempoRev >= 2 ? flTempoFromValue (v) : tempoFromValue (v);
}

// Round 190xg (tempoRev 2): a tempo clip's own time per song tick: FL moves a clip on by (float) (1 / PPQ) beats a tick
// (the FL timing's PPQ; LYNX's own songs FL's default 96). 1 before.
inline double clipTimeRate (const Song& song) noexcept
{
    if (song.tempoRev < 2)
        return 1.0;
    const auto flPpq = (double) (song.flAutomationPpq > 0 ? song.flAutomationPpq : 96);
    return (double) (float) (1.0 / flPpq) * flPpq;
}

struct Write
{
    double tick = -std::numeric_limits<double>::infinity();
    float value = std::numeric_limits<float>::quiet_NaN();
    bool any() const noexcept { return ! std::isnan (value); }
};

// The last event of `lane` with from <= tick <= at, or nullptr.
inline const PatternEvent* lastEvent (const PatternEvents& lane, double at, double from = -1.0) noexcept
{
    const auto it = std::upper_bound (lane.events.begin(), lane.events.end(), at, [] (double t, const PatternEvent& e) { return t < (double) e.tick; });
    if (it == lane.events.begin())
        return nullptr;
    const auto& e = *(it - 1);
    return (double) e.tick >= from ? &e : nullptr;
}

// The latest Tempo event pattern clip `c` has played at or before song tick `tick` (FL plays a clip's events only while
// the position is inside it), into `best` when later than what it holds.
inline void clipWrite (const Clip& c, const PatternEvents& lane, std::int64_t patternLength, double tick, Write& best) noexcept
{
    if (tick < (double) c.start || c.length <= 0)
        return;
    const auto t = std::min (tick, (double) c.end() - 1.0e-6);
    const auto offset = (double) c.offset;
    const auto loops = stretchedClipsLoop() && patternLength > 0 && c.offset + c.length > patternLength;
    if (! loops)
    {
        if (const auto* e = lastEvent (lane, t - (double) c.start + offset, offset))
        {
            const auto at = (double) c.start + (double) e->tick - offset;
            if (at > best.tick)
                best = { at, e->value };
        }
        return;
    }
    // a stretched clip loops its pattern (LYNX's stretchedClipsLoop, issue #25): each pass plays the events before the
    // pattern's length, the first pass from the clip's offset
    const auto length = (double) patternLength;
    const auto pos = t - (double) c.start + offset;
    const auto pass = std::floor (pos / length);
    const auto inPass = pos - pass * length;
    const auto* e = lastEvent (lane, std::min (inPass, length - 1.0e-6), pass == 0.0 ? offset : -1.0);
    auto at = 0.0;
    if (e != nullptr)
        at = (double) c.start - offset + pass * length + (double) e->tick;
    else if (pass > 0.0 && (e = lastEvent (lane, length - 1.0e-6, pass == 1.0 ? offset : -1.0)) != nullptr)
        at = (double) c.start - offset + (pass - 1.0) * length + (double) e->tick;
    if (e != nullptr && at > best.tick)
        best = { at, e->value };
}

inline const Clip& clipOf (const Clip& c) noexcept { return c; }
inline const Clip& clipOf (const Clip* c) noexcept { return *c; }

// The clips of the playlist tempoAt reads (round perfgate190id): automation clips of a tempo automation and pattern
// clips whose pattern has a Tempo lane, in playlist order. tempoAtIn (song, these, tick) == tempoAt (song, tick), and
// a scan of the song's tempo (RackRenderer's shifter plan: every 16th of the song) no longer reads every clip each time
inline std::vector<const Clip*> tempoClips (const Song& song)
{
    std::vector<const Clip*> clips;
    for (const auto& c : song.playlist)
        if ((c.kind == ClipKind::automation && c.automation >= 0 && c.automation < (int) song.automations.size()
             && song.automations[(std::size_t) c.automation].target.kind == AutomationTargetKind::tempo)
            || (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size()
                && tempoLane (song.patterns[(std::size_t) c.pattern]) != nullptr))
            clips.push_back (&c);
    return clips;
}

// (passTicks: Pattern mode's ticks of one pass; 0 = the pattern's own length. Round 192e, core/PatternRange.h: longer while the
// Piano roll's time selection plays on past the pattern's end, where the last event's tempo holds)
template <typename Clips>
double tempoAtIn (const Song& song, const Clips& playlist, double tick, double passTicks = 0.0) noexcept;

// The tempo (BPM) at `tick`: a song position in song mode (inside the song's length), the pattern position (counting
// its loops from 0) in pattern mode.
inline double tempoAt (const Song& song, double tick, double passTicks = 0.0) noexcept
{
    return tempoAtIn (song, song.playlist.vec(), tick, passTicks); // (round 190sp: the std::vector itself: its loop reads no CowVector)
}

// tempoAt over `playlist` (the song's playlist, or a part of it in its order that holds every clip tempoClips gives)
template <typename Clips>
double tempoAtIn (const Song& song, const Clips& playlist, double tick, double passTicks) noexcept
{
    const auto base = song.bpm;
    if (song.mode != PlayMode::song)
    {
        if (song.currentPattern < 0 || song.currentPattern >= (int) song.patterns.size())
            return base;
        const auto& pattern = song.patterns[(std::size_t) song.currentPattern];
        const auto* lane = tempoLane (pattern);
        if (lane == nullptr)
            return base;
        const auto length = passTicks > 0.0 ? passTicks : (double) std::max<std::int64_t> (1, pattern.effectiveLength (song.meter()));
        const auto pass = std::floor (std::max (0.0, tick) / length);
        const auto* e = lastEvent (*lane, std::max (0.0, tick) - pass * length);
        if (e == nullptr && pass > 0.0)
            e = lastEvent (*lane, length - 1.0e-6); // the previous loop's last event holds
        return e != nullptr ? tempoOf (song, e->value) : base;
    }

    // the tempo automations (issue #97, the rule of every target, RackRenderer's automationValueAt): inside clips the
    // one that started last wins (same start: the lowest automation); after them, the value the clip that ended last
    // ended with (written at its end); before the first clip, the first clip's first value (round 178a, lowest priority;
    // unverified against FL for the tempo: the other targets have their own value there)
    Write automation;
    if (tempoAutomation (song) >= 0)
    {
        const Clip* inside = nullptr;
        const Clip* ended = nullptr;
        const Clip* first = nullptr;
        for (const auto& entry : playlist)
        {
            const Clip& c = clipOf (entry);
            if (c.kind != ClipKind::automation || c.automation < 0 || c.automation >= (int) song.automations.size() || c.length <= 0
                || c.muted || song.isTrackMuted (c.track))
                continue;
            const auto& a = song.automations[(std::size_t) c.automation];
            if (a.target.kind != AutomationTargetKind::tempo || a.isLive())
                continue;
            if (first == nullptr || c.start < first->start || (c.start == first->start && c.automation < first->automation))
                first = &c;
            if (tick < (double) c.start)
                continue;
            if (tick < (double) c.end())
            {
                if (inside == nullptr || c.start > inside->start || (c.start == inside->start && c.automation < inside->automation))
                    inside = &c;
            }
            else if (ended == nullptr || c.end() > ended->end() || (c.end() == ended->end() && c.start > ended->start))
                ended = &c;
        }
        if (inside != nullptr) // (round 190xg: tempoRev 2 moves the clip's own time on as FL does, clipTimeRate)
            return tempoOf (song, song.automations[(std::size_t) inside->automation].playAt ((tick - (double) inside->start) * clipTimeRate (song) + (double) inside->offset, tick));
        if (ended != nullptr)
            automation = { (double) ended->end(), song.automations[(std::size_t) ended->automation].playAt ((double) (ended->length + ended->offset), (double) ended->end()) };
        else if (first != nullptr)
            automation.value = song.automations[(std::size_t) first->automation].playAt ((double) first->offset, (double) first->start);
    }

    Write events;
    if (hasTempoEvents (song))
        for (const auto& entry : playlist)
            if (const Clip& c = clipOf (entry); c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size() && ! c.muted && ! song.isTrackMuted (c.track))
            {
                const auto& pattern = song.patterns[(std::size_t) c.pattern];
                if (const auto* lane = tempoLane (pattern))
                    clipWrite (c, *lane, pattern.effectiveLength (song.meter()), tick, events);
            }

    if (events.any() && (! automation.any() || events.tick > automation.tick))
        return tempoOf (song, events.value);
    if (automation.any())
        return tempoOf (song, automation.value);
    return base;
}

// Round 192f: the fastest tempo of the song (song mode) at its ticks 0, step, 2 * step ... up to `length`, and `atLeast`:
// max (atLeast, tempoAt of each of them), to the last bit. The shifter plan reads it at every edit (RackRenderer's voicePlan),
// and one tempoAt per 16th of the song had become dearer with FL's rounding (tempoOf, round 190xg): Thief, whose tempo clip lasts
// the whole song, +1.5 on 8.7 million instructions per edit. Which clip has the tempo only changes where a clip starts or ends,
// so it is looked up once between two such ticks; there the value stands still, except inside a clip, which is read at each of
// the same ticks; and a higher value is never a lower tempo, so only the highest one becomes a tempo.
inline double fastestTempo (const Song& song, double atLeast, std::int64_t length, std::int64_t step)
{
    auto bpm = atLeast;
    const auto clips = tempoClips (song);
    if (song.mode != PlayMode::song || hasTempoEvents (song)) // (the patterns' Tempo events: a new value at any tick of a clip)
    {
        for (std::int64_t t = 0; t <= length; t += step)
            bpm = std::max (bpm, tempoAtIn (song, clips, (double) t));
        return bpm;
    }

    std::vector<const Clip*> playing; // (the ones tempoAtIn takes)
    std::vector<std::int64_t> edges { 0 };
    for (const auto* c : clips)
        if (c->length > 0 && ! c->muted && ! song.isTrackMuted (c->track) && ! song.automations[(std::size_t) c->automation].isLive())
        {
            playing.push_back (c);
            for (const auto edge : { c->start, c->end() })
                if (edge > 0 && edge <= length)
                    edges.push_back (edge);
        }
    if (playing.empty())
        return length >= 0 ? std::max (bpm, song.bpm) : bpm;
    std::sort (edges.begin(), edges.end());
    edges.erase (std::unique (edges.begin(), edges.end()), edges.end());

    const auto rate = clipTimeRate (song);
    auto highest = -std::numeric_limits<float>::infinity();
    auto any = false;
    for (std::size_t i = 0; i < edges.size(); ++i)
    {
        // the ticks of this stretch: from the first multiple of `step` in it, before the next edge
        const auto from = (edges[i] + step - 1) / step * step;
        const auto to = i + 1 < edges.size() ? edges[i + 1] - 1 : length;
        if (from > to)
            continue;
        const Clip* inside = nullptr;
        const Clip* ended = nullptr;
        const Clip* first = nullptr;
        for (const auto* c : playing) // (the choice of tempoAtIn)
        {
            if (first == nullptr || c->start < first->start || (c->start == first->start && c->automation < first->automation))
                first = c;
            if (from < c->start)
                continue;
            if (from < c->end())
            {
                if (inside == nullptr || c->start > inside->start || (c->start == inside->start && c->automation < inside->automation))
                    inside = c;
            }
            else if (ended == nullptr || c->end() > ended->end() || (c->end() == ended->end() && c->start > ended->start))
                ended = c;
        }
        const auto take = [&] (float v) {
            if (v >= highest) // (never a NaN)
                highest = v, any = true;
        };
        if (inside != nullptr)
        {
            const auto& a = song.automations[(std::size_t) inside->automation];
            for (auto t = from; t <= to; t += step)
                take (a.playAt (((double) t - (double) inside->start) * rate + (double) inside->offset, (double) t));
            continue;
        }
        const auto v = ended != nullptr
                           ? song.automations[(std::size_t) ended->automation].playAt ((double) (ended->length + ended->offset), (double) ended->end())
                           : song.automations[(std::size_t) first->automation].playAt ((double) first->offset, (double) first->start);
        if (std::isnan (v)) // (as tempoAtIn: no value, the song's own tempo)
            bpm = std::max (bpm, song.bpm);
        else
            take (v);
    }
    return any ? std::max (bpm, tempoOf (song, highest)) : bpm;
}
} // namespace lynx::tempomap
