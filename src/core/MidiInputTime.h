#pragma once

// Round 190zn (190zm finding 4): the time a MIDI input message counts from when it is recorded.
//
// JUCE stamps a message with the time its driver gave it. CoreMIDI's and ALSA's stamps are exact; Windows' WinMM gives
// whole milliseconds (juce_Midi_windows.cpp: the MIM_DATA time, a 1 ms counter added to the port's start time), and
// 190zm measured them 0.45-1.2 ms before the message was even sent: recorded notes jittered by up to 1.3 ms (p99)
// through a port that delivers them within 0.34 ms. When the callback runs within 2 ms of such a stamp, the callback's
// own clock is the better time (it is late by the port's delivery only); a callback held up longer keeps the stamp.
// A stamp from another clock (0, or more than a second away) is replaced by now, as before (round 170d).
//
// No JUCE.

#include <cmath>

namespace lynx::midiin
{
// `stampedMs` = the message's stamp, `nowMs` = the callback's clock (both JUCE's getMillisecondCounterHiRes);
// `coarseStamps` = the platform's stamps are whole milliseconds (Windows)
inline double eventTimeMs (double stampedMs, double nowMs, bool coarseStamps) noexcept
{
    if (! (std::abs (stampedMs - nowMs) < 1000.0))
        return nowMs;
    if (coarseStamps && nowMs - stampedMs < 2.0)
        return nowMs;
    return stampedMs;
}

// The live clock's time for each audio callback (round 190zn, F4 measured: with the stamps fixed, recorded notes still
// jittered by ~1 ms p99 on Windows): a callback starts when the OS wakes its thread, up to a millisecond or more after
// its block was due, but the blocks themselves are due at the device's steady pace. This follows that pace: each
// callback is expected one block after the last (`advance`), and only a small part of how far it lands from that moves
// the clock — 1 % of a late wake-up, 30 % of an early one (wake-ups are late, never early, so the clock settles near
// the earliest of them) — so it keeps the device's pace and drift but not the wake-up jitter (a 0..1.5 ms jitter becomes
// about 0.14 ms p99; after a stall it is back on the pace within a few blocks). A callback far off the pace (a dropout, a restart, a driver that waits) starts the clock again from
// it.
struct SteadyClock
{
    // the time of the callback that starts now (`nowMs`)
    double at (double nowMs) noexcept
    {
        if (lastMs < 0.0 || stepMs <= 0.0)
            return lastMs = nowMs;
        const auto expected = lastMs + stepMs;
        const auto off = nowMs - expected;
        if (off > 2.0 * stepMs + 5.0 || off < -(stepMs + 1.0))
            return lastMs = nowMs;
        return lastMs = expected + (off > 0.0 ? 0.01 : 0.3) * off;
    }
    // the block that callback processed lasts this long: the next one is due after it
    void advance (double blockMs) noexcept { stepMs = blockMs; }
    void reset() noexcept
    {
        lastMs = -1.0;
        stepMs = 0.0;
    }

private:
    double lastMs = -1.0, stepMs = 0.0;
};

// Whether this platform's MIDI input stamps are whole milliseconds
constexpr bool coarseStamps() noexcept
{
#if defined(_WIN32)
    return true;
#else
    return false;
#endif
}
} // namespace lynx::midiin
