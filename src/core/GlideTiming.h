#pragma once

#include <algorithm>
#include <cmath>

namespace lynx::gesture
{
// Share of the remaining distance to cover after `elapsedMs`, so a glide takes the same time at any refresh rate
inline double glideFraction (double elapsedMs, double timeConstantMs = 55.0) noexcept
{
    return 1.0 - std::exp (-std::clamp (elapsedMs, 0.0, 50.0) / timeConstantMs);
}
} // namespace lynx::gesture
