#pragma once

#include <algorithm>
#include <cmath>

// A note's fine pitch (Note::finePitch, cents) and FL Studio's byte for it (round 191z, issue #540).
// FL keeps a note's fine pitch in one byte (the .flp note record's byte 16, the piano roll score files, the arpeggiator's
// levels, the piano roll scripts' pitchofs + 120): 120 = none, each step 10 cents, 0…240 = −1200…+1200 cents (FL 2026's
// offline render of notes with the bytes 108, 132, 150, 90, 240 and 0: −120, +120, +300, −300, +1200, −1200 cents).
// LYNX read the byte as one cent per step before (a tenth of FL's pitch) and kept ±120 cents.
namespace lynx::finepitch
{
inline constexpr float maxCents = 1200.0f; // FL's range: ±1200 cents (an octave)
inline constexpr float centsPerFlStep = 10.0f;

inline float clampCents (float cents) noexcept { return std::isfinite (cents) ? std::clamp (cents, -maxCents, maxCents) : 0.0f; }

// FL's byte (0…240, 120 = none) -> cents
inline float ofFlByte (int byte) noexcept { return (float) (std::clamp (byte, 0, 240) - 120) * centsPerFlStep; }

// cents -> FL's byte (to the nearest 10 cents, halves away from zero)
inline int flByteOf (double cents) noexcept
{
    if (! std::isfinite (cents))
        return 120;
    return (int) std::clamp (std::lround (120.0 + cents / (double) centsPerFlStep), 0L, 240L);
}

// the piano roll's fine pitch lane (0…1) over FL's range
inline float laneOf (float cents) noexcept { return (clampCents (cents) + maxCents) / (2.0f * maxCents); }
inline float centsOfLane (float v) noexcept { return std::clamp (v, 0.0f, 1.0f) * (2.0f * maxCents) - maxCents; }
} // namespace lynx::finepitch
