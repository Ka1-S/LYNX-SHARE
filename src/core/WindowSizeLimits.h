#pragma once

// Issue #581: the smallest and largest size LYNX tells an X11 window manager (WM_NORMAL_HINTS), in physical pixels.
// X11 has no window larger than 32767. JUCE's "no limit of its own" is 0x3fffffff points; at a scale of 200 % that is one below
// the largest int, and Muffin (Cinnamon) and Mutter (GNOME) add their title bar to it: the sum became negative, and the window
// was held at a height of 1 px, its title bar alone. At 300 % the product itself no longer fitted an int.
#include <algorithm>
#include <cmath>

namespace lynx::windowlimits
{
constexpr int largestWindow = 32767;

struct Range
{
    int least = 1, most = largestWindow;
};

// `least`, `most`: a constrainer's limits in points, for the window with its frame; `frame`: the frame's two sides together,
// in points. With the frame added by the window manager (in physical pixels) the result still is no more than largestWindow.
inline Range forWindow (int least, int most, double scale, int frame)
{
    const auto pixels = [scale] (int points) { return (int) std::clamp (scale * points, 0.0, (double) largestWindow); };
    // (JUCE cuts each side of the frame down to whole points: with a scale, up to one point a side is missing from `frame`)
    const auto whole = std::max (0, frame) + (scale > 1.0 ? 2 : 0);
    const auto room = std::max (1, largestWindow - (int) std::ceil (scale * whole));
    Range r;
    r.least = std::clamp (pixels (least) - frame, 1, room);
    r.most = std::clamp (pixels (most) - frame, r.least, room);
    return r;
}
} // namespace lynx::windowlimits
