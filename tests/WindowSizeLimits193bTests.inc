// Round 193b (issue #581): no size LYNX tells an X11 window manager is above 32767, at any scale, also with the title bar added
#include "core/WindowSizeLimits.h"

TEST (issue581_a_window_without_a_maximum_never_tells_more_than_x11_has)
{
    constexpr int noLimit = 0x3fffffff; // (JUCE's ComponentBoundsConstrainer without a limit of its own)
    for (const auto scale : { 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0, 4.0 })
        for (const auto frame : { 0, 26, 32, 46, 200 }) // (points; the window manager adds frame x scale)
        {
            const auto free = lynx::windowlimits::forWindow (0, noLimit, scale, frame);
            CHECK (free.least == 1);
            CHECK (free.most + (int) std::ceil (scale * frame) <= 32767);
            CHECK (free.most >= 31000); // (any screen's size: the window can still be maximised and tiled)
            // a minimum near the limit: never above the maximum, never above X11's
            const auto both = lynx::windowlimits::forWindow (noLimit, noLimit, scale, frame);
            CHECK (both.least == both.most && both.most + (int) std::ceil (scale * frame) <= 32767);
        }
    // a frame thinner than a point: openbox draws 1 px at each side, at 200 % JUCE tells 0 points for both
    for (const auto scale : { 1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 3.0, 4.0 })
        for (int side = 0; side <= 80; ++side)
        {
            const auto told = (int) (side * (1.0 / scale)) * 2;
            CHECK (lynx::windowlimits::forWindow (0, noLimit, scale, told).most + 2 * side <= 32767);
        }
    CHECK (lynx::windowlimits::forWindow (0, noLimit, 1.0, 0).most == 32767); // (100 %: nothing is cut)
    // a window's own limits stay what they were
    const auto own = lynx::windowlimits::forWindow (400, 4000, 2.0, 32);
    CHECK (own.least == 768 && own.most == 7968);
    const auto plain = lynx::windowlimits::forWindow (240, 1200, 1.0, 0);
    CHECK (plain.least == 240 && plain.most == 1200);
    const auto odd = lynx::windowlimits::forWindow (333, 1001, 1.5, 0);
    CHECK (odd.least == 499 && odd.most == 1501);
}
