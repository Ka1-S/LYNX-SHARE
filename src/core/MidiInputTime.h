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

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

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
        const auto wokeBefore = std::exchange (wokeMs, nowMs);
        ++blocks;
        if (lastMs < 0.0 || stepMs <= 0.0)
            return restart (nowMs);
        const auto expected = lastMs + stepMs;
        const auto off = nowMs - expected;
        // Round 190zq-B (F4 under load). 190zn restarted the clock from a callback far behind the pace, then took up to
        // 15 blocks to come back near the earliest wake-ups (30 % of an early one per block): notes in those blocks landed
        // early by up to the stall's length. Now:
        // - a callback far behind keeps the pace for itself, and the next callback tells what it was: one right after it
        //   (less than half a block later) is the device catching up its blocks, or handing over several at once
        //   (WASAPI's 10 ms periods) — the pace was right; one a block later is a device that went on without the
        //   stalled blocks (a dropout): the clock starts again from the earlier of the two and follows early wake-ups in
        //   full for a few blocks (its first callback may have woken late). With blocks of 4 ms or more, a callback
        //   whole blocks behind (within a quarter block or 1.5 ms) most likely follows dropped blocks: it starts the
        //   clock again at once, and a callback right behind it still takes the old pace back;
        // - a callback queued right behind the last one moves the clock by nothing when late (it is late by the queue);
        // - a pace that moved by less than a restart (a dropout of a block or two; 1 % a block took hundreds of blocks):
        //   callbacks all well behind the clock (1 ms + half a block) for 40 ms (at least three; longer than a catch-up
        //   or a 10 ms period's hand-over takes) move it up to the earliest of them.
        const auto spaced = nowMs - wokeBefore >= 0.5 * stepMs;
        const auto holding = std::exchange (held, false);
        if (off < -(stepMs + 1.0))
        {
            heldPace = -1.0;
            return restart (nowMs);
        }
        if (off > 2.0 * stepMs + 5.0 && spaced)
        {
            if (holding)
                return restart (std::min (nowMs, wokeBefore + stepMs));
            if (stepMs >= 4.0 && std::fmod (off, stepMs) < std::min (1.5, 0.25 * stepMs))
            {
                // (whole blocks behind: most likely dropped — from here, unless the next callback comes right behind)
                restart (nowMs);
                heldPace = expected;
                return lastMs;
            }
            held = true;
            return lastMs = expected;
        }
        if (heldPace >= 0.0)
        {
            const auto pace = std::exchange (heldPace, -1.0) + stepMs;
            if (! spaced && nowMs >= pace - 1.0)
            {
                reacquire = 0;
                return lastMs = pace;
            }
        }
        if (off <= 1.0 + 0.5 * stepMs)
            behind = 0; // (a callback near the clock: it is not behind)
        else
        {
            if (behind++ == 0)
            {
                behindSince = behindAt = nowMs;
                behindBlock = blocks;
            }
            behindAt = std::min (behindAt + stepMs * (double) (blocks - behindBlock), nowMs);
            behindBlock = blocks;
            if (behind >= 3 && nowMs - behindSince >= 40.0)
                return restart (behindAt);
        }
        if (reacquire > 0)
        {
            --reacquire;
            if (off < 0.0)
                return lastMs = nowMs;
        }
        if (off > 0.0 && ! spaced)
            return lastMs = expected;
        return lastMs = expected + (off > 0.0 ? 0.01 : 0.3) * off;
    }
    // the block that callback processed lasts this long: the next one is due after it
    void advance (double blockMs) noexcept { stepMs = blockMs; }
    void reset() noexcept
    {
        lastMs = wokeMs = heldPace = -1.0;
        stepMs = 0.0;
        held = false;
        reacquire = behind = 0;
    }

private:
    double restart (double atMs) noexcept
    {
        reacquire = 8;
        behind = 0;
        held = false;
        return lastMs = atMs;
    }

    double lastMs = -1.0, stepMs = 0.0;
    double wokeMs = -1.0;              // the last callback's own wake-up time
    bool held = false;                 // the last callback was far behind and kept the pace (the next one decides)
    double heldPace = -1.0;            // the last callback was whole blocks behind and restarted: the old pace's time
    int reacquire = 0;                 // blocks left that follow early wake-ups in full (after a restart)
    int behind = 0;                    // callbacks well behind the clock since the last one near it
    double behindSince = 0.0, behindAt = 0.0; // the first one's time; the earliest of them (at block `behindBlock`)
    unsigned long long blocks = 0, behindBlock = 0;
};

// Round 190zq-B (F4: 190zn's two remaining 2.1 ms cases): Windows' whole-millisecond stamps are early by a constant
// that each port open draws anew (JUCE adds WinMM's 1 ms count to the time the port started; 190zn measured the
// median stamp 0.3-1.3 ms before the send, the earliest 1.8 ms), so a callback on time sees its stamp up to ~2.4 ms
// behind it, and the fixed 2 ms of `eventTimeMs` kept the early stamp for the notes of a port that drew a large constant
// (both bad cases: earliest stamp -1.78 / -1.83 ms, no late device block) — notes ~2.1 ms early. This learns each port's
// own distance: the earliest callback-minus-stamp lately (it follows a lower one at once, a higher one by 1 % a
// message). A callback within 2 ms of that (the 1 ms step and the callback's jitter) is on time and takes its own clock;
// a later one was held up and takes its stamp moved by that distance (plus half the 1 ms step), never later than now.
struct CoarseStampPort
{
    double timeMs (double stampedMs, double nowMs) noexcept
    {
        if (! (std::abs (stampedMs - nowMs) < 1000.0))
            return nowMs;
        const auto d = nowMs - stampedMs;
        if (! known)
        {
            base = std::min (d, 2.0); // (a first message held up does not widen the window)
            known = true;
        }
        else if (d < base)
            base = d;
        else
            base += 0.01 * (d - base);
        if (d - base < 2.0)
            return nowMs;
        return std::min (nowMs, stampedMs + base + 0.5);
    }

private:
    double base = 0.0;
    bool known = false;
};

// A few ports' `CoarseStampPort`, by a key of the caller's (the device's name hashed); the least recently used one is
// taken for a new key. Not thread-safe: the caller locks.
struct CoarseStampPorts
{
    double timeMs (std::size_t key, double stampedMs, double nowMs) noexcept
    {
        ++uses;
        Entry* pick = nullptr;
        for (auto& e : entries)
            if (e.used && e.key == key)
            {
                pick = &e;
                break;
            }
        if (pick == nullptr)
        {
            pick = &entries[0];
            for (auto& e : entries)
                if (! e.used || e.lastUse < pick->lastUse)
                {
                    pick = &e;
                    if (! e.used)
                        break;
                }
            *pick = Entry {};
            pick->used = true;
            pick->key = key;
        }
        pick->lastUse = uses;
        return pick->port.timeMs (stampedMs, nowMs);
    }

private:
    struct Entry
    {
        std::size_t key = 0;
        bool used = false;
        unsigned long long lastUse = 0;
        CoarseStampPort port;
    };
    Entry entries[8];
    unsigned long long uses = 0;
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
