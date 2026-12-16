// --- Round 190zq-B: F4 recorded-note timing under load — the live clock after a stall, each port's own stamp distance ---

#include "core/MidiInputTime.h"

#include <random>

namespace rec190zqB
{
// A device of `step` ms blocks whose callbacks wake `late` after they are due and take `proc` ms; notes arrive every
// `noteEvery` ms. A note's recorded time error is the clock's error of the callback current when it arrives (the time
// is the clock's + how long after it the note came: AudioEngine::recordTickFor). `dueOf (k)` gives block k's due time,
// `wakeOf (k, due, previousEnd)` when its callback starts.
struct Sim
{
    std::vector<double> due, woke, clock;
    template <typename Due, typename Wake>
    void run (int blocks, double step, Due&& dueOf, Wake&& wakeOf, double proc = 0.2)
    {
        lynx::midiin::SteadyClock c;
        double end = -1.0e9;
        for (int k = 0; k < blocks; ++k)
        {
            const auto d = dueOf (k);
            const auto w = std::max (wakeOf (k, d), end);
            due.push_back (d);
            woke.push_back (w);
            clock.push_back (c.at (w));
            c.advance (step);
            end = w + proc;
        }
    }
    // the errors of notes every `every` ms in [from, to)
    std::vector<double> notes (double from, double to, double every) const
    {
        std::vector<double> err;
        std::size_t k = 0;
        for (auto x = from; x < to; x += every)
        {
            while (k + 1 < woke.size() && woke[k + 1] <= x)
                ++k;
            if (woke[k] <= x)
                err.push_back (clock[k] - due[k]);
        }
        return err;
    }
};

double median (std::vector<double> v)
{
    std::sort (v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}
double worstAbout (const std::vector<double>& v, double m)
{
    double w = 0.0;
    for (const auto x : v)
        w = std::max (w, std::abs (x - m));
    return w;
}
} // namespace rec190zqB

TEST (rec190zqB_steady_clock_after_a_stall_that_catches_up)
{
    // a loaded PC (wake-ups 0..1.5 ms late) at 64 / 256 / 1024 samples (48 kHz); the audio thread stalls for 9, 20, 50 or
    // 120 ms, then the device's callbacks come one right after another until they are back on time (LYNX's own loop
    // device does this, so does a driver that queues its blocks). 190zn's clock restarted from the stalled callback and
    // took ~15 blocks to come back: notes there landed early by up to the stall (190zn: "2 notes 2.3 ms early").
    for (const int samples : { 64, 256, 1024 })
        for (const double stall : { 9.0, 20.0, 50.0, 120.0 })
        {
            const auto step = 1000.0 * samples / 48000.0;
            std::mt19937 rng ((unsigned) (samples * 1000 + (int) stall));
            std::uniform_real_distribution<double> late (0.0, 1.5);
            const int at = 600;
            rec190zqB::Sim s;
            s.run (1400, step, [&] (int k) { return 1000.0 + k * step; },
                   [&] (int k, double due) { return due + late (rng) + (k == at ? stall : 0.0); });
            const auto base = s.notes (s.woke[200], s.woke[at] - 1.0, 0.37);
            const auto m = rec190zqB::median (base);
            // every note after the callback that follows the stall, through the catch-up and after it: within 0.34 ms
            const auto after = s.notes (s.woke[at + 1], s.woke[1399], 0.37);
            CHECK (rec190zqB::worstAbout (base, m) < 0.34);
            CHECK (rec190zqB::worstAbout (after, m) < 0.34);
            // a stall long enough to restart the clock: the stalled callback itself counts only until the next one starts
            // (its processing time); a shorter one never moved it far
            if (stall > 2.0 * step + 5.0)
                CHECK (s.woke[at + 1] - s.woke[at] < 0.25);
            else
                CHECK (std::abs (s.clock[(std::size_t) at] - s.due[(std::size_t) at] - m) < 0.34);
        }
}

TEST (rec190zqB_steady_clock_after_a_dropout)
{
    // a device that went on without the stalled blocks (1..3 blocks dropped + 7 ms, 256 samples): its pace starts again
    // from there. The restart's own callback may wake late (0.2 ms, or 70 % of a block, which the next callback could read
    // as a catch-up); a jump below a restart (one block + 7 ms) is caught by eight callbacks behind. Ten blocks later every
    // note is back within 0.34 ms, and none on the way is off by more than the jump.
    for (const int dropped : { 1, 2, 3 })
        for (const double wakeLate : { 0.2, 0.7 * 1000.0 * 256 / 48000.0 })
        {
            const auto step = 1000.0 * 256 / 48000.0;
            std::mt19937 rng ((unsigned) (dropped * 10 + (int) wakeLate));
            std::uniform_real_distribution<double> late (0.0, 1.0);
            const int at = 600;
            rec190zqB::Sim s;
            s.run (1200, step, [&] (int k) { return 1000.0 + k * step + (k >= at ? dropped * step + 7.0 : 0.0); },
                   [&] (int k, double due) { return due + (k == at ? wakeLate : late (rng)); });
            const auto base = s.notes (s.woke[200], s.woke[at] - 1.0, 0.37);
            const auto m = rec190zqB::median (base);
            CHECK (rec190zqB::worstAbout (s.notes (s.woke[at + 10], s.woke[1199], 0.37), m) < 0.34);
            CHECK (rec190zqB::worstAbout (s.notes (s.woke[at], s.woke[at + 10], 0.37), m) < dropped * step + 7.0 + 1.0);
        }
}

TEST (rec190zqB_steady_clock_keeps_its_pace_without_stalls)
{
    // no stall: a device that drifts 50 ppm against the PC's clock, wake-ups 0..1.5 ms late: within 0.25 ms
    const auto step = 1000.0 * 256 / 48000.0;
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> late (0.0, 1.5);
    rec190zqB::Sim s;
    s.run (20000, step, [&] (int k) { return 1000.0 + k * step * 1.00005; }, [&] (int, double due) { return due + late (rng); });
    const auto err = s.notes (s.woke[300], s.woke[19999], 0.37);
    CHECK (rec190zqB::worstAbout (err, rec190zqB::median (err)) < 0.25);
}

TEST (rec190zqB_coarse_stamps_learn_each_ports_distance)
{
    // WinMM through JUCE: a stamp is the port's start time + WinMM's whole milliseconds, so it lands a constant `c` plus
    // 0..1 ms before the send (190zn measured the median stamp 0.3-1.3 ms early); the callback runs 0.3..0.6 ms after the
    // send, one message in 20 is held up 2.5..20 ms. Recorded time vs the send: on time within 0.34 ms of the median, held
    // up within 1 ms, for every constant. The fixed 2 ms window of eventTimeMs kept early stamps for on-time messages of a
    // port with c = -0.8 (190zn's two 2.1 ms cases).
    int oldOutliers = 0;
    for (double c = -1.0; c <= 0.21; c += 0.1)
    {
        lynx::midiin::CoarseStampPort port;
        std::mt19937 rng ((unsigned) (100 + c * 10));
        std::uniform_real_distribution<double> unit (0.0, 1.0);
        std::vector<double> onTime, heldUp;
        for (int k = 0; k < 2000; ++k)
        {
            const auto send = 5000.0 + k * 7.3 + unit (rng);
            const auto stamp = send + c - unit (rng);
            auto now = send + 0.3 + 0.3 * unit (rng);
            const auto held = k > 20 && k % 20 == 7;
            if (held)
                now += 2.5 + 17.5 * unit (rng);
            const auto t = port.timeMs (stamp, now);
            CHECK (t <= now);
            (held ? heldUp : onTime).push_back (t - send);
            if (! held && now - lynx::midiin::eventTimeMs (stamp, now, true) > 1.0)
                ++oldOutliers;
        }
        const auto m = rec190zqB::median (onTime);
        CHECK (rec190zqB::worstAbout (onTime, m) < 0.34);
        CHECK (rec190zqB::worstAbout (heldUp, m) < 1.0);
    }
    CHECK (oldOutliers > 50);
}

TEST (rec190zqB_coarse_stamps_follow_drift_and_ports)
{
    // a port whose stamps fall behind by 0.002 ms a message (4 ms over the run) and one 1.5 ms early, interleaved
    lynx::midiin::CoarseStampPorts ports;
    std::mt19937 rng (3);
    std::uniform_real_distribution<double> unit (0.0, 1.0);
    std::vector<double> a, b;
    for (int k = 0; k < 2000; ++k)
    {
        const auto send = 9000.0 + k * 5.0;
        const auto now = send + 0.3 + 0.2 * unit (rng);
        a.push_back (ports.timeMs (11, send - 0.002 * k - unit (rng), now) - send);
        b.push_back (ports.timeMs (22, send - 1.5 - unit (rng), now + 0.01) - send);
    }
    CHECK (rec190zqB::worstAbout (a, rec190zqB::median (a)) < 0.34);
    CHECK (rec190zqB::worstAbout (b, rec190zqB::median (b)) < 0.34);
    // a stamp from another clock: now, as before
    CHECK (ports.timeMs (11, 0.0, 50000.0) == 50000.0);
}
