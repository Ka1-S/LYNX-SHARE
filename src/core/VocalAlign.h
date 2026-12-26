#pragma once

// Vocal Align, the song side (round 192f, issue #550; a LYNX extra: FL has no such tool): audio clips of the Playlist lined
// up with a lead vocal, by core/DialogueAlign, as warp markers. The dialog is ui/VocalAlignDialog.
//  - A layer is one clip, or several that continue each other (a cut take): they share one timing.
//  - The lead is every audio clip of one Playlist track (a comped lead is several clips).
//  - Timing only: a layer keeps its pitch, level and tone. Nothing is baked: the channel's file stays as it is.
//  - A layer's present timing is the base: its stretch and its own warp markers go into the new markers, its volume and pan
//    envelopes move with the audio, and the audio it does not show stays hidden.
//  - A channel other clips play too is copied first (they keep their timing).
// JUCE-free; the edit runs inside AudioEngine::editSong.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/ClipEnvelope.h"
#include "core/ClipOps.h"
#include "core/DialogueAlign.h"
#include "core/Instruments.h"
#include "core/PolyEdit.h"
#include "core/TempoMap.h"
#include "core/WarpEdit.h"

namespace lynx::vocalalign
{
// Why a clip can't be aligned (the dialog says it in words)
enum class Obstacle
{
    none,
    notAudio,    // not an audio clip, or its file is missing
    reversed,    // plays backwards: warp markers run forwards
    notesEdited, // its notes were edited (core/PolyEdit): a warped clip plays the file without those edits
    ara,         // edited in an ARA plugin, which times it itself
    trimmed,     // precomputed effects cut the file (core/SamplePrecompute): markers count from the file's start
    pitch        // it is resampled so far that its pitch can't be kept (over 24 semitones)
};

// What the clip has that the alignment builds on (the dialog says that it stays)
struct Existing
{
    bool markers = false;   // warp markers of its own
    bool stretch = false;   // a stretch that keeps the pitch
    bool resampled = false; // a speed change that moves the pitch too: it becomes a pitch shift, so it sounds the same
};

inline bool tempoMoves (const Song& song) { return tempomap::tempoAutomation (song) >= 0 || tempomap::hasTempoEvents (song); }
inline double secondsPerTick (const Song& song) noexcept { return 60.0 / (std::max (1.0, song.bpm) * ppq); }
inline double secondsAtTick (const Song& song, double tick)
{
    if (! tempoMoves (song))
        return tick * secondsPerTick (song);
    const auto whole = std::floor (tick);
    const auto a = song.secondsForTicks ((std::int64_t) whole);
    return tick == whole ? a : a + (tick - whole) * (song.secondsForTicks ((std::int64_t) whole + 1) - a);
}
inline double tickAtSecond (const Song& song, double seconds)
{
    auto tick = seconds / secondsPerTick (song);
    if (! tempoMoves (song))
        return tick;
    auto lo = 0.0, hi = std::max (1.0, tick);
    while (secondsAtTick (song, hi) < seconds && hi < 1.0e10)
        hi *= 2.0;
    for (int i = 0; i < 60 && hi - lo > 1.0e-4; ++i)
        (secondsAtTick (song, tick = 0.5 * (lo + hi)) < seconds ? lo : hi) = tick;
    return 0.5 * (lo + hi);
}

// How a clip plays its file now. Beats are the channel's content beats (SamplerSettings::warp), counted at the song's
// tempo; the clip's own stretch is in secondsPerBeat. While it plays, an audio clip runs at one speed (a moving tempo
// moves where it starts, not how fast it plays).
struct Timing
{
    double start = 0.0, length = 0.0; // song seconds
    double fileSeconds = 0.0;
    double firstBeat = 0.0;           // the content beat at the clip's start
    double secondsPerBeat = 0.5;
    std::vector<WarpPoint> map;       // file seconds -> content beats, from the file's start to its end
    bool backwards = false;

    double end() const noexcept { return start + length; }
    double beatAt (double songSeconds) const noexcept { return firstBeat + (songSeconds - start) / secondsPerBeat; }
    double fileAt (double songSeconds) const { return warpedit::secondsAt (map, beatAt (songSeconds)); }
    double songAt (double beat) const noexcept { return start + (beat - firstBeat) * secondsPerBeat; }
};

inline bool timingOf (const Song& song, int index, const std::shared_ptr<const SampleData>& sample, Timing& out)
{
    if (index < 0 || index >= (int) song.playlist.size() || sample == nullptr || sample->frames() < 2 || ! (sample->sampleRate > 0.0))
        return false;
    const auto& c = song.playlist[(std::size_t) index];
    if (c.kind != ClipKind::audio || c.channel < 0 || c.channel >= (int) song.channels.size() || c.length < 1)
        return false;
    const auto& ch = song.channels[(std::size_t) c.channel];
    const auto rate = sample->sampleRate;
    out.fileSeconds = (double) sample->frames() / rate;
    out.map = warpedit::editableMarkers (ch.sampler, out.fileSeconds);
    if (out.map.size() >= 2)
    {
        // (markers that stop short of the file's ends: the end segments go on, as they play)
        const auto a = warpedit::beatAt (out.map, 0.0), b = warpedit::beatAt (out.map, out.fileSeconds);
        std::erase_if (out.map, [&] (const WarpPoint& p) { return p.seconds < 1.0e-6 || p.seconds > out.fileSeconds - 1.0e-6; });
        out.map.insert (out.map.begin(), { 0.0, a });
        out.map.push_back ({ out.fileSeconds, b });
    }
    else
    {
        const auto span = clipops::clipSpan (ch, sample);
        const auto perTick = clipops::framesPerTick (ch, (double) span.frames, rate, song.bpm);
        if (! (perTick > 0.0) || span.frames < 2)
            return false;
        out.map = { { (double) span.first / rate, 0.0 }, { (double) (span.first + span.frames) / rate, (double) span.frames / perTick / ppq } };
    }
    const auto stretch = std::clamp (c.stretch, 0.01, 100.0);
    out.start = secondsAtTick (song, (double) c.start);
    out.length = secondsAtTick (song, (double) c.end()) - out.start;
    out.firstBeat = ((double) c.offset + (double) c.offsetFraction) / ppq / stretch;
    out.secondsPerBeat = secondsPerTick (song) * ppq * stretch;
    out.backwards = clipops::playsBackwards (ch, c);
    return true;
}

// The pitch (semitones) a clip gets from being resampled by its stretch, which a stretch that keeps the pitch would lose
inline double resampledPitch (const SamplerSettings& s, const Clip& c, double fileSeconds, double bpm) noexcept
{
    if (s.keepPitch)
        return 0.0;
    auto speed = 1.0 / std::clamp (c.stretch, 0.01, 100.0);
    if (s.stretchBeats > 0.0f)
        speed *= fileSeconds / ((double) s.stretchBeats * 60.0 / std::max (1.0, bpm));
    return 12.0 * std::log2 (speed);
}

inline Obstacle obstacleOf (const Song& song, int index, const std::shared_ptr<const SampleData>& sample)
{
    Timing t;
    if (! timingOf (song, index, sample, t))
        return Obstacle::notAudio;
    const auto& c = song.playlist[(std::size_t) index];
    const auto& ch = song.channels[(std::size_t) c.channel];
    if (ch.ara.active())
        return Obstacle::ara;
    if (! polyedit::stateKey (ch.polyEdit).empty())
        return Obstacle::notesEdited;
    if (t.backwards)
        return Obstacle::reversed;
    if (const auto span = clipops::clipSpan (ch, sample); span.first != 0 || span.frames + 1 < (std::int64_t) sample->frames())
        return Obstacle::trimmed;
    if (std::abs ((double) ch.sampler.pitch + resampledPitch (ch.sampler, c, t.fileSeconds, song.bpm)) > 24.0)
        return Obstacle::pitch;
    return Obstacle::none;
}

inline Existing existingOf (const Song& song, int index, double fileSeconds)
{
    Existing e;
    const auto& c = song.playlist[(std::size_t) index];
    const auto& s = song.channels[(std::size_t) c.channel].sampler;
    e.markers = warpedit::editableMarkers (s, fileSeconds).size() > 2;
    e.stretch = s.keepPitch && (s.stretchBeats > 0.0f || c.stretch != 1.0);
    e.resampled = std::abs (resampledPitch (s, c, fileSeconds, song.bpm)) > 0.005;
    return e;
}

// The clips grouped into layers: one each, or the pieces of a cut take that continue each other
inline std::vector<std::vector<int>> layersOf (const Song& song, std::vector<int> clips)
{
    std::erase_if (clips, [&] (int i) { return i < 0 || i >= (int) song.playlist.size() || song.playlist[(std::size_t) i].kind != ClipKind::audio; });
    std::sort (clips.begin(), clips.end(), [&] (int a, int b) {
        const auto& x = song.playlist[(std::size_t) a];
        const auto& y = song.playlist[(std::size_t) b];
        return x.track != y.track ? x.track < y.track : x.start != y.start ? x.start < y.start : a < b;
    });
    clips.erase (std::unique (clips.begin(), clips.end()), clips.end());
    std::vector<std::vector<int>> out;
    const auto steady = ! tempoMoves (song); // (under a moving tempo the pieces of a cut don't quite continue each other)
    for (const auto i : clips)
    {
        if (steady && ! out.empty() && clipops::continuesClip (song.playlist[(std::size_t) out.back().back()], song.playlist[(std::size_t) i]))
            out.back().push_back (i);
        else
            out.push_back ({ i });
    }
    return out;
}

// What the lead's track plays: its audio clips, the muted ones and `except` left out
inline std::vector<int> leadClips (const Song& song, int track, const std::vector<int>& except = {})
{
    std::vector<int> out;
    for (int i = 0; i < (int) song.playlist.size(); ++i)
        if (const auto& c = song.playlist[(std::size_t) i]; c.kind == ClipKind::audio && c.track == track && ! c.muted
                                                            && std::find (except.begin(), except.end(), i) == except.end())
            out.push_back (i);
    return out;
}

// The tracks that can lead `clips`: those with an audio clip over one of them in time, on another track (top to bottom)
inline std::vector<int> leadTracks (const Song& song, const std::vector<int>& clips)
{
    std::vector<int> out;
    for (const auto i : clips)
        for (const auto& c : song.playlist)
            if (const auto& l = song.playlist[(std::size_t) i]; c.kind == ClipKind::audio && ! c.muted && c.track != l.track && c.start < l.end() && c.end() > l.start)
                out.push_back (c.track);
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    return out;
}

// The lead the dialog starts with (its list changes it): a track whose name or clip says so ("Lead vox"), else the top one
// of several selected tracks, else the nearest one above the selection, else the nearest below. -1: none.
inline int pickLead (const Song& song, const std::vector<int>& clips)
{
    const auto tracks = leadTracks (song, clips);
    if (tracks.empty())
        return -1;
    auto top = std::numeric_limits<int>::max(), bottom = 0;
    for (const auto i : clips)
    {
        top = std::min (top, song.playlist[(std::size_t) i].track);
        bottom = std::max (bottom, song.playlist[(std::size_t) i].track);
    }
    const auto says = [] (std::string name) {
        for (auto& c : name)
            c = c >= 'A' && c <= 'Z' ? (char) (c + 32) : c;
        for (const auto* word : { "lead", "main vo", "principal", "guide" })
            if (name.find (word) != std::string::npos)
                return true;
        return false;
    };
    for (const auto t : tracks)
    {
        if (t < (int) song.playlistTracks.size() && says (song.playlistTracks[(std::size_t) t].name))
            return t;
        for (const auto i : leadClips (song, t))
            if (const auto ch = song.playlist[(std::size_t) i].channel; ch >= 0 && ch < (int) song.channels.size() && says (song.channels[(std::size_t) ch].name))
                return t;
    }
    if (bottom > top)
        return std::find (tracks.begin(), tracks.end(), top) != tracks.end() ? top : tracks.front();
    for (auto it = tracks.rbegin(); it != tracks.rend(); ++it)
        if (*it < top)
            return *it;
    return tracks.front();
}

// Adds what a clip plays between the song seconds `from` and `from` + out.size() / rate (mono, without its volume)
// (`stop` turning true: it gives up)
inline void addPlayed (const SampleData& sample, const Timing& t, double from, double rate, std::vector<float>& out, const std::atomic<bool>* stop = nullptr)
{
    const auto* l = sample.leftData();
    const auto* r = sample.isStereo() ? sample.rightData() : l;
    const auto frames = (double) sample.frames();
    const auto a = (std::int64_t) std::ceil ((t.start - from) * rate - 1.0e-6), b = (std::int64_t) std::ceil ((t.end() - from) * rate - 1.0e-6);
    for (auto i = std::max<std::int64_t> (0, a); i < std::min<std::int64_t> ((std::int64_t) out.size(), b); ++i)
    {
        if ((i & 0xffff) == 0 && stop != nullptr && stop->load (std::memory_order_relaxed))
            return;
        auto at = t.fileAt (from + (double) i / rate) * sample.sampleRate;
        if (t.backwards)
            at = (t.map.front().seconds + t.map.back().seconds) * sample.sampleRate - 1.0 - at;
        if (std::abs (at - std::round (at)) < 1.0e-4)
            at = std::round (at);
        if (! (at >= 0.0) || at > frames - 1.0)
            continue;
        const auto k = (std::size_t) at;
        const auto next = std::min (k + 1, (std::size_t) frames - 1);
        const auto f = (float) (at - (double) k);
        out[(std::size_t) i] += 0.5f * ((l[k] + r[k]) * (1.0f - f) + (l[next] + r[next]) * f);
    }
}

// A layer's window for the analysis: its own seconds and `maxMove` round them, in song seconds
struct Window
{
    double from = 0.0, seconds = 0.0;
};
inline Window windowOf (const Timing& first, const Timing& last, double maxMove) noexcept
{
    const auto from = std::max (0.0, first.start - maxMove);
    return { from, last.end() + maxMove - from };
}

// What an aligned layer gets. Applied by apply().
struct Plan
{
    struct Piece
    {
        int clip = -1;
        std::uint64_t uid = 0;
        std::int64_t start = 0, length = 1;
        double offset = 0.0; // content ticks
    };
    std::vector<Piece> pieces;
    std::vector<WarpPoint> before, markers; // the file's timing now (Timing::map) and after
    double stretchTicks = ppq;              // content ticks per channel beat (the clip's own stretch)
    double pitch = 0.0;                     // semitones to add (Timing: a resampled clip keeps its pitch)
    bool vocal = false;                     // the stretch mode becomes Vocal (the clip had none that keeps the pitch)
    double late = 0.0, most = 0.0;          // seconds: how late it was as a whole, the furthest it moves
    bool valid() const noexcept { return ! pieces.empty() && markers.size() >= 2; }
};

// `map`: the layer's shaped map, its seconds counted from the song second `from`. An edge of the layer that another clip of
// the track touches stays; else it moves with the audio, so no hidden audio appears and none is lost.
inline Plan planOf (const Song& song, const std::vector<int>& layer, const Timing& t, const align::Map& map, double from)
{
    Plan plan;
    if (layer.empty() || map.empty() || t.map.size() < 2)
        return plan;
    const auto takeAt = [&] (double s) { return from + map.takeAt (s - from); };
    const auto newPlace = [&] (double old) { // where what played at `old` plays now (the map's inverse)
        auto lo = old - 5.0, hi = old + 5.0;
        for (int i = 0; i < 50; ++i)
            (takeAt (0.5 * (lo + hi)) < old ? lo : hi) = 0.5 * (lo + hi);
        return 0.5 * (lo + hi);
    };
    const auto& first = song.playlist[(std::size_t) layer.front()];
    const auto& last = song.playlist[(std::size_t) layer.back()];
    const auto touched = [&] (std::int64_t edge, double moved, bool left) {
        const auto tick = tickAtSecond (song, moved);
        for (int i = 0; i < (int) song.playlist.size(); ++i)
        {
            const auto& c = song.playlist[(std::size_t) i];
            if (c.track != first.track || std::find (layer.begin(), layer.end(), i) != layer.end())
                continue;
            if (left ? c.end() <= edge && (c.end() == edge || (double) c.end() > tick) : c.start >= edge && (c.start == edge || (double) c.start < tick))
                return true;
        }
        return false;
    };
    const auto oldEnd = secondsAtTick (song, (double) last.end());
    auto start = newPlace (t.start), end = newPlace (oldEnd);
    if (touched (first.start, start, true))
        start = t.start;
    if (touched (last.end(), end, false))
        end = oldEnd;
    start = std::max ({ 0.0, start, newPlace (t.songAt (t.map.front().beats)) }); // (nothing plays before the file's start)
    if (! (end > start + 0.005))
        return plan;

    const auto fileOf = [&] (double s) { return t.fileAt (takeAt (s)); };
    const auto f0 = std::clamp (fileOf (start), 0.0, t.fileSeconds);
    const auto beat0 = warpedit::beatAt (t.map, f0);
    const auto beatOf = [&] (double s) { return beat0 + (s - start) / t.secondsPerBeat; };
    struct Point
    {
        WarpPoint p;
        bool own; // the clip's own marker (kept)
    };
    std::vector<Point> inside { { { f0, beat0 }, false } };
    const auto last0 = std::min (end, newPlace (t.songAt (t.map.back().beats)));
    for (const auto& [g, take] : align::simplified (map, 0.002).points)
        if (const auto s = from + g; s > start && s < last0)
            inside.push_back ({ { fileOf (s), beatOf (s) }, false });
    for (const auto& p : t.map)
        if (const auto s = newPlace (t.songAt (p.beats)); s > start && s < last0)
            inside.push_back ({ { p.seconds, beatOf (s) }, true });
    inside.push_back ({ { fileOf (last0), beatOf (last0) }, false });
    std::sort (inside.begin(), inside.end(), [] (const Point& a, const Point& b) { return a.p.seconds < b.p.seconds; });
    // before the layer the file keeps its beats; after it they follow on
    for (const auto& p : t.map)
        if (p.seconds < f0 - 0.002)
            plan.markers.push_back (p);
    const auto f1 = inside.back().p.seconds, shift = inside.back().p.beats - warpedit::beatAt (t.map, f1);
    const auto gap = warpedit::minBeatGap;
    for (std::size_t i = 0; i < inside.size(); ++i)
    {
        const auto& q = inside[i];
        const auto close = [&] (const WarpPoint& a, const WarpPoint& b) { return b.seconds - a.seconds < 0.002 || b.beats - a.beats < gap; };
        if (! plan.markers.empty() && close (plan.markers.back(), q.p))
        {
            if (! q.own && i + 1 < inside.size())
                continue;
            while (plan.markers.size() > 1 && close (plan.markers.back(), q.p))
                plan.markers.pop_back();
            if (close (plan.markers.back(), q.p))
                continue;
        }
        plan.markers.push_back (q.p);
    }
    for (const auto& p : t.map)
        if (p.seconds > f1 + 0.002 && p.beats + shift > plan.markers.back().beats + 1.0e-6)
            plan.markers.push_back ({ p.seconds, p.beats + shift });
    // the file's two ends, exactly
    if (plan.markers.front().seconds > 0.0)
    {
        if (plan.markers.front().seconds <= 0.002)
            plan.markers.front().seconds = 0.0;
        else
            plan.markers.insert (plan.markers.begin(), { 0.0, 0.0 });
    }
    if (plan.markers.back().seconds < t.fileSeconds)
    {
        const auto end1 = warpedit::beatAt (plan.markers, t.fileSeconds);
        if (t.fileSeconds - plan.markers.back().seconds <= 0.002)
            plan.markers.pop_back();
        plan.markers.push_back ({ t.fileSeconds, end1 });
    }
    plan.before = t.map;
    plan.stretchTicks = ppq * std::clamp (first.stretch, 0.01, 100.0);
    const auto& sampler = song.channels[(std::size_t) first.channel].sampler;
    plan.pitch = resampledPitch (sampler, first, t.fileSeconds, song.bpm);
    plan.vocal = ! (sampler.keepPitch && (sampler.stretchBeats > 0.0f || first.stretch != 1.0));

    // the clips: whole ticks, the content under them exact
    std::vector<double> edges { start };
    for (std::size_t k = 1; k < layer.size(); ++k)
        edges.push_back (std::clamp (newPlace (secondsAtTick (song, (double) song.playlist[(std::size_t) layer[k]].start)), edges.back(), end));
    edges.push_back (end);
    std::vector<std::int64_t> ticks;
    for (const auto e : edges)
        ticks.push_back (std::max<std::int64_t> (ticks.empty() ? 0 : ticks.back() + 1, std::llround (tickAtSecond (song, e))));
    for (std::size_t k = 0; k < layer.size(); ++k)
    {
        const auto s = secondsAtTick (song, (double) ticks[k]);
        plan.pieces.push_back ({ layer[k], song.playlist[(std::size_t) layer[k]].uid, ticks[k], ticks[k + 1] - ticks[k], std::max (0.0, beatOf (s) * plan.stretchTicks) });
    }
    plan.late = align::lateness (map);
    for (std::size_t k = 0; k < map.points.size(); ++k)
        if (const auto s = from + map.points[k].first; s >= start && s <= end && (k >= map.loud.size() || map.loud[k] > 0.25f))
            plan.most = std::max (plan.most, std::abs (map.points[k].second - map.points[k].first));
    return plan;
}

// Whether anything but `clips` (other clips, the other arrangements and the clip grid too, or notes) plays the channel
inline bool shared (const Song& song, const std::vector<int>& clips, int channel)
{
    auto users = 0, own = 0;
    song.forEachClipList ([&] (const std::vector<Clip>& list) {
        for (const auto& c : list)
            users += c.kind == ClipKind::audio && c.channel == channel ? 1 : 0;
    });
    for (const auto i : clips)
        own += song.playlist[(std::size_t) i].channel == channel ? 1 : 0;
    if (users > own)
        return true;
    return std::any_of (song.patterns.begin(), song.patterns.end(), [&] (const Pattern& p) {
        return std::any_of (std::as_const (p.notes).begin(), std::as_const (p.notes).end(), [&] (const Note& n) { return n.channel == channel; });
    });
}

// Applies a plan (its clips are the ones it was made from). False: a clip is gone.
inline bool apply (Song& song, const Plan& plan)
{
    if (! plan.valid())
        return false;
    std::vector<int> clips;
    for (const auto& p : plan.pieces)
    {
        if (p.clip < 0 || p.clip >= (int) song.playlist.size() || song.playlist[(std::size_t) p.clip].kind != ClipKind::audio
            || song.playlist[(std::size_t) p.clip].uid != p.uid)
            return false;
        clips.push_back (p.clip);
    }
    auto channel = song.playlist[(std::size_t) clips.front()].channel;
    if (shared (song, clips, channel))
        channel = clipops::makeAudioUnique (song, clips);
    if (channel < 0 || channel >= (int) song.channels.size())
        return false;
    auto& s = song.channels[(std::size_t) channel].sampler;
    s.warp = plan.markers;
    s.pitch = (float) std::clamp ((double) s.pitch + plan.pitch, -24.0, 24.0);
    s.keepPitch = true;
    if (plan.vocal)
    {
        s.stretchMethod = StretchMethod::mono;
        s.flStretchMode = 0;
    }
    warpedit::syncLength (s, plan.markers.back().seconds);
    for (const auto& p : plan.pieces)
    {
        auto& c = song.playlist[(std::size_t) p.clip];
        c.start = p.start;
        c.length = p.length;
        c.offset = std::llround (p.offset);
        c.offsetFraction = (float) (p.offset - (double) c.offset);
        c.fadeIn = std::min (c.fadeIn, c.length);
        c.fadeOut = std::min (c.fadeOut, c.length - c.fadeIn);
        // the envelopes' points stay on the audio they were drawn on
        if (const auto* e = clipenv::of (song, c); e != nullptr && ! (e->volume.empty() && e->pan.empty()))
        {
            auto& own = clipenv::own (song, c);
            for (auto* lane : { &own.volume, &own.pan })
                for (auto& q : *lane)
                    q.tick = std::llround (warpedit::beatAt (plan.markers, warpedit::secondsAt (plan.before, (double) q.tick / plan.stretchTicks)) * plan.stretchTicks);
        }
    }
    return true;
}

// ---- the lead and the project's tempo ----
// An aligned layer follows the project's tempo (warp markers are beats). A lead that plays at its file's own speed does not,
// so a later tempo change would pull them apart. Made to follow too, it sounds the same at the tempo the song has now: its
// stretch is 1:1.
inline bool followsTempo (const Song& song, int index)
{
    const auto& c = song.playlist[(std::size_t) index];
    return song.channels[(std::size_t) c.channel].sampler.stretchBeats > 0.0f;
}

// Whether that is possible without a change to hear: nothing resamples the file
inline bool canFollowTempo (const Song& song, int index, const std::shared_ptr<const SampleData>& sample)
{
    if (obstacleOf (song, index, sample) != Obstacle::none)
        return false;
    const auto& c = song.playlist[(std::size_t) index];
    const auto& ch = song.channels[(std::size_t) c.channel];
    return c.stretch == 1.0 && ch.sampler.pitch == 0.0f && ch.misc.fineTune == 0.0f && ch.sampler.warp.empty() && ch.sampler.stretchPitch == 0.0f;
}

// Makes these clips (with their files' seconds) follow it. A channel that other clips or notes play too is copied first:
// those keep their own speed.
inline void followTempoToo (Song& song, const std::vector<std::pair<int, double>>& clips)
{
    std::vector<int> done;
    for (const auto& [first, fileSeconds] : clips)
    {
        const auto source = song.playlist[(std::size_t) first].channel;
        if (std::find (done.begin(), done.end(), first) != done.end() || followsTempo (song, first) || ! (fileSeconds > 0.0))
            continue;
        std::vector<int> same;
        for (const auto& entry : clips)
            if (song.playlist[(std::size_t) entry.first].channel == source)
                same.push_back (entry.first);
        done.insert (done.end(), same.begin(), same.end());
        const auto channel = shared (song, same, source) ? clipops::makeAudioUnique (song, same) : source;
        if (channel < 0)
            continue;
        auto& s = song.channels[(std::size_t) channel].sampler;
        s.stretchBeats = (float) (fileSeconds * std::max (1.0, song.bpm) / 60.0);
        s.keepPitch = true;
        s.stretchMethod = StretchMethod::mono;
        s.flStretchMode = 0;
    }
}
} // namespace lynx::vocalalign
