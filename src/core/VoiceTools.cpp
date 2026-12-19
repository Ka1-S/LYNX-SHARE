#include "core/VoiceTools.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <vector>

#include "core/Biquad.h"
#include "core/Effects.h"
#include "core/FastMath.h"
#include "core/FxSleep.h"
#include "core/LrCrossover.h"

// REA_rodada119. Literature behind the two engines:
//  - Linkwitz-Riley crossovers and the all-pass compensation that keeps a band split phase-coherent:
//    S. Linkwitz, "Active Crossover Networks for Noncoincident Drivers", JAES 24(1), 1976; the tree / all-pass
//    arrangement as in U. Zölzer (ed.), "DAFX", 2nd ed., ch. 2 (filters) and ch. 4 (dynamics);
//  - multiband downward expansion as a broadband noise reducer (the classic "noise gate per band" scheme of tape
//    noise reduction units and single-ended hiss reducers), with a soft-knee gain computer and log-domain smoothing:
//    D. Giannoulis, M. Massberg, J. D. Reiss, "Digital Dynamic Range Compressor Design — A Tutorial and Analysis",
//    JAES 60(6), 2012 (the same computer, below the threshold);
//  - delay-line pitch shifting with two crossfaded read taps (the "rotating tape head" / Doppler shifter):
//    DAFX ch. 6 (time-segment processing) and J. Dattorro, "Effect Design, Part 2: Delay-Line Modulation and
//    Chorus", JAES 45(10), 1997; doubling by short, slightly detuned delays: the same paper (doubler / chorus);
//  - shelving filters: R. Bristow-Johnson, "Cookbook formulae for audio EQ biquad filter coefficients".

namespace lynx::voicetools
{
namespace
{
constexpr double pi = 3.141592653589793;
constexpr double twoPi = 2.0 * pi;
inline double clamp01 (float v) noexcept { return (double) std::clamp (v, 0.0f, 1.0f); }
inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
inline bool on (float v) noexcept { return v >= 0.5f; }
inline double coef (double ms, double sr) noexcept { return ms <= 0.0 ? 0.0 : std::exp (-1000.0 / (ms * sr)); }

std::string fmt (const char* f, double v)
{
    char b[64];
    std::snprintf (b, sizeof b, f, v);
    return b;
}
std::string hzText (double f) { return f >= 1000.0 ? fmt ("%.2f kHz", f / 1000.0) : fmt ("%.0f Hz", f); }
} // namespace

// =====================================================================================================================
// Quell Denoiser
// =====================================================================================================================
namespace quell
{
double outputDb (float v) noexcept { return -12.0 + 24.0 * clamp01 (v); }

const Tuning& defaultTuning() noexcept
{
    // REA_rodada119 §3: fitted to the reference's band gains on three vocal takes (raw and −12 dB) at Amount 23, 40
    // and 70 % plus sine stairs and tone bursts (tmp/w119/py/qfit.py)
    static const Tuning t = []
    {
        Tuning u;
        const double thr0[bands] { -34.00, -52.00, -43.50, -47.50, -51.00, -65.00 };
        const double thr1[bands] { -21.00, -42.50, -39.00, -40.00, -42.00, -48.50 };
        const double r0[bands] { 8.00, 27.00, 29.00, 26.00, 29.00, 13.50 };
        const double r1[bands] { 25.00, 26.00, 27.50, 26.00, 26.00, 17.50 };
        const double c0[bands] { 0.00, 0.00, 0.00, 0.50, 0.50, 2.30 };
        const double c1[bands] { 1.50, -0.75, 0.25, 0.00, 0.50, 3.20 };
        for (int b = 0; b < bands; ++b)
        {
            u.thr0[b] = thr0[b];
            u.thr1[b] = thr1[b];
            u.range0[b] = r0[b];
            u.range1[b] = r1[b];
            u.floorCut0[b] = c0[b];
            u.floorCut1[b] = c1[b];
        }
        u.slope = 1.40;
        u.knee = 19.00;
        u.detAttackMs = 2.00;
        u.detReleaseMs = 5.00;
        u.openMs = 2.00;
        u.closeMs = 45.00;
        return u;
    }();
    return t;
}

namespace
{
// round 191a-C (CPU, the same bits): reductionDb's values that depend on the band and the Amount alone, worked out once
// per block instead of per band and sample; reduce() is reductionDb's own arithmetic on them, in its order
struct BandLaw
{
    double thr = 0.0, range = 0.0, cut = 0.0, half = 0.0, slope = 1.0, knee = 0.0;

    BandLaw() = default;
    BandLaw (const Tuning& t, int b, double amount) noexcept
    {
        b = std::clamp (b, 0, bands - 1);
        amount = std::clamp (amount, 0.0, 1.0);
        thr = t.thr0[b] + (t.thr1[b] - t.thr0[b]) * amount;
        range = t.range0[b] + (t.range1[b] - t.range0[b]) * amount;
        cut = t.floorCut0[b] + (t.floorCut1[b] - t.floorCut0[b]) * amount;
        half = 0.5 * t.knee;
        slope = t.slope;
        knee = t.knee;
    }

    double reduce (double levelDb) const noexcept
    {
        // soft-knee downward expander: below the knee the reduction grows by `slope` dB per dB
        const auto under = thr - levelDb;
        double r;
        if (under <= -half)
            r = 0.0;
        else if (under >= half || knee <= 0.0)
            r = slope * under;
        else
            r = slope * (under + half) * (under + half) / (2.0 * knee);
        return std::min (range, std::max (0.0, r)) + cut;
    }
};
} // namespace

double reductionDb (const Tuning& t, int b, double levelDb, double amount) noexcept
{
    return BandLaw (t, b, amount).reduce (levelDb);
}

namespace
{
// ---- the matched engine (round 124) ---------------------------------------------------------------------------------
// [EXEC] black-box measurements of the official NS1 trial (docs/analise/REA_rodada124.md §6), our own code:
// - at amount 0 its output is the input through two all-passes: RBJ 60.07 Hz Q 1.0 and 16 kHz Q 0.90 (0.08° RMS);
// - the bands' gains act on top of that without adding latency: the band below 60 Hz and the band above 16 kHz as
//   gain-reduced parts of the split, the middle as a cascade of peaking cuts (0 dB = exactly transparent);
// - each band: linked power detector, a downward expander (threshold / range move with the amount, soft knee), one
//   loud band also opens its neighbours (spread), fast opening, slower closing; static shelves by amount.
// The parameters were fitted on her takes and pink noise at her four NS1 settings (tmp/vm124/ns/nsmodel.cpp).
// Not reproduced: the reference's slow adaptation to steady noise (seconds), which mostly matters on test noise.
namespace fitted
{
struct Fit
{
    int bands = 7;
    double f0 = 173.0000, step = 1.0, q = 1.2300;
    double t0 = -39.9100, t1 = -30.8000, r0 = 182.1000, r1 = -57.0900; // range clamped to 15 … 60 dB
    double lowCut0 = -1.1780, lowCut1 = 16.0600, highCut0 = 2.3640, highCut1 = 4.0990;
    double slope = 0.4462, knee = 39.1100, spread = 10.2100, detA = 0.6090, detR = 2.9100, open = 3.0050, close = 26.7000;
    double tOff[9] { -0.3251, -0.0701, 0.2107, 0.2187, 0.1810, -0.0680, -0.1600, 0.0210, -0.6890 };
    double lsF = 68.550, lsG0 = -0.0337, lsG1 = 0.0399, hsF = 9000.0, hsG0 = -3.0, hsG1 = -3.0; // the static HF slope, the same for every amount (measured 0.15 … 0.8)
};
const Fit fit;

struct Bq
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};
    void set (double B0, double B1, double B2, double A0, double A1, double A2) noexcept { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }
    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }
    double run (double x, int c) noexcept
    {
        const auto y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return y;
    }
    void ap (double sr, double fc, double qq) noexcept { const auto w = twoPi * fc / sr, a = std::sin (w) / (2 * qq), c = std::cos (w); set (1 - a, -2 * c, 1 + a, 1 + a, -2 * c, 1 - a); }
    // round 190mg (ns1): the first-order all-pass (bilinear, corner prewarped)
    void ap1 (double sr, double fc) noexcept { const auto K = std::tan (0.5 * twoPi * fc / sr); set (K - 1, K + 1, 0, K + 1, K - 1, 0); }
    void lp (double sr, double fc, double qq) noexcept { const auto w = twoPi * fc / sr, a = std::sin (w) / (2 * qq), c = std::cos (w); set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
    void bp (double sr, double fc, double qq) noexcept { const auto w = twoPi * fc / sr, a = std::sin (w) / (2 * qq), c = std::cos (w); set (a, 0, -a, 1 + a, -2 * c, 1 - a); }
    void shelf (double sr, double fc, double g, bool high) noexcept
    {
        const auto A = std::pow (10.0, g / 40.0), w = twoPi * fc / sr, cw = std::cos (w), al = std::sin (w) / (2 * 0.7071), sq = 2 * std::sqrt (A) * al;
        if (high)
            set (A * ((A + 1) + (A - 1) * cw + sq), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sq), (A + 1) - (A - 1) * cw + sq, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sq);
        else
            set (A * ((A + 1) - (A - 1) * cw + sq), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sq), (A + 1) + (A - 1) * cw + sq, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sq);
    }
};

class Engine
{
public:
    static constexpr int maxBands = 7;
    void prepare (double rate) noexcept
    {
        sr = rate;
        ap1.ap (sr, 60.0658, 0.9998);
        ap2.ap (sr, 16000.0, 0.8992);
        lpA.lp (sr, 60.0658, 0.9998);
        lpB = lpA;
        ap2low.ap (sr, 16000.0, 0.8992);
        lp2A.lp (sr, 16000.0, 0.8992);
        lp2B = lp2A;
        for (int b = 0; b < fit.bands; ++b)
            detector[(std::size_t) b].bp (sr, centre (b), fit.q);
        designedAmount = -1.0;
        trackDesigned = nullptr; // the tracker's coefficients follow the rate too
        reset();
    }
    void reset() noexcept
    {
        for (auto* f : { &ap1, &ap2, &lpA, &lpB, &ap2low, &lp2A, &lp2B, &lsh, &hsh })
            f->reset();
        for (auto& f : detector)
            f.reset();
        for (auto& f : peaking)
            f.reset();
        env.fill (0.0);
        gdb.fill (0.0);
        smoothPow.fill (0.0);
        trackEnv.fill (0.0);
        for (auto& f : trackBand)
            f.reset();
        curMin.fill (1e30);
        ringMin.fill (1e30);
        for (auto& ring : subMin)
            ring.fill (1e30);
        subPos = subHead = blockPos = 0;
        blockPow.fill (0.0);
        trackRed.fill (0.0);
    }
    // in place; returns the mean reduction (dB) of the block for the meter. `tr` = the noise-floor tracker (round
    // 190dp), nullptr = round 124's fixed thresholds (bit for bit)
    double process (float* l, float* r, int n, double amt, bool listenOnly, float out, const Track* tr = nullptr, bool zero = false) noexcept
    {
        // round 190lf (zeroLaw): the engine's share over the bare all-pass pair (1 = the engine alone, as before)
        const auto wet = zero && amt < zeroFade ? std::max (0.0, amt) / zeroFade : 1.0;
        if (tr != nullptr && (tr != trackDesigned || amt != trackAmount))
            designTrack (*tr, amt);
        const int nb = fit.bands + 2;
        if (amt != designedAmount)
        {
            designedAmount = amt;
            for (int b = 0; b < nb; ++b)
            {
                threshold[(std::size_t) b] = fit.t0 + (fit.t1 - fit.t0) * amt + fit.tOff[b];
                range[(std::size_t) b] = std::clamp (fit.r0 + (fit.r1 - fit.r0) * amt, 15.0, 60.0);
                staticCut[(std::size_t) b] = b == 0 ? fit.lowCut0 + (fit.lowCut1 - fit.lowCut0) * amt
                                           : (b == nb - 1 ? fit.highCut0 + (fit.highCut1 - fit.highCut0) * amt : 0.0);
            }
            lsh.shelf (sr, fit.lsF, fit.lsG0 + (fit.lsG1 - fit.lsG0) * amt, false);
            hsh.shelf (sr, fit.hsF, fit.hsG0 + (fit.hsG1 - fit.hsG0) * amt, true);
        }
        const auto ea = coef (fit.detA, sr), er = coef (fit.detR, sr), go = coef (fit.open, sr), gc = coef (fit.close, sr);
        double sumRed = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double xs[2] { l[i], r[i] };
            double a[2], low[2], high[2], bandSig[maxBands][2];
            for (int c = 0; c < 2; ++c)
            {
                const auto t = ap1.run (xs[c], c);
                a[c] = ap2.run (t, c);
                low[c] = ap2low.run (lpB.run (lpA.run (xs[c], c), c), c);
                high[c] = a[c] - lp2B.run (lp2A.run (t, c), c);
                for (int b = 0; b < fit.bands; ++b)
                    bandSig[b][c] = detector[(std::size_t) b].run (a[c], c);
            }
            double lev[maxBands + 2];
            const auto pw = [] (double u0, double u1) { return 0.5 * (u0 * u0 + u1 * u1); };
            for (int b = 0; b < nb; ++b)
            {
                const auto p = b == 0 ? pw (low[0], low[1]) : (b == nb - 1 ? pw (high[0], high[1]) : pw (bandSig[b - 1][0], bandSig[b - 1][1]));
                auto& e = env[(std::size_t) b];
                e = p > e ? p + (e - p) * ea : p + (e - p) * er;
                lev[b] = 10.0 * std::log10 (e + 1e-30) + 3.0103;
                if (tr != nullptr)
                {
                    // the tracker's own narrower band on the channels' mean (round 190dp), its power summed over the block
                    if (narrow && b >= 1 && b <= fit.bands)
                    {
                        const auto u = trackBand[(std::size_t) b - 1].run (0.5 * (a[0] + a[1]), 0);
                        blockPow[(std::size_t) b] += u * u;
                    }
                    else
                        blockPow[(std::size_t) b] += p;
                }
            }
            if (tr != nullptr && ++blockPos >= trackBlock)
                trackStep (*tr, nb, lev);
            for (int b = 0; b < nb; ++b)
            {
                auto level = lev[b];
                if (b >= 1 && b <= fit.bands)
                    for (int j = 1; j <= fit.bands; ++j)
                        if (j != b)
                            level = std::max (level, lev[j] - fit.spread * std::abs (j - b));
                const auto d = threshold[(std::size_t) b] - level;
                double red;
                if (d <= -fit.knee / 2)
                    red = 0.0;
                else if (d >= fit.knee / 2)
                    red = fit.slope * d;
                else
                {
                    const auto u = d + fit.knee / 2;
                    red = fit.slope * u * u / (2 * fit.knee);
                }
                auto reduce = std::min (range[(std::size_t) b], red);
                if (tr != nullptr)
                    reduce = std::max (reduce, trackRed[(std::size_t) b]); // round 190dp: the floor's expander
                const auto target = -(reduce + staticCut[(std::size_t) b]);
                auto& g = gdb[(std::size_t) b];
                g = target > g ? target + (g - target) * go : target + (g - target) * gc;
            }
            for (int b = 0; b < fit.bands; ++b)
            {
                const auto w = twoPi * centre (b) / sr, al = std::sin (w) / (2 * fit.q), cw = std::cos (w), A = std::pow (10.0, gdb[(std::size_t) b + 1] / 40.0);
                peaking[(std::size_t) b].set (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
            }
            const auto gl = std::pow (10.0, gdb[0] / 20.0), gh = std::pow (10.0, gdb[(std::size_t) nb - 1] / 20.0);
            for (int c = 0; c < 2; ++c)
            {
                auto o = a[c] - (1.0 - gl) * low[c] - (1.0 - gh) * high[c];
                for (int b = 0; b < fit.bands; ++b)
                    o = peaking[(std::size_t) b].run (o, c);
                o = hsh.run (lsh.run (o, c), c);
                if (wet < 1.0)
                    o = a[c] + (o - a[c]) * wet; // round 190lf: 0 % = exactly the all-pass pair
                // Listen: what is taken away (the open chain minus the processed one)
                const auto y = listenOnly ? a[c] - o : o;
                (c == 0 ? l[i] : r[i]) = (float) y * out;
            }
            double red = 0.0;
            for (int b = 0; b < nb; ++b)
                red -= gdb[(std::size_t) b];
            sumRed += red / nb;
        }
        return n > 0 ? sumRed / n : 0.0;
    }

private:
    void designTrack (const Track& t, double amt) noexcept
    {
        trackDesigned = &t;
        trackAmount = amt;
        const auto blockRate = sr / trackBlock;
        smoothK = coef (t.smoothMs, blockRate);
        blockA = coef (fit.detA, blockRate);
        blockR = coef (fit.detR, blockRate);
        subLength = std::max (1, (int) std::lround (t.windowS * sr / subWindows));
        trackOff = t.off0 + (t.off1 - t.off0) * std::pow (std::clamp (amt, 0.0, 1.0), t.offPow);
        trackRange = std::max (0.0, t.range0 + (t.range1 - t.range0) * amt);
        trackGain = std::pow (10.0, 0.1 * (t.bias + trackOff));
        kneeRatio = std::pow (10.0, 0.1 * 0.5 * t.knee);
        narrow = t.q > 0.0;
        if (narrow)
            for (int b = 0; b < fit.bands; ++b)
                trackBand[(std::size_t) b].bp (sr, centre (b), t.q);
    }
    // round 190dp: one block of the tracker (every `trackBlock` samples: the block's mean band power is smoothed, its
    // running minimum kept, the floor's own soft-knee expander evaluated; the gains still move every sample)
    void trackStep (const Track& t, int nb, const double* lev) noexcept
    {
        blockPos = 0;
        for (int b = 0; b < nb; ++b)
        {
            const auto p = blockPow[(std::size_t) b] * (1.0 / trackBlock);
            blockPow[(std::size_t) b] = 0.0;
            auto& sm = smoothPow[(std::size_t) b];
            sm = p + (sm - p) * smoothK;
            auto& cm = curMin[(std::size_t) b];
            cm = std::min (cm, sm);
            auto& en = trackEnv[(std::size_t) b];
            en = p > en ? p + (en - p) * blockA : p + (en - p) * blockR;
            // the expander, in power ratios (a level well above the threshold costs no logarithm)
            const auto lowest = std::min (cm, ringMin[(std::size_t) b]);
            const auto thr = std::max (2.0 * lowest + 2e-30, 1e-12) * trackGain; // the floor (a sine's peak) + bias + off
            const auto mid = b >= 1 && b <= fit.bands;
            const auto here = narrow || ! mid ? 2.0 * en + 2e-30 : std::pow (10.0, 0.1 * lev[b]);
            const auto dt = here >= thr * kneeRatio ? -t.knee : 10.0 * std::log10 (thr / here);
            double rt;
            if (dt <= -t.knee / 2)
                rt = 0.0;
            else if (dt >= t.knee / 2 || t.knee <= 0.0)
                rt = t.slope * dt;
            else
            {
                const auto u = dt + t.knee / 2;
                rt = t.slope * u * u / (2 * t.knee);
            }
            trackRed[(std::size_t) b] = std::min (trackRange, std::max (0.0, rt));
        }
        if ((subPos += trackBlock) >= subLength)
        {
            // a sub-window ends: its minimum joins the window's, the oldest leaves
            subPos = 0;
            for (int b = 0; b < nb; ++b)
            {
                auto& ring = subMin[(std::size_t) b];
                ring[(std::size_t) subHead] = curMin[(std::size_t) b];
                curMin[(std::size_t) b] = 1e30;
                auto lo = 1e30;
                for (const auto m : ring)
                    lo = std::min (lo, m);
                ringMin[(std::size_t) b] = lo;
            }
            subHead = (subHead + 1) % subWindows;
        }
    }
    double centre (int b) const noexcept { return fit.f0 * std::pow (2.0, b * fit.step); }
    // round 190dp: the tracker's state (smoothed band power, the running sub-window minimum, the last sub-windows')
    const Track* trackDesigned = nullptr;
    static constexpr int trackBlock = 16;
    double trackAmount = -1.0, smoothK = 0.0, blockA = 0.0, blockR = 0.0, trackOff = 0.0, trackRange = 0.0, trackGain = 1.0, kneeRatio = 1.0;
    int subLength = 1, subPos = 0, subHead = 0, blockPos = 0;
    std::array<double, maxBands + 2> smoothPow {}, curMin {}, ringMin {}, trackEnv {}, blockPow {}, trackRed {}; // power (linear), dB
    std::array<Bq, maxBands> trackBand;
    bool narrow = false;
    std::array<std::array<double, subWindows>, maxBands + 2> subMin {};
    double sr = 48000.0, designedAmount = -1.0;
    Bq ap1, ap2, lpA, lpB, ap2low, lp2A, lp2B, lsh, hsh;
    std::array<Bq, maxBands> detector, peaking;
    std::array<double, maxBands + 2> env {}, gdb {}, threshold {}, range {}, staticCut {};
};
} // namespace fitted

// ---- the NS1 law (round 190mg ns1) ------------------------------------------------------------------------------------
// [REA of the NS1 trial's DSP for the structure only; every number fitted on our own probes and renders of the trial,
// docs/analise/REA_rodada190mg_ns1.md] Zero latency, per sample:
// - front end: two complementary all-pass splits in cascade (a first- and a second-order all-pass: low part = their
//   half sum, high part = their half difference), the low part of the first (at the low corner) and the high part of
//   the second (at the high corner) multiplied by the cut; at cut 0 dB each split is exactly its second-order all-pass;
// - six bands (centres from the low to the high corner, geometric), each three cascaded Regalia–Mitra sections
//   y = (x + A x) / 2 + g (x − A x) / 2 on the same all-pass A, one gain g per band (g = 1: exactly transparent);
// - per band, from the mid signal: a band-pass detector, rectified; a noise floor that slews up / down by fixed dB per
//   second (frozen under a gate), a level follower that slews the same way, a threshold between floor and level
//   (the layout's position), kept within fixed distances above the floor, lifted while a voice-activity flag says
//   "pause"; a soft weight w = T⁴ / (e⁴ + T⁴), the gain 1 − (1 − g_min) w², opening / closing smoothing.
namespace ns1
{
struct Fit // (the fitted values: lowFit / highFit below, in this field order)
{
    double q1;                       // the low split's second-order Q
    double depthDb, bandQ;           // the cut at a band centre (dB, the three sections together); the RM all-passes' Q
    double detQ, detScale;           // the detector: two band-passes of this Q in cascade; its input scale
    double floorUp, floorDown, gateDb, levUp, levDown; // floor / level slews (dB per second), the floor's gate (dBFS)
    double aboveDb, capDb, ktDb;     // the threshold: at least / at most this far over the floor (dB); its scale (dB)
    double openMs, closeMs;          // gain smoothing
    double vadDb, vadBoostDb, vadHoldMs, vadLo, vadHi; // the pause flag: band over its floor (dB), lift (dB), hold, range (Hz)
    double floorInitDb;              // floor / level start (dBFS)
    double absAtt, absRel;           // the rectified detector's envelope (ms; release 0 = none)
};
// fitted at 20 … 50 % (the three measured settings share one set) and at 100 %; in between, each value linearly
constexpr Fit lowFit { 1, 8.5, 0.7, 2.7, 0.5, 0.75, 13, -80, 118600, 32, 9, 21, -10, 3.4, 38, 23, 3, 60, 100, 998, -70, 0, 0 };
constexpr Fit highFit { 1, 9.9, 0.5, 1.2, 0.5, 1.5, 47, -80, 118600, 38, 9, 25, 1, 2.4, 30, 36, 3, 60, 100, 998, -60, 0.1, 0.5 };
inline Fit fitAt (double amt) noexcept
{
    const auto t = std::clamp ((amt - 0.5) / 0.5, 0.0, 1.0);
    if (t <= 0.0)
        return lowFit;
    const auto mix = [t] (double a, double b) { return a + (b - a) * t; };
    Fit f;
    f.q1 = mix (lowFit.q1, highFit.q1);
    f.depthDb = mix (lowFit.depthDb, highFit.depthDb);
    f.bandQ = mix (lowFit.bandQ, highFit.bandQ);
    f.detQ = mix (lowFit.detQ, highFit.detQ);
    f.detScale = mix (lowFit.detScale, highFit.detScale);
    f.floorUp = mix (lowFit.floorUp, highFit.floorUp);
    f.floorDown = mix (lowFit.floorDown, highFit.floorDown);
    f.gateDb = mix (lowFit.gateDb, highFit.gateDb);
    f.levUp = mix (lowFit.levUp, highFit.levUp);
    f.levDown = mix (lowFit.levDown, highFit.levDown);
    f.aboveDb = mix (lowFit.aboveDb, highFit.aboveDb);
    f.capDb = mix (lowFit.capDb, highFit.capDb);
    f.ktDb = mix (lowFit.ktDb, highFit.ktDb);
    f.openMs = mix (lowFit.openMs, highFit.openMs);
    f.closeMs = mix (lowFit.closeMs, highFit.closeMs);
    f.vadDb = mix (lowFit.vadDb, highFit.vadDb);
    f.vadBoostDb = mix (lowFit.vadBoostDb, highFit.vadBoostDb);
    f.vadHoldMs = mix (lowFit.vadHoldMs, highFit.vadHoldMs);
    f.vadLo = mix (lowFit.vadLo, highFit.vadLo);
    f.vadHi = mix (lowFit.vadHi, highFit.vadHi);
    f.floorInitDb = mix (lowFit.floorInitDb, highFit.floorInitDb);
    f.absAtt = mix (lowFit.absAtt, highFit.absAtt);
    f.absRel = mix (lowFit.absRel, highFit.absRel);
    return f;
}
constexpr int nb = 6, sections = 3;

class Engine
{
public:
    void prepare (double rate) noexcept
    {
        sr = rate;
        designedAmount = -1.0;
        reset();
    }
    void reset() noexcept
    {
        for (auto* f : { &s1a1, &s1a2, &s2a1, &s2a2 })
            f->reset();
        for (auto& row : rm)
            for (auto& f : row)
                f.reset();
        for (auto& f : det)
            f.reset();
        for (auto& f : det2)
            f.reset();
        const auto init = std::pow (10.0, fitAt (designedAmount < 0.0 ? 0.0 : designedAmount).floorInitDb / 20.0);
        floorv.fill (init);
        lev.fill (init);
        gain.fill (1.0);
        env.fill (0.0);
        noiseCount = 0;
        flag = 1.0;
    }
    // in place; returns the mean reduction (dB) of the block for the meter
    double process (float* l, float* r, int n, double amt, bool listenOnly, float out) noexcept
    {
        if (amt != designedAmount)
            design (amt);
        double sumRed = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double xs[2] { l[i], r[i] };
            double w[2];
            for (int c = 0; c < 2; ++c)
            {
                const auto a1 = s1a1.run (xs[c], c), a2 = s1a2.run (xs[c], c);
                const auto u = 0.5 * (a2 - a1) + gLow * 0.5 * (a2 + a1);
                const auto b1 = s2a1.run (u, c), b2 = s2a2.run (u, c);
                w[c] = 0.5 * (b2 + b1) + gHigh * 0.5 * (b2 - b1);
            }
            const auto mid = 0.5 * (w[0] + w[1]) * detScale;
            double e[nb];
            for (int b = 0; b < nb; ++b)
            {
                const auto ad = std::abs (det2[(std::size_t) b].run (det[(std::size_t) b].run (mid, 0), 0));
                if (useEnv)
                {
                    auto& v = env[(std::size_t) b];
                    v = ad > v ? ad + (v - ad) * envA : ad + (v - ad) * envR;
                    e[b] = v + 1e-9;
                }
                else
                    e[b] = ad + 1e-9;
            }
            // the voice flag: a band of its range over its floor -> voice; else, after the hold, a pause
            bool voice = false;
            for (int b = 0; b < nb; ++b)
                if (vadBand[(std::size_t) b] && e[b] > floorv[(std::size_t) b] * vadK)
                    voice = true;
            if (voice)
            {
                noiseCount = 0;
                flag = 1.0;
            }
            else if (++noiseCount >= holdN)
            {
                noiseCount = holdN;
                flag = boost;
            }
            double red = 0.0;
            for (int b = 0; b < nb; ++b)
            {
                auto& fl = floorv[(std::size_t) b];
                auto& lv = lev[(std::size_t) b];
                const auto level = lv;
                if (e[b] >= gate)
                {
                    fl *= e[b] > fl ? up : down;
                    lv *= e[b] > level ? lu : ld;
                }
                const auto thr = fl + position * (level - fl);
                const auto T = std::max (aboveK * fl, std::min (kT * thr, capK * fl)) * flag;
                const auto t2 = T * T, q2 = e[b] * e[b], T4 = t2 * t2;
                const auto wt = T4 / (q2 * q2 + T4);
                const auto target = 1.0 - (1.0 - gmin) * wt * wt;
                auto& g = gain[(std::size_t) b];
                g = target > g ? target + (g - target) * go : target + (g - target) * gc;
                red += g;
            }
            for (int c = 0; c < 2; ++c)
            {
                auto y = w[c];
                for (int b = 0; b < nb; ++b)
                    for (int k = 0; k < sections; ++k)
                    {
                        const auto A = rm[(std::size_t) b][(std::size_t) k].run (y, c);
                        y = 0.5 * (y + A) + gain[(std::size_t) b] * 0.5 * (y - A);
                    }
                // Listen: what is taken away (the open chain minus the processed one)
                const auto v = listenOnly ? w[c] - y : y;
                (c == 0 ? l[i] : r[i]) = (float) v * out;
            }
            sumRed += red;
        }
        // the meter: the mean band cut at the centres (dB)
        const auto meanGain = n > 0 ? sumRed / (n * nb) : 1.0;
        return -20.0 * sections * std::log10 (std::max (1e-6, meanGain));
    }

private:
    void design (double amt) noexcept
    {
        const bool first = designedAmount < 0.0;
        designedAmount = amt;
        const auto lay = ns1Layout (amt);
        const auto fit = fitAt (amt);
        s1a1.ap1 (sr, lay.minFc);
        s1a2.ap (sr, lay.minFc, fit.q1);
        s2a1.ap1 (sr, std::min (lay.maxFc, 0.49 * sr));
        s2a2.ap (sr, std::min (lay.maxFc, 0.49 * sr), lay.q2);
        gLow = gHigh = dbToGain (lay.cutDb);
        position = lay.position;
        // the depth fades in up to the first measured setting (20 %)
        const auto depth = fit.depthDb * std::min (1.0, std::max (0.0, amt) / zeroFade);
        gmin = std::pow (10.0, -depth / (20.0 * sections));
        for (int b = 0; b < nb; ++b)
        {
            const auto fc = std::min (lay.minFc * std::pow (lay.maxFc / lay.minFc, b / (nb - 1.0)), 0.45 * sr);
            for (auto& f : rm[(std::size_t) b])
                f.ap (sr, fc, fit.bandQ);
            det[(std::size_t) b].bp (sr, fc, fit.detQ);
            det2[(std::size_t) b].bp (sr, fc, fit.detQ);
            vadBand[(std::size_t) b] = fc >= fit.vadLo && fc <= fit.vadHi;
        }
        const auto ln10_20 = std::log (10.0) / 20.0;
        up = std::exp (ln10_20 * fit.floorUp / sr);
        down = std::exp (-ln10_20 * fit.floorDown / sr);
        lu = std::exp (ln10_20 * fit.levUp / sr);
        ld = std::exp (-ln10_20 * fit.levDown / sr);
        go = coef (fit.openMs, sr);
        gc = coef (fit.closeMs, sr);
        holdN = std::max (1, (int) std::lround (fit.vadHoldMs * 0.001 * sr));
        detScale = fit.detScale;
        useEnv = fit.absRel > 0.0;
        envA = coef (fit.absAtt, sr);
        envR = coef (fit.absRel, sr);
        gate = std::pow (10.0, fit.gateDb / 20.0);
        aboveK = std::pow (10.0, fit.aboveDb / 20.0);
        capK = std::pow (10.0, fit.capDb / 20.0);
        kT = std::pow (10.0, fit.ktDb / 20.0);
        vadK = std::pow (10.0, fit.vadDb / 20.0);
        boost = std::pow (10.0, fit.vadBoostDb / 20.0);
        if (first)
        {
            const auto init = std::pow (10.0, fit.floorInitDb / 20.0);
            floorv.fill (init);
            lev.fill (init);
        }
    }
    double sr = 48000.0, designedAmount = -1.0;
    double up = 1.0, down = 1.0, lu = 1.0, ld = 1.0, go = 0.0, gc = 0.0, gLow = 1.0, gHigh = 1.0, position = 0.0, gmin = 1.0;
    double gate = 0.0, aboveK = 1.0, capK = 1.0, kT = 1.0, vadK = 1.0, boost = 1.0, flag = 1.0, detScale = 0.5, envA = 0.0, envR = 0.0;
    bool useEnv = false;
    int holdN = 1, noiseCount = 0;
    fitted::Bq s1a1, s1a2, s2a1, s2a2;
    std::array<std::array<fitted::Bq, sections>, nb> rm;
    std::array<fitted::Bq, nb> det, det2;
    std::array<double, nb> floorv {}, lev {}, gain {}, env {};
    std::array<bool, nb> vadBand {};
};
} // namespace ns1

class Quell final : public Effect
{
public:
    explicit Quell (const Tuning& t, const Track* tr = nullptr) : tuning (t), track (tr != nullptr ? *tr : measuredTrack())
    {
        refreshPairs();
    }

    void prepare (double sampleRate) noexcept override
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        for (int k = 0; k < bands - 1; ++k)
        {
            splitters[(std::size_t) k].design (sr, split[k], 24);
            for (auto& a : comp[(std::size_t) k])
                a.design (sr, split[k], 24);
        }
        detA = coef (tuning.detAttackMs, sr);
        detR = coef (tuning.detReleaseMs, sr);
        openC = coef (tuning.openMs, sr);
        closeC = coef (tuning.closeMs, sr);
        restGuard.prepare (sr); // round 190zk
        refreshPairs(); // (round 191a-C)
        reset();
    }

    void reset() noexcept override
    {
        for (auto& s : splitters)
            s.reset();
        for (auto& row : comp)
            for (auto& a : row)
                a.reset();
        power.fill (0.0);
        gainDb.fill (0.0);
        ns1On = false; // round 190mg: the NS1 law's engine restarts (prepared again at the current rate)
        restGuard.reset(); // round 190zk
    }

    // Round 190zk (exact sleep, core/FxSleep.h): the classic engine (Matched off, the default) at rest — every split and
    // all-pass state zero (either sign: a zero state only ever meets a zero input or is added to a non-zero product) and
    // every band's power +0 — turns zeros in into zeros out (+0: the band sums start at +0). What still moves with time
    // alone is each band's gain gliding to the target of a −300 dB level and the meters; a skipped block replays those
    // with the loop's own operations (rest()). The matched / NS1 engines never sleep: a skip there runs the block.
    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0);
        if (restPass.skip() && ! on (p[matched]))
        {
            rest (n, p);
            return;
        }
        const auto amt = clamp01 (p[amount]);
        const bool listenOnly = on (p[listen]);
        const auto out = (float) dbToGain (outputDb (p[output]));
        if (on (p[matched]))
        {
            // round 190mg (ns1): the NS1 law above 0 % (and from then on, so that automation down to 0 stays continuous).
            // Round 190mm (owner, 11-19): Amount 0 runs the NS1 engine's own open all-pass pair too (refcap182's 0 % mix
            // −54 → −76 dB ESR); the zero law and the NS1 law are both unreleased, so no saved project changes
            if (on (p[ns1Law]))
            {
                if (! ns1On)
                {
                    ns1Engine.prepare (sr);
                    ns1On = true;
                }
                const auto red = ns1Engine.process (l, r, n, amt, listenOnly, out);
                meter[0].store ((float) std::clamp (red / 30.0, 0.0, 1.0), std::memory_order_relaxed);
                return;
            }
            ns1On = false;
            if (! matchedOn)
            {
                matchedEngine.prepare (sr);
                matchedOn = true;
            }
            const auto red = matchedEngine.process (l, r, n, amt, listenOnly, out, on (p[law]) ? &track : nullptr, on (p[zeroLaw]));
            meter[0].store ((float) std::clamp (red / 30.0, 0.0, 1.0), std::memory_order_relaxed);
            return;
        }
        matchedOn = false;
        std::array<double, bands> sumRed {};
        std::array<BandLaw, bands> law; // round 191a-C: reductionDb's per-block part (the same bits)
        for (int b = 0; b < bands; ++b)
            law[(std::size_t) b] = BandLaw (tuning, b, amt);
        const bool fast = engineRev >= 10;
        for (int i = 0; i < n; ++i)
        {
            float band[2][bands];
           #if LYNX_BIQUAD_SSE2
            // round 190zk (CPU, the same samples): both channels' splits side by side (LrSplit::run2 / allpass2)
            {
                auto rest = _mm_setr_ps (l[i], r[i], 0.0f, 0.0f);
                alignas (16) float lanes[4];
                for (int k = 0; k < bands - 1; ++k)
                {
                    __m128 lo, hi;
                    splitters[(std::size_t) k].run2 (rest, lo, hi, splitPairs[(std::size_t) k]);
                    for (int j = k + 1; j < bands - 1; ++j)
                        lo = comp[(std::size_t) j][(std::size_t) k].allpass2 (lo, compPairs[(std::size_t) j][(std::size_t) k]);
                    _mm_store_ps (lanes, lo);
                    band[0][k] = lanes[0];
                    band[1][k] = lanes[1];
                    rest = hi;
                }
                _mm_store_ps (lanes, rest);
                band[0][bands - 1] = lanes[0];
                band[1][bands - 1] = lanes[1];
            }
           #else
            for (int c = 0; c < 2; ++c)
            {
                float rest = c == 0 ? l[i] : r[i];
                for (int k = 0; k < bands - 1; ++k)
                {
                    float lo, hi;
                    splitters[(std::size_t) k].run (rest, c, lo, hi);
                    // keep the low band in phase with the bands split after it (their splits' all-passes)
                    for (int j = k + 1; j < bands - 1; ++j)
                        lo = comp[(std::size_t) j][(std::size_t) k].allpass (lo, c);
                    band[c][k] = lo;
                    rest = hi;
                }
                band[c][bands - 1] = rest;
            }
           #endif
            float yl = 0.0f, yr = 0.0f, dl = 0.0f, dr = 0.0f;
            for (int b = 0; b < bands; ++b)
            {
                const auto e = 0.5 * ((double) band[0][b] * band[0][b] + (double) band[1][b] * band[1][b]);
                auto& pw = power[(std::size_t) b];
                pw = e + (pw - e) * (e > pw ? detA : detR);
                // round 190ym (EffectSlot::engineRev 10, 190yf's D4): LYNX's own log10 / exp2 (under 1e-15 relative:
                // the float gains match the C library's but for the last bit now and then) instead of two libm calls
                // per band and sample
                const auto levelDb = 10.0 * (fast ? fastmath::log10 (2.0 * pw + 1e-30) : std::log10 (2.0 * pw + 1e-30)); // a sine reads its peak level
                const auto target = -law[(std::size_t) b].reduce (levelDb);
                auto& g = gainDb[(std::size_t) b];
                g = target + (g - target) * (target > g ? openC : closeC);
                sumRed[(std::size_t) b] += -g;
                const auto lin = (float) (fast ? fastmath::exp2 (g * 0.16609640474436811) : dbToGain (g));
                yl += lin * band[0][b];
                yr += lin * band[1][b];
                dl += (1.0f - lin) * band[0][b];
                dr += (1.0f - lin) * band[1][b];
            }
            l[i] = out * (listenOnly ? dl : yl);
            r[i] = out * (listenOnly ? dr : yr);
        }
        storeMeters (sumRed, n);
        if (atRest()) // round 190zk: a tail has died away (or nothing was heard): the guard may count towards its sleep
            restGuard.rested();
    }

    float controlOutput (int k) const noexcept override
    {
        return k >= 0 && k <= bands ? meter[(std::size_t) k].load (std::memory_order_relaxed) : 0.0f;
    }
    void setEngineRev (int rev) noexcept override { engineRev = rev; }

private:
    void storeMeters (const std::array<double, bands>& sumRed, int n) noexcept
    {
        double mean = 0.0;
        for (int b = 0; b < bands; ++b)
        {
            const auto red = n > 0 ? sumRed[(std::size_t) b] / n : 0.0;
            meter[(std::size_t) b + 1].store ((float) std::clamp (red / 30.0, 0.0, 1.0), std::memory_order_relaxed);
            mean += red / bands;
        }
        meter[0].store ((float) std::clamp (mean / 30.0, 0.0, 1.0), std::memory_order_relaxed);
    }

    // round 190zk: every band's power +0 and every filter state of the splits zero (a tail has died away under
    // flush-to-zero). The powers first: they stay above zero for seconds after any sound, so the scan runs only then
    bool atRest() const noexcept
    {
        for (const auto pw : power)
            if (pw != 0.0)
                return false;
        const auto still = [] (const LrSplit& s) noexcept {
            for (const auto* side : { &s.lp, &s.hp })
                for (const auto& q : *side)
                    if (q.z1[0] != 0.0 || q.z1[1] != 0.0 || q.z2[0] != 0.0 || q.z2[1] != 0.0)
                        return false;
            return true;
        };
        for (const auto& s : splitters)
            if (! still (s))
                return false;
        for (const auto& row : comp)
            for (const auto& a : row)
                if (! still (a))
                    return false;
        return true;
    }

    // round 190zk: a skipped block of the classic engine at rest (see process()): each band's gain glides to the target
    // of its +0 power with the loop's operations, sample by sample, and the meters take what the loop would give them
    void rest (int n, const EffectParams& p) noexcept
    {
        matchedOn = false;
        const auto amt = clamp01 (p[amount]);
        const bool fast = engineRev >= 10;
        std::array<double, bands> sumRed {};
        for (int b = 0; b < bands; ++b)
        {
            const auto pw = power[(std::size_t) b]; // (+0: at rest)
            const auto levelDb = 10.0 * (fast ? fastmath::log10 (2.0 * pw + 1e-30) : std::log10 (2.0 * pw + 1e-30));
            const auto target = -reductionDb (tuning, b, levelDb, amt);
            auto g = gainDb[(std::size_t) b];
            auto sum = sumRed[(std::size_t) b];
            for (int i = 0; i < n; ++i)
            {
                g = target + (g - target) * (target > g ? openC : closeC);
                sum += -g;
            }
            gainDb[(std::size_t) b] = g;
            sumRed[(std::size_t) b] = sum;
        }
        storeMeters (sumRed, n);
    }

    // round 191a-C: the splits' coefficients broadcast once per design (LrSplit::pairs) for run2 / allpass2
    void refreshPairs() noexcept
    {
       #if LYNX_BIQUAD_SSE2
        for (int k = 0; k < bands - 1; ++k)
        {
            splitters[(std::size_t) k].pairs (splitPairs[(std::size_t) k]);
            for (int j = 0; j < bands - 1; ++j)
                comp[(std::size_t) j][(std::size_t) k].pairs (compPairs[(std::size_t) j][(std::size_t) k]);
        }
       #endif
    }

    fxsleep::Guard restGuard; // round 190zk: core/FxSleep.h
    int engineRev = 0;
    Tuning tuning;
    Track track;
    double sr = 48000.0, detA = 0.0, detR = 0.0, openC = 0.0, closeC = 0.0;
    std::array<LrSplit, bands - 1> splitters;
    // comp[j][k]: split j's all-pass applied to band k (k < j)
    std::array<std::array<LrSplit, bands - 1>, bands - 1> comp;
   #if LYNX_BIQUAD_SSE2
    std::array<LrSplit::Pairs, bands - 1> splitPairs {}; // round 191a-C: their coefficients broadcast (prepare)
    std::array<std::array<LrSplit::Pairs, bands - 1>, bands - 1> compPairs {};
   #endif
    std::array<double, bands> power {}, gainDb {};
    std::array<std::atomic<float>, bands + 1> meter {};
    fitted::Engine matchedEngine;
    bool matchedOn = false;
    ns1::Engine ns1Engine; // round 190mg
    bool ns1On = false;
};
} // namespace

Ns1Layout ns1Layout (double amount) noexcept
{
    // the reference's five saved states (RealWorld 85 / 86 = the corners, 206 / 203 = the cuts, 226 = the position) at
    // 0 / 20 / 35 / 50 / 100 %; the high split's Q measured on our probes / renders (REA_rodada190mg_ns1.md §2)
    static constexpr double at[] { 0.0, 0.2, 0.35, 0.5, 1.0 };
    static constexpr double lo[] { 60.0, 60.0, 65.0, 70.0, 110.0 }, hi[] { 16000.0, 14000.0, 13500.0, 13000.0, 8000.0 };
    static constexpr double cut[] { 0.0, -10.0, -25.0, -40.0, -70.0 }, pos[] { 0.0, 0.02, 0.0325, 0.045, 0.8 };
    static constexpr double q[] { 0.8992, 0.370, 0.392, 0.432, 0.6992 };
    const auto a = std::clamp (amount, 0.0, 1.0);
    int k = 0;
    while (k < 3 && a > at[k + 1])
        ++k;
    const auto t = (a - at[k]) / (at[k + 1] - at[k]);
    const auto lin = [&] (const double* v) { return v[k] + (v[k + 1] - v[k]) * t; };
    const auto lg = [&] (const double* v) { return v[k] * std::pow (v[k + 1] / v[k], t); };
    Ns1Layout l;
    l.minFc = lg (lo);
    l.maxFc = lg (hi);
    l.cutDb = lin (cut);
    l.position = lin (pos);
    l.q2 = lin (q);
    return l;
}

std::unique_ptr<Effect> make (const Tuning& t) { return std::make_unique<Quell> (t); }
std::unique_ptr<Effect> makeTracked (const Track& t) { return std::make_unique<Quell> (defaultTuning(), &t); }

const Track& measuredTrack() noexcept
{
    static const Track t;
    return t;
}
} // namespace quell

// =====================================================================================================================
// Gemini Doubler
// =====================================================================================================================
namespace gemini
{
// Round 191g-A (CPU, the same bits): x − floor (x) for a phase just stepped. In (0, 2) floor (x) is 0 or 1 and in
// (−1, 0) it is −1, so the difference is x, x − 1 or x + 1 exactly; anywhere else (±0, ≤ −1, ≥ 2, inf / NaN) floor itself
inline double wrapPhase (double x) noexcept
{
    if (x > 0.0 && x < 2.0)
        return x >= 1.0 ? x - 1.0 : x;
    if (x > -1.0 && x < 0.0) // (floor −1: x − (−1))
        return x + 1.0;
    return x - std::floor (x);
}
double outputDb (float v) noexcept { return -24.0 + 24.0 * clamp01 (v); }
double gainDb (float v) noexcept { return -48.0 + 48.0 * clamp01 (v); }
double panDegrees (float v) noexcept { return -45.0 + 90.0 * clamp01 (v); }
double delayMs (float v) noexcept { return 100.0 * clamp01 (v); }
double feedback (float v) noexcept { return clamp01 (v); }
double detuneCents (float v) noexcept { return -100.0 + 200.0 * clamp01 (v); }
double depthCents (float v) noexcept { return -200.0 + 400.0 * clamp01 (v); }
double rateValue (float v) noexcept { return 0.1 * std::pow (4000.0, clamp01 (v)); }
double shelfDb (float v, bool measured) noexcept { return measured ? -88.0 + 100.0 * clamp01 (v) : -30.0 + 42.0 * clamp01 (v); }
float shelfValue (double db, bool measured) noexcept
{
    return (float) std::clamp (measured ? (db + 88.0) / 100.0 : (db + 30.0) / 42.0, 0.0, 1.0);
}
bool measuredEq (const EffectParams& p) noexcept { return on (p[eqLaw]); }
// round 165w [EXEC] (REA_rodada165w §3): the 17.1 trials' shelf is two identical first-order sections, each with half the
// gain (dB) and its fixed corner at f0 · 1.557 (high shelf) or f0 / 1.5605 (low shelf); the other corner moves with the
// gain, so below about −24 dB the shelf turns into a 12 dB / octave cut at that corner (the manual's "the floor drops to
// make a cut filter"). Fitted on stepped tones at −88 … +12 dB, 101 / 281 / 1189 / 2448 Hz: within 0.04 dB rms.
constexpr double shelfCorner = 1.557, lowShelfCorner = 1.5605; // high / low (fitted separately)
double shelfResponseDb (double f, double f0, double db, bool high, bool measured) noexcept
{
    // the engine's response at 48 kHz (its bilinear filters: frequencies through the same pre-warp)
    const auto warp = [] (double hz) { return std::tan (pi * std::min (hz, 0.49 * 48000.0) / 48000.0); };
    const auto g = dbToGain (db);
    const auto w = warp (f);
    if (measured)
    {
        const auto a = std::sqrt (g), wp = warp (high ? f0 * shelfCorner : f0 / lowShelfCorner), wz = high ? wp / a : wp * a;
        const auto x = (1.0 + (w / wz) * (w / wz)) / (1.0 + (w / wp) * (w / wp));
        return 2.0 * (10.0 * std::log10 (x) + (high ? 0.0 : 20.0 * std::log10 (a)));
    }
    const auto r = std::max (g, 1.0 / g);
    const auto lo = high ? f0 : f0 / r, up = high ? f0 * r : f0;
    double fz, fp, k;
    if (high)
        fz = g >= 1.0 ? lo : up, fp = g >= 1.0 ? up : lo, k = 1.0;
    else
        fz = g >= 1.0 ? up : lo, fp = g >= 1.0 ? lo : up, k = g >= 1.0 ? r : 1.0 / r;
    const auto wz = warp (fz), wp = warp (fp);
    return 20.0 * std::log10 (k) + 10.0 * std::log10 ((1.0 + (w / wz) * (w / wz)) / (1.0 + (w / wp) * (w / wp)));
}
double freqHz (float v) noexcept { return 16.0 * std::pow (21357.0 / 16.0, clamp01 (v)); }
float freqValue (double hz) noexcept { return (float) std::clamp (std::log (std::max (hz, 1.0) / 16.0) / std::log (21357.0 / 16.0), 0.0, 1.0); }
int sourceOf (float v) noexcept { return std::clamp ((int) std::floor (clamp01 (v) * 3.0), 0, 2); }
double windowMs (float rangeV) noexcept { return on (rangeV) ? 53.333 : 13.333; }

namespace
{
// mono delay line with linear-interpolated reads
struct Line
{
    std::vector<float> buf;
    int pos = 0;
    void allocate (int n) { buf.assign ((std::size_t) std::max (n, 4), 0.0f); pos = 0; }
    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    void push (float x) noexcept
    {
        buf[(std::size_t) pos] = x;
        if (++pos == (int) buf.size())
            pos = 0;
    }
    // d samples ago, linearly interpolated (the measured reference's voices)
    float linear (double d) const noexcept
    {
        const auto size = (int) buf.size();
        d = std::clamp (d, 1.0, (double) size - 4.0);
        const auto di = (int) d;
        const auto f = (float) (d - di);
        auto i0 = pos - di;
        if (i0 < 0)
            i0 += size;
        auto i1 = i0 - 1;
        if (i1 < 0)
            i1 += size;
        return buf[(std::size_t) i0] + f * (buf[(std::size_t) i1] - buf[(std::size_t) i0]);
    }
    // d samples ago (d ≥ 1: the sample pushed last is 1 ago)
    float at (double d) const noexcept
    {
        const auto size = (int) buf.size();
        d = std::clamp (d, 1.0, (double) size - 4.0);
        const auto di = (int) d;
        const auto f = (float) (d - di);
        auto i0 = pos - di;
        if (i0 < 0)
            i0 += size;
        // 4-point Hermite between the samples d and d + 1 ago (keeps the top octave of a fractional delay)
        const auto at = [this, size] (int i) { i %= size; return buf[(std::size_t) (i < 0 ? i + size : i)]; };
        const auto xm1 = at (i0 + 1), x0 = at (i0), x1 = at (i0 - 1), x2 = at (i0 - 2);
        const auto c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
};

class Gemini final : public Effect
{
public:
    void prepare (double sampleRate) noexcept override
    {
        sr = sampleRate > 0.0 ? sampleRate : 48000.0;
        spliceReady = false; // round 190mg: the splice law's coefficients follow the rate
        for (auto& z : spl)
            z.hist.assign (2 * spliceHist, 0.0f); // (here, not on the audio thread)
        spliceUsed = false;
        // longest read: 100 ms of delay + the 53 ms window (+ the octave's doubled sweep) + margin
        const auto n = (int) std::ceil (0.25 * sr) + 8;
        for (auto& v : voice)
            v.line.allocate (n);
        for (auto& d : direct)
            d.allocate ((int) std::ceil (0.03 * sr) + 8);
        restGuard.prepare (sr); // round 190zk
        reset();
    }

    void reset() noexcept override
    {
        for (auto& v : voice)
        {
            v.line.clear();
            v.offset = 495.0;
            v.head = 0.0;
            v.second = -1.0;
            v.phase = 0.0;
            v.lfo = 0.0;
            v.last = 0.0f;
            v.fbHp.reset();
        }
        for (auto& d : direct)
            d.clear();
        for (auto& z : spl) // round 190mg (the history is cleared only once the law has run)
        {
            z.pos = z.other = z.energy = 0.0;
            z.fade = 1.0;
            z.corr.fill (0.0f);
            z.at = 0;
            if (spliceUsed)
                std::fill (z.hist.begin(), z.hist.end(), 0.0f);
        }
        lowShelf.reset();
        highShelf.reset();
        designed = false;
        restGuard.reset(); // round 190zk
        restKnown = true;
    }

    // Round 190zk (exact sleep, core/FxSleep.h): at rest — every line and both direct lines all +0, the voices' last
    // outputs and every filter state zero — zeros in give zeros out (each voice reads +0 and pushes +0: its source is +0
    // and its feedback a zero product added to it). What still moves with time alone are the lines' write positions, the
    // pitch LFOs and the read heads (offset / head / grain phase) and the meters; a skipped block replays those with the
    // loop's own operations (rest()). The splice law (the Waves translator's) does not sleep: a skip there runs the block.
    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        if (voice[0].line.buf.empty())
            return;
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0);
        if (restPass.skip() && p[gemini::spliceLaw] < 0.5f)
        {
            rest (n, p);
            return;
        }
        design (p);
        // round 135w: RESET — a flip of the momentary value restarts every LFO at the same phase
        if (const auto r = p[modReset] >= 0.5f; r != lastReset)
        {
            lastReset = r;
            for (auto& v : voice)
                v.lfo = 0.0;
        }
        float peakIn = 0.0f, peakOut = 0.0f; // the editor's level meters (round 129: the reference's output meters)
        for (int i = 0; i < n; ++i)
            peakIn = std::max (peakIn, std::max (std::abs (l[i]), std::abs (r[i])));
        const auto master = (float) dbToGain (outputDb (p[output]));
        const bool dirOn = on (p[directOn]);
        const auto dirGain = dirOn ? (float) dbToGain (gainDb (p[directGain])) : 0.0f;
        const auto rot = -panDegrees (p[directPan]) * pi / 180.0; // −45°: L = (L + R)/√2, R = (R − L)/√2
        const auto rc = (float) std::cos (rot), rs = (float) std::sin (rot);
        const auto window = windowMs (p[range]) * 0.001 * sr;
        // [EXEC] measured: with Align the direct signal comes 6.67 ms late and every pass through a voice takes its
        // delay + 10.3 ms (the repeats too); without it a voice takes its delay alone
        const bool aligned = on (p[align]);
        // [EXEC] round 124: 320 samples at 44.1 and 48 kHz alike (a fixed sample count, not a time)
        const auto alignSamples = aligned ? 320.0 : 0.0;
        const auto voiceExtra = (aligned ? 0.0103 * sr : 0.0) - 0.5 * window;
        const bool lowOnV = on (p[lowOn]), highOnV = on (p[highOn]);
        const bool headLaw = p[gemini::headLaw] >= 0.5f;
        const bool splice = p[gemini::spliceLaw] >= 0.5f; // round 190mg (hidden, the Waves translator's)
        if (splice)
        {
            if (! spliceReady)
                prepareSplice();
            setSpliceRange (on (p[range]));
        }
        const auto headRange = 252.0 * sr / 48000.0; // round 190do [EXEC]: the measured head's range (samples at 48 kHz)

        VoiceSetup vs[voices];
        for (int k = 0; k < voices; ++k)
            vs[k] = setup (p, k);
       #if LYNX_BIQUAD_SSE2
        const auto lowPair = lowShelf.pair(), highPair = highShelf.pair(); // (round 191a-C: this block's coefficients)
       #endif

        // round 190mg: the sample loop is instantiated twice, so the paths without the splice law compile as before
        const auto run = [&]<bool kSplice>() {
            for (int i = 0; i < n; ++i)
            {
                const float inL = l[i], inR = r[i];
                float wetL = 0.0f, wetR = 0.0f;
                for (int k = 0; k < voices; ++k)
                {
                    auto& v = voice[k];
                    const auto& s = vs[k];
                    const auto own = k % 2 == 0 ? inL : inR, other = k % 2 == 0 ? inR : inL; // odd voices: the left side
                    const auto src = s.source == 0 ? own : (s.source == 1 ? 0.5f * (own + other) : 0.5f * (own - other));
                    // feedback from the voice's last output through the low cut
                    v.line.push (src + s.fb * v.fbHp.process (v.last, 0));
                    if (! s.active)
                    {
                        v.last = 0.0f;
                        continue;
                    }
                    // triangle LFO on the pitch
                    v.lfo += s.lfoInc;
                    v.lfo = wrapPhase (v.lfo); // (round 191g-A: − floor, exact)
                    const auto tri = v.lfo < 0.5 ? 4.0 * v.lfo - 1.0 : 3.0 - 4.0 * v.lfo;
                    auto ratio = std::pow (2.0, (s.cents + s.depth * tri) / 1200.0);
                    if (s.octave)
                        ratio *= 0.5;
                    if (! s.octave && aligned)
                    {
                        // [EXEC] round 124 (official trial, impulse trains at ±1 … ±100 cents, 44.1 / 48 kHz): ONE read head
                        // at delay + offset, the offset starting at 495 samples (so 0 cents = delay + 495 exactly) and
                        // drifting by (1 − ratio) per sample inside a 496-sample range; at the range's end the head fades
                        // out over 1.3 samples of offset, jumps back by the range and fades in again (pitch down), or a
                        // second head enters at the top while the first finishes at the bottom (pitch up); linear reads
                        const auto drift = 1.0 - ratio;
                        float y = 0.0f;
                        if (drift >= 0.0)
                        {
                            v.offset += drift;
                            if (v.offset >= downMax)
                                v.offset -= downMax - downMin;
                            const auto g = std::min ({ 1.0, (downMax - v.offset) / fade, (v.offset - downMin) / fade });
                            y = (float) std::max (0.0, g) * v.line.linear (1.0 + s.delay + v.offset);
                            v.second = -1.0;
                        }
                        else
                        {
                            v.offset += drift;
                            if (v.second < 0.0 && v.offset <= upMin + upOverlap)
                                v.second = v.offset + (upMax - upMin - upOverlap);
                            if (v.second >= 0.0)
                                v.second += drift;
                            if (v.offset <= upMin)
                            {
                                v.offset = v.second >= 0.0 ? v.second : v.offset + (upMax - upMin);
                                v.second = -1.0;
                            }
                            const auto gIn = std::clamp ((upMax - v.offset) / upFadeIn, 0.0, 1.0);
                            y = (float) gIn * v.line.linear (1.0 + s.delay + v.offset);
                            if (v.second >= 0.0)
                                y += (float) std::clamp ((upMax - v.second) / upFadeIn, 0.0, 1.0) * v.line.linear (1.0 + s.delay + v.second);
                        }
                        v.last = y;
                        wetL += s.gl * y;
                        wetR += s.gr * y;
                        continue;
                    }
                    if (kSplice && ! s.octave)
                    {
                        v.last = spliceVoice (v, spl[(std::size_t) k], s.delay, ratio, src);
                        wetL += s.gl * v.last;
                        wetR += s.gr * v.last;
                        continue;
                    }
                    if (! s.octave && headLaw)
                    {
                        // round 190do [EXEC] (tp172d renders, Align off: the voices' delays tracked over 8 s of music): ONE
                        // read head at delay + offset; the offset drifts by (1 − ratio) per sample away from the delay (pitch
                        // down: later, up to +R; pitch up: earlier, down to −R) and jumps back by R towards the delay, a
                        // second head crossfading in over the last X samples of offset; linear reads
                        v.head += 1.0 - ratio;
                        if (v.head >= headRange)
                            v.head -= headRange;
                        else if (v.head <= -headRange)
                            v.head += headRange;
                        const auto edge = headRange - std::abs (v.head);
                        const auto g1 = std::clamp (edge / headFade, 0.0, 1.0);
                        const auto read = [&v, &s] (double o) { return v.line.linear (std::max (1.0, 1.0 + s.delay + o)); };
                        auto y = (float) g1 * read (v.head);
                        if (g1 < 1.0)
                            y += (float) (1.0 - g1) * read (v.head - (v.head > 0.0 ? headRange : -headRange));
                        v.last = y;
                        wetL += s.gl * y;
                        wetR += s.gr * y;
                        continue;
                    }
                    // two read taps half a window apart sweep the window at (1 − ratio) samples per sample
                    v.phase += (1.0 - ratio) / window;
                    v.phase = wrapPhase (v.phase); // (round 191g-A: − floor, exact)
                    float y = 0.0f;
                    for (int t = 0; t < 2; ++t)
                    {
                        auto ph = v.phase + 0.5 * t;
                        ph = wrapPhase (ph); // (round 191g-A: − floor, exact)
                        const auto w = (float) std::sin (pi * ph); // power-complementary crossfade of the two grains
                        y += w * v.line.at (1.0 + s.delay + voiceExtra + ph * window);
                    }
                    v.last = y;
                    wetL += s.gl * y;
                    wetR += s.gr * y;
                }
               #if LYNX_BIQUAD_SSE2
                if (lowOnV || highOnV) // (round 191a-C: both channels of each shelf at once, Biquad::process2: the same bits)
                {
                    auto w = _mm_setr_ps (wetL, wetR, 0.0f, 0.0f);
                    if (lowOnV)
                        w = lowShelf.process2 (w, lowPair);
                    if (highOnV)
                        w = highShelf.process2 (w, highPair);
                    alignas (16) float lanes[4];
                    _mm_store_ps (lanes, w);
                    wetL = lanes[0];
                    wetR = lanes[1];
                }
               #else
                if (lowOnV)
                {
                    wetL = lowShelf.process (wetL, 0);
                    wetR = lowShelf.process (wetR, 1);
                }
                if (highOnV)
                {
                    wetL = highShelf.process (wetL, 0);
                    wetR = highShelf.process (wetR, 1);
                }
               #endif
                // the direct signal: rotated in the stereo field, delayed by half a window when aligned with the voices
                direct[0].push (inL);
                direct[1].push (inR);
                const auto dL = alignSamples > 0.0 ? direct[0].at (1.0 + alignSamples) : inL;
                const auto dR = alignSamples > 0.0 ? direct[1].at (1.0 + alignSamples) : inR;
                const auto oL = dirGain * (rc * dL + rs * dR), oR = dirGain * (rc * dR - rs * dL);
                l[i] = master * (oL + wetL);
                r[i] = master * (oR + wetR);
                peakOut = std::max (peakOut, std::max (std::abs (l[i]), std::abs (r[i])));
            }
        };
        if (splice)
            run.template operator()<true>();
        else
            run.template operator()<false>();
        meterIn.store (std::min (peakIn, 1.0f), std::memory_order_relaxed);
        meterOut.store (std::min (peakOut, 1.0f), std::memory_order_relaxed);
        // round 190zk: sound ends what is known about the rest; a block with nothing in or out looks again (the
        // splice law's detector keeps moving: it never counts as at rest)
        if (peakIn != 0.0f)
            restKnown = false;
        else if (! restKnown && peakOut == 0.0f && ! splice && atRest())
        {
            restKnown = true;
            restGuard.rested();
        }
    }

    // 2 / 3 = input / output peak (round 129)
    float controlOutput (int k) const noexcept override
    {
        return k == 2 ? meterIn.load (std::memory_order_relaxed) : k == 3 ? meterOut.load (std::memory_order_relaxed) : 0.0f;
    }

private:
    struct VoiceSetup
    {
        bool active;
        float gl, gr, fb;
        double delay, cents, depth, lfoInc;
        bool octave;
        int source;
    };
    VoiceSetup setup (const EffectParams& p, int k) const noexcept
    {
        VoiceSetup s;
        s.active = on (p[(std::size_t) voiceParam (k, vOn)]);
        const auto g = dbToGain (gainDb (p[(std::size_t) voiceParam (k, vGain)]));
        // equal-power pan over ±45°: −45 = left only, 0 = −3 dB on each side
        const auto a = (panDegrees (p[(std::size_t) voiceParam (k, vPan)]) + 45.0) * pi / 180.0;
        s.gl = (float) (g * std::cos (a));
        s.gr = (float) (g * std::sin (a));
        s.fb = (float) feedback (p[(std::size_t) voiceParam (k, vFeedback)]);
        s.delay = delayMs (p[(std::size_t) voiceParam (k, vDelay)]) * 0.001 * sr;
        s.cents = detuneCents (p[(std::size_t) voiceParam (k, vDetune)]);
        s.depth = depthCents (p[(std::size_t) voiceParam (k, vDepth)]);
        s.lfoInc = 0.5 * rateValue (p[(std::size_t) voiceParam (k, vRate)]) / sr;
        s.octave = on (p[(std::size_t) voiceParam (k, vOctave)]);
        s.source = sourceOf (p[(std::size_t) voiceParam (k, vSource)]);
        return s;
    }

    // round 190zk: every line, the voices' last outputs and every filter state zero (the lines as bits: +0 only)
    bool atRest() const noexcept
    {
        const auto still = [] (const Biquad& b) noexcept { return b.z1[0] == 0.0 && b.z1[1] == 0.0 && b.z2[0] == 0.0 && b.z2[1] == 0.0; };
        if (! still (lowShelf) || ! still (highShelf))
            return false;
        for (const auto& v : voice)
            if (v.last != 0.0f || ! still (v.fbHp))
                return false;
        const auto clear = [] (const Line& line) noexcept {
            const auto size = (int) line.buf.size(), half = size / 2;
            return fxsleep::zeros (line.buf.data(), line.buf.data() + half, half) && (size % 2 == 0 || line.buf.back() == 0.0f);
        };
        for (const auto& v : voice)
            if (! clear (v.line))
                return false;
        return clear (direct[0]) && clear (direct[1]);
    }

    // round 190zk: a skipped block at rest (see process()): the settings are the last block's (the guard's), so the
    // filters are designed and the modulation reset seen; per voice the same updates as the loop, sample by sample
    void rest (int n, const EffectParams& p) noexcept
    {
        const auto window = windowMs (p[range]) * 0.001 * sr;
        const bool aligned = on (p[align]);
        const bool headLaw = p[gemini::headLaw] >= 0.5f;
        const auto headRange = 252.0 * sr / 48000.0;
        for (int k = 0; k < voices; ++k)
        {
            auto& v = voice[k];
            const auto s = setup (p, k);
            const auto size = (int) v.line.buf.size();
            v.line.pos = (int) (((std::int64_t) v.line.pos + n) % size); // (n pushes of +0 into a line of +0)
            if (! s.active)
                continue; // (v.last is +0 already)
            // (no depth: cents + ±0 · tri is cents, or a zero of either sign when cents is one, so the ratio is the
            // same value every sample: worked out once, with the loop's expression)
            const bool still = s.depth == 0.0;
            double held = 0.0;
            for (int i = 0; i < n; ++i)
            {
                v.lfo += s.lfoInc;
                v.lfo = wrapPhase (v.lfo); // (round 191g-A: − floor, exact)
                double ratio = held;
                if (! still || i == 0)
                {
                    const auto tri = v.lfo < 0.5 ? 4.0 * v.lfo - 1.0 : 3.0 - 4.0 * v.lfo;
                    ratio = std::pow (2.0, (s.cents + s.depth * tri) / 1200.0);
                    if (s.octave)
                        ratio *= 0.5;
                    held = ratio;
                }
                if (! s.octave && aligned)
                {
                    const auto drift = 1.0 - ratio;
                    if (drift >= 0.0)
                    {
                        v.offset += drift;
                        if (v.offset >= downMax)
                            v.offset -= downMax - downMin;
                        v.second = -1.0;
                    }
                    else
                    {
                        v.offset += drift;
                        if (v.second < 0.0 && v.offset <= upMin + upOverlap)
                            v.second = v.offset + (upMax - upMin - upOverlap);
                        if (v.second >= 0.0)
                            v.second += drift;
                        if (v.offset <= upMin)
                        {
                            v.offset = v.second >= 0.0 ? v.second : v.offset + (upMax - upMin);
                            v.second = -1.0;
                        }
                    }
                }
                else if (! s.octave && headLaw)
                {
                    v.head += 1.0 - ratio;
                    if (v.head >= headRange)
                        v.head -= headRange;
                    else if (v.head <= -headRange)
                        v.head += headRange;
                }
                else
                {
                    v.phase += (1.0 - ratio) / window;
                    v.phase = wrapPhase (v.phase); // (round 191g-A: − floor, exact)
                }
            }
        }
        for (auto& d : direct)
            d.pos = (int) (((std::int64_t) d.pos + n) % (int) d.buf.size());
        meterIn.store (0.0f, std::memory_order_relaxed); // (the loop's peaks of +0 in and out)
        meterOut.store (0.0f, std::memory_order_relaxed);
    }

    fxsleep::Guard restGuard; // round 190zk: core/FxSleep.h
    bool restKnown = true;    // round 190zk: nothing heard since reset() or atRest() last held
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f };
    bool lastReset = false;
    static constexpr double headFade = 2.0; // round 190do: the measured head's crossfade at a jump (samples of offset)
    void design (const EffectParams& p) noexcept
    {
        float key[6] { p[lowGain], p[lowFreq], p[highGain], p[highFreq], p[feedbackCut], p[eqLaw] };
        if (designed && std::equal (key, key + 6, lastKey))
            return;
        std::copy (key, key + 6, lastKey);
        designed = true;
        if (measuredEq (p)) // round 165w: the measured law (two first-order sections)
        {
            measuredShelf (lowShelf, freqHz (p[lowFreq]), shelfDb (p[lowGain]), false);
            measuredShelf (highShelf, freqHz (p[highFreq]), shelfDb (p[highGain]), true);
        }
        else
        // [EXEC] measured: first-order shelves; a high shelf of gain g at f0 has its corners at f0 and f0 · max (g, 1/g)
        // (-12 dB at 3538 Hz: -2.1 dB at 3.5 kHz, -6.8 at 8 kHz, -11.9 at 16 kHz; +6 dB at 1306 Hz: +2.6 at 1.5 kHz,
        // +4.5 at 3 kHz); the low shelf mirrors it (corners f0 / max (g, 1/g) and f0)
        {
            firstOrderShelf (lowShelf, freqHz (p[lowFreq]), shelfDb (p[lowGain], false), false);
            firstOrderShelf (highShelf, freqHz (p[highFreq]), shelfDb (p[highGain], false), true);
        }
        // [EXEC] round 124: the feedback low cut is a first-order (bilinear) high-pass — 16 Hz: -3.0 dB / +45° at
        // 16 Hz, first sample 0.99895 of a repeat's impulse
        const auto k = std::tan (pi * std::min (freqHz (p[feedbackCut]), 0.45 * sr) / sr);
        for (auto& v : voice)
        {
            v.fbHp.b0 = 1.0 / (1.0 + k);
            v.fbHp.b1 = -v.fbHp.b0;
            v.fbHp.b2 = 0.0;
            v.fbHp.a1 = (k - 1.0) / (k + 1.0);
            v.fbHp.a2 = 0.0;
        }
    }

    // round 165w: H(s) = [a (1 + s/wz) / (1 + s/wp)]² (low; a = √g, wz = wp · a) or [(1 + s/wz) / (1 + s/wp)]² (high;
    // wz = wp / a), the fixed corner wp pre-warped, bilinear
    void measuredShelf (Biquad& b, double f0, double db, bool high) const noexcept
    {
        const auto a = std::sqrt (dbToGain (db));
        const auto fp = high ? f0 * shelfCorner : f0 / lowShelfCorner;
        const auto wp = std::tan (pi * std::min (fp, 0.49 * sr) / sr), wz = high ? wp / a : wp * a, k = high ? 1.0 : a;
        const auto n0 = k * (wz + 1.0) / wz, n1 = k * (wz - 1.0) / wz;
        const auto d0 = (wp + 1.0) / wp, d1 = (wp - 1.0) / wp;
        const auto c0 = n0 / d0, c1 = n1 / d0, p1 = d1 / d0;
        b.b0 = c0 * c0;
        b.b1 = 2.0 * c0 * c1;
        b.b2 = c1 * c1;
        b.a1 = 2.0 * p1;
        b.a2 = p1 * p1;
    }

    // H(s) = k (1 + s/wz) / (1 + s/wp), bilinear with the corners pre-warped
    void firstOrderShelf (Biquad& b, double f0, double db, bool high) const noexcept
    {
        const auto g = dbToGain (db);
        const auto r = std::max (g, 1.0 / g);
        const auto lo = high ? f0 : f0 / r, up = high ? f0 * r : f0;
        // high boost: zero lo, pole up; high cut: pole lo, zero up; low boost: pole lo, zero up, × r; low cut: zero lo, pole up, ÷ r
        double fz, fp, k;
        if (high)
            fz = g >= 1.0 ? lo : up, fp = g >= 1.0 ? up : lo, k = 1.0;
        else
            fz = g >= 1.0 ? up : lo, fp = g >= 1.0 ? lo : up, k = g >= 1.0 ? r : 1.0 / r;
        const auto warp = [this] (double f) { return std::tan (pi * std::min (f, 0.49 * sr) / sr); };
        const auto wz = warp (fz), wp = warp (fp);
        // s → (1 − z⁻¹)/(1 + z⁻¹) with s/w: (1 + s/wz) → ((wz + 1) + (wz − 1) z⁻¹) / (wz (1 + z⁻¹))
        const auto n0 = k * (wz + 1.0) / wz, n1 = k * (wz - 1.0) / wz;
        const auto d0 = (wp + 1.0) / wp, d1 = (wp - 1.0) / wp;
        b.b0 = n0 / d0;
        b.b1 = n1 / d0;
        b.b2 = 0.0;
        b.a1 = d1 / d0;
        b.a2 = 0.0;
    }

    // the measured read-head range (samples of offset over the voice's delay; REA_rodada124 §4)
    static constexpr double downMin = 79.4, downMax = 575.7, fade = 1.3;
    static constexpr double upMin = 62.0, upMax = 558.4, upOverlap = 4.2, upFadeIn = 0.7;

    static constexpr int spliceLags = 20; // round 190mg: the splice law's candidate lags
    struct Voice
    {
        Line line;
        double offset = 495.0, second = -1.0;
        double head = 0.0; // round 190do: the measured single head's offset (samples over the voice's delay)
        double phase = 0.0, lfo = 0.0;
        float last = 0.0f;
        Biquad fbHp;
    };
    // round 190mg: the splice law's state per voice (apart from Voice: the old paths keep their layout) — the head's lag
    // (samples ago, 0 = unset), the old head's distance from it during a fade, the fade's gain, the running energy and
    // autocorrelation at the candidate lags, and the source's recent history written twice (reads never wrap)
    static constexpr int spliceHist = 4096; // > the longest candidate lag (495 · 4 at Range 1), a power of two
    struct Splice
    {
        double pos = 0.0, other = 0.0, fade = 1.0, energy = 0.0;
        std::array<float, spliceLags> corr {}; // (single precision, as the DSP keeps them)
        std::vector<float> hist; // 2 · spliceHist, allocated when the law is first used
        int at = 0;
    };
    std::array<Splice, voices> spl;

    // round 190mg [REA, the Waves doubler's DSP] — one read head per voice at `lag` samples ago, drifting by (1 − ratio)
    // per sample. Its free band is the delay ± W (W = 256 samples, ×4 with Range); past it the head jumps by the
    // candidate lag with the highest running autocorrelation of the source (20 lags 256·2^(k/20)·W/256, one-pole 20 ms
    // average) as soon as the source is quiet (mean square < 0.001), or the head sits on a near-zero sample (|x| < 0.01)
    // while that autocorrelation exceeds 0.1 × the mean square; 32 samples further the jump is forced. The old head fades
    // out linearly over W samples. Linear reads. Every number is from the DSP (sizes in samples, not time).
    std::array<int, spliceLags> lagList {};
    bool spliceReady = false, spliceUsed = false;
    double spliceW = 256.0, spliceC = 0.0, spliceFadeInc = 1.0;
    float spliceC4 = 0.0f; // the autocorrelation's weight per update (every 4th sample)
    void prepareSplice() noexcept
    {
        spliceReady = true;
        spliceUsed = true;
        spliceC = std::exp (-1.0 / (0.020 * sr));
        spliceC4 = (float) (1.0 - std::pow (spliceC, 4.0));
    }
    void setSpliceRange (bool wide) noexcept
    {
        const auto w = wide ? 4.0 : 1.0;
        if (spliceW == 256.0 * w && lagList[0] != 0)
            return;
        spliceW = 256.0 * w;
        spliceFadeInc = 1.0 / spliceW; // [EXEC] the old head fades out linearly over W samples (fitted on noise probes: 256)
        for (int k = 0; k < spliceLags; ++k)
            lagList[(std::size_t) k] = (int) std::floor (std::pow (2.0, 0.05 * k) * w * 256.0 + 0.5);
    }
    [[gnu::noinline]] float spliceVoice (Voice& v, Splice& z, double delay, double ratio, float src) noexcept
    {
        const auto size = (int) v.line.buf.size();
        const auto ago = [&v, size] (int d) { auto i = v.line.pos - d; return v.line.buf[(std::size_t) (i < 0 ? i + size : i)]; };
        // the detector: running energy and autocorrelation of the source (one-pole averages)
        z.at = (z.at + 1) & (spliceHist - 1);
        z.hist[(std::size_t) z.at] = z.hist[(std::size_t) (z.at + spliceHist)] = src;
        const float* h = z.hist.data() + z.at + spliceHist; // h[0] = this sample, h[-d] = d samples before
        const auto a = 1.0 - spliceC, x = (double) src;
        z.energy += a * (x * x - z.energy);
        // the autocorrelation every 4th sample (the same 20 ms average: the DSP updates it every sample; a quarter of the
        // work, the jump decisions still every sample)
        if ((z.at & 3) == 0)
        {
            const auto af = spliceC4, xf = src;
            for (int k = 0; k < spliceLags; ++k)
            {
                auto& r = z.corr[(std::size_t) k];
                r += af * (xf * h[-lagList[(std::size_t) k]] - r);
            }
        }
        // the delay is at least W + 64 samples (the DSP's minimum without Align)
        const auto centre = std::max (delay, spliceW + 64.0);
        if (z.pos <= 0.0)
            z.pos = centre;
        z.pos += 1.0 - ratio;
        const auto lo = centre - spliceW, hi = centre + spliceW;
        if (z.pos <= lo || z.pos >= hi)
        {
            // the candidate with the highest autocorrelation (the last of equals)
            float best = 0.0f;
            int bestLag = lagList[0];
            for (int k = 0; k < spliceLags; ++k)
                if (best <= z.corr[(std::size_t) k])
                    best = z.corr[(std::size_t) k], bestLag = lagList[(std::size_t) k];
            const bool up = z.pos <= lo;
            const auto at = std::clamp ((int) std::lround (z.pos), 1, size - 4);
            const bool forced = up ? z.pos <= lo - 32.0 : z.pos >= hi + 32.0;
            if (forced || z.energy < 0.001 || (std::abs (ago (at)) < 0.01f && 0.1 * z.energy < (double) best))
            {
                const auto step = up ? (double) bestLag : -(double) bestLag;
                z.pos += step;
                z.other = -step;
                z.fade = 0.0;
            }
        }
        const auto read = [&v, size] (double d) { return v.line.linear (std::clamp (1.0 + d, 1.0, (double) size - 5.0)); };
        auto y = read (z.pos);
        if (z.fade < 1.0)
        {
            z.fade = std::min (1.0, z.fade + spliceFadeInc);
            const auto old = read (z.pos + z.other);
            y = (float) (old + (double) (y - old) * z.fade);
        }
        return y;
    }

    double sr = 48000.0;
    std::array<Voice, voices> voice;
    std::array<Line, 2> direct;
    Biquad lowShelf, highShelf;
    bool designed = false;
    float lastKey[6] {};
};
} // namespace
} // namespace gemini

// =====================================================================================================================
// registry
// =====================================================================================================================
const EffectInfo& quellInfo()
{
    static const EffectInfo info { "Quell Denoiser", { { "Amount", 0.3f }, { "Listen", 0.0f }, { "Output", 0.5f }, { "Matched", 0.0f }, { "Law", 1.0f } } };
    return info;
}

const EffectInfo& geminiInfo()
{
    static const EffectInfo info { "Gemini Doubler",
                                   { { "Output", 1.0f }, { "Direct", 1.0f }, { "Direct gain", 1.0f }, { "Direct pan", 0.5f },
                                     // round 165 [EXEC]: the 17.1 trials' fresh instance — Align off, both shelves on (low 0 dB at
                                     // 101 Hz, high +4.1 dB at 1306 Hz); only new instances change (projects keep their values)
                                     // round 165w: gains on the measured law (−88 … +12 dB): 0 dB = 0.88, +4.1 dB = 0.921
                                     { "Align", 0.0f }, { "Low shelf", 1.0f }, { "Low gain", 0.88f },
                                     { "Low freq", gemini::freqValue (101.0) }, { "High shelf", 1.0f }, { "High gain", 0.921f },
                                     { "High freq", gemini::freqValue (1306.0) }, { "Feedback cut", 0.0f }, { "Range", 0.0f },
                                     // voice 1 (left) and voice 2 (right): a classic double, 9.4 / 23.7 ms, ±6 cents, −6 dB
                                     { "V1 on", 1.0f }, { "V1 gain", 0.875f }, { "V1 pan", 0.0f }, { "V1 delay", 0.094f },
                                     { "V1 feedback", 0.0f }, { "V1 detune", 0.53f }, { "V1 depth", 0.5f }, { "V1 rate", 0.2776f },
                                     { "V1 octave", 0.0f }, { "V1 source", 0.1667f },
                                     { "V2 on", 1.0f }, { "V2 gain", 0.875f }, { "V2 pan", 1.0f }, { "V2 delay", 0.237f },
                                     { "V2 feedback", 0.0f }, { "V2 detune", 0.47f }, { "V2 depth", 0.5f }, { "V2 rate", 0.2776f },
                                     { "V2 octave", 0.0f }, { "V2 source", 0.1667f },
                                     // round 135w: voices 3 and 4 (the four-voice doubler's), off; ±45° like its defaults
                                     { "V3 on", 0.0f }, { "V3 gain", 0.875f }, { "V3 pan", 0.0f }, { "V3 delay", 0.14f },
                                     { "V3 feedback", 0.0f }, { "V3 detune", 0.56f }, { "V3 depth", 0.5f }, { "V3 rate", 0.2776f },
                                     { "V3 octave", 0.0f }, { "V3 source", 0.1667f },
                                     { "V4 on", 0.0f }, { "V4 gain", 0.875f }, { "V4 pan", 1.0f }, { "V4 delay", 0.30f },
                                     { "V4 feedback", 0.0f }, { "V4 detune", 0.44f }, { "V4 depth", 0.5f }, { "V4 rate", 0.2776f },
                                     { "V4 octave", 0.0f }, { "V4 source", 0.1667f },
                                     { "Mod reset", 0.0f },
                                     // round 165w: the measured shelves (a project saved before keeps round 124's: upgradeLoadedEffectParams)
                                     { "EQ law", 1.0f },
                                     // round 190do: the measured single read head (Align off); projects saved before keep two
                                     { "Head law", 1.0f } } };
    return info;
}

bool isVoiceKind (EffectKind kind) noexcept { return kind == EffectKind::quellDenoiser || kind == EffectKind::geminiDoubler; }

std::unique_ptr<Effect> make (EffectKind kind)
{
    switch (kind)
    {
        case EffectKind::quellDenoiser: return quell::make (quell::defaultTuning());
        case EffectKind::geminiDoubler: return std::make_unique<gemini::Gemini>();
        default: return nullptr;
    }
}

std::string paramText (EffectKind kind, int param, float v)
{
    v = std::clamp (v, 0.0f, 1.0f);
    if (kind == EffectKind::quellDenoiser)
    {
        switch (param)
        {
            case quell::amount: return fmt ("%.1f%%", 100.0 * v);
            case quell::listen: return on (v) ? "removed noise" : "off";
            case quell::output: return fmt ("%+.1f dB", quell::outputDb (v));
            case quell::law: return on (v) ? "Measured" : "Classic";
            default: return fmt ("%.2f", v);
        }
    }
    if (kind == EffectKind::geminiDoubler)
    {
        using namespace gemini;
        if (param == modReset)
            return "reset";
        if (param >= voice1 && param < modReset)
        {
            switch ((VoiceParam) ((param - voice1) % voiceParams))
            {
                case vOn: case vOctave: return on (v) ? "on" : "off";
                case vGain: return fmt ("%.1f dB", gainDb (v));
                case vPan: return fmt ("%+.1f°", panDegrees (v));
                case vDelay: return fmt ("%.1f ms", delayMs (v));
                case vFeedback: return fmt ("%.0f%%", 100.0 * feedback (v));
                case vDetune: return fmt ("%+.0f c", detuneCents (v));
                case vDepth: return fmt ("%+.0f c", depthCents (v));
                case vRate: return fmt ("%.1f", rateValue (v));
                case vSource:
                {
                    static const char* const names[3] { "own side", "L + R", "L − R" };
                    return names[sourceOf (v)];
                }
                default: break;
            }
            return fmt ("%.2f", v);
        }
        switch (param)
        {
            case output: return fmt ("%.1f dB", outputDb (v));
            case directGain: return fmt ("%.1f dB", gainDb (v));
            case directPan: return fmt ("%+.1f°", panDegrees (v));
            case lowGain: case highGain: return fmt ("%+.1f dB", shelfDb (v));
            case eqLaw: return on (v) ? "measured" : "round 124";
            case headLaw: return on (v) ? "Measured" : "Classic";
            case lowFreq: case highFreq: case feedbackCut: return hzText (freqHz (v));
            case range: return on (v) ? "20 Hz" : "80 Hz";
            default: return on (v) ? "on" : "off";
        }
    }
    return fmt ("%.2f", v);
}
} // namespace lynx::voicetools
