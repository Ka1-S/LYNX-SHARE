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
// Issue #503 for the Mixer (round 190yv, 190yr's plan): the same band right of a strip (MixerTrack::spacerAfter), from the
// Mixer track menu's Visual spacer › Insert spacer left / right and Remove spacers. A view: no group meaning (FL's own
// Group › Separator keeps that), nothing that plays changes, saved per track only when on. The Pattern layout's Mixer
// only, as the Playlist's. Its own switch: Settings › LYNX extras "Visual spacers between Mixer strips"
// (ui-options.txt mixerSpacers), on by default.
namespace mixer
{
inline bool enabled = true;

// the band's width (logical pixels; the Playlist's height)
inline constexpr int gapWidth = gapHeight;

inline bool after (const Song& song, int track) noexcept
{
    return track >= 0 && track < (int) song.mixer.size() && song.mixer[(std::size_t) track].spacerAfter;
}

inline bool any (const Song& song) noexcept
{
    for (const auto& t : song.mixer)
        if (t.spacerAfter)
            return true;
    return false;
}

// the strip shown left of `track`: the one before it in the same dock block (-1 none). The Master (0) counts: a spacer
// may sit right of it.
inline int previousInBlock (const Song& song, int track) noexcept
{
    if (track <= 0 || track >= (int) song.mixer.size())
        return -1;
    const auto dock = song.mixer[(std::size_t) track].dock;
    for (int t = track - 1; t >= 0; --t)
        if (song.mixer[(std::size_t) t].dock == dock)
            return t;
    return -1;
}

// the strip shown right of `track` in its block (-1 none)
inline int nextInBlock (const Song& song, int track) noexcept
{
    if (track < 0 || track >= (int) song.mixer.size())
        return -1;
    const auto dock = song.mixer[(std::size_t) track].dock;
    for (int t = track + 1; t < (int) song.mixer.size(); ++t)
        if (song.mixer[(std::size_t) t].dock == dock)
            return t;
    return -1;
}

inline void set (Song& song, int track, bool on)
{
    if (track >= 0 && track < (int) song.mixer.size())
        song.mixer[(std::size_t) track].spacerAfter = on;
}

// `tracks` sorted (the Mixer's selection): left = right of the strip before the first; right = right of the last
inline bool canInsertLeft (const Song& song, const std::vector<int>& tracks) noexcept
{
    if (tracks.empty())
        return false;
    const auto p = previousInBlock (song, tracks.front());
    return p >= 0 && ! after (song, p);
}

inline bool canInsertRight (const Song& song, const std::vector<int>& tracks) noexcept
{
    return ! tracks.empty() && nextInBlock (song, tracks.back()) >= 0 && ! after (song, tracks.back());
}

inline void insertLeft (Song& song, const std::vector<int>& tracks)
{
    if (! tracks.empty())
        set (song, previousInBlock (song, tracks.front()), true);
}

inline void insertRight (Song& song, const std::vector<int>& tracks)
{
    if (! tracks.empty())
        set (song, tracks.back(), true);
}

inline bool anyAround (const Song& song, const std::vector<int>& tracks) noexcept
{
    if (tracks.empty())
        return false;
    if (after (song, previousInBlock (song, tracks.front())))
        return true;
    for (const auto t : tracks)
        if (after (song, t))
            return true;
    return false;
}

inline void removeAround (Song& song, const std::vector<int>& tracks)
{
    if (tracks.empty())
        return;
    set (song, previousInBlock (song, tracks.front()), false);
    for (const auto t : tracks)
        set (song, t, false);
}
} // namespace mixer
} // namespace lynx::spacers
