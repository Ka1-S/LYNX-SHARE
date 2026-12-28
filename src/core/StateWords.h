#pragma once

#include <concepts>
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

// A stored float or double (a plug-in state, a number in a project's text) as the whole number before it. One that Whole can't
// hold (a damaged file: 1e29, a NaN) was undefined; now it is Whole's lowest number, as x86 gave it (JUCE fix 690 does the same).
template <typename Whole = std::int32_t, std::floating_point Float>
constexpr Whole wholeOf (Float stored) noexcept
{
    constexpr auto low = (Float) std::numeric_limits<Whole>::min(); // (-low is the first number past the end, exact in Float)
    return stored >= low && stored < -low ? (Whole) stored : std::numeric_limits<Whole>::min();
}

// A stored knob held in its range where it enters an instrument or an effect (a NaN is the lower end). The ranges are the
// plug-in's own or wider: no state of FL Studio's presets and demo songs has a value outside them, only a damaged one.
template <typename Number>
constexpr Number keptWithin (Number stored, Number low, Number high) noexcept
{
    return stored >= low ? (stored <= high ? stored : high) : low;
}

// A stored word plus a small number, staying at int's ends.
constexpr std::int32_t plusWithin (std::int32_t stored, std::int32_t more) noexcept
{
    const auto sum = (std::int64_t) stored + more;
    return sum < std::numeric_limits<std::int32_t>::min() ? std::numeric_limits<std::int32_t>::min()
         : sum > std::numeric_limits<std::int32_t>::max() ? std::numeric_limits<std::int32_t>::max()
                                                          : (std::int32_t) sum;
}
} // namespace lynx
