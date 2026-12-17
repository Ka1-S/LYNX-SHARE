#pragma once

// Round 190zu-C (E-fades 7e7f30): FL's loop crossfade, as its auto-sampler ("DirectWave instrument rendering", form
// TDWPRenderForm, Loop › Crossfade / Length / Tension / Snap) applies it to each take, and Edison's Loop tuner without
// blur (the same routine). [DECOMP FLEngine 2026 FUN_0069a600 = Edison FUN_007b4620, called from FUN_00c4f680 with blur
// order 0; tension warp FUN_006774b0; root period FUN_00695ac0 / FUN_006a01f0; evidence:
// lynx-work/engine035j_190zu/c/EVIDENCE.md §Q1.] Clean-room: our own code from the law.
//
// Loop [s, e] (inclusive frames), Length CF 0…5000 (FL's default 2500), Tension T 0…1000 (250), Snap S 1…7 (5):
//  1. step = P·{0, 1, 2, 4, 8, 16, 32}[S − 1] (S 1: no snap, step 1), P = the root's period in frames, sr / f with
//     f = 440·2^((note − 57)/12) (FL's FUN_006a01f0: 57.0 and 440.0 are its constants), note = root key + fine / 100;
//  2. keep = n − (n / 10000)·CF with n = e − s + 1, cut down to whole steps (truncation), s' = e − round(keep) + 1 in
//     [0, e]: the loop's START moves later, so the loop is a whole number of root periods × 2^(S − 2);
//  3. L = min(e − s', s' − s);
//  4. for d = 1 … L − 1 (from the loop end back): x = ½(1 + cos π(1 − d/L)) (float), the loop end's sample e − d + 1
//     becomes W(x)·itself + W(1 − x)·the sample s' − d (the audio right before the new start);
//  5. W(u) = u when T = 0, else 1 − ((v + 1)^(1 − u) − 1)/v with v = 1001^(T/1000) − 1 (FL keeps 1/v and ln(v + 1) as
//     floats). T 250 (the default): W(½) = 0.703, near equal power.
// Edison's blur (order > 1: a comb of shifted copies, RMS-matched) is not part of it (the auto-sampler passes 0).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lynx::flloop
{
struct Settings
{
    int length = 2500;  // 0 … 5000
    int tension = 250;  // 0 … 1000
    int snap = 5;       // 1 … 7
};

// FL's tension warp (FUN_006774b0 + its users): `tension` is FL's signed value (v = sign·(1001^(|T|/1000) − 1))
struct Warp
{
    float v = 0.0f, inv = 0.0f, logv = 0.0f;
    explicit Warp (int tension) noexcept
    {
        const auto magnitude = (float) (std::exp ((double) (float) std::abs ((double) tension / 1000.0) * std::log (1001.0)) - 1.0);
        v = tension < 0 ? -magnitude : magnitude;
        if (v != 0.0f)
        {
            inv = (float) (1.0 / std::abs ((double) v));
            logv = (float) std::log (std::abs ((double) v) + 1.0);
        }
    }
    float operator() (float u) const noexcept
    {
        if (v == 0.0f)
            return u;
        if (v > 0.0f)
            return (float) (1.0 - (std::exp ((1.0 - (double) u) * (double) logv) - 1.0) * (double) inv);
        return (float) ((std::exp ((double) u * (double) logv) - 1.0) * (double) inv);
    }
};

// The root period in frames (FUN_00695ac0): sr / (440·2^((note − 57)/12))
inline double rootPeriod (double sampleRate, double note) noexcept
{
    return sampleRate / (440.0 * std::pow (2.0, (note - 57.0) / 12.0));
}

// Tunes the loop [start, end] (inclusive frames) of `channels` (each one the sample's frames) in place; returns the new
// loop start (the end stays). A loop shorter than 2 frames, or an empty sample, is left as it is.
inline std::int64_t tune (std::vector<std::vector<float>*> channels, std::int64_t start, std::int64_t end, double sampleRate, double rootNote,
                          const Settings& s) noexcept
{
    if (channels.empty() || channels.front() == nullptr || end <= start || start < 0)
        return start;
    const auto frames = (std::int64_t) channels.front()->size();
    end = std::min (end, frames - 1);
    if (end <= start)
        return start;
    static constexpr int table[8] { 1, 0, 1, 2, 4, 8, 16, 32 }; // (FLEngine 0x13ec3f0, indexed by the snap)
    const auto snapFactor = (float) table[std::clamp (s.snap, 1, 7)];
    const auto step = snapFactor == 0.0f ? 1.0 : rootPeriod (sampleRate, rootNote) * (double) snapFactor;
    const auto n = end - start + 1;
    auto keep = (double) n - ((double) n / 10000.0) * (double) std::clamp (s.length, 0, 5000);
    keep = (double) (std::int64_t) (keep / step) * step; // (cvttsd2si: truncation)
    auto newStart = end - (std::int64_t) std::nearbyint (keep) + 1; // (cvtsd2si: round half to even)
    newStart = std::clamp<std::int64_t> (newStart < 1 ? 0 : newStart, 0, end);
    const auto length = (int) std::min (end - newStart, newStart - start);
    if (length <= 0)
        return newStart;
    const Warp warp (std::clamp (s.tension, 0, 1000));
    constexpr double pi = 3.141592653589793;
    for (std::int64_t d = 1; d < length; ++d)
    {
        const auto x = (float) ((std::cos ((1.0 - (double) d / (double) length) * pi) + 1.0) * 0.5);
        const auto y = 1.0f - x;
        const auto a = warp (x), b = warp (y);
        for (auto* ch : channels)
        {
            if (ch == nullptr || (std::int64_t) ch->size() <= end)
                continue;
            auto& out = (*ch)[(std::size_t) (end - d + 1)];
            out = out * a + (*ch)[(std::size_t) (newStart - d)] * b;
        }
    }
    return newStart;
}
} // namespace lynx::flloop
