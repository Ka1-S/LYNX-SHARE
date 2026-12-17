// --- Round 190zn: the latency ping's noise (190zm finding 2), MIDI input times on coarse stamps (finding 4) --------------

#include "core/MidiInputTime.h"
#include "core/TakeRecording.h"

#include <random>

namespace rec190zn
{
// the ping through a loopback of `delay` samples and `gain`, the input's own noise uniform in +-`floor`; blocks of 256
lynx::takes::LatencyPing::Result ping (int delay, float gain, float floor, double noiseSeconds)
{
    lynx::takes::LatencyPing p;
    p.start (8, 12000, 0.5f, noiseSeconds, 48000.0, 0.25f, 0.5);
    std::vector<float> line ((std::size_t) 600000, 0.0f);
    std::mt19937 rng (190);
    std::uniform_real_distribution<float> noise (-floor, floor);
    std::vector<float> out (256), in (256);
    std::int64_t pos = 0;
    for (int guard = 0; p.isRunning() && guard < 2300; ++guard)
    {
        for (int i = 0; i < 256; ++i)
        {
            const auto at = pos + i - delay;
            in[(std::size_t) i] = (at >= 0 ? gain * line[(std::size_t) at] : 0.0f) + noise (rng);
        }
        std::fill (out.begin(), out.end(), 0.0f);
        float* outs[] = { out.data(), nullptr };
        p.process (in.data(), outs, 2, 256);
        for (int i = 0; i < 256; ++i)
            line[(std::size_t) (pos + i)] = out[(std::size_t) i];
        pos += 256;
    }
    return p.result();
}
} // namespace rec190zn

TEST (rec190zn_ping_finds_a_quiet_loopback_with_noise)
{
    using Method = lynx::takes::LatencyPing::Method;
    // 190zm's UMC22: the loop returns about -88 dB of what is played, the input's floor near -80 dBFS: no click is found,
    // the noise is (its round trip to the sample)
    const auto quiet = rec190zn::ping (1295, 4.0e-5f, 2.0e-4f, 3.0);
    CHECK (quiet.ok && quiet.method == Method::noise && quiet.samples == 1295);
    CHECK (quiet.found == 0 && quiet.marginDb > 12.0f);
    CHECK (quiet.peak > 2.0e-5f && quiet.peak < 8.0e-5f); // (the loop's gain, -88 dB)
    // an inverted loop is found as well
    const auto inverted = rec190zn::ping (912, -4.0e-5f, 2.0e-4f, 3.0);
    CHECK (inverted.ok && inverted.method == Method::noise && inverted.samples == 912);
    // nothing comes back: no value (never a guess)
    const auto none = rec190zn::ping (1295, 0.0f, 2.0e-4f, 3.0);
    CHECK (! none.ok && none.method == Method::noise && none.problem == "no signal" && none.marginDb < 8.0f);
    // a loud loop keeps the clicks (no noise played)
    const auto loud = rec190zn::ping (371, 0.1f, 1.0e-4f, 3.0);
    CHECK (loud.ok && loud.method == Method::clicks && loud.samples == 371 && loud.found == 8);
    // without the noise asked for: the clicks alone, as before
    const auto old = rec190zn::ping (1295, 4.0e-5f, 2.0e-4f, 0.0);
    CHECK (! old.ok && old.method == Method::clicks && old.found == 0);
}

TEST (rec190zn_correlation_lag)
{
    // a reference found again at lag 37 in a longer recording, scaled by 0.5
    std::vector<float> ref (4096), rec (4096 + 200, 0.0f);
    for (std::size_t k = 0; k < ref.size(); ++k)
        ref[k] = lynx::takes::noiseSign ((std::int64_t) k);
    for (std::size_t k = 0; k < ref.size(); ++k)
        rec[k + 37] = 0.5f * ref[k];
    float margin = 0.0f, gain = 0.0f;
    CHECK (lynx::takes::correlationLag (rec.data(), (std::int64_t) rec.size(), ref.data(), (std::int64_t) ref.size(), 200, margin, gain) == 37);
    CHECK (std::abs (gain - 0.5f) < 1.0e-4f && margin > 20.0f);
    CHECK (lynx::takes::correlationLag (rec.data(), 0, ref.data(), (std::int64_t) ref.size(), 200, margin, gain) == -1);
}

TEST (rec190zn_midi_input_time_on_coarse_stamps)
{
    using lynx::midiin::eventTimeMs;
    // a stamp from another clock (or none): now
    CHECK (eventTimeMs (0.0, 50000.0, true) == 50000.0 && eventTimeMs (0.0, 50000.0, false) == 50000.0);
    // Windows' 1 ms stamps (coarse): a message that reached the callback within 2 ms of its stamp takes the callback's
    // time (the stamp is up to 1.2 ms early: 190zm), a later one keeps its stamp (the callback was held up)
    CHECK (eventTimeMs (1000.0, 1000.9, true) == 1000.9);
    CHECK (eventTimeMs (1000.0, 1001.99, true) == 1001.99);
    CHECK (eventTimeMs (1000.0, 1002.5, true) == 1000.0);
    CHECK (eventTimeMs (1001.0, 1000.6, true) == 1000.6); // (a stamp rounded up past now)
    // precise stamps (CoreMIDI, ALSA): always the stamp
    CHECK (eventTimeMs (1000.0, 1000.9, false) == 1000.0);
    CHECK (eventTimeMs (1000.0, 1003.0, false) == 1000.0);
}

TEST (rec190zn_steady_clock_keeps_the_device_pace)
{
    // callbacks due every 256 samples at 48 kHz, each woken 0..1.5 ms late (a loaded Windows): the clock's error about
    // its own median stays far below the wake-up jitter; after a stall of 50 ms it starts again (round 190zq-B: from the
    // callback after it)
    lynx::midiin::SteadyClock clock;
    std::mt19937 rng (4);
    std::uniform_real_distribution<double> late (0.0, 1.5);
    const auto block = 1000.0 * 256.0 / 48000.0;
    std::vector<double> err;
    double rawWorst = 0.0;
    for (int k = 0; k < 4000; ++k)
    {
        const auto due = 1000.0 + k * block + (k >= 3000 ? 50.0 : 0.0);
        const auto woke = due + late (rng);
        const auto t = clock.at (woke);
        clock.advance (block);
        if ((k > 200 && k < 3000) || k > 3200)
            err.push_back (t - due);
        rawWorst = std::max (rawWorst, woke - due);
        if (k == 3000)
            CHECK (std::abs (t - (due - 50.0)) < 0.6); // (the stall keeps the pace for itself: round 190zq-B)
        if (k == 3001)
            CHECK (std::abs (t - due) < 1.6); // (the next one, a block later, starts it again: a dropout)
    }
    std::sort (err.begin(), err.end());
    const auto median = err[err.size() / 2];
    double p99 = 0.0;
    std::vector<double> dev;
    for (const auto e : err)
        dev.push_back (std::abs (e - median));
    std::sort (dev.begin(), dev.end());
    p99 = dev[(std::size_t) (dev.size() * 0.99)];
    CHECK (p99 < 0.2 && rawWorst > 1.4);
    CHECK (median >= 0.0 && median < 0.6);
}
