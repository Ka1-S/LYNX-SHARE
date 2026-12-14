#pragma once

// Issue #503 (round 190yr; REAPER's "Visual spacer"): an empty band between two Playlist tracks, to set groups of tracks
// apart (the drums from the vocals, a reference track at the top). FL Studio has none (its Playlist track menu), so this is
// a LYNX extra: the track menu's Visual spacer › Insert spacer above / below and Remove spacers set
// PlaylistTrack::spacerBelow, saved with the project ("playlistTrackSpacers", only when a track has one, so a project
// without spacers is saved byte for byte as before). Nothing that plays changes, and an .flp / .als / DAWproject export
// leaves it out (a view). The Pattern layout's Playlist only (the Simple and Clip-launch layouts line their rows up with
// other views). No JUCE: tests/Issues190yrTests.inc.

#include <vector>

#include "core/Song.h"

namespace lynx::spacers
{
// Settings › LYNX extras "Visual spacers between Playlist tracks" (ui-options.txt trackSpacers): on = the menu items show
// and the spacers are drawn; off = the items go and the tracks sit together as in FL (the spacers stay in the project). On
// by default: nothing changes until a spacer is inserted.
inline bool enabled = true;

// the band's height in the Playlist (logical pixels; REAPER's default "Visual track spacer size" is 16)
inline constexpr int gapHeight = 14;

inline bool below (const Song& song, int track) noexcept
{
    return track >= 0 && track < (int) song.playlistTracks.size() && song.playlistTracks[(std::size_t) track].spacerBelow;
}

// the band under `track` (0 = none, or the extra is off)
inline int gapAfter (const Song& song, int track) noexcept { return enabled && below (song, track) ? gapHeight : 0; }

inline bool any (const Song& song) noexcept
{
    for (const auto& t : song.playlistTracks)
        if (t.spacerBelow)
            return true;
    return false;
}

// "Insert spacer above" sets the band under the track before it (none above the first track); "below" under the track
inline void set (Song& song, int track, bool on)
{
    if (track < 0 || track >= 500)
        return;
    if ((int) song.playlistTracks.size() <= track)
    {
        if (! on)
            return;
        song.playlistTracks.resize ((std::size_t) track + 1);
    }
    song.playlistTracks[(std::size_t) track].spacerBelow = on;
}

inline void insertAbove (Song& song, const std::vector<int>& tracks)
{
    if (! tracks.empty() && tracks.front() > 0)
        set (song, tracks.front() - 1, true);
}

inline void insertBelow (Song& song, const std::vector<int>& tracks)
{
    if (! tracks.empty())
        set (song, tracks.back(), true);
}

// the bands above and below the tracks (and between them)
inline void removeAround (Song& song, const std::vector<int>& tracks)
{
    if (tracks.empty())
        return;
    set (song, tracks.front() - 1, false);
    for (const auto t : tracks)
        set (song, t, false);
}

inline bool anyAround (const Song& song, const std::vector<int>& tracks) noexcept
{
    if (tracks.empty())
        return false;
    if (below (song, tracks.front() - 1))
        return true;
    for (const auto t : tracks)
        if (below (song, t))
            return true;
    return false;
}
} // namespace lynx::spacers
