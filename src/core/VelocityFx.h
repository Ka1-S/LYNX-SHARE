#pragma once

// Round 191k-7 (B-LiveMidiVelocity): Live's Velocity MIDI effect as a channel note-effect slot (Song.h VelocityFx).
//
// Live's law for a note's velocity v (1 … 127), in its order (Live 12's device: its controls, their ranges and modes as the
// .als stores them [DATA]; the straight-line part is the law the .als import wrote into the notes since round 190cf,
// measured against Live's render of a Velocity set within 0.08 dB, round 190ug s8):
//   - the input window: Lowest … Lowest + Range (at most 127);
//   - Mode Gate: a note outside the window is not played; Fixed: every note plays at Out Hi; Clip: the velocity is
//     clipped into the window;
//   - x = where it sits in the window (0 … 1; 1 for an empty window), y = the curve of x, the output Out Low + y ·
//     (Out Hi − Out Low) (Out Low above Out Hi turns the line over);
//   - Random: ± up to Random velocity steps added [model: uniform], then 1 … 127.
// The curve: Drive bends it (Live: "pushes the values to the extremes"), Compand turns it into an S (above 0, expand)
// or its inverse (below 0, compress) around the window's middle — LYNX's own shape for both [model: Live's own curve is
// not measured; Live's trial has expired]: y = x^(2^(−2 Drive)), then u = 2y − 1, y = (1 + sign u · |u|^(2^(−2 Compand))) / 2.
// Drive and Compand 0 give the straight line bit for bit as the .als import wrote it into the notes.
// Operation: Velocity (the note-on), Release velocity (the note-off's), or Both. Random draws come from the channel's
// own stream, restarted when playback starts, so a render plays the same notes each time.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/Song.h"

namespace lynx::velfx
{
inline bool active (const VelocityFx& fx) noexcept { return fx.on && fx.enabled; }

inline double curve (const VelocityFx& fx, double x) noexcept
{
    if (fx.drive != 0.0f)
        x = std::pow (std::clamp (x, 0.0, 1.0), std::pow (2.0, -2.0 * (double) fx.drive));
    if (fx.compand != 0.0f)
    {
        const double u = 2.0 * x - 1.0;
        const double m = std::pow (std::abs (u), std::pow (2.0, -2.0 * (double) fx.compand));
        x = 0.5 * (1.0 + (u < 0.0 ? -m : m));
    }
    return x;
}

// the next draw of a channel's stream: −1 … 1 (xorshift32; the state is never 0)
inline double nextRandom (std::uint32_t& state) noexcept
{
    auto x = state != 0 ? state : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return (double) (x >> 8) / (double) (1u << 23) - 1.0;
}

inline std::uint32_t seedFor (std::uint32_t songSeed, int channel) noexcept
{
    auto h = songSeed * 0x9e3779b1u ^ ((std::uint32_t) channel + 1u) * 0x85ebca6bu;
    h ^= h >> 15;
    return h != 0 ? h : 1u;
}

// One velocity (0 … 1) through the law; false = Gate drops the note. `release`: a note-off's release velocity (no Gate)
inline bool map (const VelocityFx& fx, float& velocity, std::uint32_t& rng, bool release = false) noexcept
{
    const auto in = std::clamp ((double) velocity * 127.0, 1.0, 127.0);
    const auto lo = (double) fx.lowest, hi = (double) std::min (127, fx.lowest + fx.range);
    if (! release && fx.mode == 1 && (in < lo - 0.5 || in > hi + 0.5))
        return false;
    double out;
    if (fx.mode == 2 && fx.random <= 0.0f)
    {
        velocity = (float) fx.outHi / 127.0f; // (Fixed: as the import wrote it into the notes)
        return true;
    }
    if (fx.mode == 2)
        out = (double) fx.outHi;
    else
    {
        const auto x = hi > lo ? (std::clamp (in, lo, hi) - lo) / (hi - lo) : 1.0;
        out = fx.outLow + curve (fx, x) * (fx.outHi - fx.outLow);
    }
    if (fx.random > 0.0f)
        out += nextRandom (rng) * (double) fx.random;
    velocity = (float) std::clamp (out / 127.0, 1.0 / 127.0, 1.0);
    return true;
}

inline bool mapsNoteOn (const VelocityFx& fx) noexcept { return fx.operation != 1; }
inline bool mapsRelease (const VelocityFx& fx) noexcept { return fx.operation != 0; }
} // namespace lynx::velfx
