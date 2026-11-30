#pragma once

// Round 190ta (the 0.1.33 REA gap-hunt of FL Studio 2026): FL's Channel rack menu (SSMenu) items on the selected channels
// that LYNX lacked (FL's DFM, /mnt/e/lynx-work/rea190bc/areas/rack.tsv rack-0065..0084): Color selected › Gradient... /
// Random / All..., Mute selected, Unmute selected, Set swing mix for selected › 0 % ... 100 %, Select mixer tracks for the
// selected channels ("Select the mixer tracks that the selected channels are routed to"). The menu is in
// ui/MainComponent.cpp (addRackSelectionItems190ta); no JUCE here (tests/Rea033_190taTests.inc).

#include <algorithm>
#include <cstdint>
#include <vector>

#include "core/MixerOps.h"
#include "core/Song.h"

namespace lynx::racksel190ta
{
inline bool valid (const Song& s, int c) noexcept { return c >= 0 && c < (int) s.channels.size(); }

// Gradient...: the selected channels in rack order from `from` to `to` (the Mixer's gradient steps)
inline void gradient (Song& s, std::vector<int> channels, std::uint32_t from, std::uint32_t to)
{
    std::sort (channels.begin(), channels.end());
    channels.erase (std::unique (channels.begin(), channels.end()), channels.end());
    std::erase_if (channels, [&s] (int c) { return ! valid (s, c); });
    const auto n = (int) channels.size();
    for (int k = 0; k < n; ++k)
        s.channels[(std::size_t) channels[(std::size_t) k]].colour = mixerops::gradientColourStep (from, to, k, n);
}
// All...: one colour for every selected channel (0 = the theme's)
inline void colourAll (Song& s, const std::vector<int>& channels, std::uint32_t colour)
{
    for (auto c : channels)
        if (valid (s, c))
            s.channels[(std::size_t) c].colour = colour;
}
inline void setMuted (Song& s, const std::vector<int>& channels, bool muted)
{
    for (auto c : channels)
        if (valid (s, c))
            s.channels[(std::size_t) c].muted = muted;
}
inline void setSwingMix (Song& s, const std::vector<int>& channels, float mix)
{
    for (auto c : channels)
        if (valid (s, c))
            s.channels[(std::size_t) c].swingMix = std::clamp (mix, 0.0f, 1.0f);
}
// the mixer tracks the selected channels are routed to (each once, in track order; the Master too when a channel goes there)
inline std::vector<int> mixerTracksOf (const Song& s, const std::vector<int>& channels)
{
    std::vector<int> tracks;
    for (auto c : channels)
        if (valid (s, c))
            if (const auto t = s.channels[(std::size_t) c].mixerTrack; t >= 0 && t < (int) s.mixer.size())
                tracks.push_back (t);
    std::sort (tracks.begin(), tracks.end());
    tracks.erase (std::unique (tracks.begin(), tracks.end()), tracks.end());
    return tracks;
}
} // namespace lynx::racksel190ta
