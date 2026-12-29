#pragma once

// Which display frames a capped animation runs on (round 174e2, ui/FrameTicker.h). A Pacer runs a frame once the
// next due time is reached (half a display frame early counts), then moves the due time on by one interval of the cap:
// 72 Hz on a 144 Hz display = every other frame, 60 Hz = every 2nd / 3rd frame. Every ticker with the same cap shares
// one Pacer and the same vertical blank's time stamp, so they run on the same frames (one window present per frame);
// a stamp seen again (another ticker on the same blank) gets the same answer. A cap at 0.9 of the refresh or above
// runs every frame. Time based, it is not thrown off by a second monitor's blanks or by missed frames.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>

namespace lynx::framepace
{
struct Pacer
{
    bool runs (double stampMs, double periodMs, double capHz)
    {
        if (capHz <= 0.0 || periodMs <= 0.0 || capHz * periodMs / 1000.0 >= 0.9)
            return true;
        if (stampMs == lastStampMs)
            return lastRan;
        lastStampMs = stampMs;
        const auto interval = 1000.0 / capHz;
        lastRan = stampMs + 0.5 * periodMs >= dueMs;
        if (lastRan) // (on cadence; after a stall it starts again from now instead of catching up)
            dueMs = std::max (dueMs + interval, stampMs + 0.5 * interval);
        return lastRan;
    }

    double lastStampMs = -1.0, dueMs = 0.0;
    bool lastRan = false;
};

// Settings › General › Animation rate (round 190ip; proposal 3 of round 190hc, Live's frame clock): a user cap runs on
// every n-th display frame, a whole divisor of the refresh, so its frames are evenly paced (a 60 Hz cap on a 144 Hz
// display was every 2nd or 3rd frame, 57.6-60 a second unevenly; now every 3rd, 48 evenly). `balancedCap`: the refresh
// halved until it is at most 100 Hz (Live's rule: 72 on 144 Hz, 60 on 120 / 240 Hz, 82.5 on 165 Hz, a 60 Hz display at
// its refresh).
constexpr double balancedCap = -1.0;

inline int evenDivisor (double refreshHz, double capHz)
{
    if (refreshHz <= 0.0 || capHz == 0.0)
        return 1;
    if (capHz < 0.0) // balanced
    {
        int n = 1;
        while (refreshHz / n > 100.0 * 1.02 && n < 64)
            n *= 2;
        return n;
    }
    // the smallest n whose refresh / n is at most the cap (2 % slack: a 59.94 Hz display with a 60 Hz cap runs at its refresh)
    int n = 1;
    while (refreshHz / n > capHz * 1.02 && n < 64)
        ++n;
    return n;
}

// Every n-th frame, counted from the frame it last ran on (half a frame of slack for the stamps' jitter); the same stamp
// again (another ticker on the same blank) gets the same answer; after a stall it runs at once, without a burst.
struct Divider
{
    bool runs (double stampMs, double periodMs, int n)
    {
        if (n <= 1 || periodMs <= 0.0)
            return true;
        if (stampMs == lastStampMs)
            return lastRan;
        lastStampMs = stampMs;
        lastRan = stampMs >= nextMs;
        if (lastRan)
            nextMs = stampMs + ((double) n - 0.5) * periodMs;
        return lastRan;
    }

    double lastStampMs = -1.0, nextMs = 0.0;
    bool lastRan = false;
};

// Round 192f (issue #575): the frame grid that ui/FrameTicker's vertical blanks run on: the display's frame period
// measured from the blanks, the Animation rate's dividers, the caps' pacers and the readouts' divider (FrameTicker.h).
// The tickers that share a grid run on the same frames, so their window presents once per frame. A stamp seen again
// (another ticker on the same blank) gets the same answer.
struct Grid
{
    double periodMs = 0.0;
    std::map<int, Divider> dividers; // (by n)
    std::map<int, Pacer> pacers;     // (by cap x 10)
    Divider readout;
};

// The grid of the vertical blanks of one clock (`clock`: ui/FrameTicker.h's key for the display a view is on). Round
// 192f (issue #575): one grid per display. A second display's blanks come with their own stamps (and maybe another
// refresh); fed into one grid, its dividers gave every frame to one display's views and none, or few, to the other's (the
// Channel rack on another display than the main window stood still or stuttered). With one display there is one grid,
// as before.
inline Grid& gridForClock (std::uintptr_t clock)
{
    static std::map<std::uintptr_t, Grid> grids; // (message thread; a handful of displays)
    return grids[clock];
}

// What a ticker's caps are on a frame (ui/FrameTicker.h): its own cap, Settings › General › Animation rate (0 = the
// refresh, -1 = Balanced, else Hz), the background cap when it holds on this frame, the readouts' cap (0 = not paced)
struct Caps
{
    double maxHz = 170.0;
    int rateLimit = 0;
    bool background = false;
    double backgroundHz = 30.0;
    double readoutCapHz = 36.0;
};

// The readouts' divisor at this frame period: the smallest n that brings the refresh to the readouts' cap, never below
// (and a multiple of) the Animation rate's own divisor, so a readout frame is always one the capped tickers run on
inline int readoutDivisor (double periodMs, const Caps& c)
{
    const auto refresh = 1000.0 / periodMs;
    const auto own = c.readoutCapHz > 0.0 ? evenDivisor (refresh, c.readoutCapHz) : 1;
    auto user = c.rateLimit != 0 ? evenDivisor (refresh, c.rateLimit < 0 ? balancedCap : (double) c.rateLimit) : 1;
    if (c.background)
        user = std::max (user, evenDivisor (refresh, c.backgroundHz));
    return user * ((own + user - 1) / user);
}

// A vertical blank for one ticker. measure(): the grid's frame period from this ticker's own last stamp; false when the
// stamp is the ticker's last one again (nothing to do). decide(): whether the ticker runs on this frame, and whether it
// is a readout frame (`paced`: the readouts are paced at all; when not, every step is a readout frame).
struct Frame
{
    bool runs = false, readoutDue = true, readoutPaced = false;
};

inline bool measure (Grid& g, double& lastFrameMs, double frameMs)
{
    if (const auto delta = frameMs - lastFrameMs; lastFrameMs > 0.0 && delta > 2.0 && delta < 50.0)
        g.periodMs = g.periodMs <= 0.0 ? delta : g.periodMs + 0.05 * (std::min (delta, g.periodMs * 1.5) - g.periodMs);
    if (frameMs == lastFrameMs)
        return false;
    lastFrameMs = frameMs;
    return true;
}

inline Frame decide (Grid& g, double frameMs, const Caps& c)
{
    const auto period = g.periodMs;
    if (period > 0.0)
    {
        auto n = c.rateLimit != 0 ? evenDivisor (1000.0 / period, c.rateLimit < 0 ? balancedCap : (double) c.rateLimit) : 1;
        if (c.background)
            n = std::max (n, evenDivisor (1000.0 / period, c.backgroundHz));
        // (2 % slack: the toolbar's own 72 Hz cap on a 144 Hz display is the same rate as Balanced, and must run on the
        // same frames, not on the other half)
        if (n > 1 && c.maxHz >= 0.98 * 1000.0 / period / n)
        {
            if (! g.dividers[n].runs (frameMs, period, n))
                return {};
        }
        else if (! g.pacers[(int) std::lround (c.maxHz * 10.0)].runs (frameMs, period, c.maxHz))
            return {};
    }
    Frame f;
    f.runs = true;
    if (period > 0.0 && c.readoutCapHz > 0.0)
        f.readoutDue = g.readout.runs (frameMs, period, readoutDivisor (period, c)), f.readoutPaced = true;
    return f;
}
} // namespace lynx::framepace
