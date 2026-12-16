#pragma once

// Round 190zp sub-round B (audit C-liveArrangement:4.5:611380, ledger arrangement-0145 / -0146; coordinator decision
// 190zg a-1 option A): Live 12's Link Tracks / Unlink Track(s). Live's Arrangement track-header menu has "Link Tracks"
// (enabled with two or more tracks selected) and "Unlink Track(s)" (enabled when a selected track is linked; Live 12
// capture 190zg raw/lv04-link-menu-crop.png). Linked tracks carry a small link glyph at the top right of their header
// (lv05b-marks.png, lv05-linkmark-x6.png), a time selection drawn on one covers the others too (lv06-linksel-crop.png), and
// Live's manual (12, "Linked-Track Editing"): edits of a clip apply to the clips of the linked tracks that share its start
// and end. Live saves the links in the set (each track's LinkedTrackGroupId, the set's LinkedTrackGroups).
//
// LYNX keeps the link as PlaylistTrack::linkGroup (0 = not linked; tracks with the same number > 0 are one link), saved as
// ONE optional .lynx field "playlistTrackLinks" ([[track, group]...]) written only when a track is linked, so every
// project without links stays byte-identical. Only the Clip-launch layout's Arrangement (Live's look) shows and applies
// links; the Pattern and Simple layouts ignore them (the numbers stay in the song). Nothing that plays changes.
// No JUCE: tests/Link190zpTests.inc.

#include <algorithm>
#include <set>
#include <vector>

#include "core/Song.h"

namespace lynx::linktracks
{
inline int groupOf (const Song& song, int track) noexcept
{
    return track >= 0 && track < (int) song.playlistTracks.size() ? song.playlistTracks[(std::size_t) track].linkGroup : 0;
}

// The tracks linked with `track`, itself included, in order; just { track } when it is not linked (or alone in its link).
inline std::vector<int> linkedTracks (const Song& song, int track)
{
    const auto group = groupOf (song, track);
    if (group <= 0)
        return { track };
    std::vector<int> out;
    for (int t = 0; t < (int) song.playlistTracks.size(); ++t)
        if (song.playlistTracks[(std::size_t) t].linkGroup == group)
            out.push_back (t);
    return out;
}

// Live's link mark is drawn on a track that shares its link with at least one other track.
inline bool isLinked (const Song& song, int track)
{
    return linkedTracks (song, track).size() > 1;
}

inline bool anyLinked (const Song& song)
{
    return std::any_of (song.playlistTracks.begin(), song.playlistTracks.end(), [] (const PlaylistTrack& t) { return t.linkGroup > 0; });
}

// "Link Tracks": enabled with two or more distinct tracks (Live greys it with one).
inline bool canLink (const std::vector<int>& tracks)
{
    std::set<int> distinct;
    for (auto t : tracks)
        if (t >= 0 && t < 500)
            distinct.insert (t);
    return distinct.size() >= 2;
}

// "Unlink Track(s)": enabled when one of the tracks is linked (Live greys it otherwise, lv04).
inline bool canUnlink (const Song& song, const std::vector<int>& tracks)
{
    return std::any_of (tracks.begin(), tracks.end(), [&song] (int t) { return isLinked (song, t); });
}

// Renumbers the links 1, 2, ... in the order of their first track and dissolves a link left with one track (an unlink or
// a deleted track), so the saved numbers stay small and stable.
inline void normalise (Song& song)
{
    std::vector<int> count;
    for (const auto& t : song.playlistTracks)
        if (t.linkGroup > 0)
        {
            if ((int) count.size() <= t.linkGroup)
                count.resize ((std::size_t) t.linkGroup + 1, 0);
            ++count[(std::size_t) t.linkGroup];
        }
    std::vector<int> renumber (count.size(), 0);
    int next = 0;
    for (auto& t : song.playlistTracks)
    {
        if (t.linkGroup <= 0)
        {
            t.linkGroup = 0;
            continue;
        }
        const auto g = (std::size_t) t.linkGroup;
        if (count[g] < 2)
        {
            t.linkGroup = 0;
            continue;
        }
        if (renumber[g] == 0)
            renumber[g] = ++next;
        t.linkGroup = renumber[g];
    }
}

// "Link Tracks" on `tracks`: one new link holding them (a track that was in another link leaves it; that link keeps its
// other tracks while two or more are left).
inline void link (Song& song, const std::vector<int>& tracks)
{
    if (! canLink (tracks))
        return;
    int top = 0;
    for (const auto& t : song.playlistTracks)
        top = std::max (top, t.linkGroup);
    for (auto t : tracks)
        if (t >= 0 && t < 500)
        {
            if ((int) song.playlistTracks.size() <= t)
                song.playlistTracks.resize ((std::size_t) t + 1);
            song.playlistTracks[(std::size_t) t].linkGroup = top + 1;
        }
    normalise (song);
}

// "Unlink Track(s)": each of `tracks` leaves its link.
inline void unlink (Song& song, const std::vector<int>& tracks)
{
    for (auto t : tracks)
        if (t >= 0 && t < (int) song.playlistTracks.size())
            song.playlistTracks[(std::size_t) t].linkGroup = 0;
    normalise (song);
}

// A time selection on `tracks` covers every track linked with one of them (lv06), sorted, each once.
inline std::vector<int> withLinkedTracks (const Song& song, const std::vector<int>& tracks)
{
    std::set<int> out (tracks.begin(), tracks.end());
    for (auto t : tracks)
        for (auto other : linkedTracks (song, t))
            out.insert (other);
    return { out.begin(), out.end() };
}

// The clips of the current arrangement that an edit of clip `clip` also edits: those on the tracks linked with its track
// that start and end where it does (Live's manual: linked edits apply to clips with the same start and end). `clip`
// itself is not in the list.
inline std::vector<int> twinClips (const Song& song, int clip)
{
    std::vector<int> out;
    if (clip < 0 || clip >= (int) song.playlist.size())
        return out;
    const auto& c = song.playlist[(std::size_t) clip];
    const auto group = groupOf (song, c.track);
    if (group <= 0)
        return out;
    for (int i = 0; i < (int) song.playlist.size(); ++i)
        if (const auto& o = song.playlist[(std::size_t) i]; i != clip && o.track != c.track && groupOf (song, o.track) == group
                                                             && o.start == c.start && o.length == c.length)
            out.push_back (i);
    return out;
}

// `clip` and its twins, sorted.
inline std::vector<int> withTwins (const Song& song, int clip)
{
    auto out = twinClips (song, clip);
    out.push_back (clip);
    std::sort (out.begin(), out.end());
    return out;
}

// A clip selection with the twins of every clip in it (Live's shared selection: a click or a box on a linked track selects
// the same clips on the linked tracks). A Ctrl+click that takes a clip out takes its twins out first (withTwins), so
// this never puts back what the user took out. Sorted, each once.
inline std::vector<int> linkedSelection (const Song& song, std::vector<int> clips)
{
    if (! anyLinked (song))
        return clips;
    std::set<int> out (clips.begin(), clips.end());
    for (auto c : clips)
        for (auto twin : twinClips (song, c))
            out.insert (twin);
    return { out.begin(), out.end() };
}
} // namespace lynx::linktracks
