#pragma once

#include <cstdint>
#include <limits>

namespace lynx
{
// A plug-in state's setting above the low end of its range (round 192d). A setting is any 32-bit word in a damaged state, and
// `raw - lo` in int then goes past int's ends; in 64 bits it can't. The same number for every state that did not overflow, and
// the same float or double after the conversion (both round an exact integer).
constexpr std::int64_t aboveLow (std::int32_t raw, std::int32_t lo) noexcept { return (std::int64_t) raw - lo; }

// A pad's cut group in a state (-1 = none, 0 = the first) as LYNX counts them (0 = none, 1 = the first); int's last value stays.
constexpr std::int32_t groupAfter (std::int32_t stored) noexcept
{
    return stored < 0 ? 0 : stored == std::numeric_limits<std::int32_t>::max() ? stored : stored + 1;
}

// A stored float as the whole number before it. One that an int can't hold (a damaged state: 1e29, a NaN) was undefined; now it
// is int's lowest number, as x86 gave it (JUCE fix 690 does the same for a project's numbers).
constexpr std::int32_t wholeOf (float stored) noexcept
{
    return stored >= -2147483648.0f && stored < 2147483648.0f ? (std::int32_t) stored : std::numeric_limits<std::int32_t>::min();
}
} // namespace lynx
