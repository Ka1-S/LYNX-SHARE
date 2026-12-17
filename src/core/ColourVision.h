#pragma once

// Round 190zg-c (audits K-a11yVision c72a4f / 432f83): colour-vision checks of the theme's state colours. JUCE-free, so
// the core tests run them over every built-in theme.
//
// - simulate(): how a colour looks to someone with protanopia, deuteranopia or tritanopia (Machado, Oliveira & Fernandes
//   2009, severity 1.0, applied in linear sRGB).
// - deltaE2000(): the CIEDE2000 colour difference (CIE 1976 Lab, D65). Two state colours closer than mergedBelow read as
//   one colour (about the "clearly different at a glance" limit for small marks such as LEDs and steps).
// - statePairs(): the pairs of colours that tell two states of one control apart (mute LED on / off, a lit / empty step,
//   armed / selected, the meter zones...), each with its second cue (a shape, a text, a position) when it has one. A pair
//   with no second cue is colour-only information: it must stay apart under every simulation.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/ThemePalette.h"

namespace lynx::themes
{
// (the fixed state colours, themes::fixed, are in core/ThemePalette.h)

enum class Vision : int { normal = 0, protan, deutan, tritan };
inline constexpr std::array<Vision, 4> visions { Vision::normal, Vision::protan, Vision::deutan, Vision::tritan };
inline const char* visionName (Vision v) noexcept
{
    switch (v)
    {
        case Vision::protan: return "protan";
        case Vision::deutan: return "deutan";
        case Vision::tritan: return "tritan";
        case Vision::normal: break;
    }
    return "normal";
}

inline constexpr double mergedBelow = 10.0; // CIEDE2000

namespace vision
{
inline double toLinear (int c) noexcept
{
    const auto v = c / 255.0;
    return v <= 0.04045 ? v / 12.92 : std::pow ((v + 0.055) / 1.055, 2.4);
}
inline std::array<double, 3> linearRgb (std::uint32_t argb) noexcept
{
    return { toLinear ((int) ((argb >> 16) & 0xffu)), toLinear ((int) ((argb >> 8) & 0xffu)), toLinear ((int) (argb & 0xffu)) };
}
inline std::array<double, 3> simulateLinear (std::array<double, 3> c, Vision v) noexcept
{
    using M = std::array<std::array<double, 3>, 3>;
    static constexpr M protan { { { 0.152286, 1.052583, -0.204868 }, { 0.114503, 0.786281, 0.099216 }, { -0.003882, -0.048116, 1.051998 } } };
    static constexpr M deutan { { { 0.367322, 0.860646, -0.227968 }, { 0.280085, 0.672501, 0.047413 }, { -0.011820, 0.042940, 0.968881 } } };
    static constexpr M tritan { { { 1.255528, -0.076749, -0.178779 }, { -0.078411, 0.930809, 0.147602 }, { 0.004733, 0.691367, 0.303900 } } };
    if (v == Vision::normal)
        return c;
    const auto& m = v == Vision::protan ? protan : v == Vision::deutan ? deutan : tritan;
    std::array<double, 3> out {};
    for (int i = 0; i < 3; ++i)
    {
        double s = 0.0;
        for (int j = 0; j < 3; ++j)
            s += m[(std::size_t) i][(std::size_t) j] * c[(std::size_t) j];
        out[(std::size_t) i] = std::clamp (s, 0.0, 1.0);
    }
    return out;
}
inline std::array<double, 3> lab (std::array<double, 3> l) noexcept
{
    const auto x = (0.4124 * l[0] + 0.3576 * l[1] + 0.1805 * l[2]) / 0.95047;
    const auto y = 0.2126 * l[0] + 0.7152 * l[1] + 0.0722 * l[2];
    const auto z = (0.0193 * l[0] + 0.1192 * l[1] + 0.9505 * l[2]) / 1.08883;
    const auto f = [] (double t) { return t > 0.008856 ? std::cbrt (t) : 7.787 * t + 16.0 / 116.0; };
    return { 116.0 * f (y) - 16.0, 500.0 * (f (x) - f (y)), 200.0 * (f (y) - f (z)) };
}
} // namespace vision

// CIEDE2000 between two Lab colours
inline double deltaE2000 (std::array<double, 3> p, std::array<double, 3> q) noexcept
{
    constexpr double pi = 3.14159265358979323846;
    const auto rad = [] (double d) { return d * pi / 180.0; };
    const auto deg = [] (double r) { return r * 180.0 / pi; };
    const auto c1 = std::hypot (p[1], p[2]), c2 = std::hypot (q[1], q[2]);
    const auto cb = (c1 + c2) / 2.0;
    const auto cb7 = std::pow (cb, 7.0);
    const auto g = 0.5 * (1.0 - std::sqrt (cb7 / (cb7 + std::pow (25.0, 7.0))));
    const auto a1 = (1.0 + g) * p[1], a2 = (1.0 + g) * q[1];
    const auto c1p = std::hypot (a1, p[2]), c2p = std::hypot (a2, q[2]);
    auto h1 = std::fmod (deg (std::atan2 (p[2], a1)) + 360.0, 360.0), h2 = std::fmod (deg (std::atan2 (q[2], a2)) + 360.0, 360.0);
    const auto dl = q[0] - p[0], dc = c2p - c1p;
    double dh = 0.0;
    if (c1p * c2p != 0.0)
        dh = std::abs (h2 - h1) <= 180.0 ? h2 - h1 : (h2 > h1 ? h2 - h1 - 360.0 : h2 - h1 + 360.0);
    const auto dH = 2.0 * std::sqrt (c1p * c2p) * std::sin (rad (dh / 2.0));
    const auto lb = (p[0] + q[0]) / 2.0, cbp = (c1p + c2p) / 2.0;
    double hb = h1 + h2;
    if (c1p * c2p != 0.0)
        hb = std::abs (h1 - h2) <= 180.0 ? (h1 + h2) / 2.0 : (h1 + h2 < 360.0 ? (h1 + h2 + 360.0) / 2.0 : (h1 + h2 - 360.0) / 2.0);
    const auto t = 1.0 - 0.17 * std::cos (rad (hb - 30.0)) + 0.24 * std::cos (rad (2.0 * hb)) + 0.32 * std::cos (rad (3.0 * hb + 6.0))
                   - 0.20 * std::cos (rad (4.0 * hb - 63.0));
    const auto dth = 30.0 * std::exp (-std::pow ((hb - 275.0) / 25.0, 2.0));
    const auto cbp7 = std::pow (cbp, 7.0);
    const auto rc = 2.0 * std::sqrt (cbp7 / (cbp7 + std::pow (25.0, 7.0)));
    const auto sl = 1.0 + 0.015 * (lb - 50.0) * (lb - 50.0) / std::sqrt (20.0 + (lb - 50.0) * (lb - 50.0));
    const auto sc = 1.0 + 0.045 * cbp, sh = 1.0 + 0.015 * cbp * t;
    const auto rt = -std::sin (rad (2.0 * dth)) * rc;
    return std::sqrt ((dl / sl) * (dl / sl) + (dc / sc) * (dc / sc) + (dH / sh) * (dH / sh) + rt * (dc / sc) * (dH / sh));
}

// The difference of two opaque colours as seen with `v`
inline double visionDifference (std::uint32_t a, std::uint32_t b, Vision v) noexcept
{
    return deltaE2000 (vision::lab (vision::simulateLinear (vision::linearRgb (a), v)), vision::lab (vision::simulateLinear (vision::linearRgb (b), v)));
}

// a source-over blend of `top` (its own alpha) on an opaque `under`
inline std::uint32_t over (std::uint32_t top, std::uint32_t under) noexcept
{
    const auto a = ((top >> 24) & 0xffu) / 255.0;
    std::uint32_t out = 0xff000000u;
    for (int shift = 0; shift <= 16; shift += 8)
    {
        const auto t = (double) ((top >> shift) & 0xffu), u = (double) ((under >> shift) & 0xffu);
        out |= (std::uint32_t) std::lround (t * a + u * (1.0 - a)) << shift;
    }
    return out;
}

struct StatePair
{
    const char* name;      // "mute LED: on / off"
    std::uint32_t a, b;    // the two states' colours (opaque, as drawn on their surface)
    const char* secondCue; // what else tells them apart (nullptr: colour only)
};

// The state pairs of the Pattern layout's controls, in the palette's colours (and the fixed ones above)
inline std::vector<StatePair> statePairs (const Palette& p)
{
    return {
        { "mute LED: on / off", fixed::ledOn, p.ledOff, nullptr },
        { "step: lit / empty", p.accent, p.stepOff, nullptr },
        { "step: lit / empty (other beat)", p.accent, p.stepOffAlt, nullptr },
        { "step: lit / Piano roll note only", p.accent, p.stepNote, nullptr },
        { "step: Piano roll note only / empty (other beat)", p.stepNote, p.stepOffAlt, nullptr },
        { "track: armed / selected", fixed::record, p.accent, "the record button's circle; selection is an outline" },
        { "mixer: unmuted LED / armed", fixed::ledOn, fixed::record, "the LED's place vs the record button's circle" },
        { "meter: safe / hot zone", fixed::meterLow, fixed::meterMid, "the zone's height in the meter" },
        { "meter: hot zone / clip", fixed::meterMid, fixed::meterClip, "the clip lamp above the meter" },
        { "meter: safe zone / clip", fixed::meterLow, fixed::meterClip, "the clip lamp above the meter" },
        { "note: muted / soft", p.noteMuted, p.noteSoft, nullptr },
    };
}

// Round 190zp-a (audit K-a11yVision 432f83, "colour-only information not yet counted"): the colour pairs beyond the
// controls' states above that tell two things apart in LYNX's views, each with what else tells them apart. A pair with
// no second cue is colour-only and must stay >= mergedBelow apart under every simulation (tests/Look190zpATests.inc).
inline std::vector<StatePair> otherPairs (const Palette& p)
{
    return {
        { "notice: done / problem stripe", fixed::ledOn, fixed::warning, "the notice's own sentence says what happened" },
        { "notice: problem / info stripe", fixed::warning, p.accent, "the notice's own sentence says what happened" },
        { "Playlist: automation clip / pattern clip", fixed::automation, p.accent, "an automation clip draws its curve, a pattern its notes" },
        { "Playlist: playhead / marker", p.accent, fixed::warning, "the playhead is a full-height line with its head, a marker a flag with its name" },
        { "value: pan or link (info) / level (accent)", fixed::info, p.accent, "the knob's caption and its arc's start (centre vs left)" },
        { "Piano roll: loud / soft note (velocity)", p.noteHard, p.noteSoft, nullptr }, // (FL's own velocity shading; the velocity lane shows it too, but not in the note)
        { "Piano roll: muted note / note", p.noteMuted, p.accent, nullptr },
    };
}

// the pairs closer than mergedBelow under `v`
inline std::vector<StatePair> mergedPairs (const Palette& p, Vision v)
{
    std::vector<StatePair> out;
    for (const auto& pair : statePairs (p))
        if (visionDifference (pair.a, pair.b, v) < mergedBelow)
            out.push_back (pair);
    return out;
}
} // namespace lynx::themes
