#pragma once
// Round 190zv-A (B-LiveAutoFilterLegacy, B-LiveAutoFilter): the laws of Live's Auto Filter modulation (the legacy device
// `AutoFilter` and Live 12's `AutoFilter2`), fitted from Live 12 renders of the 190ei set (e1 f00 … f50; clean-room, from the
// audio only: the cutoff traced per window by a least-squares fit of the filter's coefficients against the known input,
// then each law fitted by simulating the filter on that input). JUCE-free (tests/LiveAutoFilter190zvATests.inc).
//
// Where they run (EffectSlot::engineRev 24 on; below 24 nothing here is used and both effects play as before, bit for bit):
// - the Peak Controller that the .als import links to the Filter's cutoff carries a hidden law ([lawParam], set only by the
//   Auto Filter translator; 0 = FL's Peak Controller, every project before): its envelope follower runs per sample with
//   the Auto Filter's attack / release and smoother, and its LFO is evaluated where the Filter will be at the end of the
//   next block (a link's value reaches its target one block later), by Live's control grid for the legacy device;
// - the Filter in its Live law (filterLiveLaw) runs a topology-preserving state-variable filter (the same response as the
//   cookbook biquad when the cutoff stands still [MEASURED: static z1 / z2 / e1 f90 / f91 unchanged], but Live's own
//   behaviour while it moves) and glides its cutoff across each block, sample by sample, from the block before's value.

#include <algorithm>
#include <cmath>

namespace lynx::liveaf
{
// the Peak Controller's hidden parameters (after FL's twelve and the extra shape [12]); saved only while non-zero
constexpr int lawParam = 13;     // law / 4: 0 none (FL), 1 legacy device with its LFO rate in Hz, 2 legacy synced, 3 AutoFilter2
constexpr int attackParam = 14;  // the follower's attack in seconds / 10
constexpr int releaseParam = 15; // the follower's release in seconds / 10
enum Law : int
{
    none = 0,
    legacyFree = 1,
    legacySynced = 2,
    autoFilter2 = 3
};
inline int lawOf (float v) noexcept { return std::isnan (v) ? 0 : std::clamp ((int) std::lround (v * 4.0f), 0, 3); }
inline float lawValue (int law) noexcept { return (float) std::clamp (law, 0, 3) / 4.0f; }
inline float secondsValue (double seconds) noexcept { return (float) std::clamp (seconds / 10.0, 0.0, 1.0); }
inline double secondsOf (float v) noexcept { return std::clamp ((double) v, 0.0, 1.0) * 10.0; }

// The envelope follower [MEASURED e1 f30–f33 (1 kHz sine and noise staircases, ModHub ±60), f50 (side chain from a kick)]:
// a one-pole on max(|L|, |R|) rising with the Attack and falling with the Release (time constants = the device's own ms:
// fitted 5.8 … 6.3 ms and 196 … 200 ms for Attack 6 / Release 200), then a one-pole smoother of 36 ms (fitted 35.8 … 37.3);
// the cutoff moves by ModHub semitones per unit of its output (fitted 59.9 … 60.4 at ±60), cutoff traced within 0.002 …
// 0.016 st rms. AutoFilter2 [MEASURED f40–f42, Envelope_Attack 1 ms, Release 0.25 s]: a peak detector (attack 0.022 ms),
// release 560 ms, smoother 0.41 ms, 96 semitones per 1.0 of Envelope_Amount; only that one setting was rendered, so its
// attack and release are taken as proportional to the device's (×0.022, ×2.24).
constexpr double legacySmoothMs = 36.0;
constexpr double af2SmoothMs = 0.41;
constexpr double af2AttackScale = 0.022;
constexpr double af2ReleaseScale = 2.24;

inline double onePole (double ms, double sampleRate) noexcept
{
    return ms <= 0.0 ? 1.0 : 1.0 - std::exp (-1000.0 / (ms * sampleRate));
}

struct Follower
{
    double level = 0.0, smooth = 0.0; // the attack / release stage, the smoother
    double attack = 1.0, release = 1.0, smoother = 1.0;

    void set (double attackMs, double releaseMs, double smoothMs, double sampleRate) noexcept
    {
        attack = onePole (attackMs, sampleRate);
        release = onePole (releaseMs, sampleRate);
        smoother = onePole (smoothMs, sampleRate);
    }
    void reset() noexcept { level = smooth = 0.0; }
    void process (const float* l, const float* r, int n) noexcept
    {
        auto e = level, f = smooth;
        const auto a = attack, b = release, s = smoother;
        for (int i = 0; i < n; ++i)
        {
            const auto v = (double) std::max (std::abs (l[i]), std::abs (r[i]));
            e += (v > e ? a : b) * (v - e);
            f += s * (e - f);
        }
        level = std::isfinite (e) ? e : 0.0;
        smooth = std::isfinite (f) ? f : 0.0;
    }
    // the smoother's value `n` samples on, the stage before it held where it is (its best guess while the next block's
    // audio is unknown: the 36 ms smoother is what makes it close)
    double predict (int n) const noexcept { return level + (smooth - level) * std::pow (1.0 - smoother, (double) std::max (0, n)); }
};

// The legacy device's LFO [MEASURED e1 f00 / f01 (synced 1/4), f10–f14 (1 Hz, types 0–4); amount = semitones exactly
// (12.000 / 29.998 fitted)]: Live works it out on a grid of 100 samples (at 48 kHz) that starts 10 samples into the song,
// and glides linearly from one grid value to the next over those 100 samples (a square's edge: a straight 100-sample
// ramp from sample +10 after it, every edge of the render alike). Each grid point at time t reads the wave at t + lead:
// lead −4 samples for the sine, triangle and square at a rate in Hz, +90 for the saws at a rate in Hz and for the synced
// rate (sine measured; the other synced shapes taken the same). Fitted ESR against Live through the state-variable
// filter: sine −56.3 dB, triangle −57.0, square −35.7, rising / falling saw −36.0 / −34.0, synced sine −55.2.
// AutoFilter2's LFO [MEASURED f20–f27]: per sample, no lag (−66 dB), 96 semitones per 1.0 of Lfo_Amount.
constexpr double gridSamples48 = 100.0;
constexpr double gridOffset48 = 10.0;
constexpr double leadFree48 = -4.0;
constexpr double leadLate48 = 90.0;

// the legacy device's LFO value at sample position m (from the song's start) for a wave w (position → value), at `sr`
template <typename Wave>
double legacyLfo (const Wave& w, double m, double sr, double lead48) noexcept
{
    const auto scale = sr / 48000.0;
    const auto k = gridSamples48 * scale, o = gridOffset48 * scale, lead = lead48 * scale;
    const auto j = std::floor ((m - o) / k);
    const auto tk = o + j * k;
    const auto before = w (tk - k + lead), after = w (tk + lead);
    return before + (after - before) * (m - tk) / k;
}

// the Filter's cutoff glide inside a block: the value at sample i (0 … n−1) of a block that moves from `from` to `to`
inline double glide (double from, double to, int i, int n) noexcept { return n <= 0 ? to : from + (to - from) * (double) (i + 1) / (double) n; }

// A topology-preserving state-variable filter (two trapezoidal integrators), low / high / band pass, per channel. The
// same magnitude and phase as the cookbook biquad at a fixed cutoff; while the cutoff moves its states keep their meaning
// (Live's filter behaves so [MEASURED: square-wave LFO −35.7 dB with it, −28.4 with the biquad's direct forms]).
struct Svf
{
    double s1[2] {}, s2[2] {};
    double g = 0.0, k = 1.0, a1 = 1.0;

    void reset() noexcept { s1[0] = s1[1] = s2[0] = s2[1] = 0.0; }
    // cutoff in Hz (kept below 0.45 × the rate, as the cookbook Filter does), q
    void set (double sampleRate, double hz, double q) noexcept
    {
        constexpr double pi = 3.141592653589793;
        g = std::tan (pi * std::min (hz, sampleRate * 0.45) / sampleRate);
        k = 1.0 / std::max (q, 1.0e-3);
        a1 = 1.0 / (1.0 + g * (g + k));
    }
    void setCutoff (double sampleRate, double hz) noexcept
    {
        constexpr double pi = 3.141592653589793;
        g = std::tan (pi * std::min (hz, sampleRate * 0.45) / sampleRate);
        a1 = 1.0 / (1.0 + g * (g + k));
    }
    // type 0 low pass, 1 high pass, 2 band pass (0 dB at its peak)
    double process (double x, int ch, int type) noexcept
    {
        const auto v3 = x - s2[ch];
        const auto v1 = a1 * s1[ch] + g * a1 * v3;
        const auto v2 = s2[ch] + g * v1;
        s1[ch] = 2.0 * v1 - s1[ch];
        s2[ch] = 2.0 * v2 - s2[ch];
        return type == 0 ? v2 : type == 1 ? x - k * v1 - v2 : k * v1;
    }
};
} // namespace lynx::liveaf
