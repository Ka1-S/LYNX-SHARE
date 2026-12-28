#pragma once

// Issue #591 (round 193c): the LYNX extra "playlist.gridFollowsSnap" (Settings › LYNX extras, ui-options.txt "gridFollowsSnap",
// off by default; also at the end of the Playlist snap box's list). FL Studio's Playlist draws its grid by zoom (bars, beats,
// half beats), whatever the snap. On: with a fixed snap value (a number of steps or beats, a bar) the Playlist's Pattern-layout
// grid draws that value's lines inside each bar instead, as long as they are at least `minPixels` apart; closer, the zoom's
// grid as before. The Piano roll already draws its finest lines at the snap step (PianoRollComponent::gridTicksIn).
//
// No JUCE: tests/round/gridsnap193c.sh checks it in the app.

#include <cstdint>

namespace lynx::gridsnap
{
inline bool& followsSnap() noexcept
{
    static bool on = false;
    return on;
}

constexpr double minPixels = 6.0;

// The step the grid draws inside a bar of `barLength` ticks for the snap step `step` (fixed: the snap is a fixed value), or
// 0 for the zoom's own grid
constexpr std::int64_t drawnStep (bool on, bool fixed, std::int64_t step, double pixelsPerTick, std::int64_t barLength) noexcept
{
    return on && fixed && step > 0 && step <= barLength && (double) step * pixelsPerTick >= minPixels ? step : 0;
}
} // namespace lynx::gridsnap
