#pragma once

// Round 192a (issue #567): how large a plugin's own view may make a window of LYNX. The view asks for its size and LYNX's window
// follows it. ZL Equalizer 2 (LV2, Linux, UI scale 200 %) and JUCE's host once disagreed about the scale, and each answer doubled the
// window: at 30480 x 30572 its picture could not be made, and LYNX crashed. Whatever a view asks for, a window ends at twice the
// largest screen, and never has more than 16384 pixels a side (one picture of that size is 1 GB).

#include <algorithm>

namespace lynx::hostedsize
{
constexpr int mostPixels = 16384, leastPixels = 4096;

// The longest side in window units: `screenSide` is the largest screen's in them, `pixelsPerUnit` the scale (UI and system)
constexpr int longestSide (int screenSide, double pixelsPerUnit) noexcept
{
    const auto perUnit = pixelsPerUnit > 0.0 ? pixelsPerUnit : 1.0;
    return std::clamp (2 * std::clamp (screenSide, 0, mostPixels), (int) (leastPixels / perUnit), (int) (mostPixels / perUnit));
}
} // namespace lynx::hostedsize
