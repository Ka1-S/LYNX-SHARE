#pragma once

// Issue #468 (round 191m, LYNX extra "audio.loopGuard", on by default): the input loop guard.
//
// audio2000's steps (Debian 13, ALSA's "Default ALSA Output (currently PipeWire Media Server)" as input and output): a new
// Voice / audio or Guitar / bass track starts armed, and an armed insert hears its input (FL's "When armed"). When the
// device input is a copy of what LYNX plays — PipeWire and PulseAudio make the default capture device the monitor of the
// output when there is no microphone, a loopback cable, or a microphone right at the speakers — every sound goes round:
// output -> input -> insert -> output, one round trip later each time. It keeps repeating and, with any gain on the way,
// grows (the report's "feedback loop" that stops when the track is disarmed). The output guard (core/OutputGuard.h) only
// catches it once it runs far over 0 dBFS.
//
// The guard compares what goes out with what comes back on the monitored inputs. The audio thread keeps both, mono and
// decimated to about 11 kHz, in rings (the output's, and one per monitored device input channel, so two inputs heard at once
// are judged apart; push(): only while an insert monitors a device input; no work otherwise). The
// message thread looks at the last half second ten times a second (update()):
//  - lag L (> 0, up to ~0.28 s): where the input holds the output best, in[k + L] ~ out[k] (cross-correlation);
//  - the input's own share of the output: an insert that monitors its input puts it into the output, maybe late by the
//    plugin delay compensation p, so out[k] ~ b * in[k - p] + the rest. A real microphone's signal comes back "in" the
//    output that way, and a held note or a sung vowel also resembles itself a period later, so a plain correlation of
//    in[k + L] with out[k] cannot tell a microphone from a loop. The partial correlation can: in[k + L] with out[k] once
//    in[k - p] is accounted for. A microphone's later input owes the output nothing beyond the input itself (about 0);
//    in a loop the later input IS the output (about 1, however far the loop has grown).
// Two analyses in a row of one input at the same lag (within 2 samples, or a whole number of round trips apart) with a partial correlation of at least 0.6 and a plain one of
// at least 0.8 (a loop through a monitor of the output is a copy: about 1; a microphone that hears the speakers stays
// lower), both signals over -60 dBFS, trip the guard: the monitoring of every device input is held (the inserts are fed as with monitoring off;
// recording, meters and the takes go on), and the message thread says so. It stays held until the device restarts or
// the person asks to hear the input again (resume()).
//
// What it cannot see: a loop that only repeats itself (the same round trip of the same sound, nothing new played) is, sample
// for sample, a monitored input whose output is that input; it trips while something new goes round (a note, a chord).
//
// Real-time safe on the audio side: no allocation, no lock (atomics only). No JUCE: tests/Issues191mTests.inc.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/TakeRecording.h" // takes::correlationLag (FFT cross-correlation, round 190zn)

namespace lynx::loopguard
{
// the LYNX extra's switch (ui-options.txt "loopGuard"); read by the audio thread
inline std::atomic<bool>& enabled() noexcept
{
    static std::atomic<bool> on { true };
    return on;
}

constexpr double analysisRate = 11025.0; // the rings' rate (the device rate / a whole factor)
constexpr int ringSize = 1 << 14;        // ~1.5 s at 11 kHz
constexpr int window = 1536;             // the output window compared (~0.14 s)
constexpr int maxLag = 3072;             // round trips up to ~0.28 s
constexpr int maxDelay = 1024;           // the monitored input's delay in the output (PDC), up to ~93 ms
constexpr int history = window + maxLag + maxDelay; // decimated samples an analysis needs
constexpr float minRms = 0.001f;          // -60 dBFS
constexpr float minPartial = 0.6f;
constexpr float minPlain = 0.8f;
constexpr int hitsToTrip = 2;

// What one analysis found.
struct Verdict
{
    bool enough = false; // both signals present, enough history
    int lag = -1;        // decimated samples
    int delay = -1;      // the monitored input's delay in the output (decimated samples)
    float plain = 0.0f;  // correlation of in[k + lag] with out[k]
    float partial = 0.0f; // the same once in[k - delay] is accounted for
    bool loop() const noexcept { return enough && std::abs (partial) >= minPartial && std::abs (plain) >= minPlain; } // (an inverting loop too)
};

namespace detail
{
inline double dot (const float* a, const float* b, int n) noexcept
{
    double s = 0.0;
    for (int i = 0; i < n; ++i)
        s += (double) a[i] * b[i];
    return s;
}

// x = in[base + L + k], y = out[base + k], z = in[base - delay + k] over k < window; `in` / `out` hold `history` samples
inline Verdict judge (const float* in, const float* out)
{
    Verdict v;
    const auto base = maxDelay; // (the input before `base` is where a delayed share of it in the output comes from)
    const auto* y = out + base;
    const auto ey = dot (y, y, window);
    if (! (ey > (double) minRms * minRms * window))
        return v;
    // the lag: in (recorded, from base) holds y at in[base + L + k]; L >= 1 (a monitored input is never early)
    float margin = 0.0f, gain = 0.0f;
    const auto lag = takes::correlationLag (in + base + 1, window + maxLag - 1, y, window, maxLag - 1, margin, gain);
    if (lag < 0)
        return v;
    v.lag = lag + 1;
    const auto* x = in + base + v.lag;
    const auto ex = dot (x, x, window);
    if (! (ex > (double) minRms * minRms * window))
        return v;
    // the monitored input's delay in the output: out[base + k] ~ b * in[base - p + k], p in [0, maxDelay). With both
    // windows reversed, correlationLag's positive lags are those delays: c[p] = sum y[k] * in[base - p + k]
    std::vector<float> rin ((std::size_t) (window + maxDelay)), ry ((std::size_t) window);
    for (int k = 0; k < window + maxDelay; ++k)
        rin[(std::size_t) k] = in[base + window - 1 - k];
    for (int k = 0; k < window; ++k)
        ry[(std::size_t) k] = y[window - 1 - k];
    const auto bestP = std::max (0, takes::correlationLag (rin.data(), window + maxDelay, ry.data(), window, maxDelay, margin, gain));
    v.delay = bestP;
    const auto* z = in + base - bestP;
    const auto ez = dot (z, z, window);
    const auto rxy = dot (x, y, window) / std::sqrt (ex * ey);
    v.plain = (float) rxy;
    v.enough = true;
    if (! (ez > (double) minRms * minRms * window))
    {
        v.partial = (float) rxy; // (no input in the output: nothing to account for)
        return v;
    }
    const auto rxz = dot (x, z, window) / std::sqrt (ex * ez);
    const auto ryz = dot (y, z, window) / std::sqrt (ey * ez);
    const auto d = (1.0 - rxz * rxz) * (1.0 - ryz * ryz);
    if (! (d > 1.0e-6))
    {
        v.enough = false; // (the output is the input itself, or the later input is: nothing to tell them apart)
        return v;
    }
    v.partial = (float) ((rxy - rxz * ryz) / std::sqrt (d));
    return v;
}
} // namespace detail

class Guard
{
public:
    // ---- audio thread -------------------------------------------------------------------------------------------------
    // Once per device block, with the final output. `mask`: the device input channels an insert monitored in this block
    // (bit c = channel c); 0 = none (nothing is kept, and the history starts again).
    void push (const float* const* inputs, int numInputs, std::uint64_t mask, const float* const* outputs, int numOutputs, int n,
               double sampleRate) noexcept
    {
        if (mask == 0 || n <= 0 || ! enabled().load (std::memory_order_relaxed))
        {
            for (auto& r : runs)
                r.store (0, std::memory_order_relaxed);
            accCount = 0;
            return;
        }
        const auto factor = std::max (1, (int) std::lround ((sampleRate > 0.0 ? sampleRate : 44100.0) / analysisRate));
        // each monitored device channel in a ring of its own (channel c in slot c % slots): two inputs heard at once (a
        // guitar and a monitor of the output) are told apart, as their sum would not be
        std::array<int, slots> perSlot {};
        int outs = 0, any = 0;
        for (int c = 0; c < numInputs && c < 64; ++c)
            if (((mask >> c) & 1u) != 0 && inputs[c] != nullptr)
                any += ++perSlot[(std::size_t) (c % slots)] == 1 ? 1 : 0;
        for (int c = 0; c < numOutputs; ++c)
            outs += outputs[c] != nullptr ? 1 : 0;
        if (any == 0 || outs == 0)
        {
            for (auto& r : runs)
                r.store (0, std::memory_order_relaxed);
            return;
        }
        auto w = writeIndex.load (std::memory_order_relaxed);
        std::int64_t written = 0;
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < numInputs && c < 64; ++c)
                if (((mask >> c) & 1u) != 0 && inputs[c] != nullptr)
                    accIn[(std::size_t) (c % slots)] += inputs[c][i] / (float) perSlot[(std::size_t) (c % slots)];
            float b = 0.0f;
            for (int c = 0; c < numOutputs; ++c)
                if (outputs[c] != nullptr)
                    b += outputs[c][i];
            accOut += b / (float) outs;
            if (++accCount >= factor)
            {
                const auto at = (std::size_t) (w & (ringSize - 1));
                for (std::size_t sl = 0; sl < slots; ++sl)
                {
                    ringIn[sl * (std::size_t) ringSize + at].store (sane (accIn[sl] / (float) factor), std::memory_order_relaxed);
                    accIn[sl] = 0.0f;
                }
                ringOut[at].store (sane (accOut / (float) factor), std::memory_order_relaxed);
                ++w;
                ++written;
                accOut = 0.0f;
                accCount = 0;
            }
        }
        for (std::size_t sl = 0; sl < slots; ++sl)
            runs[sl].store (perSlot[sl] > 0 ? runs[sl].load (std::memory_order_relaxed) + written : 0, std::memory_order_relaxed);
        writeIndex.store (w, std::memory_order_release);
    }

    // ---- message thread -----------------------------------------------------------------------------------------------
    // The newest half second of every input monitored all through it, each judged on its own (`slotVerdicts`); the
    // verdict of the one that looks most like a loop.
    Verdict analyse()
    {
        Verdict best;
        const auto w = writeIndex.load (std::memory_order_acquire);
        for (auto& v : slotVerdicts)
            v = {};
        if (w < (std::int64_t) history)
            return best;
        out.resize ((std::size_t) history);
        in.resize ((std::size_t) history);
        bool outRead = false;
        for (std::size_t sl = 0; sl < slots; ++sl)
        {
            if (runs[sl].load (std::memory_order_relaxed) < (std::int64_t) history)
                continue;
            for (int k = 0; k < history; ++k)
            {
                const auto at = (std::size_t) ((w - history + k) & (ringSize - 1));
                in[(std::size_t) k] = ringIn[sl * (std::size_t) ringSize + at].load (std::memory_order_relaxed);
                if (! outRead)
                    out[(std::size_t) k] = ringOut[at].load (std::memory_order_relaxed);
            }
            outRead = true;
            // (the output window ends maxLag samples before the newest one, so every lag has its input)
            const auto v = detail::judge (in.data(), out.data());
            slotVerdicts[sl] = v;
            if (! best.enough || (v.enough && ((v.loop() && ! best.loop()) || (v.loop() == best.loop() && v.partial > best.partial))))
                best = v;
        }
        return best;
    }

    // An analysis when there is new data; true when the guard trips now. Call it about ten times a second. Each input is
    // followed on its own: two analyses in a row of the same input at the same lag trip it.
    bool update()
    {
        if (held.load (std::memory_order_relaxed) || ! enabled().load (std::memory_order_relaxed))
        {
            slotHits = {};
            return false;
        }
        const auto w = writeIndex.load (std::memory_order_acquire);
        if (w == analysedAt)
            return false;
        analysedAt = w;
        const auto lagsBefore = slotLags;
        last = analyse();
        bool trip = false;
        for (std::size_t sl = 0; sl < slots; ++sl)
        {
            const auto& v = slotVerdicts[sl];
            auto& h = slotHits[sl];
            h = ! v.loop() ? 0 : h > 0 && sameRoundTrip (v.lag, lagsBefore[sl]) ? h + 1 : 1; // (the same round trip each time)
            slotLags[sl] = v.lag;
            if (h >= hitsToTrip)
            {
                trip = true;
                last = v;
            }
        }
        if (! trip)
            return false;
        slotHits = {};
        held.store (true, std::memory_order_relaxed);
        trips.fetch_add (1, std::memory_order_relaxed);
        return true;
    }

    // The monitoring is held (read by the renderer: the inserts get no device input to hear)
    bool isHeld() const noexcept { return held.load (std::memory_order_relaxed); }
    std::atomic<bool>& heldFlag() noexcept { return held; }
    std::uint32_t tripCount() const noexcept { return trips.load (std::memory_order_relaxed); }
    const Verdict& lastVerdict() const noexcept { return last; }
    // The person asked to hear the input again, or the device restarted (the history starts again)
    void resume() noexcept
    {
        held.store (false, std::memory_order_relaxed);
        slotHits = {};
        for (auto& r : runs)
            r.store (0, std::memory_order_relaxed);
    }

    // Two lags of one loop: the same (within 2 samples), or one a whole number of round trips of the other (a sound that
    // went round twice matches the output two round trips back as well)
    static bool sameRoundTrip (int a, int b) noexcept
    {
        if (a <= 0 || b <= 0)
            return false;
        const auto big = std::max (a, b), small = std::min (a, b);
        const auto times = (int) std::lround ((double) big / (double) small);
        return times >= 1 && std::abs (big - times * small) <= 2 * times;
    }

private:
    static float sane (float x) noexcept { return std::isfinite (x) ? std::clamp (x, -64.0f, 64.0f) : 0.0f; }

    // (on the heap: 128 KB would make the AudioEngine that holds a Guard too big for a start-up block's stack)
    static constexpr std::size_t slots = 8; // (input rings: device channel c in slot c % 8)
    std::unique_ptr<std::atomic<float>[]> ringIn = std::make_unique<std::atomic<float>[]> (slots * (std::size_t) ringSize),
                                          ringOut = std::make_unique<std::atomic<float>[]> ((std::size_t) ringSize);
    std::atomic<std::int64_t> writeIndex { 0 };
    std::array<std::atomic<std::int64_t>, slots> runs {}; // (each slot's samples in a row while monitored)
    std::array<float, slots> accIn {};
    float accOut = 0.0f;
    int accCount = 0;
    std::atomic<bool> held { false };
    std::atomic<std::uint32_t> trips { 0 };
    // message thread
    std::int64_t analysedAt = -1;
    std::array<int, slots> slotHits {}, slotLags {};
    std::array<Verdict, slots> slotVerdicts {};
    Verdict last;
    std::vector<float> in, out;
};
} // namespace lynx::loopguard
