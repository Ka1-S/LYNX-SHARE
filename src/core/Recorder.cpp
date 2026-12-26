#include "core/Recorder.h"
#include "core/AutomationModes.h"
#include "core/LayoutStyle.h"
#include "core/MeterGrid.h"
#include "core/MidiControls.h"
#include "core/PlaylistOps.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace lynx
{
std::int64_t patternPositionForTick (const Song& song, double tick, std::int64_t loopLength)
{
    const auto position = (std::int64_t) std::floor (std::max (0.0, tick));

    if (song.mode == PlayMode::song)
    {
        const auto songLength = std::max<std::int64_t> (1, song.songLength());
        const auto inSong = position % songLength; // the song plays in a loop

        for (const auto& c : song.playlist)
            if (c.kind == ClipKind::pattern && c.pattern == song.currentPattern && inSong >= c.start && inSong < c.end())
                return clipPatternTick (song, c, inSong);
    }

    return position % std::max<std::int64_t> (1, loopLength);
}

void commitTake (Pattern& pattern, std::vector<Note> notes, RecordMode mode, std::int64_t grid, std::vector<int>& clearedChannels)
{
    if (mode == RecordMode::replace)
        for (const auto& n : notes)
            if (std::find (clearedChannels.begin(), clearedChannels.end(), n.channel) == clearedChannels.end())
            {
                clearedChannels.push_back (n.channel);
                auto& existing = pattern.notes;
                existing.erase (std::remove_if (existing.begin(), existing.end(), [&n] (const Note& o) { return o.channel == n.channel; }),
                                existing.end());
            }

    if (grid > 1)
        for (auto& n : notes)
            n.start = std::max<std::int64_t> (0, (n.start + grid / 2) / grid * grid);

    pattern.notes.insert (pattern.notes.end(), notes.begin(), notes.end());
    pattern.sortNotes();
}

void quantizeTake (std::vector<Note>& notes, const TakeQuantize& q)
{
    const auto nearest = [] (std::int64_t t, std::int64_t g) { return std::max<std::int64_t> (0, (t + g / 2) / g * g); };

    for (auto& n : notes)
    {
        const auto end = n.start + std::max<std::int64_t> (1, n.length);

        if (q.stepSequencer)
        {
            n.start = nearest (n.start, ticksPerStep);
            n.length = ticksPerStep;
            continue;
        }

        if (q.grid <= 1)
            continue;

        if (q.starts)
            n.start = nearest (n.start, q.grid);

        if (q.end == NoteEnd::quantize)
            n.length = std::max (q.grid, nearest (end, q.grid) - n.start);
        else if (q.end == NoteEnd::keepEnd)
            n.length = std::max<std::int64_t> (1, end - n.start);
        // keepLength: the length as played
    }
}

void commitTake (Pattern& pattern, std::vector<Note> notes, RecordMode mode, const TakeQuantize& q, std::vector<int>& clearedChannels)
{
    quantizeTake (notes, q);
    commitTake (pattern, std::move (notes), mode, 0, clearedChannels);
}

std::vector<PunchRange> punchRanges (const std::vector<Marker>& markers)
{
    std::vector<const Marker*> sorted;
    for (const auto& m : markers)
        if (m.action == Marker::punchIn || m.action == Marker::punchOut)
            sorted.push_back (&m);
    std::stable_sort (sorted.begin(), sorted.end(), [] (const Marker* a, const Marker* b) { return a->tick < b->tick; });

    std::vector<PunchRange> out;
    std::int64_t openAt = -1;
    bool any = false;
    for (const auto* m : sorted)
    {
        if (m->action == Marker::punchIn)
        {
            if (openAt < 0)
                openAt = m->tick;
        }
        else if (openAt >= 0 || ! any) // a stop with no start before it: from the song start
        {
            const auto from = openAt >= 0 ? openAt : 0;
            if (m->tick > from)
                out.push_back ({ from, m->tick });
            openAt = -1;
        }
        any = true;
    }
    if (openAt >= 0)
        out.push_back ({ openAt, std::numeric_limits<std::int64_t>::max() / 4 });
    if (out.empty() && any) // only markers that open and close nothing: an empty range (nothing recorded)
        out.push_back ({ 0, 0 });
    return out;
}

bool inPunchRanges (const std::vector<PunchRange>& ranges, double tick) noexcept
{
    if (ranges.empty())
        return true;
    return std::any_of (ranges.begin(), ranges.end(), [tick] (const PunchRange& r) { return tick >= (double) r.in && tick < (double) r.out; });
}

std::vector<ClipPart> punchParts (const std::vector<PunchRange>& ranges, std::int64_t start, std::int64_t length, std::int64_t offset)
{
    if (ranges.empty())
        return { { start, length, offset } };

    std::vector<ClipPart> out;
    const auto end = start + length;
    for (const auto& r : ranges)
    {
        const auto from = std::max (start, r.in), to = std::min (end, r.out);
        if (to > from)
            out.push_back ({ from, to - from, offset + (from - start) });
    }
    return out;
}

bool placePatternClipAt (Song& song, int pattern, std::int64_t tick, int track)
{
    if (pattern < 0 || pattern >= (int) song.patterns.size())
        return false;

    tick = std::max<std::int64_t> (0, tick);

    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::pattern && c.pattern == pattern && tick >= c.start && tick < c.end())
            return false;

    const auto bar = song.barAt (tick);
    Clip clip;
    clip.kind = ClipKind::pattern;
    clip.pattern = pattern;
    clip.start = bar.tick;
    clip.length = song.patterns[(std::size_t) pattern].effectiveLength (song.meter());

    clip.track = track >= 0 ? track : patternClipTrack (song, clip.start);
    song.playlist.push_back (clip);
    return true;
}

int patternClipTrack (const Song& song, std::int64_t start)
{
    // the first track with nothing from the clip's start on, a clip ending right there included: the take's clip grows
    // to the right while recording (FL, round 168k [EXEC] fl2: Pattern 1 on Track 1 up to bar 2, the take's clip from
    // bar 2 went to Track 2; on an empty Playlist to Track 1)
    for (int track = 0;; ++track)
    {
        const auto busy = std::any_of (song.playlist.begin(), song.playlist.end(), [&] (const Clip& c) {
            return c.track == track && c.end() >= start;
        });
        if (! busy)
            return track;
    }
}

namespace
{
// The clip of the take's pattern playing at song position `tick` (the last one in the list, as the Playlist draws it).
// `pattern` < 0: the current pattern (FL's take); NoteRecorder::freshClip: none (issue #538: a take into a new clip of a
// track, whose pattern has no clip yet).
const Clip* currentPatternClipAt (const Song& song, std::int64_t tick, int pattern = -1)
{
    if (pattern == NoteRecorder::freshClip)
        return nullptr;
    if (pattern < 0)
        pattern = song.currentPattern;
    const Clip* found = nullptr;
    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::pattern && c.pattern == pattern && tick >= c.start && tick < c.end())
            found = &c;
    return found;
}

bool inCurrentPatternClip (const Song& song, std::int64_t tick, int pattern = -1)
{
    return currentPatternClipAt (song, tick, pattern) != nullptr;
}

} // namespace

// Where a take played at song `tick` inside clip `c` lands in its pattern: its place along the clip, never folded by the
// pattern's length, with LYNX's "Stretched pattern clips loop their pattern" on or off (issue #126; FL's rule, round
// 168k [EXEC]: a 1-bar pattern's clip stretched to 4 bars, notes played at bars 2.1 / 3.3 / 4.2 stayed there and the
// pattern became 4 bars). 0.1.23 folded the take into the pattern with the option on, so a take in an empty clip only
// ever filled its first bar.
std::int64_t clipPatternTick (const Song&, const Clip& c, std::int64_t tick)
{
    return tick - c.start + c.offset;
}

std::int64_t clipLoopLength (const Song& song, const Clip& c)
{
    if (! stretchedClipsLoop() || c.pattern < 0 || c.pattern >= (int) song.patterns.size())
        return 0;
    const auto length = song.patterns[(std::size_t) c.pattern].effectiveLength (song.meter());
    return length > 0 && c.offset + c.length > length ? length : 0;
}

std::int64_t patternContentLength (const Song& song, int pattern)
{
    if (pattern < 0 || pattern >= (int) song.patterns.size())
        return 0;
    const auto& p = song.patterns[(std::size_t) pattern];
    std::int64_t end = 0;
    for (const auto& n : p.notes)
        end = std::max (end, n.start + std::max<std::int64_t> (1, n.length));
    if (end <= 0)
        return 0;
    const std::int64_t bar = song.barTicks();
    return std::min ((end + bar - 1) / bar * bar, std::max<std::int64_t> (1, p.effectiveLength (song.meter())));
}

std::int64_t takeOriginFor (const Song& song, std::int64_t tick, bool* fromClip, int pattern)
{
    tick = std::max<std::int64_t> (0, tick);
    if (const auto* c = currentPatternClipAt (song, tick, pattern))
    {
        if (fromClip != nullptr)
            *fromClip = true;
        return c->start - c->offset;
    }
    if (fromClip != nullptr)
        *fromClip = false;
    auto origin = song.barAt (tick).tick;
    // a loop region plays over and over: its notes keep one origin, the bar the region starts in
    if (song.hasLoop() && tick >= song.loopStart && tick < song.loopEnd)
        origin = std::min (origin, song.barAt (song.loopStart).tick);
    return origin;
}

std::int64_t songNotePosition (const Song& song, std::int64_t tick, std::int64_t origin, int pattern)
{
    tick = std::max<std::int64_t> (0, tick);
    if (const auto* c = currentPatternClipAt (song, tick, pattern))
        return std::max<std::int64_t> (0, clipPatternTick (song, *c, tick));
    auto local = tick - std::max<std::int64_t> (0, origin);
    if (local < 0) // played after the song (or the loop region) went back to its start: the take goes on after it
        local += song.hasLoop() ? song.loopEnd - song.loopStart : std::max<std::int64_t> (1, song.songLength());
    return std::max<std::int64_t> (0, local);
}

bool growForSongTake (Song& song, int pattern, std::int64_t origin, std::int64_t reach, const std::vector<Note>& notes)
{
    if (pattern < 0 || pattern >= (int) song.patterns.size() || notes.empty() || origin < 0)
        return false;

    auto& p = song.patterns[(std::size_t) pattern];
    bool changed = false;
    std::int64_t lastStart = -1;
    for (const auto& n : notes)
        lastStart = std::max (lastStart, n.start);

    // a set length grows by whole bars to the notes recorded past it (FL's pattern length follows its notes)
    const std::int64_t bar = song.barTicks();
    if (p.lengthTicks > 0 && lastStart >= p.lengthTicks)
    {
        p.lengthTicks = (lastStart / bar + 1) * bar;
        changed = true;
    }

    // the take's clip (the one whose pattern start is the origin) reaches the bar of the last note when no clip of the
    // pattern plays there: from its pattern position on, the whole pattern (it stays an automatic-length clip)
    if (reach < origin)
        return changed;
    const auto lastSong = reach;
    const auto covered = std::any_of (song.playlist.begin(), song.playlist.end(), [&] (const Clip& c) {
        return c.kind == ClipKind::pattern && c.pattern == pattern && lastSong >= c.start && lastSong < c.end();
    });
    if (covered)
        return changed;
    Clip* take = nullptr;
    for (auto& c : song.playlist)
        if (c.kind == ClipKind::pattern && c.pattern == pattern && c.start - c.offset == origin && c.start <= lastSong
            && (take == nullptr || c.end() > take->end()))
            take = &c;
    if (take == nullptr)
        return changed;
    const auto lastBar = song.barAt (lastSong);
    const auto end = std::max (lastBar.tick + std::max<std::int64_t> (1, lastBar.length), origin + p.effectiveLength (song.meter()));
    if (end > take->end())
    {
        take->length = end - take->start;
        changed = true;
    }
    return changed;
}

void commitNoteBatch (Song& song, const NoteRecorder& recorder, std::vector<Note> notes, RecordMode mode, const TakeQuantize& q,
                      std::vector<int>& clearedChannels, bool placeClip, bool firstBatch, int intoPattern, int onTrack)
{
    const auto pattern = intoPattern >= 0 ? intoPattern : song.currentPattern;
    if (pattern < 0 || pattern >= (int) song.patterns.size() || notes.empty())
        return;
    quantizeTake (notes, q);
    // a note folded into the loop (foldedTakeTick) and quantised onto the loop's end goes to its start (the next pass's
    // first beat); a note of the first pass quantised there too, as 0.1.23 did
    if (song.mode == PlayMode::song && recorder.originFromClip() && recorder.foldLoop() > 0 && recorder.foldContent() > 0)
        for (auto& n : notes)
            if (n.start == recorder.foldLoop())
                n.start = 0;
    // the same with the Piano roll's time selection in Pattern mode (round 192e): it plays from its start again
    if (const auto range = recorder.playedRange(); song.mode == PlayMode::pattern && range.active())
        for (auto& n : notes)
            if (n.start == range.to)
                n.start = range.from;
    commitTake (song.patterns[(std::size_t) pattern], notes, mode, 0, clearedChannels);

    if (song.mode != PlayMode::song || recorder.songOrigin() < 0)
        return;
    if (placeClip && firstBatch && ! recorder.originFromClip())
        placePatternClipAt (song, pattern, recorder.songOrigin(), onTrack);
    growForSongTake (song, pattern, recorder.songOrigin(), recorder.originReach(), notes);
}

// --- live note timing and the count-in catch (round 170d) -------------------------------------------------------------

double liveTickAt (const LiveClock& clock, double eventMs, double compensationMs) noexcept
{
    if (! clock.running || clock.ticksPerMs <= 0.0)
        return clock.tick;
    // (a time stamp from another clock or a stale queue: at most a quarter second either way)
    const auto elapsed = std::clamp (eventMs - clock.timeMs, -250.0, 250.0);
    return clock.tick + (elapsed - std::max (0.0, compensationMs)) * clock.ticksPerMs;
}

std::int64_t countInWrap (std::int64_t countIn, std::int64_t loopLength) noexcept
{
    const auto loop = std::max<std::int64_t> (1, loopLength);
    return std::max<std::int64_t> (1, (std::max<std::int64_t> (0, countIn) + loop - 1) / loop) * loop;
}

bool catchEarlyNote (RecordedEvent& e, CountInCatch& c)
{
    if (c.start < 0)
        return true;
    auto found = std::find_if (c.moved.begin(), c.moved.end(), [&e] (const CountInCatch::Moved& m) { return m.channel == e.channel && m.key == e.key; });
    const auto start = (double) c.start;

    if (e.on)
    {
        if (found != c.moved.end()) // a repeated note-on: the previous one's move is over
            c.moved.erase (found);
        if (e.tick >= start)
            return true;
        if (e.tick >= start - (double) std::max<std::int64_t> (0, c.window))
        {
            c.moved.push_back ({ e.channel, e.key, start - e.tick, false });
            e.tick = start;
            return true;
        }
        if (c.songMode)
            return e.tick >= 0.0; // its real song position (nothing before the song start)
        const auto wrap = (double) std::max<std::int64_t> (1, c.wrap);
        c.moved.push_back ({ e.channel, e.key, wrap, true });
        e.tick += wrap;
        return true;
    }

    // a release: follows its note-on's move
    if (found == c.moved.end())
        return true;
    if (e.tick < start)
        e.tick += found->shift; // released before the start: the played length
    else if (found->wrapped)
        e.tick = start + (double) std::max<std::int64_t> (1, c.wrap); // held over the start: to the loop's end
    // (a caught note released after the start keeps its release)
    c.moved.erase (found);
    return true;
}

std::int64_t countInLength (const Song& song, int bars, std::int64_t tick)
{
    // (issue #504, round 193d: the whole bar of the signature there, the pattern's own in Pattern mode)
    tick = std::max<std::int64_t> (0, tick);
    if (song.mode == PlayMode::pattern && ! song.patterns.empty())
    {
        const auto& p = song.patterns[(std::size_t) std::clamp (song.currentPattern, 0, (int) song.patterns.size() - 1)];
        return std::max (0, bars) * metergrid::sectionAt (song, p, tick % std::max<std::int64_t> (1, p.effectiveLength (song.meter()))).bar();
    }
    return std::max (0, bars) * metergrid::sectionAt (song, tick).bar();
}

// --- automation recording (REA round 143) ---------------------------------------------------------------

namespace
{
std::int64_t nearestOnGrid (std::int64_t t, std::int64_t grid) noexcept
{
    return grid > 1 ? std::max<std::int64_t> (0, (t + grid / 2) / grid * grid) : t;
}

struct LocalPoint
{
    std::int64_t tick = 0;
    float value = 0.0f;
};

// Splits points at the loop's wrap (a tick that goes back) into runs that move forward.
std::vector<std::vector<LocalPoint>> forwardRuns (const std::vector<LocalPoint>& points)
{
    std::vector<std::vector<LocalPoint>> runs;
    for (const auto& p : points)
    {
        if (runs.empty() || p.tick < runs.back().back().tick)
            runs.emplace_back();
        auto& run = runs.back();
        if (! run.empty() && run.back().tick == p.tick)
            run.back().value = p.value; // one value per tick: the last one
        else
            run.push_back (p);
    }
    return runs;
}

bool sameValue (float a, float b) noexcept { return std::abs (a - b) < 1.0e-6f; }
} // namespace

std::int64_t songTickForRecorded (const Song& song, double tick, bool linear)
{
    auto t = (std::int64_t) std::floor (std::max (0.0, tick));
    if (linear && ! song.hasLoop())
        return t;
    if (song.hasLoop())
    {
        if (t >= song.loopEnd)
            t = song.loopStart + (t - song.loopStart) % std::max<std::int64_t> (1, song.loopEnd - song.loopStart);
        return t;
    }
    if (const auto length = song.songLength(); length > 0)
        t %= length;
    return t;
}

void thinAutomation (std::vector<AutomationPoint>& points, std::int64_t from, std::int64_t to)
{
    for (std::size_t i = 1; i + 1 < points.size();)
    {
        const auto& p = points[i];
        if (p.tick >= from && p.tick <= to && sameValue (points[i - 1].value, p.value) && sameValue (points[i + 1].value, p.value)
            && points[i - 1].tension == 0.0f && p.tension == 0.0f && points[i - 1].mode == 0 && p.mode == 0)
            points.erase (points.begin() + (std::ptrdiff_t) i);
        else
            ++i;
    }
}

void growTakeClip (Song& song, const AutomationWrite& w, std::int64_t tick, bool finished)
{
    if (! w.createdByTake || w.automation < 0)
        return;
    for (auto& c : song.playlist)
        if (c.kind == ClipKind::automation && c.automation == w.automation)
        {
            if (tick <= c.start)
                return;
            auto end = std::max (c.end(), tick);
            if (finished)
            {
                const auto bar = song.barAt (std::max<std::int64_t> (c.start, end - 1));
                end = std::max (end, bar.tick + std::max<std::int64_t> (1, bar.length));
            }
            c.length = end - c.start;
            return;
        }
}

void commitAutomationPoints (Song& song, AutomationWrite& w, std::vector<RecordedValue> points, std::int64_t grid, bool linear)
{
    std::vector<LocalPoint> ticks;
    for (const auto& p : points)
        ticks.push_back ({ nearestOnGrid (songTickForRecorded (song, p.tick, linear), grid), std::clamp (p.value, 0.0f, 1.0f) });

    for (const auto& run : forwardRuns (ticks))
    {
        const auto t0 = run.front().tick, t1 = run.back().tick;
        auto covers = [&] (const Clip& c, bool own) {
            // (the take's own clip covers everything after its start: it grows with the take, even over a pause of
            // the gesture — issue #12, a new clip began after every pause)
            return c.kind == ClipKind::automation && c.start <= t0 && (own || t0 < c.end());
        };

        // the clip to write into: the one this take writes, else a clip of the parameter playing there, else a new one
        int clipIndex = -1;
        for (int i = 0; i < (int) song.playlist.size(); ++i)
            if (song.playlist[(std::size_t) i].automation == w.automation && w.automation >= 0 && covers (song.playlist[(std::size_t) i], w.createdByTake))
                clipIndex = i;
        if (clipIndex < 0)
            for (int i = 0; i < (int) song.playlist.size(); ++i)
            {
                const auto& c = song.playlist[(std::size_t) i];
                if (covers (c, false) && c.automation >= 0 && c.automation < (int) song.automations.size()
                    && song.automations[(std::size_t) c.automation].target == w.target && ! song.automations[(std::size_t) c.automation].isLive())
                    clipIndex = i;
            }
        if (clipIndex >= 0 && song.playlist[(std::size_t) clipIndex].automation != w.automation)
        {
            w.automation = song.playlist[(std::size_t) clipIndex].automation;
            w.createdByTake = false;
            w.lastLocal = -1;
        }
        if (clipIndex < 0)
        {
            Automation a;
            a.name = w.name;
            a.target = w.target;
            song.automations.push_back (std::move (a));
            const auto bar = song.barAt (t0);
            Clip clip;
            clip.kind = ClipKind::automation;
            clip.automation = (int) song.automations.size() - 1;
            clip.start = bar.tick;
            clip.length = std::max<std::int64_t> (1, bar.length);
            // the first track with nothing from the clip's start on (the clip grows while recording)
            for (int track = 0;; ++track)
                if (std::none_of (song.playlist.begin(), song.playlist.end(), [&] (const Clip& c) { return c.track == track && c.end() > clip.start; }))
                {
                    clip.track = track;
                    break;
                }
            song.playlist.push_back (clip);
            clipIndex = (int) song.playlist.size() - 1;
            w.automation = clip.automation;
            w.createdByTake = true;
            w.lastLocal = -1;
        }

        auto& clip = song.playlist[(std::size_t) clipIndex];
        if (w.createdByTake && t1 >= clip.end()) // the take's own clip grows by bars
        {
            const auto bar = song.barAt (t1);
            clip.length = std::max (t1 + 1, bar.tick + std::max<std::int64_t> (1, bar.length)) - clip.start;
        }

        auto& a = song.automations[(std::size_t) clip.automation];
        std::vector<AutomationPoint> fresh;
        for (const auto& p : run)
            if (p.tick >= clip.start && p.tick < clip.end()) // an existing clip is not stretched
                fresh.push_back ({ p.tick - clip.start + clip.offset, p.value, 0.0f });
        writeRecordedStretch (a, std::move (fresh), w);
    }
}

void writeRecordedStretch (Automation& a, std::vector<AutomationPoint> fresh, AutomationWrite& w)
{
    if (fresh.empty())
        return;
    // round 190mx (GitHub #198): a hand move sampled about 30 times a second is kept as the few points that draw the same
    // curve within recordThinTolerance (the first and last of each batch stay, so batches join exactly)
    thinRecordedCurve (fresh, recordThinTolerance);

    const auto l0 = fresh.front().tick, l1 = fresh.back().tick;
    const auto continuing = w.lastLocal >= 0 && w.lastLocal < l0;
    const auto from = continuing ? w.lastLocal + 1 : l0;
    const auto hasBefore = std::any_of (a.points.begin(), a.points.end(), [&] (const AutomationPoint& p) { return p.tick < from; });
    const auto hasAfter = std::any_of (a.points.begin(), a.points.end(), [&] (const AutomationPoint& p) { return p.tick > l1 + 1; });
    const auto oldAtFrom = a.valueAt ((double) from - 1.0);
    const auto oldAfter = a.valueAt ((double) l1 + 1.0);
    if (! continuing) // (round 190pa: what Touch glides back to)
        w.hadCurve = ! a.points.empty();
    w.returnValue = oldAfter;

    // what lay under the gesture is replaced; the curve before and after it stays
    a.points.erase (std::remove_if (a.points.begin(), a.points.end(), [&] (const AutomationPoint& p) { return p.tick >= from && p.tick <= l1 + 1; }),
                    a.points.end());
    if (! continuing && hasBefore && from > 0)
        a.points.push_back ({ from - 1, oldAtFrom, 0.0f });
    a.points.insert (a.points.end(), fresh.begin(), fresh.end());
    if (hasAfter)
        a.points.push_back ({ l1 + 1, oldAfter, 0.0f });
    std::stable_sort (a.points.begin(), a.points.end(), [] (const AutomationPoint& x, const AutomationPoint& y) { return x.tick < y.tick; });
    thinAutomation (a.points.edit(), from, l1);
    w.lastLocal = l1;
}

bool automationTakeFrame (int mode, bool held, double msSinceMove, double tick, float value, double takeStart, bool& started,
                          std::vector<RecordedValue>& pending)
{
    const auto m = automodes::fromInt (mode);
    if (! automodes::stillWriting (m, held, msSinceMove))
        return false;
    if (automodes::writesFromStart (m) && ! started && takeStart >= 0.0 && takeStart < tick)
        pending.push_back ({ takeStart, value });
    started = true;
    pending.push_back ({ tick, value });
    return true;
}

bool glideBackToCurve (Automation& a, const AutomationWrite& w, std::int64_t ticks)
{
    if (w.lastLocal < 0 || ! w.hadCurve || ticks <= 1)
        return false;
    const auto t0 = w.lastLocal, target = t0 + ticks;
    // the curve that was there: the points after the stretch's return point are the old ones; with none, the old curve
    // held the value it had after the stretch
    const auto later = std::any_of (a.points.begin(), a.points.end(), [t0] (const AutomationPoint& p) { return p.tick > t0 + 1; });
    const auto value = later ? a.valueAt ((double) target) : w.returnValue;
    if (value < 0.0f)
        return false;
    a.points.erase (std::remove_if (a.points.begin(), a.points.end(), [=] (const AutomationPoint& p) { return p.tick > t0 && p.tick <= target; }),
                    a.points.end());
    a.points.push_back ({ target, std::clamp (value, 0.0f, 1.0f), 0.0f });
    std::stable_sort (a.points.begin(), a.points.end(), [] (const AutomationPoint& x, const AutomationPoint& y) { return x.tick < y.tick; });
    return true;
}

void thinRecordedCurve (std::vector<AutomationPoint>& points, float tolerance)
{
    if (points.size() < 3 || tolerance <= 0.0f)
        return;
    // Ramer-Douglas-Peucker on (tick, value) with the distance measured along the value axis (what is heard): a point
    // stays when the straight line between the points kept around it misses it by more than `tolerance`
    std::vector<char> keep (points.size(), 0);
    keep.front() = keep.back() = 1;
    std::vector<std::pair<std::size_t, std::size_t>> spans { { 0, points.size() - 1 } };
    while (! spans.empty())
    {
        const auto [a, b] = spans.back();
        spans.pop_back();
        if (b <= a + 1)
            continue;
        const auto& pa = points[a];
        const auto& pb = points[b];
        const auto span = (double) (pb.tick - pa.tick);
        auto worst = 0.0;
        auto at = a;
        for (auto i = a + 1; i < b; ++i)
        {
            const auto f = span > 0.0 ? (double) (points[i].tick - pa.tick) / span : 0.0;
            const auto line = (double) pa.value + f * (double) (pb.value - pa.value);
            if (const auto d = std::abs ((double) points[i].value - line); d > worst)
            {
                worst = d;
                at = i;
            }
        }
        if (worst > (double) tolerance)
        {
            keep[at] = 1;
            spans.push_back ({ a, at });
            spans.push_back ({ at, b });
        }
    }
    std::size_t out = 0;
    for (std::size_t i = 0; i < points.size(); ++i)
        if (keep[i] != 0)
            points[out++] = points[i];
    points.resize (out);
}

bool recordsAsPatternEvents (const AutomationTarget& t) noexcept
{
    // (a controller's pitch wheel, pressure and CCs on a channel are not the generator's own parameters)
    return t.kind == AutomationTargetKind::channelParam && ! midictl::isMidiParam (t.param);
}

AutomationDestination recordedAutomationDestination (bool songMode, int layoutStyle, const AutomationTarget& t) noexcept
{
    if (! songMode)
        return AutomationDestination::patternEvents;
    const auto style = (layoutstyle::Style) layoutStyle;
    if (style == layoutstyle::Style::clipLaunch)
        return AutomationDestination::lane;
    if (style == layoutstyle::Style::pattern && recordsAsPatternEvents (t))
        return AutomationDestination::patternEvents;
    return AutomationDestination::automationClip;
}

void commitLanePoints (Song& song, AutomationWrite& w, std::vector<RecordedValue> points, std::int64_t grid, bool linear)
{
    std::vector<LocalPoint> ticks;
    for (const auto& p : points)
        ticks.push_back ({ nearestOnGrid (songTickForRecorded (song, p.tick, linear), grid), std::clamp (p.value, 0.0f, 1.0f) });
    for (const auto& run : forwardRuns (ticks))
    {
        // the lane of the parameter: the one this take writes, else the track's lane for it, else a new one (empty: before
        // its first point it holds the first value, after its last the last, as a parameter never automated before)
        auto automation = w.automation;
        if (automation < 0 || automation >= (int) song.automations.size() || autolanes::ownerTrack (song, automation) < 0)
        {
            const auto track = autolanes::trackFor (song, w.target);
            const auto before = song.automations.size();
            automation = autolanes::addLane (song, track, w.target, w.name, run.front().value);
            if (automation < 0)
                continue;
            if (song.automations.size() > before) // (made now: no flat line of its own)
                song.automations[(std::size_t) automation].points.clear();
            if (automation != w.automation)
                w.lastLocal = -1;
            w.automation = automation;
            w.createdByTake = false; // (a lane covers the whole song: nothing grows)
        }
        std::vector<AutomationPoint> fresh;
        for (const auto& p : run)
            fresh.push_back ({ p.tick, p.value, 0.0f });
        writeRecordedStretch (song.automations[(std::size_t) automation], std::move (fresh), w);
    }
}

namespace
{
void writeEventRuns (Song& song, int patternIndex, AutomationWrite& w, const std::vector<LocalPoint>& ticks, std::int64_t loopLength);
}

void commitEventPoints (Song& song, int patternIndex, AutomationWrite& w, std::vector<RecordedValue> points, std::int64_t loopLength,
                        std::int64_t grid)
{
    if (patternIndex < 0 || patternIndex >= (int) song.patterns.size() || points.empty())
        return;

    loopLength = std::max<std::int64_t> (1, loopLength);
    std::vector<LocalPoint> ticks;
    for (const auto& p : points)
        ticks.push_back ({ nearestOnGrid (patternPositionForTick (song, p.tick, loopLength), grid) % loopLength, std::clamp (p.value, 0.0f, 1.0f) });
    writeEventRuns (song, patternIndex, w, ticks, loopLength);
}

void commitClipEnvelopePoints (Song& song, int patternIndex, AutomationWrite& w, std::vector<RecordedValue> localPoints, std::int64_t length,
                               std::int64_t grid)
{
    if (patternIndex < 0 || patternIndex >= (int) song.patterns.size() || localPoints.empty())
        return;
    length = std::max<std::int64_t> (1, length);
    std::vector<LocalPoint> ticks;
    for (const auto& p : localPoints)
    {
        const auto t = (std::int64_t) std::floor (std::max (0.0, p.tick));
        ticks.push_back ({ nearestOnGrid (t % length, grid) % length, std::clamp (p.value, 0.0f, 1.0f) });
    }
    writeEventRuns (song, patternIndex, w, ticks, length);
}

namespace
{
void writeEventRuns (Song& song, int patternIndex, AutomationWrite& w, const std::vector<LocalPoint>& ticks, std::int64_t loopLength)
{
    auto& pattern = song.patterns[(std::size_t) patternIndex];
    auto lane = std::find_if (pattern.events.begin(), pattern.events.end(), [&] (const PatternEvents& e) { return e.target == w.target; });
    if (lane == pattern.events.end())
    {
        pattern.events.push_back ({ w.target, {} });
        lane = pattern.events.end() - 1;
        w.lastLocal = -1;
    }
    auto& events = lane->events;

    for (const auto& run : forwardRuns (ticks))
    {
        const auto l0 = run.front().tick, l1 = run.back().tick;
        const auto continuing = w.lastLocal >= 0 && w.lastLocal < l0;
        const auto from = continuing ? w.lastLocal + 1 : l0;
        const auto heldBefore = std::any_of (events.begin(), events.end(), [&] (const PatternEvent& e) { return e.tick < from; });
        const auto nextOld = std::find_if (events.begin(), events.end(), [&] (const PatternEvent& e) { return e.tick > l1 + 1; });
        // the value that held after the gesture before it was recorded (it comes back after the gesture)
        const auto oldAfter = lane->valueAt ((double) l1 + 1.0);
        const auto restore = heldBefore && (nextOld == events.end() || nextOld->tick > l1 + 1);

        events.erase (std::remove_if (events.begin(), events.end(), [&] (const PatternEvent& e) { return e.tick >= from && e.tick <= l1 + 1; }),
                      events.end());
        for (const auto& p : run)
            events.push_back ({ p.tick, p.value });
        if (restore && l1 + 1 < loopLength)
            events.push_back ({ l1 + 1, oldAfter });
        std::stable_sort (events.begin(), events.end(), [] (const PatternEvent& x, const PatternEvent& y) { return x.tick < y.tick; });
        // steps: an event that repeats the value before it changes nothing
        for (std::size_t i = 1; i < events.size();)
            if (events[i].tick >= from && events[i].tick <= l1 && sameValue (events[i].value, events[i - 1].value))
                events.erase (events.begin() + (std::ptrdiff_t) i);
            else
                ++i;
        w.lastLocal = l1;
    }
}
} // namespace

void NoteRecorder::begin (std::int64_t loopLength)
{
    active = true;
    linear = false;
    patternOrigin = -1.0;
    range = {};
    loop = std::max<std::int64_t> (1, loopLength);
    origin = -1;
    reach = -1;
    fromClip = false;
    takeFoldLoop = takeFoldContent = 0;
    clipsOf = -1;
    held.clear();
}

std::int64_t NoteRecorder::songTick (const Song& song, double tick) const
{
    const auto position = (std::int64_t) std::floor (std::max (0.0, tick));
    if (linear || song.hasLoop()) // (a loop region: the transport wraps it itself)
        return position;
    return position % std::max<std::int64_t> (1, song.songLength()); // the song plays in a loop
}

void NoteRecorder::add (const Song& song, const RecordedEvent& e)
{
    if (! active)
        return;

    if (e.lane >= 0) // MPE stage 2 (issue #108): a held MPE note's bend / timbre / pressure moved
    {
        if (e.lane >= noteCurveLaneCount)
            return;
        const auto it = held.find (std::make_pair (e.channel, e.key));
        if (it == held.end() || ! it->second.expression)
            return;
        auto& curve = it->second.curve[(std::size_t) e.lane];
        const auto at = (float) std::max (0.0, e.tick - it->second.tick);
        if (curve.size() < maxTakePoints)
        {
            if (! curve.empty() && curve.back().tick >= at)
                curve.back().value = e.value; // (two changes on one tick: the later)
            else
                curve.push_back ({ at, e.value });
        }
        return;
    }

    const auto id = std::make_pair (e.channel, e.key);

    if (e.on)
    {
        // Song mode: the take's first note sets where the pattern's start lies for the notes outside its clips
        if (song.mode == PlayMode::song && origin < 0)
        {
            const auto at = songTick (song, e.tick);
            origin = takeOriginFor (song, at, &fromClip, clipsOf);
            // the hybrid fold (issue #126): the clip's loop and its pattern's content as the take begins
            takeFoldLoop = takeFoldContent = 0;
            if (const auto* c = currentPatternClipAt (song, at, clipsOf); c != nullptr && fromClip)
                if (takeFoldLoop = clipLoopLength (song, *c); takeFoldLoop > 0)
                    takeFoldContent = patternContentLength (song, c->pattern);
        }

        // repeated note without an "off" in between: close the previous one
        if (auto it = held.find (id); it != held.end())
            finish (song, e.channel, e.key, it->second, e.tick);

        held[id] = { e.tick, e.velocity, e.expression, e.finePitch, e.modX, e.modY, {} };
        if (e.expression) // (the take's curves start at the note's own values)
        {
            auto& h = held[id];
            h.curve[(std::size_t) NoteCurveLane::pitch].push_back ({ 0.0f, std::isfinite (e.value) ? e.value : e.finePitch });
            h.curve[(std::size_t) NoteCurveLane::timbre].push_back ({ 0.0f, e.modX });
            h.curve[(std::size_t) NoteCurveLane::pressure].push_back ({ 0.0f, std::clamp ((e.modY - 0.5f) * 2.0f, 0.0f, 1.0f) });
        }
        return;
    }

    if (auto it = held.find (id); it != held.end())
    {
        if (e.expression && it->second.expression) // (the note's peak pressure comes with its "off")
            it->second.modY = e.modY;
        finish (song, e.channel, e.key, it->second, e.tick);
        held.erase (it);
    }
}

void NoteRecorder::end (const Song& song, double tick)
{
    for (const auto& [id, h] : held)
        finish (song, id.first, id.second, h, tick);

    held.clear();
    active = false;
}

Note NoteRecorder::makeNote (const Song& song, int channel, int key, const Held& h, double endTick, std::int64_t& takeOrigin,
                              bool& takeFromClip, std::int64_t& takeReach) const
{
    Note n;
    bool foldedNote = false;
    if (song.mode == PlayMode::song)
    {
        const auto at = songTick (song, h.tick);
        if (takeOrigin < 0)
            takeOrigin = takeOriginFor (song, at, &takeFromClip, clipsOf);
        n.start = songNotePosition (song, at, takeOrigin, clipsOf);
        if (! inCurrentPatternClip (song, at, clipsOf))
            takeReach = std::max (takeReach, takeOrigin + n.start);
        else if (const auto* c = currentPatternClipAt (song, at, clipsOf); takeFromClip && c != nullptr && c->start - c->offset == takeOrigin)
            if (const auto folded = foldedTakeTick (n.start, takeFoldLoop, takeFoldContent); folded != n.start)
            {
                n.start = folded;
                foldedNote = true;
            }
    }
    else
    {
        n.start = patternOrigin >= 0.0 ? (std::int64_t) std::floor (std::max (0.0, h.tick - patternOrigin))
                                       : patternPositionForTick (song, patternrange::heardTick (range, loop, h.tick), loop);
    }
    // Song mode loops (the loop region, or the whole song): a note held across the loop's end ends after the wrap
    auto played = song.mode == PlayMode::pattern
                      ? patternrange::heldTicks (range, loop, patternrange::heardTick (range, loop, h.tick), patternrange::heardTick (range, loop, endTick))
                      : endTick - h.tick;
    if (played < 0.0 && song.mode == PlayMode::song)
        played += (double) (song.hasLoop() ? song.loopEnd - song.loopStart : std::max<std::int64_t> (1, song.songLength()));
    n.length = std::max<std::int64_t> (ticksPerStep / 8, (std::int64_t) std::llround (played));
    if (foldedNote) // (a folded note held across the loop's end is cut there: the pattern keeps its length)
        n.length = std::clamp<std::int64_t> (n.length, 1, takeFoldLoop - n.start);
    n.channel = channel;
    n.key = std::clamp (key, 0, 127);
    n.velocity = std::clamp (h.velocity, 0.0f, 1.0f);
    if (h.expression) // issue #108: an MPE note's bend, timbre and pressure, as the piano roll's per-note values
    {
        n.finePitch = std::isfinite (h.finePitch) ? std::clamp (h.finePitch, -120.0f, 120.0f) : 0.0f;
        n.modX = std::isfinite (h.modX) ? std::clamp (h.modX, 0.0f, 1.0f) : 0.5f;
        n.modY = std::isfinite (h.modY) ? std::clamp (h.modY, 0.0f, 1.0f) : 0.5f;
        n.curves = takeCurves (h.curve, n.finePitch, n.modX, (double) n.length);
    }
    return n;
}

// MPE stage 2 (issue #108): a held MPE note's take as its curves (core/NoteCurves.h), thinned. The pitch lane is the
// bend over the note's fine pitch (which holds the bend at the "on", clamped to ±120 cents); a lane that never moved
// is left out (the note's fine pitch / Mod X / Mod Y already say it), and so is what came after the note's end.
NoteCurvesRef NoteRecorder::takeCurves (const std::array<std::vector<NoteCurvePoint>, noteCurveLaneCount>& take, float finePitch,
                                        float modX, double length)
{
    NoteCurves c;
    for (int i = 0; i < noteCurveLaneCount; ++i)
    {
        const auto lane = (NoteCurveLane) i;
        std::vector<NoteCurvePoint> points;
        for (const auto& q : take[(std::size_t) i])
            if ((double) q.tick <= length)
                points.push_back ({ q.tick, notecurves::clampValue (lane, lane == NoteCurveLane::pitch ? q.value - finePitch : q.value) });
        if (points.empty())
            continue;
        const auto base = lane == NoteCurveLane::pitch ? 0.0f : lane == NoteCurveLane::timbre ? modX : points.front().value;
        const auto tolerance = notecurves::thinTolerance (lane);
        const auto moved = std::any_of (points.begin(), points.end(), [&] (const NoteCurvePoint& q) { return std::abs (q.value - base) > tolerance; });
        // (the pitch lane also stays when it is constant but off the fine pitch: a bend beyond ±120 cents at the "on")
        if (! moved)
            continue;
        if (points.size() >= 2 || lane == NoteCurveLane::pitch)
            c.lane (lane) = notecurves::thin (points, tolerance);
    }
    NoteCurvesRef out;
    out = std::move (c);
    return out;
}

void NoteRecorder::finish (const Song& song, int channel, int key, const Held& h, double endTick)
{
    finished.push_back (makeNote (song, channel, key, h, endTick, origin, fromClip, reach));
}

NoteRecorder::Preview NoteRecorder::preview (const Song& song, double nowTick) const
{
    Preview p;
    p.origin = origin;
    p.fromClip = fromClip;
    p.reach = reach;
    if (! active)
        return p;
    p.notes.reserve (held.size());
    for (const auto& [id, h] : held)
    {
        // (a note-on stamped a hair after the UI's estimate of now: at least its minimum length)
        const auto n = makeNote (song, id.first, id.second, h, std::max (nowTick, h.tick), p.origin, p.fromClip, p.reach);
        p.notes.push_back (n);
    }
    return p;
}

std::vector<Note> NoteRecorder::takeFinished()
{
    std::vector<Note> out;
    out.swap (finished);
    return out;
}

// --- Capture MIDI (round 170d) -----------------------------------------------------------------------------------------

namespace
{
double captureEnd (const scorelog::Entry& e, const CaptureOptions& o) noexcept
{
    return e.endMs >= 0.0 ? e.endMs : std::max (e.startMs, o.nowMs);
}
} // namespace

std::vector<scorelog::Entry> capturePhrase (const Song& song, const std::vector<scorelog::Entry>& log, const CaptureOptions& options)
{
    std::vector<scorelog::Entry> phrase;
    auto usable = [&] (const scorelog::Entry& e) {
        return ! e.recorded && e.startMs > options.afterMs && e.channel >= 0 && e.channel < (int) song.channels.size();
    };
    // back from the newest note, while the transport state stays and no silence is longer than gapMs
    auto newest = (int) log.size() - 1;
    while (newest >= 0 && ! usable (log[(std::size_t) newest]))
        --newest;
    if (newest < 0)
        return phrase;
    const auto played = log[(std::size_t) newest].startTick >= 0.0;
    auto phraseStart = log[(std::size_t) newest].startMs;
    for (auto i = newest; i >= 0; --i)
    {
        const auto& e = log[(std::size_t) i];
        if (e.recorded || e.startMs <= options.afterMs)
            break;
        if ((e.startTick >= 0.0) != played || captureEnd (e, options) < phraseStart - std::max (0.0, options.gapMs))
            break;
        if (e.channel < 0 || e.channel >= (int) song.channels.size()) // (a channel deleted since)
            continue;
        phrase.push_back (e);
        phraseStart = std::min (phraseStart, e.startMs);
    }
    std::reverse (phrase.begin(), phrase.end());
    return phrase;
}

CaptureResult captureMidi (Song& song, const std::vector<scorelog::Entry>& log, const CaptureOptions& options)
{
    CaptureResult result;
    if (song.patterns.empty() || song.currentPattern < 0 || song.currentPattern >= (int) song.patterns.size())
        return result;
    auto endOf = [&options] (const scorelog::Entry& e) { return captureEnd (e, options); };
    const auto phrase = capturePhrase (song, log, options);
    if (phrase.empty())
        return result;
    for (const auto& e : phrase)
        result.newestMs = std::max (result.newestMs, e.startMs);
    const auto played = phrase.back().startTick >= 0.0;
    result.played = played;

    const auto ticksPerMs = std::max (1.0, song.bpm) * ppq / 60000.0;
    const auto pattern = song.currentPattern;
    std::vector<int> cleared;

    if (! played && song.mode != PlayMode::song)
    {
        // stopped, Pattern mode: from the pattern start, the timing kept (the pattern grows to the phrase)
        std::vector<Note> notes;
        for (const auto& e : phrase)
        {
            Note n;
            n.start = (std::int64_t) std::llround ((e.startMs - phrase.front().startMs) * ticksPerMs);
            n.length = std::max<std::int64_t> (ticksPerStep / 8, (std::int64_t) std::llround ((endOf (e) - e.startMs) * ticksPerMs));
            n.channel = e.channel;
            n.key = std::clamp (e.key, 0, 127);
            n.velocity = std::clamp (e.velocity, 0.0f, 1.0f);
            notes.push_back (n);
        }
        result.notes = (int) notes.size();
        NoteRecorder none;
        commitNoteBatch (song, none, std::move (notes), options.mode, options.quantize, cleared, false, true);
        return result;
    }

    // as a take: the note-ons and releases through a NoteRecorder (Song mode: placed where they were played, a clip at
    // the origin; Pattern mode: in the loop)
    const auto base = played ? 0.0 : (double) song.barAt (std::max<std::int64_t> (0, options.playhead)).tick;
    std::vector<RecordedEvent> events;
    for (const auto& e : phrase)
    {
        const auto on = played ? e.startTick : base + (e.startMs - phrase.front().startMs) * ticksPerMs;
        const auto off = on + (endOf (e) - e.startMs) * ticksPerMs;
        events.push_back ({ on, e.channel, e.key, e.velocity, true });
        events.push_back ({ off, e.channel, e.key, 0.0f, false });
    }
    // in the order they happened (a release before a note-on at the same tick)
    std::stable_sort (events.begin(), events.end(), [] (const RecordedEvent& a, const RecordedEvent& b) {
        return a.tick < b.tick || (a.tick == b.tick && ! a.on && b.on);
    });
    NoteRecorder recorder;
    recorder.begin (song.patterns[(std::size_t) pattern].effectiveLength (song.meter()));
    // (Song mode: the positions are already the song's — played ones as the transport wrapped them, stopped ones laid
    // out from the playhead's bar — none wraps again at the song's end)
    recorder.setLinear (song.mode == PlayMode::song);
    double last = 0.0;
    for (const auto& ev : events)
    {
        recorder.add (song, ev);
        last = std::max (last, ev.tick);
    }
    recorder.end (song, last);
    auto notes = recorder.takeFinished();
    result.notes = (int) notes.size();
    commitNoteBatch (song, recorder, std::move (notes), options.mode, options.quantize, cleared, options.placeClip, true);
    return result;
}
} // namespace lynx
