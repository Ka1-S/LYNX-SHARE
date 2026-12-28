#pragma once

// Round 192a: when the sound of a live block is needed. A plugin in a separate process that is late is waited for until then
// and is silent for the block (engine/PluginSandbox.cpp). The time belongs to the block, not to each plugin: several late
// ones share it, and a block cut in pieces (the automation's grid, a loop's wrap) has all of it.
//
// The device callback has a block and a half, 5 ms at least, from its start (round 190wx). The render-ahead thread has what
// waits in its ring, less one block, which the device may be about to take. A real-time export has 500 ms: its file must have
// no gap.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace lynx::livedeadline
{
inline constexpr double leastMs = 5.0, mostMs = 500.0;

// a real-time export runs (message thread writes)
inline std::atomic<bool>& patient() noexcept
{
    static std::atomic<bool> on { false };
    return on;
}

inline std::int64_t nowNs() noexcept
{
    return std::chrono::duration_cast<std::chrono::nanoseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline std::int64_t after (std::int64_t fromNs, double ms) noexcept { return fromNs + (std::int64_t) (ms * 1.0e6); }

// from a callback's start, for a device block of `blockMs`
inline double callbackMs (double blockMs) noexcept
{
    return patient().load (std::memory_order_relaxed) ? mostMs : std::clamp (1.5 * blockMs, leastMs, mostMs);
}
// from now, on the render-ahead thread, with `readyMs` of sound in its ring
inline double aheadMs (double readyMs, double blockMs) noexcept { return std::max (callbackMs (blockMs), readyMs - blockMs); }

// how long one plugin may be waited for now, in whole ms. `dueNs` 0: nobody said (a block on its own): as a callback of that
// length. Past the time a plugin still gets 1 ms: one that is well has answered by then
inline int waitMs (std::int64_t dueNs, std::int64_t now, double blockMs) noexcept
{
    const auto ms = dueNs == 0 ? std::ceil (callbackMs (blockMs)) : std::floor ((double) (dueNs - now) * 1.0e-6);
    return (int) std::clamp (ms, 1.0, mostMs);
}
} // namespace lynx::livedeadline
