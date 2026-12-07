#pragma once

// Issue #468 (round 190wm, LYNX extra "audio.outputGuard", on by default): the output guard on the device output.
//
// A report of "intense noise that keeps getting louder" after random actions (a filter or a feedback path blowing up):
// the Master's output protection (core/SoftClip.h clipOvers) turns NaN / inf into silence and clamps overs to full scale,
// so a runaway signal came out as full-scale noise until the window was closed. The guard mutes the device output when
// the signal before that protection
//   - turns invalid (NaN or inf) or reaches +60 dBFS (a blow-up): at once;
//   - stays over +24 dBFS for 0.3 s (no mix does that: a 0 dB Master at FL's +5.6 dB headroom peaks near +6 dBFS);
// tells the message thread (trips(), which resets every effect and plugin as FL's Stop sound does and shows a notice),
// and brings the sound back with a 50 ms fade once the signal has stayed valid and under +12 dBFS for 0.5 s.
//
// Real-time safe: no allocation, no lock; one pass over the block (an abs / max and a multiply-add per sample). Normal
// signals pass bit-exact: the guard only reads them. No JUCE: tests/Bugs035b_190wmTests.inc.

#include <atomic>
#include <cmath>
#include <cstdint>

namespace lynx::outputguard
{
// the LYNX extra's switch (ui-options.txt "outputGuard"); read by the audio thread
inline std::atomic<bool>& enabled() noexcept
{
    static std::atomic<bool> on { true };
    return on;
}

constexpr float blowUpLevel = 1000.0f;   // +60 dBFS: mute at once
constexpr float runawayLevel = 16.0f;    // +24 dBFS ...
constexpr double runawaySeconds = 0.3;   // ... for this long: mute
constexpr float cleanLevel = 4.0f;       // +12 dBFS: under this (and valid) counts as clean
constexpr double cleanSeconds = 0.5;     // clean this long after a mute: the sound comes back
constexpr double fadeInSeconds = 0.05;

struct Scan
{
    float peak = 0.0f;
    bool invalid = false;
};

// The block's highest magnitude, and whether any sample is NaN or inf (x * 0 is NaN for both)
inline Scan scan (const float* const* channels, int numChannels, int n) noexcept
{
    Scan s;
    float poison = 0.0f;
    for (int c = 0; c < numChannels; ++c)
        if (const auto* d = channels[c]; d != nullptr)
            for (int i = 0; i < n; ++i)
            {
                const auto x = d[i];
                poison += x * 0.0f;
                const auto a = std::abs (x);
                s.peak = a > s.peak ? a : s.peak;
            }
    s.invalid = poison != poison;
    return s;
}

class Guard
{
public:
    // Call once per device block on the final output, before clipOvers. Returns true when this block muted the output.
    bool process (float* const* channels, int numChannels, int n, double sampleRate) noexcept
    {
        if (n <= 0)
            return false;
        if (! enabled().load (std::memory_order_relaxed))
        {
            muted = false;
            mutedNow.store (false, std::memory_order_relaxed);
            overSamples = cleanSamples = 0;
            fade = 1.0f;
            return false;
        }
        const auto rate = sampleRate > 0.0 ? sampleRate : 44100.0;
        const auto s = scan (channels, numChannels, n);
        auto tripped = false;
        if (! muted)
        {
            if (s.invalid || s.peak >= blowUpLevel)
                tripped = true;
            else if (s.peak >= runawayLevel)
            {
                overSamples += n;
                tripped = (double) overSamples >= runawaySeconds * rate;
            }
            else
                overSamples = 0;
            if (tripped)
            {
                muted = true;
                overSamples = cleanSamples = 0;
                tripCount.fetch_add (1, std::memory_order_relaxed);
            }
        }
        else
        {
            if (s.invalid || s.peak >= cleanLevel)
                cleanSamples = 0;
            else
                cleanSamples += n;
            if ((double) cleanSamples >= cleanSeconds * rate)
            {
                muted = false;
                cleanSamples = 0;
                fade = 0.0f; // (back with a short fade)
            }
        }

        mutedNow.store (muted, std::memory_order_relaxed);
        if (muted)
        {
            for (int c = 0; c < numChannels; ++c)
                if (auto* d = channels[c]; d != nullptr)
                    for (int i = 0; i < n; ++i)
                        d[i] = 0.0f;
        }
        else if (fade < 1.0f)
        {
            const auto step = (float) (1.0 / (fadeInSeconds * rate));
            auto g = fade;
            for (int i = 0; i < n; ++i)
            {
                g = g + step < 1.0f ? g + step : 1.0f;
                for (int c = 0; c < numChannels; ++c)
                    if (auto* d = channels[c]; d != nullptr)
                        d[i] *= g;
            }
            fade = g;
        }
        return tripped;
    }

    bool isMuted() const noexcept { return mutedNow.load (std::memory_order_relaxed); } // (any thread)
    // how many times the guard muted the output (any thread): the message thread compares it with what it has seen
    std::uint32_t trips() const noexcept { return tripCount.load (std::memory_order_relaxed); }

private:
    bool muted = false;
    std::int64_t overSamples = 0, cleanSamples = 0;
    float fade = 1.0f;
    std::atomic<std::uint32_t> tripCount { 0 };
    std::atomic<bool> mutedNow { false };
};
} // namespace lynx::outputguard
