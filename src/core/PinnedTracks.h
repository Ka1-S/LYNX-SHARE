#pragma once

// Round 190so (issue #293, yannikthegenius; REAPER's "Pin tracks to top of arrange view"): pinned Playlist tracks. A
// pinned track is drawn in a band at the top of the track area that does not scroll vertically; the other tracks scroll
// under it. FL 2026 has no pinned tracks (its Playlist track menu, live check 190so tm1c), so this is a LYNX extra: the
// track menu's "Pin to top" sets PlaylistTrack::pinned, saved with the project ("playlistTracksPinned"). Nothing that plays
// changes, and an .flp / .als / DAWproject export leaves it out (a view).
//
// The band holds the pinned tracks in their own order (with the automation lanes drawn under them, when clip lanes are on),
// at most 40 % of the view's height; a taller band scrolls inside (the wheel over it).
// A pinned group header takes its grouped tracks along (the menu pins them all). No JUCE: tests/PlaylistView190soTests.inc.

#include <algorithm>
#include <vector>

#include "core/PlaylistViewOptions.h"
#include "core/Song.h"

namespace lynx::pinned
{
// Settings › LYNX extras "Pinned tracks" (ui-options.txt pinnedTracks): on = the menu item shows and pinned tracks stay
// at the top; off = the menu item is gone and every track scrolls as in FL (the pins stay in the project). On by default:
// nothing changes until a track is pinned, no FL gesture changes, no file changes unless the user pins.
inline bool enabled = true;

inline bool isPinned (const Song& song, int track) noexcept
{
    return track >= 0 && track < (int) song.playlistTracks.size() && song.playlistTracks[(std::size_t) track].pinned;
}

inline int pinnedCount (const Song& song) noexcept
{
    return (int) std::count_if (song.playlistTracks.begin(), song.playlistTracks.end(), [] (const PlaylistTrack& t) { return t.pinned; });
}

// The tracks "Pin to top" / "Unpin" changes for a press on `track`: the track, and when it is a group header (FL's groups,
// LYNX's folders) every track of its group.
inline std::vector<int> pinTargets (const Song& song, int track)
{
    std::vector<int> out;
    if (track < 0)
        return out;
    out.push_back (track);
    if (! noteedit::isGroupHeader (song, track))
        return out;
    const auto depth = noteedit::folderDepth (song, track);
    for (int t = track + 1; t < (int) song.playlistTracks.size(); ++t)
    {
        if (! song.playlistTracks[(std::size_t) t].grouped || noteedit::folderDepth (song, t) <= depth)
            break;
        out.push_back (t);
    }
    return out;
}

// Moves the rows of pinned tracks (a pinned track and the lanes drawn under it) to the front of the drawn order, keeping
// the order inside each part. Returns how many rows are pinned (the band's rows: 0..order.size()).
inline int pinFirst (const Song& song, cliplanes::Projection& p)
{
    if (! enabled)
        return 0;
    const auto rows = (int) p.order.size();
    const auto rootPinned = [&] (int track) {
        const auto owner = p.ownerOf (track);
        return isPinned (song, owner >= 0 ? owner : track);
    };
    auto any = false;
    for (int r = 0; r < rows && ! any; ++r)
        any = rootPinned (p.order[(std::size_t) r]);
    if (! any)
        return 0;
    std::stable_partition (p.order.begin(), p.order.end(), rootPinned);
    int count = 0;
    for (int r = 0; r < rows; ++r)
    {
        const auto t = p.order[(std::size_t) r];
        if (t >= 0 && t < (int) p.rowOf.size())
            p.rowOf[(std::size_t) t] = r;
        if (rootPinned (t))
            count = r + 1;
    }
    return count;
}

// The band's height: the pinned rows' total, at most 40 % of the view (coordinator 190so: the band never takes the view
// over; beyond that the band scrolls inside, the wheel over it).
inline int bandHeight (int pinnedRowsTotal, int viewHeight) noexcept
{
    const auto most = std::max (0, viewHeight * 2 / 5);
    return std::clamp (pinnedRowsTotal, 0, most);
}
} // namespace lynx::pinned
