#pragma once

// Round 190zg-c (audit K-scaling 599de9): a one-time hint on the first start when the screen asks for another Interface
// size (Settings › General; toolbarlayout::uiScales). JUCE-free, so the rule is tested in the core tests.
//
// - A 4K screen (3840 px wide or more) that the system does not scale (under 125 %): LYNX's 13 px text is tiny there, so
//   150 % is offered (200 % would show a 1920 px desk, the size LYNX is laid out for, but halves the room; 150 % keeps
//   2560 px of room, the common choice for a 27" 4K screen).
// - A screen narrower than 1366 px (in the system's own scaled pixels): the toolbar folds its panels and the windows
//   do not fit, so the largest smaller step that gives at least 1366 px of room is offered (90 % for 1280 px).
// - Nothing when the user has already chosen a size (anything but 100 %), or when the screen is in between.

#include <array>

namespace lynx::scaleadvice
{
inline constexpr int fourKWidth = 3840, smallWidth = 1366;
inline constexpr std::array<int, 2> smallerSteps { 90, 80 }; // (toolbarlayout::uiScales below 100, largest first)

// the Interface size to offer (percent), or 0 for none
inline int suggested (int physicalWidth, double systemScale, int currentPercent) noexcept
{
    if (currentPercent != 100 || physicalWidth <= 0)
        return 0;
    const auto scale = systemScale > 0.0 ? systemScale : 1.0;
    if (physicalWidth >= fourKWidth && scale < 1.25)
        return 150;
    const auto logical = (double) physicalWidth / scale;
    if (logical >= smallWidth)
        return 0;
    for (const auto step : smallerSteps)
        if (logical * 100.0 / step >= smallWidth)
            return step;
    return smallerSteps.back();
}
} // namespace lynx::scaleadvice
