#pragma once

// Range edits on chosen tracks (round 190pa, research190oe P14; REAPER's razor edits, Live's time selection over some
// tracks). A LYNX extra: a time range that covers only some Playlist tracks (or one automation lane of a track) and the
// commands on just that part of the arrangement: cut, copy, paste, delete, duplicate, split at its edges, move, and the
// plan of a render to audio (core/QuickRender.h). FL's own time selection (Song::loopStart / loopEnd, every track) and
// its commands stay as they are.
//
// What a range holds on its tracks: the parts of their clips inside it (pattern, audio and automation clips, cut at the
// edges as Live's and REAPER's razor edits do) and the curve of each automation lane of those tracks (core/AutoLanes.h,
// the lanes under a track in the three layouts). Nothing is rippled: the other tracks stay exactly as they were, and the
// range's tracks keep their timing after it (REAPER's default, ripple off).
//
// Plain edits on a Song, each run inside AudioEngine::editSong (one undo step). JUCE-free and header-only; tested in
// tests/AutoModes190paTests.inc and tests/Razor190y0Tests.inc (round 190y0, issue #426: audio, pattern and automation
// clips cut at the edges, copy by drag, the switches per layout).

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <cmath>
#include <map>

#include "core/ArrangeOps.h"
#include "core/ClipEnvelope.h"
#include "core/CopyName.h"
#include "core/RackOps.h"
#include "core/Song.h"
#include "core/TrackClips.h"

namespace lynx::rangeedit
{
using Range = TrackRange; // (core/Song.h: Song::trackRange)

// A range made from two corners (the tracks between and including them; the ticks in either order).
inline Range fromCorners (std::int64_t tickA, std::int64_t tickB, int trackA, int trackB, int laneAutomation = -1)
{
    Range r;
    r.from = std::max<std::int64_t> (0, std::min (tickA, tickB));
    r.to = std::max<std::int64_t> (0, std::max (tickA, tickB));
    for (int t = std::max (0, std::min (trackA, trackB)); t <= std::max (trackA, trackB); ++t)
        r.tracks.push_back (t);
    r.laneAutomation = trackA == trackB ? laneAutomation : -1;
    return r;
}

// The automations whose lanes the range holds: every lane of its tracks, or the one lane.
inline std::vector<int> laneAutomations (const Song& song, const Range& r)
{
    std::vector<int> out;
    if (r.laneAutomation >= 0)
    {
        if (r.laneAutomation < (int) song.automations.size())
            out.push_back (r.laneAutomation);
        return out;
    }
    for (const auto t : r.tracks)
        for (const auto a : arrange::laneAutomations (song, t))
            if (std::find (out.begin(), out.end(), a) == out.end())
                out.push_back (a);
    return out;
}

// The lane automation's owner track (the first track whose lanes hold it), -1: none.
inline int laneOwner (const Song& song, int automation)
{
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        for (const auto& lane : song.playlistTracks[(std::size_t) t].lanes)
            if (lane.automation == automation)
                return t;
    return -1;
}

// What a range copy holds; clip starts count from the range's start, tracks from its top track.
struct RangeClip
{
    std::int64_t length = 0;
    int trackCount = 0;
    std::vector<Clip> clips;
    struct Lane
    {
        int automation = -1;
        int track = 0;                       // from the top track
        std::vector<AutomationPoint> points; // from the range's start, a point on each edge
    };
    std::vector<Lane> lanes;
    bool empty() const noexcept { return length <= 0 || (clips.empty() && lanes.empty()); }
};

inline bool inRange (const Range& r, const Clip& c) noexcept
{
    return r.laneAutomation < 0 && r.covers (c.track) && c.length > 0 && c.start < r.to && c.end() > r.from;
}

inline RangeClip copyRange (const Song& song, const Range& r)
{
    RangeClip out;
    if (r.empty())
        return out;
    out.length = r.to - r.from;
    out.trackCount = r.tracks.back() - r.tracks.front() + 1;
    for (const auto& c : song.playlist)
        if (inRange (r, c))
            if (auto x = arrange::cropped (c, r.from, r.to))
            {
                x->start -= r.from;
                x->track -= r.top();
                x->uid = 0;
                out.clips.push_back (*x);
            }
    for (const auto a : laneAutomations (song, r))
    {
        const auto& points = song.automations[(std::size_t) a].points;
        if (points.empty())
            continue;
        if (auto piece = arrange::detail::piece (points, r.from, r.to); ! piece.empty())
            out.lanes.push_back ({ a, std::max (0, laneOwner (song, a) - r.top()), std::move (piece) });
    }
    return out;
}

namespace detail
{
// [from, to) of one curve is cleared: the points inside go, a point on each edge keeps the curve outside as it was
// (inside, a straight line joins the two edge values)
inline bool clearCurve (std::vector<AutomationPoint>& p, std::int64_t from, std::int64_t to)
{
    if (p.empty() || to <= from)
        return false;
    const auto inside = std::any_of (p.begin(), p.end(), [=] (const AutomationPoint& x) { return x.tick > from && x.tick < to; });
    if (! inside)
        return false;
    const auto left = automationCurveAt (p, (double) from), right = automationCurveAt (p, (double) to);
    const auto hadLeft = arrange::detail::hasPointAt (p, from), hadRight = arrange::detail::hasPointAt (p, to);
    p.erase (std::remove_if (p.begin(), p.end(), [=] (const AutomationPoint& x) { return x.tick > from && x.tick < to; }), p.end());
    if (! hadLeft)
        p.push_back ({ from, left, 0.0f });
    if (! hadRight)
        p.push_back ({ to, right, 0.0f });
    arrange::detail::sortPoints (p);
    return true;
}

inline bool trackExists (const Song& song, int track) noexcept
{
    return track >= 0 && track < std::max<int> (500, (int) song.playlistTracks.size()); // (FL's Playlist has 500 rows)
}
} // namespace detail

// Delete: what the range holds goes (clips cut at its edges, the parts inside removed; lane curves cleared inside).
// Returns how many clips and lanes changed.
inline int clearRange (Song& song, const Range& r)
{
    if (r.empty())
        return 0;
    int changed = 0;
    std::vector<Clip> kept;
    kept.reserve (song.playlist.size() + 4);
    for (const auto& c : song.playlist)
    {
        if (! inRange (r, c))
        {
            kept.push_back (c);
            continue;
        }
        ++changed;
        if (c.start < r.from)
            if (auto left = arrange::cropped (c, c.start, r.from))
            {
                left->crossfadeIn = c.crossfadeIn;
                left->uid = c.uid;
                kept.push_back (*left);
            }
        if (c.end() > r.to)
            if (auto right = arrange::cropped (c, r.to, c.end()))
            {
                right->crossfadeOut = c.crossfadeOut;
                right->uid = c.start < r.from ? 0 : c.uid;
                kept.push_back (*right);
            }
    }
    song.playlist = std::move (kept);
    for (const auto a : laneAutomations (song, r))
        if (detail::clearCurve (song.automations[(std::size_t) a].points.edit(), r.from, r.to))
            ++changed;
    std::stable_sort (song.playlist.begin(), song.playlist.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    return changed;
}

// Cut: a copy, then Delete.
inline RangeClip cutRange (Song& song, const Range& r)
{
    auto out = copyRange (song, r);
    clearRange (song, r);
    return out;
}

// The range a paste of `clip` at `at` onto `topTrack` covers.
inline Range pastedRange (const RangeClip& clip, std::int64_t at, int topTrack)
{
    Range r;
    r.from = std::max<std::int64_t> (0, at);
    r.to = r.from + clip.length;
    for (int t = 0; t < std::max (1, clip.trackCount); ++t)
        r.tracks.push_back (std::max (0, topTrack) + t);
    if (clip.clips.empty() && clip.lanes.size() == 1 && clip.trackCount <= 1)
        r.laneAutomation = clip.lanes.front().automation;
    return r;
}

// Paste: `clip` is laid at `at` with its top track on `topTrack`; what the place it lands on held goes first (as
// Delete), the other tracks are untouched. A lane's curve lands in the same lane when the target track holds it (a
// parameter's lane belongs to its track): `skippedLanes` counts the lanes that had no place. Returns the covered range.
inline Range pasteRange (Song& song, std::int64_t at, int topTrack, const RangeClip& clip, int* skippedLanes = nullptr)
{
    auto target = pastedRange (clip, at, topTrack);
    if (skippedLanes != nullptr)
        *skippedLanes = 0;
    if (clip.empty())
        return target;
    // the lanes that land: the same automation on the target track
    std::vector<const RangeClip::Lane*> landing;
    for (const auto& lane : clip.lanes)
    {
        const auto track = target.top() + lane.track;
        const auto ok = lane.automation >= 0 && lane.automation < (int) song.automations.size() && laneOwner (song, lane.automation) == track;
        if (ok)
            landing.push_back (&lane);
        else if (skippedLanes != nullptr)
            ++*skippedLanes;
    }
    // the place is cleared: the clips of the target tracks, and the lanes that receive a curve
    {
        auto clipsOnly = target;
        if (clipsOnly.laneAutomation < 0)
        {
            const auto lanesBefore = laneAutomations (song, clipsOnly);
            std::vector<std::vector<AutomationPoint>> saved;
            for (const auto a : lanesBefore)
                saved.push_back (song.automations[(std::size_t) a].points);
            clearRange (song, clipsOnly);
            for (std::size_t i = 0; i < lanesBefore.size(); ++i) // (only lanes that get a curve are replaced)
                song.automations[(std::size_t) lanesBefore[i]].points = saved[i];
        }
    }
    for (auto c : clip.clips)
    {
        const auto valid = c.kind == ClipKind::pattern ? c.pattern >= 0 && c.pattern < (int) song.patterns.size()
                           : c.kind == ClipKind::audio ? c.channel >= 0 && c.channel < (int) song.channels.size()
                                                       : c.automation >= 0 && c.automation < (int) song.automations.size();
        c.track += target.top();
        if (! valid || ! detail::trackExists (song, c.track))
            continue;
        c.start += target.from;
        c.uid = 0;
        song.playlist.push_back (c);
    }
    for (const auto* lane : landing)
        arrange::detail::lay (song.automations[(std::size_t) lane->automation].points.edit(), target.from, lane->points);
    std::stable_sort (song.playlist.begin(), song.playlist.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    return target;
}

// Duplicate: the range is repeated right after itself on its tracks (what lay there is replaced, nothing moves).
// Returns the new range (the copy), which a repeated Duplicate continues from.
inline Range duplicateRange (Song& song, const Range& r)
{
    if (r.empty())
        return r;
    const auto copy = copyRange (song, r);
    auto out = pasteRange (song, r.to, r.top(), copy);
    out.tracks = r.tracks; // (a range over tracks 1 and 3 repeats over 1 and 3)
    out.laneAutomation = r.laneAutomation;
    return out;
}

// Split: the clips of the range's tracks that cross its edges are cut there. Returns how many cuts were made.
inline int splitAtRange (Song& song, const Range& r)
{
    if (r.empty() || r.laneAutomation >= 0)
        return 0;
    int cuts = 0;
    for (const auto edge : { r.from, r.to })
        for (std::size_t i = 0, n = song.playlist.size(); i < n; ++i)
        {
            auto& c = song.playlist[i];
            if (! r.covers (c.track) || c.length <= 0 || c.start >= edge || c.end() <= edge)
                continue;
            auto right = splitClip (c, edge);
            right.uid = 0;
            song.playlist.push_back (right);
            ++cuts;
        }
    std::stable_sort (song.playlist.begin(), song.playlist.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    return cuts;
}

// Move (a drag of the range): its content goes `deltaTicks` later and `deltaTracks` lower; the clips are cut at its
// edges first. A lane's curve moves along its own lane only (a lane belongs to its track's parameter): moved to other
// tracks, the lanes stay where they are. Returns the range where the content now lies.
inline Range moveRange (Song& song, const Range& r, std::int64_t deltaTicks, int deltaTracks)
{
    if (r.empty() || (deltaTicks == 0 && deltaTracks == 0))
        return r;
    deltaTicks = std::max (deltaTicks, -r.from);
    deltaTracks = std::max (deltaTracks, -r.top());
    auto copy = copyRange (song, r);
    if (deltaTracks != 0) // (the lanes stay)
    {
        copy.lanes.clear();
        auto clipsOnly = r;
        const auto lanes = laneAutomations (song, r);
        std::vector<std::vector<AutomationPoint>> saved;
        for (const auto a : lanes)
            saved.push_back (song.automations[(std::size_t) a].points);
        clearRange (song, clipsOnly);
        for (std::size_t i = 0; i < lanes.size(); ++i)
            song.automations[(std::size_t) lanes[i]].points = saved[i];
    }
    else
        clearRange (song, r);
    auto out = pasteRange (song, r.from + deltaTicks, r.top() + deltaTracks, copy);
    out.tracks.clear();
    for (const auto t : r.tracks)
        out.tracks.push_back (t + deltaTracks);
    out.laneAutomation = deltaTracks == 0 ? r.laneAutomation : -1;
    return out;
}

// Copy by drag (round 190y0, issue #426: REAPER's Ctrl+left drag of a razor area, Live's Ctrl+drag of a time selection):
// what the range holds is laid again `deltaTicks` later and `deltaTracks` lower, cut at its edges as Move does; the
// source stays as it was (unless the copy lands over it), what lay at the target goes first (REAPER's "trim content
// behind razor edits"). A lane's curve is copied along its own lane only (`deltaTracks` 0). Returns the range of the copy.
inline Range copyRangeTo (Song& song, const Range& r, std::int64_t deltaTicks, int deltaTracks)
{
    if (r.empty() || (deltaTicks == 0 && deltaTracks == 0))
        return r;
    deltaTicks = std::max (deltaTicks, -r.from);
    deltaTracks = std::max (deltaTracks, -r.top());
    auto copy = copyRange (song, r);
    if (deltaTracks != 0) // (a lane belongs to its track's parameter: it stays out of a copy to other tracks)
        copy.lanes.clear();
    auto out = pasteRange (song, r.from + deltaTicks, r.top() + deltaTracks, copy);
    out.tracks.clear();
    for (const auto t : r.tracks)
        out.tracks.push_back (t + deltaTracks);
    out.laneAutomation = deltaTracks == 0 ? r.laneAutomation : -1;
    return out;
}

// What a range holds that a render can play: the indices of its tracks' clips crossing it (pattern and audio; the
// render plays them through the range, cut at its edges: core/QuickRender.h planRange).
inline std::vector<int> renderClips (const Song& song, const Range& r)
{
    std::vector<int> out;
    for (int i = 0; i < (int) song.playlist.size(); ++i)
    {
        const auto& c = song.playlist[(std::size_t) i];
        if (inRange (r, c) && c.kind != ClipKind::automation && ! c.muted && ! song.isTrackMuted (c.track))
            out.push_back (i);
    }
    return out;
}

// --- Stretch (round 190y2, issue #426) -------------------------------------------------------------------------------
// REAPER 7 user guide 7.2.3: "Stretch razor selection area: Alt left drag either edge (Shift Alt left drag to ignore
// snap)"; the track's envelopes are "moved/copied/stretched/deleted" with the media selection. The range's content is
// laid again over [newFrom, newTo) at the new speed:
//  - audio pieces through LYNX's clip stretch (Clip::stretch, FL's per-clip stretch: the channel's time-stretch mode
//    decides how it sounds, as for the Playlist's STRETCH resize); each piece becomes a variant of its own, the other
//    clips of its sample are not touched; its clip envelopes follow (clipenv::scaleFrom);
//  - pattern pieces play a stretched copy of their pattern (notes, steps, events, markers and length scaled; FL's own
//    pattern clips have no per-clip speed), one copy per pattern and stretch;
//  - automation clip pieces likewise play a stretched copy of their automation;
//  - the range's automation lanes have their curve inside scaled.
// What lay where the content lands goes first (REAPER's "trim content behind razor edits"); a shorter range leaves the
// rest of its old span empty. Nothing ripples. Returns the new range.
namespace detail
{
inline std::int64_t scaled (std::int64_t ticks, double ratio) noexcept
{
    return (std::int64_t) std::llround ((double) ticks * ratio);
}

// a copy of pattern `index` at `ratio` times its timing, appended to the song (no other index moves); -1: none
inline int stretchedPattern (Song& song, int index, double ratio)
{
    if (index < 0 || index >= (int) song.patterns.size())
        return -1;
    auto copy = song.patterns[(std::size_t) index];
    const auto length = copy.effectiveLength (song.meter());
    for (auto* notes : { &copy.notes, &copy.autoNotes })
    {
        auto& edit = notes->edit();
        for (auto& n : edit)
        {
            n.start = std::max<std::int64_t> (0, scaled (n.start, ratio));
            n.length = std::max<std::int64_t> (1, scaled (n.length, ratio));
        }
    }
    for (auto& lane : copy.events)
    {
        for (auto& e : lane.events)
            e.tick = std::max<std::int64_t> (0, scaled (e.tick, ratio));
        lane.events.erase (std::unique (lane.events.begin(), lane.events.end(), [] (const PatternEvent& a, const PatternEvent& b) { return a.tick == b.tick; }),
                           lane.events.end()); // (one per tick)
    }
    for (auto& m : copy.markers)
        m.tick = std::max<std::int64_t> (0, scaled (m.tick, ratio));
    copy.lengthTicks = std::max<std::int64_t> (1, scaled (length, ratio)); // (a clip that looped it loops it the same way)
    copy.draftLength = false;
    copy.uid = 0;
    if (copy.trackClip)
        copy.name = "";
    else if (copyname::defaultPatternNumber (copy.name) != 0) // (FL: a pattern with no name shows its number)
        copy.name = newPatternName (song);
    else
        copy.name = copyname::next (copy.name, [&song] (const std::string& n) {
            return std::any_of (song.patterns.begin(), song.patterns.end(), [&n] (const Pattern& p) { return p.name == n; });
        });
    song.patterns.push_back (std::move (copy));
    return (int) song.patterns.size() - 1;
}

inline int stretchedAutomation (Song& song, int index, double ratio)
{
    if (index < 0 || index >= (int) song.automations.size())
        return -1;
    auto copy = song.automations[(std::size_t) index];
    auto& points = copy.points.edit();
    for (auto& p : points)
        p.tick = std::max<std::int64_t> (0, scaled (p.tick, ratio));
    copy.name = copyname::next (copy.name, [&song] (const std::string& n) {
        return std::any_of (song.automations.begin(), song.automations.end(), [&n] (const Automation& a) { return a.name == n; });
    });
    song.automations.push_back (std::move (copy));
    return (int) song.automations.size() - 1;
}

// an audio piece played `ratio` times longer (stretchAudioClip's scale, as a variant)
inline void stretchAudio (Song& song, Clip& c, double ratio)
{
    c.stretch = std::clamp (c.stretch * ratio, 0.01, 100.0);
    const auto offset = ((double) c.offset + (double) c.offsetFraction) * ratio;
    c.offset = std::max<std::int64_t> (0, (std::int64_t) std::floor (offset));
    c.offsetFraction = c.offset > 0 ? (float) (offset - (double) c.offset) : 0.0f;
    if (c.envelope >= 0)
        clipenv::scaleFrom (song, c, c.envelope, ratio);
}
} // namespace detail

// The stretch factors a range's audio allows (Clip::stretch stays within 0.01..100): {lowest, highest}.
inline std::pair<double, double> stretchLimits (const Song& song, const Range& r) noexcept
{
    double lo = 1.0e-3, hi = 1.0e3;
    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::audio && inRange (r, c))
        {
            const auto s = std::clamp (c.stretch, 0.01, 100.0);
            lo = std::max (lo, 0.01 / s);
            hi = std::min (hi, 100.0 / s);
        }
    return { lo, std::max (lo, hi) };
}

namespace detail
{
// `copy` (range `r`'s content, taken before) laid again over [newFrom, newTo): the old and the new span cleared first
inline Range layStretched (Song& song, const Range& r, const RangeClip& copy, std::int64_t newFrom, std::int64_t newTo)
{
    const auto ratio = (double) (newTo - newFrom) / (double) (r.to - r.from);
    auto span = r; // (the old span and the new one: what the content leaves and what it lands on)
    span.from = std::min (r.from, newFrom);
    span.to = std::max (r.to, newTo);
    clearRange (song, span);
    std::map<int, int> patterns, automations; // (one stretched copy per source)
    for (auto c : copy.clips)
    {
        c.track += r.top();
        if (! detail::trackExists (song, c.track))
            continue;
        const auto start = detail::scaled (c.start, ratio), end = detail::scaled (c.start + c.length, ratio);
        c.start = newFrom + start;
        c.length = std::max<std::int64_t> (1, end - start);
        c.uid = 0;
        if (c.kind == ClipKind::audio)
        {
            if (c.channel < 0 || c.channel >= (int) song.channels.size())
                continue;
            detail::stretchAudio (song, c, ratio);
            c.fadeIn = detail::scaled (c.fadeIn, ratio);
            c.fadeOut = detail::scaled (c.fadeOut, ratio);
            arrange::detail::clampFades (c);
        }
        else
        {
            auto& made = c.kind == ClipKind::pattern ? patterns : automations;
            const auto source = c.kind == ClipKind::pattern ? c.pattern : c.automation;
            auto it = made.find (source);
            if (it == made.end())
                it = made.emplace (source, c.kind == ClipKind::pattern ? detail::stretchedPattern (song, source, ratio)
                                                                       : detail::stretchedAutomation (song, source, ratio)).first;
            if (it->second < 0)
                continue;
            (c.kind == ClipKind::pattern ? c.pattern : c.automation) = it->second;
            c.offset = std::max<std::int64_t> (0, detail::scaled (c.offset, ratio));
            if (c.kind == ClipKind::pattern && song.patterns[(std::size_t) c.pattern].trackClip)
                song.patterns[(std::size_t) c.pattern].name = trackclips::newClipName (song, c.track);
        }
        song.playlist.push_back (c);
    }
    for (const auto& lane : copy.lanes)
    {
        if (lane.automation < 0 || lane.automation >= (int) song.automations.size())
            continue;
        auto points = lane.points;
        for (auto& p : points)
            p.tick = detail::scaled (p.tick, ratio);
        arrange::detail::lay (song.automations[(std::size_t) lane.automation].points.edit(), newFrom, points);
    }
    std::stable_sort (song.playlist.begin(), song.playlist.end(), [] (const Clip& a, const Clip& b) { return a.start < b.start; });
    auto out = r;
    out.from = newFrom;
    out.to = newTo;
    return out;
}
} // namespace detail

inline Range stretchRange (Song& song, const Range& r, std::int64_t newFrom, std::int64_t newTo)
{
    newFrom = std::max<std::int64_t> (0, newFrom);
    if (r.empty() || newTo <= newFrom || (newFrom == r.from && newTo == r.to))
        return r;
    return detail::layStretched (song, r, copyRange (song, r), newFrom, newTo);
}

// --- Several ranges at once (round 190y2, issue #426) ----------------------------------------------------------------
// REAPER: "Add to existing razor selection area: Shift Alt right drag"; non-contiguous areas "can be moved/copied
// together" (user guide 7.2.3). Song::trackRange holds the first range, Song::moreRanges the others. A set is kept
// normalised: on each track (or lane) the spans that overlap or touch are joined, then the tracks that share a span
// form one range, so no part of a track is in two ranges and a column of equal spans is one range. Every command acts
// on every range of the set; a move or a copy shifts them all by the same amount, a stretch scales them all by the
// same factor, each from the edge that stays.
using RangeSet = std::vector<Range>;

inline RangeSet rangesOf (const Song& song)
{
    RangeSet out;
    if (! song.trackRange.empty())
        out.push_back (song.trackRange);
    for (const auto& r : song.moreRanges)
        if (! r.empty())
            out.push_back (r);
    return out;
}

inline RangeSet normalised (const RangeSet& set)
{
    // per (track, lane) the spans, joined where they overlap or touch
    std::map<std::pair<int, int>, std::vector<std::pair<std::int64_t, std::int64_t>>> spans;
    for (const auto& r : set)
        if (! r.empty())
            for (const auto t : r.tracks)
                spans[{ t, r.laneAutomation }].push_back ({ r.from, r.to });
    std::map<std::tuple<std::int64_t, std::int64_t, int>, std::vector<int>> grouped; // (from, to, lane) -> tracks
    for (auto& [key, list] : spans)
    {
        std::sort (list.begin(), list.end());
        std::vector<std::pair<std::int64_t, std::int64_t>> joined;
        for (const auto& s : list)
            if (! joined.empty() && s.first <= joined.back().second)
                joined.back().second = std::max (joined.back().second, s.second);
            else
                joined.push_back (s);
        for (const auto& s : joined)
        {
            // (a lane span inside a span of its whole track is already held: the track's span holds its lanes)
            if (key.second >= 0)
            {
                const auto whole = spans.find ({ key.first, -1 });
                if (whole != spans.end()
                    && std::any_of (whole->second.begin(), whole->second.end(), [&s] (const auto& w) { return w.first <= s.first && w.second >= s.second; }))
                    continue;
            }
            grouped[{ s.first, s.second, key.second }].push_back (key.first);
        }
    }
    RangeSet out;
    for (auto& [key, tracks] : grouped)
    {
        Range r;
        r.from = std::get<0> (key);
        r.to = std::get<1> (key);
        r.laneAutomation = std::get<2> (key);
        std::sort (tracks.begin(), tracks.end());
        tracks.erase (std::unique (tracks.begin(), tracks.end()), tracks.end());
        if (r.laneAutomation >= 0) // (a lane range is one lane of one track)
            for (const auto t : tracks)
            {
                r.tracks = { t };
                out.push_back (r);
            }
        else
        {
            r.tracks = std::move (tracks);
            out.push_back (std::move (r));
        }
    }
    return out;
}

// The set stored in the song (normalised; the first range in Song::trackRange).
inline void setRanges (Song& song, const RangeSet& set)
{
    auto n = normalised (set);
    song.trackRange = n.empty() ? Range {} : n.front();
    song.moreRanges.clear();
    for (std::size_t i = 1; i < n.size(); ++i)
        song.moreRanges.push_back (n[i]);
}

// Shift+drag: `r` joins the set.
inline RangeSet addRange (RangeSet set, const Range& r)
{
    set.push_back (r);
    return normalised (set);
}

inline std::int64_t setFrom (const RangeSet& set) noexcept
{
    std::int64_t v = set.empty() ? 0 : set.front().from;
    for (const auto& r : set)
        v = std::min (v, r.from);
    return v;
}
inline std::int64_t setTo (const RangeSet& set) noexcept
{
    std::int64_t v = 0;
    for (const auto& r : set)
        v = std::max (v, r.to);
    return v;
}
inline int setTop (const RangeSet& set) noexcept
{
    int v = set.empty() ? 0 : set.front().top();
    for (const auto& r : set)
        v = std::min (v, r.top());
    return v;
}

inline int clearRanges (Song& song, const RangeSet& set)
{
    int changed = 0;
    for (const auto& r : set)
        changed += clearRange (song, r);
    return changed;
}

inline int splitAtRanges (Song& song, const RangeSet& set)
{
    int cuts = 0;
    for (const auto& r : set)
        cuts += splitAtRange (song, r);
    return cuts;
}

namespace detail
{
// every range's content taken first, then (move) every source cleared, then each laid `dt` later and `dtr` lower: a
// range may land where another one was
inline RangeSet shiftRanges (Song& song, const RangeSet& set, std::int64_t dt, int dtr, bool keepSource)
{
    if (set.empty() || (dt == 0 && dtr == 0))
        return set;
    dt = std::max (dt, -setFrom (set));
    dtr = std::max (dtr, -setTop (set));
    std::vector<RangeClip> copies;
    for (const auto& r : set)
    {
        copies.push_back (copyRange (song, r));
        if (dtr != 0) // (a lane belongs to its track's parameter: it stays)
            copies.back().lanes.clear();
    }
    if (! keepSource)
        for (const auto& r : set)
        {
            if (dtr == 0)
            {
                clearRange (song, r);
                continue;
            }
            const auto lanes = laneAutomations (song, r);
            std::vector<std::vector<AutomationPoint>> saved;
            for (const auto a : lanes)
                saved.push_back (song.automations[(std::size_t) a].points);
            clearRange (song, r);
            for (std::size_t i = 0; i < lanes.size(); ++i)
                song.automations[(std::size_t) lanes[i]].points = saved[i];
        }
    RangeSet out;
    for (std::size_t i = 0; i < set.size(); ++i)
    {
        const auto& r = set[i];
        auto landed = pasteRange (song, r.from + dt, r.top() + dtr, copies[i]);
        landed.tracks.clear();
        for (const auto t : r.tracks)
            landed.tracks.push_back (t + dtr);
        landed.laneAutomation = dtr == 0 ? r.laneAutomation : -1;
        out.push_back (landed);
    }
    return normalised (out);
}
} // namespace detail

// Move / copy by drag of the whole set (one range: moveRange / copyRangeTo).
inline RangeSet moveRanges (Song& song, const RangeSet& set, std::int64_t dt, int dtr)
{
    if (set.size() == 1)
        return { moveRange (song, set.front(), dt, dtr) };
    return detail::shiftRanges (song, set, dt, dtr, false);
}
inline RangeSet copyRangesTo (Song& song, const RangeSet& set, std::int64_t dt, int dtr)
{
    if (set.size() == 1)
        return { copyRangeTo (song, set.front(), dt, dtr) };
    return detail::shiftRanges (song, set, dt, dtr, true);
}

// Duplicate: the set repeated right after itself (its first start to its last end), on the same tracks. Returns the copy.
inline RangeSet duplicateRanges (Song& song, const RangeSet& set)
{
    if (set.size() == 1)
        return { duplicateRange (song, set.front()) };
    if (set.empty())
        return set;
    return detail::shiftRanges (song, set, setTo (set) - setFrom (set), 0, true);
}

// Stretch of the set by a drag of an edge of `grabbed` (an index into it): its moving edge goes to `edgeTick`, its
// other edge stays; every range is scaled by the same factor from the same side (`rightEdge`: its start stays).
// The factor is kept within what the audio allows and so that no range gets shorter than `minLength`.
inline double stretchFactor (const Song& song, const RangeSet& set, std::size_t grabbed, bool rightEdge, std::int64_t edgeTick, std::int64_t minLength = 1)
{
    if (grabbed >= set.size() || set[grabbed].empty())
        return 1.0;
    const auto& g = set[grabbed];
    const auto length = rightEdge ? edgeTick - g.from : g.to - edgeTick;
    auto ratio = (double) std::max<std::int64_t> (1, length) / (double) (g.to - g.from);
    for (const auto& r : set)
    {
        const auto [lo, hi] = stretchLimits (song, r);
        ratio = std::clamp (ratio, std::max (lo, (double) minLength / (double) std::max<std::int64_t> (1, r.to - r.from)), std::max (lo, hi));
        if (! rightEdge) // (a left edge never goes before the song's start)
            ratio = std::min (ratio, (double) r.to / (double) (r.to - r.from));
    }
    return ratio;
}

// Each range's new span for `ratio` (the side that stays: its start when `rightEdge`, else its end).
inline Range stretchedSpan (const Range& r, double ratio, bool rightEdge)
{
    auto out = r;
    const auto length = std::max<std::int64_t> (1, detail::scaled (r.to - r.from, ratio));
    if (rightEdge)
        out.to = r.from + length;
    else
        out.from = std::max<std::int64_t> (0, r.to - length);
    return out;
}

inline RangeSet stretchRanges (Song& song, const RangeSet& set, double ratio, bool rightEdge)
{
    if (set.empty() || ! (ratio > 0.0) || ratio == 1.0)
        return set;
    std::vector<Range> spans;
    for (const auto& r : set)
        spans.push_back (stretchedSpan (r, ratio, rightEdge));
    if (set.size() == 1)
        return { stretchRange (song, set.front(), spans.front().from, spans.front().to) };
    // several: every content taken before any is laid (a stretched range may reach over another's span on the same
    // track), then laid from the earliest range to the latest, so where two meet the later one's content stays
    // (REAPER: what lies behind is trimmed)
    std::vector<RangeClip> copies;
    for (const auto& r : set)
        copies.push_back (copyRange (song, r));
    std::vector<std::size_t> order (set.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort (order.begin(), order.end(), [&set] (std::size_t a, std::size_t b) { return set[a].from < set[b].from; });
    RangeSet out (set.size());
    for (const auto i : order)
        out[i] = detail::layStretched (song, set[i], copies[i], spans[i].from, spans[i].to);
    return normalised (out);
}

// --- Range copies of a whole set (Ctrl+C / X / V of several ranges) ----------------------------------------------------
struct RangeSetClip
{
    struct Part
    {
        RangeClip clip;
        std::int64_t at = 0; // from the set's first start
        int track = 0;       // from the set's top track
    };
    std::vector<Part> parts;
    bool empty() const noexcept
    {
        return std::all_of (parts.begin(), parts.end(), [] (const Part& p) { return p.clip.empty(); });
    }
};

inline RangeSetClip copyRanges (const Song& song, const RangeSet& set)
{
    RangeSetClip out;
    const auto from = setFrom (set);
    const auto top = setTop (set);
    for (const auto& r : set)
        out.parts.push_back ({ copyRange (song, r), r.from - from, r.top() - top });
    return out;
}

// Paste: each part laid at `at` + its place, from `topTrack` down (as pasteRange). Returns the ranges laid.
inline RangeSet pasteRanges (Song& song, std::int64_t at, int topTrack, const RangeSetClip& clip, int* skippedLanes = nullptr)
{
    RangeSet out;
    int skipped = 0;
    for (const auto& p : clip.parts)
    {
        int s = 0;
        out.push_back (pasteRange (song, at + p.at, topTrack + p.track, p.clip, &s));
        skipped += s;
    }
    if (skippedLanes != nullptr)
        *skippedLanes = skipped;
    return normalised (out);
}

// --- The Playlist's switch ----------------------------------------------------------------------------------------
// Ctrl+Alt+drag in the Playlist grid draws a range (FL 2026's Playlist gives Ctrl+Alt+drag no action of its own: Ctrl+
// drag selects, Alt only turns snap off; checked against FL's online manual's Playlist page, round 190pa). The Pattern
// layout offers it as a LYNX extra (Settings › LYNX extras, off by default); the Clip-launch layout's Arrangement always;
// the Simple layout always (round 190y0, issue #426: the timeline layout, BandLab has no gesture of its own there).
inline bool& patternLayoutOn()
{
    static bool on = false;
    return on;
}

// Round 190y0 (issue #426): the Razor switch on the Playlist's tool strip, REAPER's razor edit toolbar button (its
// "Arrange view override B": a plain left drag draws a razor area, over clips too; REAPER 7 user guide 7.3). While it
// is on, a left drag in the grid draws a range whatever the tool; a click without a drag stays the tool's click. Offered
// where range edits are on and Live has no gesture of its own for them: the Simple layout always, the Pattern layout
// with the extra above (FL's strip is unchanged without it); the Clip-launch Arrangement draws Live's time selection
// with a plain drag already. Not saved (a tool in use is not either).
inline bool& razorSwitch()
{
    static bool on = false;
    return on;
}

enum class Layout
{
    pattern,
    clipLaunch,
    simple
};

// Where ranges can be drawn at all (the Playlist's rangeEditsOn).
inline bool editsOn (Layout layout) noexcept { return layout != Layout::pattern || patternLayoutOn(); }
// Where the Razor switch shows on the tool strip.
inline bool razorOffered (Layout layout) noexcept { return layout == Layout::simple || (layout == Layout::pattern && patternLayoutOn()); }
// Whether a plain left drag draws a range now.
inline bool razorDrawing (Layout layout) noexcept { return razorOffered (layout) && razorSwitch(); }
} // namespace lynx::rangeedit
