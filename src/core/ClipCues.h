#pragma once

// Issues #376 and #377 (round 190xm, from #265): two Playlist cues FL Studio doesn't have, LYNX extras that only show
// something (on by default, switches on Settings › LYNX extras).
//  - #376 "playlist.channelVolumeCue": an audio clip whose channel is at -inf dB (Sampler settings' volume at 0) says so
//    in its title, so a reference sample that stays silent shows why.
//  - #377 "playlist.insertSoloCue": a mixer insert soloed in the Mixer that no Playlist track shows (no linked track, no
//    instrument track whose channel plays through it) gets a tag in the grid's top-right corner ("Solo: Insert 10"):
//    everything else is silent, and nothing on the Playlist said so.
// No JUCE: tests/Issues190xmUiTests.inc.

#include <vector>

#include "core/Song.h"

namespace lynx::clipcues
{
inline bool channelVolume = true;
inline bool insertSolo = true;

constexpr bool channelSilent (const ChannelDef& c) noexcept { return c.volume <= 0.0f; }

// The soloed inserts (1...) no Playlist track shows; empty when nothing is soloed (the common case costs one pass over
// the mixer)
inline std::vector<int> unshownSolos (const Song& song)
{
    std::vector<int> out;
    for (int i = 1; i < (int) song.mixer.size(); ++i)
        if (song.mixer[(std::size_t) i].solo)
            out.push_back (i);
    if (out.empty())
        return out;
    const auto shown = [&song] (int insert) {
        for (const auto& t : song.playlistTracks)
        {
            if (t.mixerTrack == insert && t.mode != PlaylistTrackMode::unassigned)
                return true;
            if (t.mode == PlaylistTrackMode::instrument && t.channel >= 0 && t.channel < (int) song.channels.size()
                && song.channels[(std::size_t) t.channel].mixerTrack == insert)
                return true;
        }
        return false;
    };
    std::vector<int> unshown;
    for (const auto i : out)
        if (! shown (i))
            unshown.push_back (i);
    return unshown;
}
} // namespace lynx::clipcues
