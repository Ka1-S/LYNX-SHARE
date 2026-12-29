#pragma once

// Timeprism (round 190ko): LYNX's spectral freezer and delay. The input is cut into overlapping spectra
// (core/SpectralCore.h); a freezer holds a spectrum and keeps playing it (by hand, every interval, or at each detected
// onset; cross-faded or with its own fade in / out, up to eight at once), and a spectral delay sends every frequency
// through its own delay time — tilted towards the highs or lows, sprayed at random, masked to one side of the spectrum,
// spread between left and right — with feedback whose repeats move up or down in frequency. It is the engine an
// imported Ableton Live "Spectral Time" opens on. Clean-room: every law below comes from LYNX's own measurements of
// Live 12.4's output on test signals (round 190ko, /mnt/e/lynx-work/meld190ko, set s1, RESULTS.md §2); nothing of
// Live's code or content is used. Header-only DSP, no allocation in process().
//
// The parameters are 0…1 (EffectParams); the laws below turn them into Live's units, which the .als import maps back.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "core/SpectralCore.h"

namespace lynx::timeprism
{
// (the Device View's card shows the first seven: the delay's main controls and the mix)
enum Param
{
    time, feedback, shift, tilt, spray, delayMix, mix, mask, stereo, input, delayOn, timeUnit, divisions, sixteenths, freezerOn, freeze,
    freezeMode, retrigger, syncUnits, interval, intervalBeats, fadeType, fadeIn, fadeOut, crossfade, sensitivity, resolution, order, count
};

// ---- the knob laws (all parameters 0..1) ---------------------------------------------------------------------------
inline bool on (float v) noexcept { return v >= 0.5f; }
inline double logLaw (float v, double lo, double hi) noexcept { return lo * std::pow (hi / lo, (double) std::clamp (v, 0.0f, 1.0f)); }
inline float logValue (double x, double lo, double hi) noexcept
{
    return (float) std::clamp (std::log (std::max (x, lo) / lo) / std::log (hi / lo), 0.0, 1.0);
}
inline int stepOf (float v, int steps) noexcept { return std::clamp ((int) std::lround (v * (float) (steps - 1)), 0, steps - 1); }
inline float stepValue (int i, int steps) noexcept { return steps > 1 ? (float) std::clamp (i, 0, steps - 1) / (float) (steps - 1) : 0.0f; }
inline double linLaw (float v, double lo, double hi) noexcept { return lo + (hi - lo) * (double) std::clamp (v, 0.0f, 1.0f); }
inline float linValue (double x, double lo, double hi) noexcept { return (float) std::clamp ((x - lo) / (hi - lo), 0.0, 1.0); }

inline double intervalSeconds (float v) noexcept { return logLaw (v, 0.02, 10.0); }
inline double fadeInSeconds (float v) noexcept { return logLaw (v, 0.002, 10.0); }
inline double fadeOutSeconds (float v) noexcept { return logLaw (v, 0.02, 10.0); }
inline double timeSeconds (float v) noexcept { return logLaw (v, 0.01, 3.0); }
inline double tiltOf (float v) noexcept { return linLaw (v, -2.0, 2.0); }
inline double sprayOf (float v) noexcept { return linLaw (v, 0.0, 0.4); }
inline double maskOf (float v) noexcept { return linLaw (v, -1.0, 1.0); }
inline double shiftHz (float v) noexcept { return linLaw (v, -400.0, 400.0); }
inline int resolutionOf (float v) noexcept { return stepOf (v, 4); } // Low, Mid, High, Ultra [SHOT 190ko res: Live's menu]
// Live's beat menus: Notes divisions 0…21 and Sync intervals 0…21, short to long (Live's LFO sync rates, in bars)
inline double divisionBeats (int index) noexcept
{
    static constexpr double bars[22] { 8.0, 6.0, 4.0, 3.0, 2.0, 1.5, 1.0, 0.75, 0.5, 0.375, 1.0 / 3.0, 0.3125, 0.25, 0.1875, 1.0 / 6.0, 0.125,
                                       1.0 / 12.0, 0.0625, 1.0 / 24.0, 0.03125, 1.0 / 48.0, 0.015625 };
    return 4.0 * bars[21 - std::clamp (index, 0, 21)]; // (ascending: 0 = 1/64, 3 = 1/24, 15 = 1 bar [MEASURED s1 t10: 85 ms and 2.0 s at 120 BPM])
}
// the delay time in seconds: Time (ms), Notes, 16th, 16th triplets, dotted 16th [Live's Mode menu]
inline double delaySeconds (const float* p, double bpm) noexcept
{
    const auto beat = 60.0 / std::max (bpm, 1.0);
    switch (stepOf (p[timeUnit], 5))
    {
        case 1: return divisionBeats (stepOf (p[divisions], 22)) * beat;
        case 2: return (double) (1 + stepOf (p[sixteenths], 16)) * 0.25 * beat;
        case 3: return (double) (1 + stepOf (p[sixteenths], 16)) * 0.25 * beat * 2.0 / 3.0;
        case 4: return (double) (1 + stepOf (p[sixteenths], 16)) * 0.25 * beat * 1.5;
        default: return timeSeconds (p[time]);
    }
}

// ---- the measured laws ---------------------------------------------------------------------------------------------
// Resolution → the frame: 512 / 1024 / 2048 / 4096 samples, a hop of a quarter [MEASURED s1 t08: a 250 ms delay of an
// impulse comes out as one impulse at 12288 samples (Ultra: 12 hops of 1024), 11776 (High: 23 of 512), 12032 (Mid / Low);
// t09: a 10 ms delay at Ultra is one hop, 1024 samples]
inline int frameSizeOf (int resolution) noexcept { return 512 << std::clamp (resolution, 0, 3); }
constexpr int maxFrame = 4096;
constexpr double maxDelaySeconds = 3.0 + 0.4 + 2.0; // the time, the spray, the tilt's reach (2 s at Tilt ±2)
// Tilt and Spray in seconds, spread over the spectrum by the bin's place x (0 at 20 Hz … 1 at 20.48 kHz, log): Tilt > 0
// delays the highs by Tilt · x, Tilt < 0 the lows by |Tilt| · (1 − x); Mask > 0 keeps them to the highs (× x^Mask), Mask < 0
// to the lows (× (1 − x)^(1.6 |Mask|)) [MEASURED s1 t03: +0.093 s per octave at Tilt 1, the 19 kHz band 0.99 s late;
// t04: Mask 0.5 → x^1.5, −0.5 → x (1 − x)^0.8]; Spray adds a fixed random 0 … Spray per bin [MEASURED t05: the energy spread
// evenly over T … T + Spray]
inline double maskWeight (double x, double mask) noexcept
{
    return mask >= 0.0 ? std::pow (std::max (x, 0.0), mask) : std::pow (std::max (1.0 - x, 0.0), 1.6 * -mask);
}
inline double tiltOffset (double x, double tilt, double mask) noexcept
{
    return std::abs (tilt) * (tilt >= 0.0 ? x : 1.0 - x) * maskWeight (x, mask);
}

class Engine
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate > 0.0 ? sampleRate : 48000.0;
        for (int r = 0; r < 5; ++r)
        {
            stft[(std::size_t) r].setDeferred (deferred); // (round 191k-A)
            stft[(std::size_t) r].prepare (frameSizeOf (r));
        }
        // the spectral delay's ring: frames × bins is the same at every resolution (2 · seconds · rate per channel)
        ringCells = (std::size_t) (2.0 * maxDelaySeconds * rate) + (std::size_t) maxFrame * 8;
        ringL.assign (ringCells, {});
        ringR.assign (ringCells, {});
        const auto bins = maxFrame / 2 + 1;
        for (auto* v : { &frozenMagL, &frozenMagR, &frozenDphL, &frozenDphR, &phaseL, &phaseR, &lastPhL, &lastPhR, &lastMag })
            v->assign ((std::size_t) bins * slots, 0.0f);
        delayOffL.assign ((std::size_t) bins, 0);
        delayOffR.assign ((std::size_t) bins, 0);
        sprayL.assign ((std::size_t) bins, 0.0f);
        sprayR.assign ((std::size_t) bins, 0.0f);
        tmpL.assign ((std::size_t) bins, {});
        tmpR.assign ((std::size_t) bins, {});
        dry.assign ((std::size_t) maxLatency, {});
        pad.assign ((std::size_t) maxLatency, {});
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : stft)
        {
            if (deferred) // (round 191k-A: a frame being worked on ends first: the shift's turn and the counts move as below 32)
            {
                Job job { *this, s, fp.data(), fBpm };
                s.finishDeferred (job);
            }
            s.restart();
        }
        std::fill (ringL.begin(), ringL.end(), spectral::cpx {});
        std::fill (ringR.begin(), ringR.end(), spectral::cpx {});
        for (auto& f : freezes)
            f = Freeze {};
        // (round 192b: the last frame's phases and levels, the frozen ones and the shift's turn too: as in a new one)
        for (auto* v : { &frozenMagL, &frozenMagR, &frozenDphL, &frozenDphR, &phaseL, &phaseR, &lastPhL, &lastPhR, &lastMag })
            std::fill (v->begin(), v->end(), 0.0f);
        shiftPhase = 0.0;
        frameIndex = 0;
        sinceFreeze = 0.0;
        refineSlot = -1, refineLeft = 0, refineBest = 0.0f, frameTotal = 0.0f;
        lastFlux = 0.0f;
        manualHeld = false;
        everFrozen = false;
        dryPos = 0;
        padPos = 0;
        std::fill (dry.begin(), dry.end(), std::array<float, 2> {});
        std::fill (pad.begin(), pad.end(), std::array<float, 2> {});
        rng.s = 0x2468aceu;
        for (std::size_t k = 0; k < sprayL.size(); ++k)
            sprayL[k] = rng.uni(), sprayR[k] = rng.uni();
        timesValid = false;
    }
    // always the largest frame's latency (it does not change with Resolution: the smaller frames wait the difference)
    int latency() const noexcept { return deferred ? maxLatency : maxFrame; }

    // Round 191k-A (EffectSlot::engineRev 32, owner decision A2, M-nativeCpu:4.5 / B-Timeprism:2.0): from 32 every frame's
    // work is spread over the next hop (spectral::Stft's deferred mode) and the largest frame's hop is added to the
    // latency (4096 + 1024 samples, reported to PDC): Ultra's 4096-sample frame no longer lands whole in the host block
    // where its hop ends (~88x the other blocks at 128 samples). The output is the one below 32, one hop (1024 samples)
    // later, bit for bit. Before prepare().
    void setRevision (int rev) noexcept { deferred = rev >= 32; }
    bool isDeferred() const noexcept { return deferred; }

    void process (float* l, float* r, int n, const float* p, double bpm) noexcept
    {
        const auto res = resolutionOf (p[resolution]);
        if (res != current)
        {
            if (deferred) // (round 191k-A: the old resolution's frame ends first, as it did whole at its hop below 32)
            {
                Job job { *this, stft[(std::size_t) current], p, bpm };
                stft[(std::size_t) current].finishDeferred (job);
            }
            current = res;
            stft[(std::size_t) res].reset();
            std::fill (ringL.begin(), ringL.end(), spectral::cpx {});
            std::fill (ringR.begin(), ringR.end(), spectral::cpx {});
            for (auto& f : freezes)
                f = Freeze {};
            padPos = 0;
            std::fill (pad.begin(), pad.end(), std::array<float, 2> {});
        }
        auto& s = stft[(std::size_t) res];
        const auto N = s.frameSize();
        const auto dryLen = latency(), padLen = dryLen - s.latency(); // (below 32: maxFrame and maxFrame − N)
        const auto inGain = std::clamp (p[input], 0.0f, 1.0f);
        const auto wet = std::clamp (p[mix], 0.0f, 1.0f);
        const auto dryGain = (float) dryLaw (wet), wetGain = (float) wetLaw (wet);
        for (int pos = 0; pos < n; pos += block)
        {
            const auto c = std::min (block, n - pos);
            float dl[block], dr[block];
            for (int i = 0; i < c; ++i)
            {
                // the dry path, delayed by the reported latency so that dry and wet line up
                auto& d = dry[(std::size_t) dryPos];
                dl[i] = d[0], dr[i] = d[1];
                d = { l[pos + i], r[pos + i] };
                dryPos = (dryPos + 1) % dryLen;
                l[pos + i] *= inGain;
                r[pos + i] *= inGain;
            }
            if (deferred)
            {
                Job job { *this, s, p, bpm };
                s.processDeferred (l + pos, r + pos, c, job);
            }
            else
                s.process (l + pos, r + pos, c, [&] (spectral::cpx* L, spectral::cpx* R) { frame (L, R, s, p, bpm); });
            for (int i = 0; i < c; ++i)
            {
                // a smaller frame waits the difference to the latency
                if (padLen > 0)
                {
                    auto& w = pad[(std::size_t) padPos];
                    const auto wl = w[0], wr = w[1];
                    w = { l[pos + i], r[pos + i] };
                    padPos = (padPos + 1) % padLen;
                    l[pos + i] = wl, r[pos + i] = wr;
                }
                l[pos + i] = l[pos + i] * wetGain + dl[i] * dryGain;
                r[pos + i] = r[pos + i] * wetGain + dr[i] * dryGain;
            }
        }
    }

    // Round 190zk (exact sleep, core/FxSleep.h; TimeprismFx asks): whether n samples of zeros may be skipped with rest()
    // under these settings, the engine having heard nothing but zeros for its sleep guard's hold (every ring, the
    // spectral delay's ring and the accumulators hold zeros). The delay's ring then only ever takes zeros, whose signs
    // no later sum or product can turn into another value (x + ±0 = x, ±0 · y = ±0; the overlap-add starts from +0),
    // so its writes may be left out. The freezer reads the phase (std::arg) of its input, where a zero's sign does
    // count: it may sleep only where it sees the transform itself (before the delay, or no delay), nothing is frozen,
    // held or being refined, and no Sync retrigger would capture (a capture of zeros still starts a freeze).
    bool restable (const float* p) const noexcept
    {
        if (! on (p[freezerOn]))
            return true;
        if (on (p[delayOn]) && on (p[order]))
            return false;
        if (manualHeld || refineLeft > 0)
            return false;
        for (const auto& f : freezes)
            if (f.active)
                return false;
        const auto manual = ! on (p[freezeMode]);
        return manual || ! on (p[freeze]) || ! on (p[retrigger]);
    }
    // Round 190zk: n samples of zeros as process() would run them in that state (restable): the dry and pad rings'
    // positions, the transform's (spectral::Stft::skip) and, per frame it would have run, what moves with time alone —
    // the freezer's clock since the last freeze, the delay's shift phase and the frame count (the ring's slot). Every
    // other state is left as a frame of zeros leaves it: the freezer's last magnitudes / phases and onset value are those
    // the frames of the guard's hold already wrote (the same transform of zeros), the delay times are cached by their key.
    void rest (int n, const float* p) noexcept
    {
        auto& s = stft[(std::size_t) current];
        const auto hop = s.hopSize();
        const auto dryLen = latency(), padLen = dryLen - s.latency();
        dryPos = (int) (((std::int64_t) dryPos + n) % dryLen);
        if (padLen > 0)
            padPos = (int) (((std::int64_t) padPos + n) % padLen);
        if (deferred)
        {
            // (round 191k-A: the frame being worked on ends with its passes run with no spectrum; each new one moves what
            // a skipped frame moves below)
            Job job { *this, s, p, 0.0 };
            s.skipDeferred (n, job, [this, p, hop] {
                if (on (p[freezerOn]))
                    sinceFreeze += hopSeconds (hop);
                if (on (p[delayOn]))
                    turnShift (shiftHz (p[shift]), hop);
                ++frameIndex;
            });
            return;
        }
        const auto frames = s.skip (n);
        const auto fz = on (p[freezerOn]), dl = on (p[delayOn]);
        const auto hz = shiftHz (p[shift]);
        for (int k = 0; k < frames; ++k)
        {
            if (fz)
                sinceFreeze += hopSeconds (hop);
            if (dl)
                turnShift (hz, hop);
            ++frameIndex;
        }
    }

    // Dry/Wet (and the delay's own Dry/Wet): an equal-power crossfade [MEASURED s1 t07: 0.707 / 0.707 at 50 %]
    static double dryLaw (double w) noexcept { return std::cos (w * spectral::pi * 0.5); }
    static double wetLaw (double w) noexcept { return std::sin (w * spectral::pi * 0.5); }

private:
    static constexpr int slots = 8, block = 256;
    static constexpr int maxLatency = maxFrame + maxFrame / 4; // (round 191k-A: the deferred mode's, Ultra's hop added)
    struct Freeze
    {
        bool active = false;
        int slot = 0;
        float level = 0.0f, inStep = 1.0f, outStep = 1.0f;
        double holdLeft = 0.0; // seconds before the fade out starts (crossfade: the interval)
        int stage = 0;          // 0 fading in, 1 holding, 2 fading out
    };

    static float princarg (float x) noexcept
    {
        constexpr auto tp = (float) (2.0 * spectral::pi);
        return x - tp * std::round (x / tp);
    }

    // a new freeze from the current analysis (its magnitudes and true phase advances)
    void capture (const spectral::cpx* L, const spectral::cpx* R, int bins, int hop, int N, double fadeInS, double fadeOutS, double hold,
                  bool envelope) noexcept
    {
        int slot = -1;
        for (int i = 0; i < slots; ++i)
            if (! freezes[(std::size_t) i].active)
            {
                slot = i;
                break;
            }
        if (slot < 0) // all busy: take the quietest
        {
            slot = 0;
            for (int i = 1; i < slots; ++i)
                if (freezes[(std::size_t) i].level < freezes[(std::size_t) slot].level)
                    slot = i;
        }
        if (! envelope) // crossfade mode: the others fade out now
            for (auto& f : freezes)
                if (f.active)
                    f.stage = 2, f.outStep = (float) (hopSeconds (hop) / std::max (fadeInS, hopSeconds (hop)));
        store (slot, L, R, bins, hop, N);
        refineSlot = slot, refineLeft = 4, refineBest = frameTotal;
        auto& f = freezes[(std::size_t) slot];
        f.active = true;
        f.slot = slot;
        f.level = 0.0f;
        f.stage = 0;
        f.inStep = (float) (hopSeconds (hop) / std::max (fadeInS, hopSeconds (hop)));
        f.outStep = (float) (hopSeconds (hop) / std::max (fadeOutS, hopSeconds (hop)));
        f.holdLeft = hold;
    }
    // a freeze's spectrum: magnitudes, true phase advances (from the previous frame's phases) and the phases now
    void store (int slot, const spectral::cpx* L, const spectral::cpx* R, int bins, int hop, int N) noexcept
    {
        auto* mL = frozenMagL.data() + (std::size_t) slot * (std::size_t) bins;
        auto* mR = frozenMagR.data() + (std::size_t) slot * (std::size_t) bins;
        auto* dL = frozenDphL.data() + (std::size_t) slot * (std::size_t) bins;
        auto* dR = frozenDphR.data() + (std::size_t) slot * (std::size_t) bins;
        auto* pL = phaseL.data() + (std::size_t) slot * (std::size_t) bins;
        auto* pR = phaseR.data() + (std::size_t) slot * (std::size_t) bins;
        for (int k = 0; k < bins; ++k)
        {
            const auto expected = (float) (2.0 * spectral::pi * k * hop / N);
            const auto phL = std::arg (L[k]), phR = std::arg (R[k]);
            mL[k] = std::abs (L[k]);
            mR[k] = std::abs (R[k]);
            dL[k] = expected + princarg (phL - lastPhL[(std::size_t) k] - expected);
            dR[k] = expected + princarg (phR - lastPhR[(std::size_t) k] - expected);
            pL[k] = phL;
            pR[k] = phR;
        }
    }
    double hopSeconds (int hop) const noexcept { return (double) hop / rate; }

    void freezer (spectral::cpx* L, spectral::cpx* R, int bins, int hop, int N, const float* p, double bpm) noexcept
    {
        const auto hopS = hopSeconds (hop);
        // the onset detector: the spectral flux (positive magnitude changes), against a threshold set by Sensitivity
        float flux = 0.0f, total = 1.0e-9f;
        for (int k = 1; k < bins; ++k)
        {
            const auto m = std::abs (L[k]) + std::abs (R[k]);
            flux += std::max (0.0f, m - lastMag[(std::size_t) k]);
            total += m;
            lastMag[(std::size_t) k] = m;
        }
        frameTotal = total;
        // a freeze keeps the loudest of its first frames: the onset's body, not its leading edge [MEASURED s1 t20: a set saved
        // frozen holds the kick at −18 dB rms]
        if (refineLeft > 0 && refineSlot >= 0)
        {
            --refineLeft;
            if (total > refineBest)
            {
                refineBest = total;
                store (refineSlot, L, R, bins, hop, N);
            }
        }
        const auto onsetValue = flux / total;
        const auto manual = ! on (p[freezeMode]);
        const auto envelope = on (p[fadeType]);
        const auto fadeInS = fadeInSeconds (p[fadeIn]), fadeOutS = fadeOutSeconds (p[fadeOut]);
        sinceFreeze += hopS;
        if (manual)
        {
            // a freeze switched on waits for sound (a set saved frozen freezes the first thing it hears [MEASURED s1 t20])
            const auto want = on (p[freeze]) && (manualHeld || total > 1.0e-4f * (float) N);
            if (want && ! manualHeld)
                capture (L, R, bins, hop, N, fadeInS, fadeOutS, 1.0e12, false);
            if (! want && manualHeld)
                for (auto& f : freezes)
                    if (f.active)
                        f.stage = 2;
            manualHeld = want;
        }
        else
        {
            const auto sync = on (p[retrigger]);
            const auto every = sync ? (on (p[syncUnits]) ? divisionBeats (stepOf (p[intervalBeats], 22)) * 60.0 / std::max (bpm, 1.0)
                                                         : intervalSeconds (p[interval]))
                                    : 0.0;
            bool trigger = false;
            if (! on (p[freeze])) // (Retrigger runs only while Freeze is on [MEASURED s1 t21: Freeze off passes the input])
                trigger = false;
            else if (sync)
                trigger = sinceFreeze >= every - 0.5 * hopS;
            else
            {
                const auto threshold = 0.6f * std::pow (1.0f - std::clamp (p[sensitivity], 0.0f, 0.999f), 2.0f) + 0.02f;
                trigger = onsetValue > threshold && lastFlux <= threshold && sinceFreeze > 0.05;
                lastFlux = onsetValue;
            }
            if (trigger)
            {
                sinceFreeze = 0.0;
                if (envelope)
                    capture (L, R, bins, hop, N, fadeInS, fadeOutS, 0.0, true);
                else
                {
                    // the cross-fade: a share of the interval (Sync), or the fade-in time itself (Onsets: Live's X-Fade knob shows
                    // Fade In in seconds there [SHOT 190ko dv-st])
                    const auto xf = std::max (hopS, sync ? (double) std::clamp (p[crossfade], 0.0f, 1.0f) * every : fadeInS);
                    capture (L, R, bins, hop, N, xf, xf, 1.0e12, false);
                }
            }
        }
        // the input's phases for the next capture
        for (int k = 0; k < bins; ++k)
            lastPhL[(std::size_t) k] = std::arg (L[k]), lastPhR[(std::size_t) k] = std::arg (R[k]);
        // the output: the input until the first freeze, then the sum of the freezes
        bool any = false;
        for (const auto& f : freezes)
            any = any || f.active;
        if (! any)
        {
            // nothing frozen: the input passes, except while Retrigger waits for its first freeze (silent [MEASURED s2 u01: no
            // sound before the first 0.5 s interval])
            if (manual || ! on (p[freeze]))
                return;
            for (int k = 0; k < bins; ++k)
                L[k] = R[k] = {};
            return;
        }
        everFrozen = true;
        std::fill (tmpL.begin(), tmpL.begin() + bins, spectral::cpx {});
        std::fill (tmpR.begin(), tmpR.begin() + bins, spectral::cpx {});
        for (auto& f : freezes)
        {
            if (! f.active)
                continue;
            switch (f.stage)
            {
                case 0:
                    f.level = std::min (1.0f, f.level + f.inStep);
                    if (f.level >= 1.0f)
                        f.stage = 1;
                    break;
                case 1:
                    f.holdLeft -= hopS;
                    if (f.holdLeft <= 0.0)
                        f.stage = 2;
                    break;
                default:
                    f.level -= f.outStep;
                    if (f.level <= 0.0f)
                    {
                        f.level = 0.0f;
                        f.active = false;
                    }
                    break;
            }
            if (! f.active)
                continue;
            const auto g = f.level;
            const auto o = (std::size_t) f.slot * (std::size_t) bins;
            for (int k = 0; k < bins; ++k)
            {
                auto& pl = phaseL[o + (std::size_t) k];
                auto& pr = phaseR[o + (std::size_t) k];
                pl = princarg (pl + frozenDphL[o + (std::size_t) k]);
                pr = princarg (pr + frozenDphR[o + (std::size_t) k]);
                tmpL[(std::size_t) k] += std::polar (frozenMagL[o + (std::size_t) k] * g, pl);
                tmpR[(std::size_t) k] += std::polar (frozenMagR[o + (std::size_t) k] * g, pr);
            }
        }
        for (int k = 0; k < bins; ++k)
            L[k] = tmpL[(std::size_t) k], R[k] = tmpR[(std::size_t) k];
    }

    // the per-bin delay in frames: Time, then Tilt (towards highs / lows), Spray (a fixed random spread), Mask (which side
    // they act on) and Stereo (left and right apart) [MEASURED s1 t03…t05]
    void delayTimes (int bins, int hop, int N, const float* p, double bpm, int maxFrames) noexcept
    {
        const auto T = delaySeconds (p, bpm);
        const auto tl = tiltOf (p[tilt]), sp = sprayOf (p[spray]), mk = maskOf (p[mask]), st = (double) std::clamp (p[stereo], 0.0f, 1.0f);
        const auto hopS = hopSeconds (hop);
        // (round 190wv, W4 P15: the per-bin delays only when what they are made of changed — not every frame; the same bits)
        const std::array<double, 9> key { T, tl, sp, mk, st, hopS, (double) bins, (double) N, (double) maxFrames };
        if (timesValid && key == timesKey)
            return;
        timesKey = key;
        timesValid = true;
        // Stereo: the right channel's tilt goes to the opposite side and its spray to its own pattern [MEASURED t05: Stereo 1 =
        // tilt +1 left / −1 right; the sprays uncorrelated]
        const auto tiltR = tl * (1.0 - 2.0 * st);
        for (int k = 0; k < bins; ++k)
        {
            const auto hz = std::max (1.0, (double) k * rate / N);
            const auto x = std::clamp (std::log2 (hz / 20.0) / 10.0, 0.0, 1.0);
            const auto w = maskWeight (x, mk);
            const auto sprayLs = sp * w * sprayL[(std::size_t) k];
            const auto sprayRs = sp * w * ((1.0 - st) * sprayL[(std::size_t) k] + st * sprayR[(std::size_t) k]);
            const auto dL = T + tiltOffset (x, tl, mk) + sprayLs, dR = T + tiltOffset (x, tiltR, mk) + sprayRs;
            delayOffL[(std::size_t) k] = std::clamp ((int) std::lround (dL / hopS), 1, maxFrames - 1);
            delayOffR[(std::size_t) k] = std::clamp ((int) std::lround (dR / hopS), 1, maxFrames - 1);
        }
    }

    // The spectral delay: R = shift (W delayed per bin), W = X + Feedback · R, out = the delay's dry / wet of X and R. Shift moves
    // every repeat, the first included [MEASURED s1 t06: a 500 Hz tone's echo at 601 Hz with Shift +100, the repeats at 700,
    // 800 … with Feedback 0.7, each 3.1 dB down]: the read spectrum moves by the nearest whole bin and turns by 2π·Shift·t at the
    // frame's time t, so the moved partial sounds at exactly its frequency + Shift
    void delay (spectral::cpx* L, spectral::cpx* R, int bins, int hop, int N, const float* p, double bpm) noexcept
    {
        const auto maxFrames = (int) (ringCells / (std::size_t) bins);
        delayTimes (bins, hop, N, p, bpm, maxFrames);
        const auto fb = std::clamp (p[feedback], 0.0f, 1.0f);
        const auto dmix = std::clamp (p[delayMix], 0.0f, 1.0f);
        const auto dry = (float) dryLaw (dmix), wet = (float) wetLaw (dmix);
        const auto slot = (std::size_t) (frameIndex % maxFrames);
        const auto hz = shiftHz (p[shift]);
        const auto whole = (int) std::lround (hz * N / rate);
        turnShift (hz, hop);
        const auto turn = std::polar (1.0f, (float) shiftPhase);
        // (round 190wv: the ring's frame wrapped once instead of two divisions per bin; delays are 1 … maxFrames − 1)
        const auto now = (int) (frameIndex % maxFrames);
        for (int k = 0; k < bins; ++k)
        {
            auto fl = now - delayOffL[(std::size_t) k], fr = now - delayOffR[(std::size_t) k];
            fl += fl < 0 ? maxFrames : 0;
            fr += fr < 0 ? maxFrames : 0;
            tmpL[(std::size_t) k] = ringL[(std::size_t) fl * (std::size_t) bins + (std::size_t) k];
            tmpR[(std::size_t) k] = ringR[(std::size_t) fr * (std::size_t) bins + (std::size_t) k];
        }
        for (int k = 0; k < bins; ++k)
        {
            spectral::cpx sl {}, sr {};
            if (whole == 0 && hz == 0.0)
                sl = tmpL[(std::size_t) k], sr = tmpR[(std::size_t) k];
            else if (const auto from = k - whole; from > 0 && from < bins - 1)
                sl = tmpL[(std::size_t) from] * turn, sr = tmpR[(std::size_t) from] * turn;
            ringL[slot * (std::size_t) bins + (std::size_t) k] = L[k] + fb * sl;
            ringR[slot * (std::size_t) bins + (std::size_t) k] = R[k] + fb * sr;
            L[k] = L[k] * dry + sl * wet;
            R[k] = R[k] * dry + sr * wet;
        }
    }

    // the shift's turn per frame (delay(), and rest() for a skipped frame: the same operations)
    void turnShift (double hz, int hop) noexcept
    {
        shiftPhase = std::fmod (shiftPhase + 2.0 * spectral::pi * hz * (double) hop / rate, 2.0 * spectral::pi);
    }

    void frame (spectral::cpx* L, spectral::cpx* R, const spectral::Stft& s, const float* p, double bpm) noexcept
    {
        const auto N = s.frameSize(), hop = s.hopSize(), bins = s.bins();
        const auto fz = on (p[freezerOn]), dl = on (p[delayOn]);
        if (on (p[order]))
        {
            if (dl)
                delay (L, R, bins, hop, N, p, bpm);
            if (fz)
                freezer (L, R, bins, hop, N, p, bpm);
        }
        else
        {
            if (fz)
                freezer (L, R, bins, hop, N, p, bpm);
            if (dl)
                delay (L, R, bins, hop, N, p, bpm);
        }
        ++frameIndex;
    }

    // ---- round 191k-A: the frame in passes (spectral::Stft's deferred mode) ----------------------------------------
    // frame() cut into passes over the bins, each the same operations on the same values in the same order as frame()'s
    // loops (a bin's work never reads another bin's result of the same pass, except where a pass ends first: the
    // delay's reads before its writes, the onset's sums before the freezer's decisions). The settings are the frame's
    // own (the call where its hop ended, as frame() had them). With no spectrum (a skipped frame of zeros) a pass moves
    // only what rest() moves: the delay's shift phase, the freezer's clock; end() counts the frame.
    enum PassKind { delayTimesPass, delayReadPass, delayWritePass, flowPass, phasePass, outPass };
    struct Plan
    {
        int count = 0;
        std::array<PassKind, 8> kind {};
        std::array<int, 8> cost {};
    };
    struct Job
    {
        Engine& e;
        const spectral::Stft& s;
        const float* p;
        double bpm;
        void begin() noexcept { e.frameBegin (s, p, bpm); }
        int passes() const noexcept { return e.plan.count; }
        int passUnits (int) const noexcept { return e.fBins; }
        int passCost (int i) const noexcept { return e.plan.cost[(std::size_t) i]; }
        void pass (spectral::cpx* L, spectral::cpx* R, int i, int k0, int k1) noexcept { e.framePass (L, R, e.plan.kind[(std::size_t) i], k0, k1); }
        void end() noexcept { ++e.frameIndex; }
    };

    void frameBegin (const spectral::Stft& s, const float* p, double bpm) noexcept
    {
        std::copy (p, p + count, fp.begin());
        fBpm = bpm;
        fN = s.frameSize(), fHop = s.hopSize(), fBins = s.bins();
        plan.count = 0;
        const auto add = [this] (PassKind k, int cost) {
            plan.kind[(std::size_t) plan.count] = k;
            plan.cost[(std::size_t) plan.count++] = cost;
        };
        const auto addDelay = [&] {
            const auto hopS = hopSeconds (fHop);
            fMaxFrames = (int) (ringCells / (std::size_t) fBins);
            fKey = { delaySeconds (fp.data(), fBpm), tiltOf (fp[tilt]), sprayOf (fp[spray]), maskOf (fp[mask]),
                     (double) std::clamp (fp[stereo], 0.0f, 1.0f), hopS, (double) fBins, (double) fN, (double) fMaxFrames };
            if (! (timesValid && fKey == timesKey))
                add (delayTimesPass, 300);
            add (delayReadPass, 29);
            add (delayWritePass, 48);
        };
        const auto addFreezer = [&] {
            int active = 0;
            for (const auto& f : freezes)
                active += f.active ? 1 : 0;
            add (flowPass, 80);
            add (phasePass, 275 + (refineLeft > 0 ? 180 : 0));
            add (outPass, 7 + 150 * active);
        };
        const auto fz = on (fp[freezerOn]), dl = on (fp[delayOn]);
        if (on (fp[order]))
        {
            if (dl)
                addDelay();
            if (fz)
                addFreezer();
        }
        else
        {
            if (fz)
                addFreezer();
            if (dl)
                addDelay();
        }
    }

    void framePass (spectral::cpx* L, spectral::cpx* R, PassKind kind, int k0, int k1) noexcept
    {
        const auto N = fN, hop = fHop, bins = fBins;
        const auto* p = fp.data();
        switch (kind)
        {
            case delayTimesPass:
            {
                // delayTimes()'s loop
                if (L == nullptr)
                    return;
                if (k0 == 0)
                    timesKey = fKey, timesValid = true;
                const auto tl = fKey[1], sp = fKey[2], mk = fKey[3], st = fKey[4], hopS = fKey[5], T = fKey[0];
                const auto tiltR = tl * (1.0 - 2.0 * st);
                for (int k = k0; k < k1; ++k)
                {
                    const auto hz = std::max (1.0, (double) k * rate / N);
                    const auto x = std::clamp (std::log2 (hz / 20.0) / 10.0, 0.0, 1.0);
                    const auto w = maskWeight (x, mk);
                    const auto sprayLs = sp * w * sprayL[(std::size_t) k];
                    const auto sprayRs = sp * w * ((1.0 - st) * sprayL[(std::size_t) k] + st * sprayR[(std::size_t) k]);
                    const auto dL = T + tiltOffset (x, tl, mk) + sprayLs, dR = T + tiltOffset (x, tiltR, mk) + sprayRs;
                    delayOffL[(std::size_t) k] = std::clamp ((int) std::lround (dL / hopS), 1, fMaxFrames - 1);
                    delayOffR[(std::size_t) k] = std::clamp ((int) std::lround (dR / hopS), 1, fMaxFrames - 1);
                }
                return;
            }
            case delayReadPass:
            {
                // delay()'s set-up and its reads
                if (k0 == 0)
                {
                    const auto hz = shiftHz (p[shift]);
                    turnShift (hz, hop);
                    if (L == nullptr)
                        return;
                    const auto fb = std::clamp (p[feedback], 0.0f, 1.0f);
                    const auto dmix = std::clamp (p[delayMix], 0.0f, 1.0f);
                    dFb = fb, dDry = (float) dryLaw (dmix), dWet = (float) wetLaw (dmix);
                    dSlot = (std::size_t) (frameIndex % fMaxFrames);
                    dWhole = (int) std::lround (hz * N / rate);
                    dStill = dWhole == 0 && hz == 0.0;
                    dTurn = std::polar (1.0f, (float) shiftPhase);
                    dNow = (int) (frameIndex % fMaxFrames);
                }
                if (L == nullptr)
                    return;
                const auto maxFrames = fMaxFrames, now = dNow;
                const int* const offL = delayOffL.data();
                const int* const offR = delayOffR.data();
                const spectral::cpx* const rL = ringL.data();
                const spectral::cpx* const rR = ringR.data();
                spectral::cpx* const tL = tmpL.data();
                spectral::cpx* const tR = tmpR.data();
                for (int k = k0; k < k1; ++k)
                {
                    auto fl = now - offL[k], fr = now - offR[k];
                    fl += fl < 0 ? maxFrames : 0;
                    fr += fr < 0 ? maxFrames : 0;
                    tL[k] = rL[(std::size_t) fl * (std::size_t) bins + (std::size_t) k];
                    tR[k] = rR[(std::size_t) fr * (std::size_t) bins + (std::size_t) k];
                }
                return;
            }
            case delayWritePass:
            {
                if (L == nullptr)
                    return;
                const auto fb = dFb, dry = dDry, wet = dWet;
                const auto whole = dWhole;
                const auto turn = dTurn;
                const auto still = dStill;
                const spectral::cpx* const tL = tmpL.data();
                const spectral::cpx* const tR = tmpR.data();
                spectral::cpx* const wL = ringL.data() + dSlot * (std::size_t) bins;
                spectral::cpx* const wR = ringR.data() + dSlot * (std::size_t) bins;
                for (int k = k0; k < k1; ++k)
                {
                    spectral::cpx sl {}, sr {};
                    if (still)
                        sl = tL[k], sr = tR[k];
                    else if (const auto from = k - whole; from > 0 && from < bins - 1)
                        sl = tL[from] * turn, sr = tR[from] * turn;
                    wL[k] = L[k] + fb * sl;
                    wR[k] = R[k] + fb * sr;
                    L[k] = L[k] * dry + sl * wet;
                    R[k] = R[k] * dry + sr * wet;
                }
                return;
            }
            case flowPass:
            {
                // freezer()'s onset sums
                if (L == nullptr)
                    return;
                if (k0 == 0)
                    fFlux = 0.0f, fTotal = 1.0e-9f;
                auto flux = fFlux, total = fTotal; // (the same sums in the same order, in registers)
                float* const last = lastMag.data();
                for (int k = std::max (k0, 1); k < k1; ++k)
                {
                    const auto m = std::abs (L[k]) + std::abs (R[k]);
                    flux += std::max (0.0f, m - last[k]);
                    total += m;
                    last[k] = m;
                }
                fFlux = flux, fTotal = total;
                return;
            }
            case phasePass:
            {
                // freezer()'s decisions, then the captures' spectra (store()) and the input's phases
                if (k0 == 0)
                {
                    if (L == nullptr)
                    {
                        sinceFreeze += hopSeconds (hop);
                        return;
                    }
                    decide (bins, hop, N, p, fBpm);
                }
                if (L == nullptr)
                    return;
                float* const lastL = lastPhL.data();
                float* const lastR = lastPhR.data();
                if (storeA < 0 && storeB < 0)
                {
                    for (int k = k0; k < k1; ++k)
                        lastL[k] = std::arg (L[k]), lastR[k] = std::arg (R[k]);
                    return;
                }
                for (int k = k0; k < k1; ++k)
                {
                    const auto phL = std::arg (L[k]), phR = std::arg (R[k]);
                    for (const auto slot : { storeA, storeB })
                    {
                        if (slot < 0)
                            continue;
                        const auto o = (std::size_t) slot * (std::size_t) bins + (std::size_t) k;
                        const auto expected = (float) (2.0 * spectral::pi * k * hop / N);
                        frozenMagL[o] = std::abs (L[k]);
                        frozenMagR[o] = std::abs (R[k]);
                        frozenDphL[o] = expected + princarg (phL - lastPhL[(std::size_t) k] - expected);
                        frozenDphR[o] = expected + princarg (phR - lastPhR[(std::size_t) k] - expected);
                        phaseL[o] = phL;
                        phaseR[o] = phR;
                    }
                    lastL[k] = phL, lastR[k] = phR;
                }
                return;
            }
            case outPass:
            {
                // freezer()'s output: the input, silence, or the sum of the freezes
                if (L == nullptr)
                    return;
                if (k0 == 0)
                {
                    bool any = false;
                    for (const auto& f : freezes)
                        any = any || f.active;
                    outMode = any ? 2 : (! on (p[freezeMode]) || ! on (p[freeze]) ? 0 : 1);
                    sounding = 0;
                    if (any)
                    {
                        everFrozen = true;
                        const auto hopS = hopSeconds (hop);
                        for (std::size_t i = 0; i < freezes.size(); ++i)
                        {
                            auto& f = freezes[i];
                            if (! f.active)
                                continue;
                            stepFade (f, hopS);
                            if (f.active)
                                soundingSlot[(std::size_t) sounding++] = (int) i;
                        }
                    }
                }
                if (outMode == 0)
                    return;
                if (outMode == 1)
                {
                    for (int k = k0; k < k1; ++k)
                        L[k] = R[k] = {};
                    return;
                }
                for (int k = k0; k < k1; ++k)
                {
                    spectral::cpx sumL {}, sumR {};
                    for (int i = 0; i < sounding; ++i)
                    {
                        const auto& f = freezes[(std::size_t) soundingSlot[(std::size_t) i]];
                        const auto g = f.level;
                        const auto o = (std::size_t) f.slot * (std::size_t) bins + (std::size_t) k;
                        auto& pl = phaseL[o];
                        auto& pr = phaseR[o];
                        pl = princarg (pl + frozenDphL[o]);
                        pr = princarg (pr + frozenDphR[o]);
                        sumL += std::polar (frozenMagL[o] * g, pl);
                        sumR += std::polar (frozenMagR[o] * g, pr);
                    }
                    L[k] = sumL, R[k] = sumR;
                }
                return;
            }
        }
    }

    // freezer()'s decisions between its onset sums and its phases (the same order; store() is left to the phase pass:
    // storeA = the refined freeze's slot, storeB = a new capture's)
    void decide (int bins, int hop, int N, const float* p, double bpm) noexcept
    {
        const auto hopS = hopSeconds (hop);
        const auto total = fTotal, flux = fFlux;
        frameTotal = total;
        storeA = storeB = -1;
        if (refineLeft > 0 && refineSlot >= 0)
        {
            --refineLeft;
            if (total > refineBest)
            {
                refineBest = total;
                storeA = refineSlot;
            }
        }
        const auto onsetValue = flux / total;
        const auto manual = ! on (p[freezeMode]);
        const auto envelope = on (p[fadeType]);
        const auto fadeInS = fadeInSeconds (p[fadeIn]), fadeOutS = fadeOutSeconds (p[fadeOut]);
        sinceFreeze += hopS;
        if (manual)
        {
            const auto want = on (p[freeze]) && (manualHeld || total > 1.0e-4f * (float) N);
            if (want && ! manualHeld)
                storeB = captureSlot (hop, fadeInS, fadeOutS, 1.0e12, false);
            if (! want && manualHeld)
                for (auto& f : freezes)
                    if (f.active)
                        f.stage = 2;
            manualHeld = want;
        }
        else
        {
            const auto sync = on (p[retrigger]);
            const auto every = sync ? (on (p[syncUnits]) ? divisionBeats (stepOf (p[intervalBeats], 22)) * 60.0 / std::max (bpm, 1.0)
                                                         : intervalSeconds (p[interval]))
                                    : 0.0;
            bool trigger = false;
            if (! on (p[freeze]))
                trigger = false;
            else if (sync)
                trigger = sinceFreeze >= every - 0.5 * hopS;
            else
            {
                const auto threshold = 0.6f * std::pow (1.0f - std::clamp (p[sensitivity], 0.0f, 0.999f), 2.0f) + 0.02f;
                trigger = onsetValue > threshold && lastFlux <= threshold && sinceFreeze > 0.05;
                lastFlux = onsetValue;
            }
            if (trigger)
            {
                sinceFreeze = 0.0;
                if (envelope)
                    storeB = captureSlot (hop, fadeInS, fadeOutS, 0.0, true);
                else
                {
                    const auto xf = std::max (hopS, sync ? (double) std::clamp (p[crossfade], 0.0f, 1.0f) * every : fadeInS);
                    storeB = captureSlot (hop, xf, xf, 1.0e12, false);
                }
            }
        }
        (void) bins;
    }
    // capture() without its store() (the phase pass stores the spectrum)
    int captureSlot (int hop, double fadeInS, double fadeOutS, double hold, bool envelope) noexcept
    {
        int slot = -1;
        for (int i = 0; i < slots; ++i)
            if (! freezes[(std::size_t) i].active)
            {
                slot = i;
                break;
            }
        if (slot < 0)
        {
            slot = 0;
            for (int i = 1; i < slots; ++i)
                if (freezes[(std::size_t) i].level < freezes[(std::size_t) slot].level)
                    slot = i;
        }
        if (! envelope)
            for (auto& f : freezes)
                if (f.active)
                    f.stage = 2, f.outStep = (float) (hopSeconds (hop) / std::max (fadeInS, hopSeconds (hop)));
        refineSlot = slot, refineLeft = 4, refineBest = frameTotal;
        auto& f = freezes[(std::size_t) slot];
        f.active = true;
        f.slot = slot;
        f.level = 0.0f;
        f.stage = 0;
        f.inStep = (float) (hopSeconds (hop) / std::max (fadeInS, hopSeconds (hop)));
        f.outStep = (float) (hopSeconds (hop) / std::max (fadeOutS, hopSeconds (hop)));
        f.holdLeft = hold;
        return slot;
    }
    // freezer()'s fade step of one freeze per frame
    static void stepFade (Freeze& f, double hopS) noexcept
    {
        switch (f.stage)
        {
            case 0:
                f.level = std::min (1.0f, f.level + f.inStep);
                if (f.level >= 1.0f)
                    f.stage = 1;
                break;
            case 1:
                f.holdLeft -= hopS;
                if (f.holdLeft <= 0.0)
                    f.stage = 2;
                break;
            default:
                f.level -= f.outStep;
                if (f.level <= 0.0f)
                {
                    f.level = 0.0f;
                    f.active = false;
                }
                break;
        }
    }

    bool deferred = false;
    Plan plan;
    std::array<float, count> fp {};
    double fBpm = 120.0;
    int fN = 0, fHop = 0, fBins = 0, fMaxFrames = 1;
    std::array<double, 9> fKey {};
    float fFlux = 0.0f, fTotal = 1.0e-9f;
    float dFb = 0.0f, dDry = 0.0f, dWet = 0.0f;
    std::size_t dSlot = 0;
    int dWhole = 0, dNow = 0;
    bool dStill = true;
    spectral::cpx dTurn {};
    int storeA = -1, storeB = -1;
    int outMode = 0, sounding = 0;
    std::array<int, slots> soundingSlot {};

    double rate = 48000.0;
    std::array<spectral::Stft, 5> stft;
    int current = 3;
    std::size_t ringCells = 0;
    std::vector<spectral::cpx> ringL, ringR, tmpL, tmpR;
    std::vector<float> frozenMagL, frozenMagR, frozenDphL, frozenDphR, phaseL, phaseR, lastPhL, lastPhR, lastMag;
    std::vector<int> delayOffL, delayOffR;
    std::array<double, 9> timesKey {};
    bool timesValid = false; // (delayOffL / R were made from timesKey and the current spray tables)
    std::vector<float> sprayL, sprayR;
    std::array<Freeze, slots> freezes {};
    std::vector<std::array<float, 2>> dry, pad;
    int dryPos = 0, padPos = 0;
    std::int64_t frameIndex = 0;
    double sinceFreeze = 0.0;
    float lastFlux = 0.0f;
    double shiftPhase = 0.0;
    int refineSlot = -1, refineLeft = 0;
    float refineBest = 0.0f, frameTotal = 0.0f;
    bool manualHeld = false, everFrozen = false;
    spectral::Rand rng;
};
} // namespace lynx::timeprism
