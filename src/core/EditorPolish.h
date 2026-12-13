#pragma once

// Editor maths added by the second UI polish round (UI-D), without JUCE (unit-tested in
// tests/UiPolish2Tests.inc). Behaviour interpreted from the FL Studio manual's Piano Roll and Playlist
// pages (docs/WORKFLOW_FL.md R5, R12, P18), clean-room.

#include <algorithm>
#include <functional>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/CopyName.h"
#include "core/RackOps.h"
#include "core/TrackClips.h"
#include "core/Song.h"

namespace lynx::polish
{
// --- Piano Roll: the selection's stretch handle (R5) -----------------------------------------------

// Scales `originals` in time around `anchor`: a note at anchor + d starts at anchor + d * factor and its
// length is scaled too (at least `minimumLength`). factor = (newEnd - anchor) / (oldEnd - anchor).
inline std::vector<Note> stretchNotes (const std::vector<Note>& originals, std::int64_t anchor, std::int64_t oldEnd, std::int64_t newEnd,
                                       std::int64_t minimumLength = 1)
{
    std::vector<Note> out = originals;
    const auto oldSpan = oldEnd - anchor;

    if (oldSpan <= 0)
        return out;

    const auto factor = (double) std::max<std::int64_t> (minimumLength, newEnd - anchor) / (double) oldSpan;

    for (auto& n : out)
    {
        const auto start = anchor + (std::int64_t) std::llround ((double) (n.start - anchor) * factor);
        const auto end = anchor + (std::int64_t) std::llround ((double) (n.start + n.length - anchor) * factor);
        n.start = std::max<std::int64_t> (0, start);
        n.length = std::max (minimumLength, end - n.start);
    }

    return out;
}

// --- Piano Roll: drum paint (R1, "paint drums") ------------------------------------------------------

// True when the channel already has a note on `key` starting inside [cellStart, cellStart + cell): drum
// paint lays at most one note per grid cell and key.
inline bool hasNoteInCell (const Pattern& pattern, int channel, int key, std::int64_t cellStart, std::int64_t cell)
{
    return std::any_of (pattern.notes.begin(), pattern.notes.end(), [&] (const Note& n) {
        return n.channel == channel && n.key == key && n.start >= cellStart && n.start < cellStart + std::max<std::int64_t> (1, cell);
    });
}

// Round 177d (pain point 25): the song tick of the pattern's tick 0 as it plays in the Playlist (its first unmuted
// clip, as for the clip ghosts; negative when the clip's offset reaches past the song's start), or nothing when no clip
// of it is on the Playlist.
inline std::optional<std::int64_t> patternSongOrigin (const Song& song, int pattern)
{
    const Clip* home = nullptr;
    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::pattern && c.pattern == pattern && ! c.muted && (home == nullptr || c.start < home->start))
            home = &c;
    if (home == nullptr)
        return std::nullopt;
    return home->start - home->offset;
}

// The number the ruler prints for bar `bar` of the pattern, for a song origin: as the Playlist counts, 0 or less when
// that bar of the pattern falls before the song's first bar (no number then).
inline std::int64_t songBarNumber (std::int64_t origin, std::int64_t bar, std::int64_t barTicks)
{
    return (std::int64_t) std::floor ((double) (origin + bar * barTicks) / (double) barTicks) + 1;
}

// --- Piano Roll: hollow ghost notes from other clips (R12) -------------------------------------------

// The notes of `channel` that play at the same time as the first Playlist clip of `pattern`, coming from
// other pattern clips, mapped into `pattern`'s own time. FL draws these hollow. Muted clips are skipped; a clip longer
// than its pattern loops it with stretchedClipsLoop() (LYNX extra), else plays it once (FL, round 168k). Empty when
// the pattern is not in the Playlist.
// `otherChannels` (round 190rc, Discord 11-24): the notes of every OTHER channel in those clips instead. In Track-only
// mode and the Simple layout each clip is a pattern of one instrument, so FL's ghosts (the pattern's other channels) are
// never there; the other tracks' clips playing at the same time take their place.
inline std::vector<Note> clipGhostNotes (const Song& song, int pattern, int channel, std::size_t limit = 2000, bool otherChannels = false)
{
    std::vector<Note> out;
    const Clip* home = nullptr;

    for (const auto& c : song.playlist)
        if (c.kind == ClipKind::pattern && c.pattern == pattern && ! c.muted && (home == nullptr || c.start < home->start))
            home = &c;

    if (home == nullptr)
        return out;

    // pattern tick 0 of the home clip, in song ticks
    const auto homeOrigin = home->start - home->offset;

    for (const auto& c : song.playlist)
    {
        if (c.kind != ClipKind::pattern || c.pattern == pattern || c.muted || c.pattern < 0 || c.pattern >= (int) song.patterns.size())
            continue;
        if (c.ghostsHidden) // (FL's track menu "Show ghost notes" off, round 190tc)
            continue;

        const auto from = std::max (c.start, home->start), to = std::min (c.end(), home->end());

        if (from >= to)
            continue;

        const auto& other = song.patterns[(std::size_t) c.pattern];
        const auto origin = c.start - c.offset;
        const auto length = std::max<std::int64_t> (1, other.effectiveLength (song.meter()));
        // a stretched clip loops its pattern when stretchedClipsLoop() (LYNX extra, issue #25); off = FL: once from
        // the clip's offset (round 168k)
        const auto loops = stretchedClipsLoop() && c.offset + c.length > length;
        const auto firstPass = loops ? std::max<std::int64_t> (0, (from - origin) / length - 1) : 0;

        for (auto pass = firstPass; pass == firstPass || (loops && origin + pass * length < to); ++pass)
            for (const auto& n : other.notes)
            {
                if ((otherChannels ? n.channel == channel : n.channel != channel) || (loops && n.start >= length))
                    continue;

                const auto at = origin + pass * length + n.start;

                if (at < from || at >= to)
                    continue;

                auto ghost = n;
                ghost.start = at - homeOrigin;
                ghost.length = std::min (n.length, to - at);
                out.push_back (ghost);

                if (out.size() >= limit)
                    return out;
            }
    }

    return out;
}

// --- Playlist: track heights (P18) -------------------------------------------------------------------

// FL's row limits (FUN_00ea0b30, round 190ft): the smallest row is 16 px, the tallest 512 px more; a row is
// minTrackHeight + size × (default − minTrackHeight), `size` being the factor FL keeps per track and in the .flp.
constexpr int minTrackHeight = 16, maxTrackHeight = minTrackHeight + 512, defaultTrackHeight = 38;

inline int clampTrackHeight (int h)
{
    return std::clamp (h, minTrackHeight, maxTrackHeight);
}

// FL keeps rows at an even height (the layout clears bit 0).
inline int evenTrackHeight (int h)
{
    return clampTrackHeight (h) & ~1;
}

// FL's size factor (Size menu 0.333 … 2, a resize drag any value ≥ 0, the .flp's f32) ↔ LYNX's px at 100 % zoom.
inline int heightForFlSize (double size, int base = defaultTrackHeight)
{
    if (! (size >= 0.0))
        size = 1.0;
    return evenTrackHeight (minTrackHeight + (int) std::lround ((base - minTrackHeight) * size));
}

inline float flSizeForHeight (int height, int base = defaultTrackHeight)
{
    if (height <= 0)
        return 1.0f;
    return (float) std::max (0, clampTrackHeight (height) - minTrackHeight) / (float) (base - minTrackHeight);
}

// FL's Playlist vertical zoom (the .flp's event 0xF2 i32 at +24, round 190oo PAT-6) ↔ its row height at 100 % UI scale:
// 16 + 2·v px (FL's vertical zoom setter 0xe83850 hands the row layout FUN_00ea0b30 the smallest row + 2·v; FL 2026's new
// project v = 16 → 48 px, Ookay - Thief v = 5 → 26 px), within LYNX's row limits.
inline int flRowHeightForZoom (int zoom)
{
    return clampTrackHeight (minTrackHeight + 2 * std::max (0, zoom));
}

inline int flZoomForRowHeight (int height)
{
    return (clampTrackHeight (height) - minTrackHeight) / 2;
}

// Heights of tracks 0..n-1 laid out top to bottom: `heights[i]` (0 or missing = `fallback`).
struct TrackLayout
{
    std::vector<int> heights; // per track; 0 = the default
    int fallback = defaultTrackHeight;

    int heightOf (int track) const
    {
        const auto h = track >= 0 && track < (int) heights.size() ? heights[(std::size_t) track] : 0;
        return h > 0 ? clampTrackHeight (h) : fallback;
    }

    // top of `track` (track 0 at 0)
    int top (int track) const
    {
        int y = 0;
        for (int t = 0; t < track; ++t)
            y += heightOf (t);
        return y;
    }

    // the track under `y` (clamped to 0..count-1)
    int trackAt (int y, int count) const
    {
        if (count <= 0)
            return 0;
        int top = 0;
        for (int t = 0; t < count; ++t)
        {
            top += heightOf (t);
            if (y < top)
                return t;
        }
        return count - 1;
    }

    int total (int count) const { return top (count); }

    void set (int track, int h)
    {
        if (track < 0)
            return;
        if ((int) heights.size() <= track)
            heights.resize ((std::size_t) track + 1, 0);
        heights[(std::size_t) track] = clampTrackHeight (h);
    }

    // all tracks: the fallback changes and per-track sizes are forgotten
    void setAll (int h)
    {
        fallback = clampTrackHeight (h);
        heights.clear();
    }
};

// --- Playlist: make unique (P8; also Shift+V while cloning a clip) -----------------------------------

// Issue #456 (round 190wm, LYNX extra "patterns.uniqueClonesChannels", off = FL's rule): each channel the pattern copy
// `pattern` plays is cloned (core/RackOps cloneChannel: right below it, "<name> #2", its settings, mixer track and plugin
// state) and the copy's notes and channel loops move to the clone, so the copy has its own volume, pan and settings. A
// track clip's copy (core/TrackClips.h) keeps its track's channel. Returns how many channels were cloned.
inline int cloneChannelsOf (Song& song, int pattern)
{
    if (pattern < 0 || pattern >= (int) song.patterns.size() || song.patterns[(std::size_t) pattern].trackClip)
        return 0;
    std::vector<int> used;
    for (const auto& n : song.patterns[(std::size_t) pattern].notes)
        if (n.channel >= 0 && n.channel < (int) song.channels.size() && std::find (used.begin(), used.end(), n.channel) == used.end())
            used.push_back (n.channel);
    std::sort (used.begin(), used.end(), std::greater<int>()); // (from the bottom: a clone shifts only the rows under it)
    int cloned = 0;
    for (const auto c : used)
    {
        const auto clone = cloneChannel (song, c); // (every pattern's notes below `c` move down one with their channels)
        if (clone < 0)
            continue;
        ++cloned;
        auto& p = song.patterns[(std::size_t) pattern];
        auto notes = p.notes; // (copy on write: the undo history may share them)
        for (auto& n : notes)
            if (n.channel == c)
                n.channel = clone;
        p.notes = std::move (notes);
        for (auto& loop : p.channelLoops)
            if (loop.channel == c)
                loop.channel = clone;
    }
    return cloned;
}

// The pattern / automation clips `clips` switch to their own copy of their pattern / automation (clips
// sharing one source share one copy). The copy is named after the source with " #2" (" #3"... when taken).
// `cloneChannels` (issue #456, round 190wm, the LYNX extra; off = FL): the copies play clones of their channels too.
inline void makeClipsUnique (Song& song, const std::vector<int>& clips, bool cloneChannels = false)
{
    std::vector<std::pair<int, int>> patterns, automations; // source -> copy

    auto copyOf = [] (std::vector<std::pair<int, int>>& map, int source) {
        for (auto& [from, to] : map)
            if (from == source)
                return to;
        return -1;
    };

    for (auto i : clips)
    {
        if (i < 0 || i >= (int) song.playlist.size())
            continue;

        auto& c = song.playlist[(std::size_t) i];

        if (c.kind == ClipKind::pattern && c.pattern >= 0 && c.pattern < (int) song.patterns.size())
        {
            auto to = copyOf (patterns, c.pattern);

            if (to < 0)
            {
                auto copy = song.patterns[(std::size_t) c.pattern];
                if (copy.trackClip) // (round 190ne: a track clip's copy is a new clip of its track, core/TrackClips.h)
                {
                    copy.name = trackclips::newClipName (song, c.track);
                    copy.uid = 0;
                }
                else if (copyname::defaultPatternNumber (copy.name) != 0) // (FL: a pattern with no name shows its number)
                    copy.name = newPatternName (song);
                else
                    copy.name = copyname::next (copy.name, [&song] (const std::string& n) {
                        return std::any_of (song.patterns.begin(), song.patterns.end(), [&n] (const Pattern& p) { return p.name == n; });
                    });
                song.patterns.push_back (std::move (copy));
                to = (int) song.patterns.size() - 1;
                patterns.push_back ({ c.pattern, to });
            }

            song.playlist[(std::size_t) i].pattern = to;
        }
        else if (c.kind == ClipKind::automation && c.automation >= 0 && c.automation < (int) song.automations.size())
        {
            auto to = copyOf (automations, c.automation);

            if (to < 0)
            {
                auto copy = song.automations[(std::size_t) c.automation];
                copy.name = copyname::next (copy.name, [&song] (const std::string& n) {
                    return std::any_of (song.automations.begin(), song.automations.end(), [&n] (const Automation& a) { return a.name == n; });
                });
                song.automations.push_back (std::move (copy));
                to = (int) song.automations.size() - 1;
                automations.push_back ({ c.automation, to });
            }

            song.playlist[(std::size_t) i].automation = to;
        }
    }

    if (cloneChannels)
        for (const auto& [from, to] : patterns)
            cloneChannelsOf (song, to);
    if (! patterns.empty())
        song.currentPattern = patterns.front().second;
}

// --- transport: "remember seek time" (G6) ----------------------------------------------------------

// Where Play starts after Stop. Without the option Stop goes back to the start (tick 0); with it, to
// the position last chosen by a click on the timeline (`seekTick`, -1 = none chosen).
inline std::int64_t stopReturnTick (bool rememberSeek, std::int64_t seekTick)
{
    return rememberSeek && seekTick > 0 ? seekTick : 0;
}
} // namespace lynx::polish
