#pragma once

#include <cstdint>

namespace lynx
{
// A plug-in state's setting above the low end of its range (round 192d). A setting is any 32-bit word in a damaged state, and
// `raw - lo` in int then goes past int's ends; in 64 bits it can't. The same number for every state that did not overflow, and
// the same float or double after the conversion (both round an exact integer).
constexpr std::int64_t aboveLow (std::int32_t raw, std::int32_t lo) noexcept { return (std::int64_t) raw - lo; }
} // namespace lynx
