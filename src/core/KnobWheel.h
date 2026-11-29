#pragma once
// Issue #302 (round 190sr): Settings › General › "Mouse wheel on knobs and faders": Always (FL Studio's behaviour, the
// default), Only with Ctrl held, or Never. With the wheel kept off a knob, the Channel Rack and the Mixer scroll under it
// instead, so scrolling past a pan or volume knob never changes it by accident. Kept in ui-options.txt ("knobWheel").
// No JUCE: tests/SmallBugs190srTests.inc.

namespace lynx::knobwheel
{
enum Mode : int
{
    always = 0,   // FL Studio: the wheel turns the knob or fader under the mouse
    withCtrl = 1, // only while Ctrl is held (Ctrl then turns at the normal speed; Shift still fine-tunes)
    never = 2     // never: the wheel scrolls the view under it
};

inline int& mode() noexcept
{
    static int m = always;
    return m;
}

constexpr int clamp (int m) noexcept { return m < always ? always : m > never ? never : m; }

// whether a wheel move with Ctrl held (or not) turns the control
constexpr bool turns (int m, bool ctrlDown) noexcept { return m == always || (m == withCtrl && ctrlDown); }

// whether Ctrl still means "fine" for the wheel (in withCtrl mode it is what lets the wheel turn the control at all)
constexpr bool ctrlIsFine (int m) noexcept { return m != withCtrl; }
} // namespace lynx::knobwheel
