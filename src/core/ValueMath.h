#pragma once

// The arithmetic of LYNX's control contract (docs/WORKFLOW_FL.md, P1 items 7 and 15): how a drag,
// a fine drag or a wheel notch changes a value, the tempo display's digit drag, and tap tempo.
// Header-only, no JUCE.

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "core/Song.h"

namespace lynx::controls
{
constexpr double fineFactor = 0.1;      // Ctrl+drag / Ctrl+wheel move 10x less
constexpr double ultraFineFactor = 0.01; // Ctrl+Shift: 100x less (round 177d, LYNX's own: precise thresholds and gains)

// How much a drag or wheel step is scaled by the modifiers held: Ctrl = fine, Ctrl+Shift = ultra-fine.
inline double fineScale (bool ctrl, bool shift) noexcept { return ! ctrl ? 1.0 : shift ? ultraFineFactor : fineFactor; }
constexpr double wheelStep = 1.0 / 50;  // one wheel notch = 2% of the range

// Value after dragging `pixelsUp` pixels (positive = up/right) from `start`; `pixelsForRange` pixels
// sweep the whole range.
inline double dragValueScaled (double start, double pixelsUp, double minimum, double maximum, double pixelsForRange, double scale) noexcept
{
    const auto perPixel = (maximum - minimum) / std::max (1.0, pixelsForRange) * scale;
    return std::clamp (start + pixelsUp * perPixel, minimum, maximum);
}
inline double dragValue (double start, double pixelsUp, double minimum, double maximum, double pixelsForRange, bool fine) noexcept
{
    return dragValueScaled (start, pixelsUp, minimum, maximum, pixelsForRange, fine ? fineFactor : 1.0);
}

// How many wheel notches a wheel event moved (never 0 for a move). `notchSize` is what one notch of a plain mouse wheel
// gives (JUCE's deltaY: 120 × 0.5 / 256 on Windows, 50 / 256 on Linux / X11; macOS lines are smaller): a notch moves
// a control by one wheel step, as in FL (round 168s, issue #32: one notch over an FL fader = 2 % [SHOT] r168s c_f07;
// LYNX counted 1.95 notches on Windows and the faders jumped twice as far).
inline double wheelNotches (double delta, double notchSize) noexcept
{
    if (delta == 0.0)
        return 0.0;
    const auto n = std::max (1.0, std::round (std::abs (delta) / std::max (1.0e-6, notchSize)));
    return delta > 0.0 ? n : -n;
}

// Wheel steps that move a mixer slot (round 170b, Busy Works on a MacBook trackpad): a mouse wheel's notch is one step;
// a trackpad's (`smooth`) small deltas add up in `accumulator` until one step's worth (`smoothStep`), and its inertia
// (the glide after the fingers leave) moves nothing, so one swipe moves the effect a slot or two, not to the end.
// Returns the signed steps to apply now (positive = up).
inline int slotWheelSteps (double& accumulator, double delta, bool smooth, bool inertial, double smoothStep = 0.3) noexcept
{
    if (inertial || delta == 0.0)
        return 0;
    if (! smooth)
    {
        accumulator = 0.0;
        return delta > 0.0 ? 1 : -1;
    }
    if ((accumulator > 0.0) != (delta > 0.0))
        accumulator = 0.0; // (the direction changed)
    accumulator += delta;
    const auto steps = (int) (accumulator / smoothStep);
    accumulator -= steps * smoothStep;
    return steps;
}

// Value after `notches` wheel notches (positive = up). `interval` > 0: at least one interval per notch.
inline double wheelValueScaled (double value, double notches, double minimum, double maximum, double scale, double interval = 0.0) noexcept
{
    auto delta = notches * (maximum - minimum) * wheelStep * scale;

    if (interval > 0.0 && std::abs (delta) < interval && delta != 0.0)
        delta = delta < 0.0 ? -interval : interval;

    return std::clamp (value + delta, minimum, maximum);
}
inline double wheelValue (double value, double notches, double minimum, double maximum, bool fine, double interval = 0.0) noexcept
{
    return wheelValueScaled (value, notches, minimum, maximum, fine ? fineFactor : 1.0, interval);
}

// Round 190td (QUEUE 0.1.33 item 77; FL 2026 captures 190tb D3 / C4 and 190td F3): FL's wheel on a knob or a fader, the
// Pattern layout's rule. One notch moves a step of the control's own (FL: 5 % of a plugin knob's range, 1 % of a mixer
// fader's 0-125 %, 3 % of a channel's volume and pan knobs); Shift doubles it, Ctrl takes a fine share of it (a plugin
// knob's half, a channel knob's two thirds, a fader's third), Ctrl+Shift stays LYNX's ultra-fine. Alt jumps to the next
// stop in the wheel's direction: the minimum, the maximum and, where the range goes past it, a fader's 100 % (0 dB);
// the default value is no stop (a channel's 78 % volume is skipped). Each notch is one undo step (the caller's edit).
enum class WheelMods { plain, fine, coarse, ultraFine, jump };
inline WheelMods flWheelMods (bool ctrlFine, bool shift, bool alt) noexcept
{
    if (alt) return WheelMods::jump;
    if (ctrlFine) return shift ? WheelMods::ultraFine : WheelMods::fine;
    return shift ? WheelMods::coarse : WheelMods::plain;
}
inline double flWheelValue (double value, double notches, double minimum, double maximum, std::optional<double> midStop, double step, double fineShare,
                            WheelMods mods) noexcept
{
    if (notches == 0.0 || ! (maximum > minimum))
        return value;
    if (mods == WheelMods::jump)
    {
        const auto eps = (maximum - minimum) * 1.0e-6;
        const double stops[] = { minimum, std::clamp (midStop.value_or (minimum), minimum, maximum), maximum };
        if (notches > 0.0)
        {
            for (const auto s : stops)
                if (s > value + eps)
                    return s;
            return maximum;
        }
        for (auto i = 2; i >= 0; --i)
            if (stops[i] < value - eps)
                return stops[i];
        return minimum;
    }
    const auto scale = mods == WheelMods::fine ? fineShare : mods == WheelMods::coarse ? 2.0 : mods == WheelMods::ultraFine ? ultraFineFactor : 1.0;
    return std::clamp (value + notches * step * scale, minimum, maximum);
}

// FL's tempo display (round 190tv, issue #364; FL 2026 live check 12-02, /mnt/e/lynx-work/tempo364_190tv/MEASUREMENTS.md):
// the digit under the pointer picks the unit a drag or a wheel notch moves: 1 BPM on the whole number (its '.' too),
// 0.1 on the tenths, 0.01 on the hundredths, 0.001 on the thousandths and right of them. `x` from the end of the '.'
// cell; `digitWidth` one decimal's cell. (190tb C4 / 190td's "decimals 0.001" was the thousandths digit.)
inline double flTempoUnitAt (double xFromDecimals, double digitWidth) noexcept
{
    if (xFromDecimals < 0.0)
        return 1.0;
    const auto digit = digitWidth > 0.0 ? (int) std::floor (xFromDecimals / digitWidth) : 2;
    return digit <= 0 ? 0.1 : digit == 1 ? 0.01 : 0.001;
}

// FL's tempo under the wheel (capture 190tb C4, round 190tv): one unit of the digit under the pointer a notch (Ctrl and
// Alt the same), Shift two.
inline double flTempoWheelStep (double unit, bool shift) noexcept
{
    return unit * (shift ? 2.0 : 1.0);
}

// FL's tempo drag (round 190tv): one unit of the pressed digit every 4 pixels (Ctrl: every 16), counted from the press
// and cut toward zero, linear however far; Shift changes nothing. The other digits keep their value (no snap): 130.530
// dragged 4 px down on the whole number is 129.530. Kept to FL's thousandths.
inline double flTempoDrag (double startBpm, double pixelsUp, double unit, bool ctrl) noexcept
{
    const auto units = std::trunc (pixelsUp / (ctrl ? 16.0 : 4.0));
    return std::clamp (std::round ((startBpm + units * unit) * 1000.0) / 1000.0, minTempo, maxTempo);
}

// FL's number wheel (TVectorDigiWheel: the Channel rack's target mixer track box, the channel's TRACK; round 190tv, FL
// 2026 live check): a drag moves the value one step every 8 pixels (Ctrl: 32), counted from the press, and the value is
// rounded half to even (Delphi's Round: from 16, 4 px down stays 16 [15.5], from 15 it is 14 [14.5]), clamped to the
// range. Round 168s' "30 px = 4 steps" is 3.75 -> 4.
constexpr double digitWheelPixels = 8.0, digitWheelPixelsFine = 32.0;
inline double roundHalfEven (double v) noexcept
{
    const auto down = std::floor (v);
    const auto rest = v - down;
    if (rest > 0.5)
        return down + 1.0;
    if (rest < 0.5)
        return down;
    return std::fmod (down, 2.0) == 0.0 ? down : down + 1.0;
}
inline double digitWheelDrag (double start, double pixelsUp, bool ctrl, double minimum, double maximum) noexcept
{
    return std::clamp (roundHalfEven (start + pixelsUp / (ctrl ? digitWheelPixelsFine : digitWheelPixels)), minimum, maximum);
}

// FL's number wheel under the wheel in the Pattern layout (round 190tv): one step a notch, Shift two, Ctrl one; Alt jumps
// to the next stop in the wheel's direction — the minimum and `lastStop` (the box's last existing insert: FL's range
// ends there; without one, the maximum). Past the last stop Alt does nothing (FL: 16 stays 16).
inline double flDigitWheelValue (double value, double notches, double minimum, double maximum, std::optional<double> lastStop, bool shift,
                                 bool alt) noexcept
{
    if (notches == 0.0 || ! (maximum > minimum))
        return value;
    if (alt)
    {
        const auto top = std::clamp (lastStop.value_or (maximum), minimum, maximum);
        if (notches > 0.0)
            return value < top - 0.5 ? top : value;
        return value > top + 0.5 ? top : value > minimum + 0.5 ? minimum : value;
    }
    return std::clamp (value + notches * (shift ? 2.0 : 1.0), minimum, maximum);
}

// A wheel that scrolls a view keeps scrolling it (round 169c, issue #32: "the mixer faders react to the mouse wheel
// accidentally while scrolling"). LYNX's mixer scrolls its strips with the wheel over the parts that are no control
// (FL's mixer does not scroll there at all [SHOT] r169c f03–f05), so a spin that started on a strip's blank part and
// then passed over a fader, knob or the EQ moved that control. The scroll goes on while the wheel keeps turning (events
// less than `holdMs` apart); a wheel over a control after a pause changes it, as in FL.
struct WheelScrollLatch
{
    static constexpr double holdMs = 400.0;
    double lastScrollMs = -1.0e12;
    void scrolled (double nowMs) noexcept { lastScrollMs = nowMs; }
    bool scrolling (double nowMs) const noexcept { return nowMs >= lastScrollMs && nowMs - lastScrollMs < holdMs; }
};

// Round 190vy (issue #437, "scrolling the Theme page changes the Adjustments knobs under the pointer"): a wheel gesture
// belongs to what it started on, as in macOS and browsers. A gesture begins with the first wheel event after `gapMs`
// without any (a trackpad's inertia events arrive well inside that); `begins` says whether this event starts one.
struct WheelGestureLatch
{
    static constexpr double gapMs = 300.0;
    double lastEventMs = -1.0e12;
    bool begins (double nowMs) noexcept
    {
        const bool starts = ! (nowMs >= lastEventMs && nowMs - lastEventMs < gapMs);
        lastEventMs = nowMs;
        return starts;
    }
};

inline double snapToInterval (double value, double minimum, double interval) noexcept
{
    return interval > 0.0 ? minimum + std::round ((value - minimum) / interval) * interval : value;
}

// --- tempo -------------------------------------------------------------------------------------

inline double clampTempo (double bpm) noexcept
{
    return std::clamp (bpm, minTempo, maxTempo);
}

// The tempo display is dragged by its digits: on the whole number one BPM per `pixelsPerStep` pixels,
// on the decimals 0.01 BPM per pixel (Ctrl: ten times finer on either).
inline double tempoDrag (double startBpm, double pixelsUp, bool onDecimals, bool fine) noexcept
{
    constexpr double pixelsPerStep = 4.0;
    double delta = onDecimals ? pixelsUp * 0.01 : std::trunc (pixelsUp / pixelsPerStep);

    if (fine)
        delta = onDecimals ? pixelsUp * 0.001 : pixelsUp / pixelsPerStep * 0.1;

    auto bpm = startBpm + delta;
    bpm = onDecimals || fine ? std::round (bpm * 1000.0) / 1000.0 : std::round (bpm * 100.0) / 100.0;
    return clampTempo (bpm);
}

inline double halfTempo (double bpm) noexcept { return clampTempo (bpm / 2.0); }
inline double doubleTempo (double bpm) noexcept { return clampTempo (bpm * 2.0); }

// Tap tempo: the tempo follows the average interval of the recent taps. A pause longer than
// `resetMs` starts over. A tempo is available from the second tap on.
class TapTempo
{
public:
    static constexpr double resetMs = 2000.0;
    static constexpr std::size_t maxTaps = 8;

    // `timeMs`: a monotonic clock. Returns the tempo once there are at least two taps.
    std::optional<double> tap (double timeMs)
    {
        if (! taps.empty() && (timeMs - taps.back() > resetMs || timeMs <= taps.back()))
            taps.clear();

        taps.push_back (timeMs);

        if (taps.size() > maxTaps)
            taps.erase (taps.begin());

        if (taps.size() < 2)
            return std::nullopt;

        const auto interval = (taps.back() - taps.front()) / (double) (taps.size() - 1);
        return clampTempo (std::round (60000.0 / interval * 100.0) / 100.0);
    }

    int count() const noexcept { return (int) taps.size(); }
    void reset() { taps.clear(); }

    // What the tempo tapper shows: waiting for the second tap, tapping (the tempo still moves), or stable (at least
    // four taps whose intervals all stay within 4% of their mean).
    enum class State
    {
        waiting,
        tapping,
        stable
    };

    State state() const noexcept
    {
        if (taps.size() < 2)
            return State::waiting;
        if (taps.size() < 4)
            return State::tapping;

        const auto mean = (taps.back() - taps.front()) / (double) (taps.size() - 1);
        for (std::size_t i = 1; i < taps.size(); ++i)
            if (std::abs ((taps[i] - taps[i - 1]) - mean) > 0.04 * mean)
                return State::tapping;
        return State::stable;
    }

    // The time of the last tap (ms), or a negative value before the first.
    double lastTap() const noexcept { return taps.empty() ? -1.0 : taps.back(); }

private:
    std::vector<double> taps;
};

// The tempo tapper's "Sync": a tap during playback puts the playhead on the nearest beat (ticks, core PPQ).
inline double nearestBeatTicks (double ticks) noexcept
{
    return std::max (0.0, std::round (ticks / (double) ppq) * (double) ppq);
}

// The tempo tapper's nudge buttons: while one is held the tempo runs `percent` faster or slower to drift the beat.
inline double nudgedTempo (double bpm, bool faster, double percent = 4.0) noexcept
{
    return clampTempo (bpm * (1.0 + (faster ? percent : -percent) / 100.0));
}

// --- utility volumes (metronome, Browser preview) ----------------------------------------------

// A utility volume knob: 0..125%, 100% = the default level. The gain follows the square of the knob (−6 dB at
// about 71%, −12 dB at 50%), so the knob's travel feels even to the ear.
constexpr double maxUtilityVolume = 1.25;

inline float utilityGain (double volume) noexcept
{
    if (! std::isfinite (volume))
        return 1.0f;
    const auto v = std::clamp (volume, 0.0, maxUtilityVolume);
    return (float) (v * v);
}

inline float metronomeGain (double volume) noexcept { return utilityGain (volume); }
inline float previewGain (double volume) noexcept { return utilityGain (volume); }

inline double clampUtilityVolume (double volume) noexcept
{
    return std::isfinite (volume) ? std::clamp (volume, 0.0, maxUtilityVolume) : 1.0;
}
} // namespace lynx::controls
