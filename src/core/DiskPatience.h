#pragma once

// Round 192b: when a disk that is asked on another thread counts as silent (ui/DiskQuestion.h).

#include <algorithm>
#include <cstdint>

namespace lynx::diskpatience
{
// Times in milliseconds. `since`: when the question was put; `lastAnswer`: when the disk answered something last (0: nothing yet), stamped by the other thread.
// Nothing at all for `patience`, or nothing more for three times that. A stamp that is ahead of `now` is no silence: the difference is signed.
constexpr bool silent (std::int64_t now, std::int64_t since, std::int64_t lastAnswer, std::int64_t patience) noexcept
{
    return now - std::max (since, lastAnswer) >= (lastAnswer != 0 ? 3 * patience : patience);
}
} // namespace lynx::diskpatience
