#include "core/MixSuite.h"
#include "core/CpuFeatures.h"
#include "core/FastMath.h"
#include "core/RenDynamics.h"
#include "core/VitaminLaw.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>

#include "core/Biquad.h"
#include "core/Simd.h"
#include "core/DynamicsSuite.h"
#include "core/Effects.h"
#include "core/EmberClassic.h"
#include "core/EmberTape.h"
#include "core/LrCrossover.h"
#include "core/ParametricEqLinear.h"
#include "core/StrikeShaper.h"
#include "core/AnvilBus.h"
#include "core/Corrode.h"
#include "core/Soundboard.h"
#include "core/Platter.h"
#include "core/Timeprism.h"
#include "core/Harmonia.h"
#include "core/Diptych.h"
#include "core/VoiceMatch.h"
#include "core/VoxStrip.h"
#include "core/FxSleep.h"

// REA_rodada96. Every formula below is textbook material, cited where it matters:
//  - biquads: R. Bristow-Johnson, "Cookbook formulae for audio EQ biquad filter coefficients";
//  - half-band FIR oversampling with a Kaiser window: Oppenheim & Schafer, "Discrete-Time Signal Processing", 7.6
//    and 4.7 (multirate), Kaiser's design formula for beta;
//  - compressor / gate gain computer with a soft knee and the "smooth branching" peak detector in the log domain:
//    D. Giannoulis, M. Massberg, J. D. Reiss, "Digital Dynamic Range Compressor Design — A Tutorial and Analysis",
//    JAES 60(6), 2012;
//  - the electro-optical cell (an electroluminescent panel lighting a photoresistor in a feedback leveler): the
//    published behaviour of such cells — about 10 ms attack, a release in two stages (roughly half the reduction
//    within ~60 ms, the rest over 0.5 to several seconds, longer after long or heavy reduction) — as described in
//    the public service literature and circuit analyses of opto levelers; the model (a fast and a slow conductance
//    and a memory that lengthens the slow release) is our own;
//  - waveshaping and its harmonics: U. Zölzer (ed.), "DAFX: Digital Audio Effects", 2nd ed., ch. 4 (nonlinear
//    processing: tube / tape / distortion curves, exciters and enhancers), and J. Pakarinen, D. T. Yeh, "A Review of
//    Digital Techniques for Modeling Vacuum-Tube Guitar Amplifiers", CMJ 33(2), 2009 (asymmetric curves → even
//    harmonics).

namespace lynx::mixsuite
{
namespace
{
constexpr double pi = 3.141592653589793;

inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
inline double gainToDb (double g) noexcept { return 20.0 * std::log10 (std::max (g, 1e-12)); }
// Round 191g-A (CPU, the same bits): a level under which gainToDb (g) is surely below `db` (−200 < db < 200), so a test
// "gainToDb (g) − db ≤ −0" needs no log10 there. 1e-9 under 10^(db / 20) is 8.7e-9 dB, which is ~10^5 times the error
// of any log10 / pow within a few ulp (≤ 1e-13 dB here), so the computed gainToDb (g) is below db for every g under it.
inline double surelyBelowDb (double db) noexcept { return db > -200.0 && db < 200.0 ? std::pow (10.0, db / 20.0) * (1.0 - 1e-9) : 0.0; }
// Round 191g-A (CPU, the same bits): (float) dbToGain (−gr). Under 1e-9 dB the double is within 1.2e-10 of 1 (any pow
// within a few ulp), and every double within 2^-25 of 1 rounds to 1.0f: no pow needed there.
inline float reductionGainF (double gr) noexcept { return gr < 1e-9 && gr > -1e-9 ? 1.0f : (float) dbToGain (-gr); }
inline double logMap (float v, double lo, double hi) noexcept { return lo * std::pow (hi / lo, (double) std::clamp (v, 0.0f, 1.0f)); }
inline double lin (float v, double lo, double hi) noexcept { return lo + (hi - lo) * (double) std::clamp (v, 0.0f, 1.0f); }
inline bool on (float v) noexcept { return v >= 0.5f; }
// one-pole smoothing coefficient for a time constant in seconds
inline double coef (double seconds, double sr) noexcept { return seconds <= 0.0 ? 0.0 : std::exp (-1.0 / (seconds * sr)); }

// |H(e^jw)| of a biquad
double biquadMag (const Biquad& b, double w)
{
    const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double nr = b.b0 + b.b1 * c1 + b.b2 * c2, ni = -(b.b1 * s1 + b.b2 * s2);
    const double dr = 1.0 + b.a1 * c1 + b.a2 * c2, di = -(b.a1 * s1 + b.a2 * s2);
    return std::sqrt ((nr * nr + ni * ni) / std::max (dr * dr + di * di, 1e-300));
}

// first-order high-pass (bilinear), stereo
struct OnePoleHp
{
    double b0 = 1, b1 = 0, a1 = 0;
    double x1[2] {}, y1[2] {};
    void set (double sr, double hz) noexcept
    {
        const auto k = std::tan (pi * std::min (hz, sr * 0.45) / sr);
        b0 = 1.0 / (1.0 + k);
        b1 = -b0;
        a1 = (k - 1.0) / (k + 1.0);
    }
    void bypass() noexcept { b0 = 1.0; b1 = a1 = 0.0; } // round 190le: a pass-through (the 32C's high-pass is second order)
    void reset() noexcept { x1[0] = x1[1] = y1[0] = y1[1] = 0.0; }
    float process (float x, int ch) noexcept
    {
        const auto y = b0 * x + b1 * x1[ch] - a1 * y1[ch];
        x1[ch] = x;
        y1[ch] = y;
        return (float) y;
    }
    double mag (double w) const
    {
        const double nr = b0 + b1 * std::cos (w), ni = -b1 * std::sin (w);
        const double dr = 1.0 + a1 * std::cos (w), di = -a1 * std::sin (w);
        return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
    }
};

// Stereo delay line of fixed capacity (no allocation).
template <int N>
struct Delay2
{
    std::array<float, N> l {}, r {};
    int pos = 0, len = 0;
    void setLength (int n) noexcept { len = std::clamp (n, 0, N - 1); }
    void reset() noexcept { l.fill (0.0f); r.fill (0.0f); pos = 0; }
    void process (float& a, float& b) noexcept
    {
        if (len == 0)
            return;
        l[(std::size_t) pos] = a;
        r[(std::size_t) pos] = b;
        auto rd = pos - len;
        if (rd < 0)
            rd += N;
        a = l[(std::size_t) rd];
        b = r[(std::size_t) rd];
        if (++pos == N)
            pos = 0;
    }
};

struct Meters
{
    std::atomic<float> gr0 { 0.0f }, gr1 { 0.0f }, in { 0.0f }, out { 0.0f };
    float read (int k) const noexcept
    {
        switch (k)
        {
            case 0: return gr0.load (std::memory_order_relaxed);
            case 1: return gr1.load (std::memory_order_relaxed);
            case 2: return in.load (std::memory_order_relaxed);
            case 3: return out.load (std::memory_order_relaxed);
            default: return 0.0f;
        }
    }
    static float peak (const float* l, const float* r, int n) noexcept
    {
        float p = 0.0f;
        for (int i = 0; i < n; ++i)
            p = std::max (p, std::max (std::abs (l[i]), std::abs (r[i])));
        return std::min (p, 1.0f);
    }
    void set (float grDb0, float grDb1, float inPeak, float outPeak) noexcept
    {
        gr0.store (std::clamp (grDb0 / 30.0f, 0.0f, 1.0f), std::memory_order_relaxed);
        gr1.store (std::clamp (grDb1 / 30.0f, 0.0f, 1.0f), std::memory_order_relaxed);
        in.store (inPeak, std::memory_order_relaxed);
        out.store (outPeak, std::memory_order_relaxed);
    }
    // round 147: a level for the second meter slot when an engine has no second reduction (Hush: the detector's
    // energy, −60 … 0 dB as 0 … 1)
    void setDetector (float db) noexcept { gr1.store (std::clamp ((db + 60.0f) / 60.0f, 0.0f, 1.0f), std::memory_order_relaxed); }
};

// ---- oversampler design ----
constexpr int stageTaps[Oversampler::maxStages] = { 95, 23, 15 }; // N = 4k + 3: the centre index c = (N − 1) / 2 is odd
constexpr double stageBeta[Oversampler::maxStages] = { 10.0, 9.0, 8.5 };

double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 50; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1e-12 * sum)
            break;
    }
    return sum;
}

// latency of a factor's path in units of the highest rate, before the pad
int rawUnits (int stages)
{
    const int f = 1 << stages;
    int u = 0;
    for (int s = 0; s < stages; ++s)
        u += ((stageTaps[s] - 1) / 2) * f / (1 << s);
    return u;
}

int pathLatency (int stages)
{
    const int f = 1 << stages;
    const int u = rawUnits (stages);
    return (u + (f - u % f) % f) / f;
}
} // namespace

// ================================================================== Oversampler

Oversampler::Oversampler()
{
    for (int s = 0; s < maxStages; ++s)
    {
        auto& stage = st[(std::size_t) s];
        const int n = stageTaps[s];
        const int c = (n - 1) / 2;
        const auto i0b = besselI0 (stageBeta[s]);
        double sum = 0.0;
        std::array<double, 64> h {};

        for (int j = 0; 2 * j < n; ++j)
        {
            const int t = 2 * j - c; // odd offset from the centre
            const auto r = (double) (2 * j - c) / c;
            const auto w = besselI0 (stageBeta[s] * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
            h[(std::size_t) j] = std::sin (0.5 * pi * t) / (0.5 * pi * t) * w; // sinc(t/2), scaled below
            sum += h[(std::size_t) j];
        }

        stage.taps = (n + 1) / 2;
        for (int j = 0; j < stage.taps; ++j)
            stage.coef[(std::size_t) j] = (float) (h[(std::size_t) j] * 0.5 / sum); // the side taps sum to 0.5
        stage.centreDelay = (c - 1) / 2;
    }
    setFactor (4);
}

int Oversampler::latency() noexcept { return pathLatency (maxStages); }

void Oversampler::setFactor (int factor) noexcept
{
    const int s = factor >= 8 ? 3 : (factor >= 4 ? 2 : 1);
    if (s == stages && (hiPadLen != 0 || loPadLen != 0 || s == maxStages))
        return;
    stages = s;
    const int f = 1 << s;
    const int u = rawUnits (s);
    hiPadLen = (f - u % f) % f;
    loPadLen = latency() - pathLatency (s);
    reset();
}

void Oversampler::reset() noexcept
{
    for (auto& s : st)
    {
        s.upHist.fill (0.0f);
        s.evenHist.fill (0.0f);
        s.oddHist.fill (0.0f);
        s.upPos = s.downPos = 0;
    }
    hiPad.fill (0.0f);
    loPad.fill (0.0f);
    hiPadPos = loPadPos = 0;
}

namespace
{
// acc[k] = Σ coef[j] · lin[L − 1 + k − j] over j = 0 … L − 1, summed in that order from 0 (as up and down sum one
// output), for k in [0, count): eight and four outputs side by side in SSE lanes, the rest one by one
void halfBandBlock (const float* coef, int L, const float* lin, int count, float* acc) noexcept;

#if LYNX_CPU_DISPATCH
// Round 190px (perf 7): sixteen and eight outputs side by side in AVX lanes. Each lane does what an SSE lane does — a
// multiply, then an add, tap after tap in the same order (AVX has no fused multiply-add) — so every output is the same
// float; the outputs left over go to the SSE / scalar loops (lin and acc moved by the outputs done).
LYNX_TARGET_AVX void halfBandBlockAvx (const float* coef, int L, const float* lin, int count, float* acc) noexcept
{
    const int P = L - 1;
    int k = 0;
    for (; k + 16 <= count; k += 16)
    {
        auto a0 = _mm256_setzero_ps(), a1 = _mm256_setzero_ps();
        for (int j = 0; j < L; ++j)
        {
            const auto c = _mm256_set1_ps (coef[j]);
            a0 = _mm256_add_ps (a0, _mm256_mul_ps (c, _mm256_loadu_ps (lin + P + k - j)));
            a1 = _mm256_add_ps (a1, _mm256_mul_ps (c, _mm256_loadu_ps (lin + P + k + 8 - j)));
        }
        _mm256_storeu_ps (acc + k, a0);
        _mm256_storeu_ps (acc + k + 8, a1);
    }
    for (; k + 8 <= count; k += 8)
    {
        auto a0 = _mm256_setzero_ps();
        for (int j = 0; j < L; ++j)
            a0 = _mm256_add_ps (a0, _mm256_mul_ps (_mm256_set1_ps (coef[j]), _mm256_loadu_ps (lin + P + k - j)));
        _mm256_storeu_ps (acc + k, a0);
    }
    if (k < count)
        halfBandBlock (coef, L, lin + k, count - k, acc + k);
}
#endif

void halfBandBlock (const float* coef, int L, const float* lin, int count, float* acc) noexcept
{
#if LYNX_CPU_DISPATCH
    if (count >= 8 && cpu::hasAvx())
    {
        halfBandBlockAvx (coef, L, lin, count, acc);
        return;
    }
#endif
    const int P = L - 1;
    int k = 0;
#if defined(LYNX_X86)
    for (; k + 8 <= count; k += 8)
    {
        auto a0 = _mm_setzero_ps(), a1 = _mm_setzero_ps();
        for (int j = 0; j < L; ++j)
        {
            const auto c = _mm_set1_ps (coef[j]);
            a0 = _mm_add_ps (a0, _mm_mul_ps (c, _mm_loadu_ps (lin + P + k - j)));
            a1 = _mm_add_ps (a1, _mm_mul_ps (c, _mm_loadu_ps (lin + P + k + 4 - j)));
        }
        _mm_storeu_ps (acc + k, a0);
        _mm_storeu_ps (acc + k + 4, a1);
    }
    for (; k + 4 <= count; k += 4)
    {
        auto a0 = _mm_setzero_ps();
        for (int j = 0; j < L; ++j)
            a0 = _mm_add_ps (a0, _mm_mul_ps (_mm_set1_ps (coef[j]), _mm_loadu_ps (lin + P + k - j)));
        _mm_storeu_ps (acc + k, a0);
    }
#endif
    for (; k < count; ++k)
    {
        float a = 0.0f;
        for (int j = 0; j < L; ++j)
            a += coef[j] * lin[P + k - j];
        acc[k] = a;
    }
}
}

// (the block's history: a stage's ring — size L, mirrored at +L, the newest sample at its position — laid out as a
// straight line, lin[P − 1 − j] = ring[pos + j] for the j-th sample before the block, then the block from lin[P])

void Oversampler::upBlock (Stage& s, const float* in, int m, float* out) noexcept
{
    const int L = s.taps, P = L - 1;
    std::array<float, 64 + 256> lin;
    std::array<float, 256> acc;
    for (int j = 0; j < P; ++j)
        lin[(std::size_t) (P - 1 - j)] = s.upHist[(std::size_t) (s.upPos + j)];
    std::copy (in, in + m, lin.data() + P);
    halfBandBlock (s.coef.data(), L, lin.data(), m, acc.data());
    for (int k = 0; k < m; ++k)
    {
        out[2 * k] = 2.0f * acc[(std::size_t) k];                      // y[2m]
        out[2 * k + 1] = lin[(std::size_t) (P + k - s.centreDelay)]; // y[2m + 1] = x[m − (c − 1) / 2]
    }
    // the ring as m calls of up leave it: the newest sample at the new position, both copies
    s.upPos = ((s.upPos - m) % L + L) % L;
    for (int j = 0; j < L; ++j)
    {
        const auto v = lin[(std::size_t) (P + m - 1 - j)];
        const auto q = (s.upPos + j) % L;
        s.upHist[(std::size_t) q] = s.upHist[(std::size_t) (q + L)] = v;
    }
}

void Oversampler::downBlock (Stage& s, const float* in, int m, float* out) noexcept
{
    const int L = s.taps, P = L - 1;
    std::array<float, 64 + 256> evenLin, oddLin;
    std::array<float, 256> acc;
    for (int j = 0; j < P; ++j)
    {
        evenLin[(std::size_t) (P - 1 - j)] = s.evenHist[(std::size_t) (s.downPos + j)];
        oddLin[(std::size_t) (P - 1 - j)] = s.oddHist[(std::size_t) (s.downPos + j)];
    }
    for (int k = 0; k < m; ++k)
    {
        evenLin[(std::size_t) (P + k)] = in[2 * k];
        oddLin[(std::size_t) (P + k)] = in[2 * k + 1];
    }
    halfBandBlock (s.coef.data(), L, evenLin.data(), m, acc.data());
    for (int k = 0; k < m; ++k)
        out[k] = acc[(std::size_t) k] + 0.5f * oddLin[(std::size_t) (P + k - s.centreDelay - 1)]; // v[2m − c]
    s.downPos = ((s.downPos - m) % L + L) % L;
    for (int j = 0; j < L; ++j)
    {
        const auto q = (s.downPos + j) % L;
        s.evenHist[(std::size_t) q] = s.evenHist[(std::size_t) (q + L)] = evenLin[(std::size_t) (P + m - 1 - j)];
        s.oddHist[(std::size_t) q] = s.oddHist[(std::size_t) (q + L)] = oddLin[(std::size_t) (P + m - 1 - j)];
    }
}

float Oversampler::padIn (float x) noexcept
{
    if (hiPadLen == 0)
        return x;
    const auto y = hiPad[(std::size_t) hiPadPos];
    hiPad[(std::size_t) hiPadPos] = x;
    hiPadPos = (hiPadPos + 1) % hiPadLen;
    return y;
}

float Oversampler::padOut (float x) noexcept
{
    if (loPadLen == 0)
        return x;
    const auto y = loPad[(std::size_t) loPadPos];
    loPad[(std::size_t) loPadPos] = x;
    loPadPos = (loPadPos + 1) % loPadLen;
    return y;
}

// ================================================================== Ridge Strip

namespace ridge
{
double hpfHz (float v) noexcept { return v <= 0.0f ? 0.0 : logMap (v, 16.0, 350.0); }
double lpfHz (float v) noexcept { return v <= 0.0f ? 0.0 : logMap (v, 22000.0, 3000.0); }
double bandGainDb (float v, bool black) noexcept { return (2.0 * std::clamp (v, 0.0f, 1.0f) - 1.0) * (black ? 18.0 : 15.0); }
double lfHz (float v) noexcept { return logMap (v, 30.0, 450.0); }
double lmfHz (float v) noexcept { return logMap (v, 200.0, 2500.0); }
double hmfHz (float v) noexcept { return logMap (v, 600.0, 7000.0); }
double hfHz (float v) noexcept { return logMap (v, 1500.0, 16000.0); }
double bandQ (float v) noexcept { return logMap (v, 0.5, 2.5); }
double ratio (float v) noexcept { return v >= 0.999f ? 1e9 : 1.0 + 19.0 * std::pow ((double) std::clamp (v, 0.0f, 1.0f), 2.0); }
double compThresholdDb (float v) noexcept { return lin (v, -40.0, 0.0); }
double releaseSeconds (float v) noexcept { return logMap (v, 0.1, 4.0); }
double gateRangeDb (float v) noexcept { return lin (v, 0.0, 60.0); }
double gateThresholdDb (float v) noexcept { return lin (v, -80.0, 0.0); }
double trimDb (float v) noexcept { return lin (v, -20.0, 20.0); }
double eQ (float v) noexcept { return vmatch::echannel::qFromDial (1.0 - (double) std::clamp (v, 0.0f, 1.0f)); }
double eCompThresholdDb (float v) noexcept { return lin (v, -20.0, 10.0); }
double eGateRangeDb (float v) noexcept { return lin (v, 0.0, 40.0); }
double eGateThresholdDb (float v) noexcept { return lin (v, -30.0, 10.0); }
bool eVoicing (const EffectParams& p) noexcept { return on (p[voicing]); }
bool vocalVoicing (const EffectParams& p) noexcept { return on (p[vocal]); }
bool k4Voicing (const EffectParams& p) noexcept { return on (p[console4k]); }
double k4Q (float v) noexcept { return logMap (v, 0.5, 3.0); }
float k4QValue (double q) noexcept { return (float) std::clamp (std::log (std::clamp (q, 0.5, 3.0) / 0.5) / std::log (6.0), 0.0, 1.0); }
int k4ColourIndex (float v) noexcept { return std::clamp ((int) std::lround (v * 2.0f), 0, 2); }
float k4ColourValue (int colour) noexcept { return (float) std::clamp (colour, 0, 2) * 0.5f; }
double k4MicDb (float v) noexcept { return lin (v, 0.0, 50.0); }
double k4OffsetDb (float v) noexcept { return lin (v, -12.0, 12.0); }
// round tp172c: the Modern voicing's scales (the reference's ranges; its ratio dial through its own read-outs)
bool modernVoicing (const EffectParams& p) noexcept { return on (p[modern]); }
double mHpfHz (float v) noexcept { return v <= 0.0f ? 0.0 : logMap (v, 20.9, 500.0); }
double mLpfKHz (float v) noexcept { return v <= 0.0f ? 0.0 : logMap (v, 27.5, 3.0); }
double mLfHz (float v) noexcept { return logMap (v, 40.0, 600.0); }
double mLmfKHz (float v) noexcept { return logMap (v, 0.2, 2.0); }
double mHmfKHz (float v) noexcept { return logMap (v, 0.6, 7.0); }
double mHfKHz (float v) noexcept { return logMap (v, 1.5, 22.0); }
double mLfGainDb (float v) noexcept { return lin (v, -16.5, 16.5); }
double mGainDb (float v) noexcept { return lin (v, -20.0, 20.0); }
double mQ (float v) noexcept { return lin (v, 0.5, 2.5); }
double mHoldSeconds (float v) noexcept { return lin (v, 0.0, 4.0); }
// round 190mm (scheps): the hidden omni law's value scales (MixSuite.h OmniParam)
namespace omni
{
float dbValue (double db) noexcept { return (float) std::clamp ((db + 72.0) / 96.0, 0.0, 1.0); }
double db (float v) noexcept { return lin (v, -72.0, 24.0); }
float hzValue (double hz) noexcept { return (float) std::clamp (std::log (std::max (hz, 20.0) / 20.0) / std::log (1000.0), 0.0, 1.0); }
double hz (float v) noexcept { return logMap (v, 20.0, 20000.0); }
float qValue (double q) noexcept { return (float) std::clamp (std::log (std::max (q, 0.1) / 0.1) / std::log (100.0), 0.0, 1.0); }
double q (float v) noexcept { return logMap (v, 0.1, 10.0); }
float msValue (double ms) noexcept { return (float) std::clamp (std::log10 (std::max (ms, 0.01) / 0.01) / 6.0, 0.0, 1.0); }
double ms (float v) noexcept { return logMap (v, 0.01, 10000.0); }
float ratioValue (double r) noexcept { return (float) std::clamp ((1.0 - 1.0 / std::clamp (r, 1.0, 20.0)) / 0.95, 0.0, 1.0); }
double ratio (float v) noexcept { return 1.0 / std::max (0.05, 1.0 - 0.95 * (double) std::clamp (v, 0.0f, 1.0f)); }
float indexValue (int k) noexcept { return (float) std::clamp (k, 0, 8) / 8.0f; }
int index (float v) noexcept { return (int) std::lround (std::clamp (v, 0.0f, 1.0f) * 8.0f); }
float orderValue (const int (&order)[5]) noexcept
{
    long code = 0;
    for (int m : order) code = code * 10 + std::clamp (m, 0, 9);
    return (float) ((double) code / 100000.0);
}
void orderOf (float v, int (&order)[5]) noexcept
{
    static constexpr int byDefault[5] = { pre, comp, ds2, eq, gate };   // the reference's default chain (REA §1)
    auto code = (long) std::lround ((double) v * 100000.0);
    int seen = 0;
    for (int i = 4; i >= 0; --i) { order[i] = (int) (code % 10); code /= 10; }
    for (int m : order) if (m >= pre && m <= comp) seen |= 1 << m;
    if (seen != 0x3e)
        for (int i = 0; i < 5; ++i) order[i] = byDefault[i];
}
bool omniLawOn (const EffectParams& p) noexcept { return p[(std::size_t) omniLaw] > 0.5f; }
} // namespace omni
namespace
{
// the reference's ratio dial (its read-outs at eighths of the travel); 63 .. infinity on the last eighth
constexpr double kModernRatio[8] { 1.0, 1.1, 1.8, 4.3, 10.0, 21.0, 38.0, 63.0 };
}
double mRatio (float v) noexcept
{
    const double x = std::clamp ((double) v, 0.0, 1.0) * 8.0;
    if (v >= 0.999f)
        return 1e9;
    if (x >= 7.0) // 63 : 1 to "infinity" (2000 : 1 just under the top)
        return 63.0 * std::pow (2000.0 / 63.0, (x - 7.0) / (7.992 - 7.0));
    const int i = (int) x;
    return kModernRatio[i] * std::pow (kModernRatio[i + 1] / kModernRatio[i], x - i);
}
float mRatioValue (double ratio) noexcept
{
    if (ratio <= 1.0) return 0.0f;
    if (ratio >= 99.5) return 1.0f; // [EXEC] the reference stores its "INF" as 100
    if (ratio >= 63.0)
        return (float) std::min (0.998, (7.0 + std::log (ratio / 63.0) / std::log (2000.0 / 63.0) * 0.992) / 8.0);
    int i = 0;
    while (i < 6 && ratio > kModernRatio[i + 1]) ++i;
    return (float) ((i + std::log (ratio / kModernRatio[i]) / std::log (kModernRatio[i + 1] / kModernRatio[i])) / 8.0);
}
double autoMakeupDb (const EffectParams& p) noexcept
{
    if (p[compRatio] <= 0.0005f || ! on (p[dynOn]))
        return 0.0;
    vmatch::echannel::Settings e;
    e.compRatio = ratio (p[compRatio]);
    e.compThreshold = std::clamp (compThresholdDb (p[compThreshold]) + 18.0, -20.0, 10.0);
    return vmatch::echannel::compMakeupDb (e);
}

// ---- round 190le: the 32C voicing's scales. The dial positions are the original's host parameters (refcap0124's
// table: its own texts at ninths of the travel); the band laws were measured on tp172c's H32_eq impulse grid
// (BLACKBOX_rodada190lb.md §4, lab fits in /mnt/e/lynx-work/harrison190le/lab)
bool h32Voicing (const EffectParams& p) noexcept
{
    return on (p[h32]) && ! modernVoicing (p) && ! k4Voicing (p) && ! eVoicing (p) && ! vocalVoicing (p);
}
namespace
{
// a law through knots at equal steps of the dial, interpolated on the logarithm (exactly invertible)
template <std::size_t N>
double logKnots (float v, const double (&hz)[N]) noexcept
{
    const auto x = (double) std::clamp (v, 0.0f, 1.0f) * (double) (N - 1);
    const auto i = std::min ((std::size_t) x, N - 2);
    return hz[i] * std::pow (hz[i + 1] / hz[i], x - (double) i);
}
template <std::size_t N>
float logKnotsValue (double f, const double (&hz)[N]) noexcept
{
    if (! (f > hz[0])) return 0.0f;
    if (f >= hz[N - 1]) return 1.0f;
    std::size_t i = 0;
    while (i + 2 < N && f > hz[i + 1]) ++i;
    return (float) (((double) i + std::log (f / hz[i]) / std::log (hz[i + 1] / hz[i])) / (double) (N - 1));
}
// the original's texts at ninths of the travel (host parameter table)
constexpr double kH32Hpf[9] { 25.0, 33.0, 85.0, 215.0, 456.0, 841.0, 1400.0, 2160.0, 3150.0 };
constexpr double kH32Lpf[9] { 160.0, 212.0, 538.0, 1360.0, 2900.0, 5340.0, 8880.0, 13710.0, 20000.0 };
constexpr double kH32Lmf[9] { 103.586, 210.0, 311.709, 414.0, 608.74, 950.0, 1778.5, 2980.0, 4366.39 };
constexpr double kH32Hmf[9] { 270.697, 427.0, 711.314, 996.0, 1421.74, 2050.0, 3544.21, 5780.0, 8000.0 };
// the end bands in Bell mode: the saved dial at quarters of the travel (tp172c states; the bell sits there exactly)
constexpr double kH32LoBell[5] { 18.9487, 58.8066, 111.355, 369.313, 798.73 };
constexpr double kH32HiBell[5] { 689.048, 1389.53, 3618.97, 9021.65, 14497.6 };
// the bells' gain taper: |gain| at |2 (v - 0.5)| (the measured dials 0.3 / 0.7 / 1 and the table's 0.5 / 0.75)
constexpr double kH32TaperX[6] { 0.0, 0.3, 0.5, 0.7, 0.75, 1.0 };
constexpr double kH32TaperDb[6] { 0.0, 2.490617, 4.5, 6.936618, 7.8, 13.737392 };
// monotone cubic through the taper's knots (Fritsch–Butland weighted harmonic slopes, as PCHIP)
double taperDb (double x) noexcept
{
    constexpr int n = 6;
    x = std::clamp (x, 0.0, 1.0);
    double d[n - 1], m[n];
    for (int k = 0; k < n - 1; ++k)
        d[k] = (kH32TaperDb[k + 1] - kH32TaperDb[k]) / (kH32TaperX[k + 1] - kH32TaperX[k]);
    m[0] = d[0];
    m[n - 1] = d[n - 2];
    for (int k = 1; k < n - 1; ++k)
    {
        const double h0 = kH32TaperX[k] - kH32TaperX[k - 1], h1 = kH32TaperX[k + 1] - kH32TaperX[k];
        const double w1 = 2.0 * h1 + h0, w2 = h1 + 2.0 * h0;
        m[k] = d[k - 1] * d[k] <= 0.0 ? 0.0 : (w1 + w2) / (w1 / d[k - 1] + w2 / d[k]);
    }
    int k = 0;
    while (k < n - 2 && x > kH32TaperX[k + 1]) ++k;
    const double h = kH32TaperX[k + 1] - kH32TaperX[k], t = (x - kH32TaperX[k]) / h, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * kH32TaperDb[k] + (t3 - 2 * t2 + t) * h * m[k] + (-2 * t3 + 3 * t2) * kH32TaperDb[k + 1]
           + (t3 - t2) * h * m[k + 1];
}
} // namespace
double h32HpfHz (float v) noexcept { return v <= 0.0f ? 0.0 : logKnots (v, kH32Hpf); }
double h32LpfHz (float v) noexcept { return v <= 0.0f ? 0.0 : logKnots (1.0f - v, kH32Lpf); }
double h32LmfHz (float v) noexcept { return logKnots (v, kH32Lmf); }
double h32HmfHz (float v) noexcept { return logKnots (v, kH32Hmf); }
// the shelves' centres: straight lines in the dial, broken at its middle (the table: 25 / 145 / 1500 Hz, 400 / 2650 / 10000 Hz)
double h32LfHz (float v, bool bell) noexcept
{
    const auto x = (double) std::clamp (v, 0.0f, 1.0f);
    return bell ? logKnots (v, kH32LoBell) : x <= 0.5 ? 25.0 + 240.0 * x : 145.0 + 2710.0 * (x - 0.5);
}
double h32HfHz (float v, bool bell) noexcept
{
    const auto x = (double) std::clamp (v, 0.0f, 1.0f);
    return bell ? logKnots (v, kH32HiBell) : x <= 0.5 ? 400.0 + 4500.0 * x : 2650.0 + 14700.0 * (x - 0.5);
}
double h32ShelfDb (float v) noexcept { return 27.0 * ((double) std::clamp (v, 0.0f, 1.0f) - 0.5); }
double h32BellDb (float v) noexcept
{
    const auto x = 2.0 * ((double) std::clamp (v, 0.0f, 1.0f) - 0.5);
    return std::copysign (taperDb (std::abs (x)), x);
}
// fitted on the bells of the grid (0.525 / 0.57 / 0.75 at 2.49 / 6.94 / 13.74 dB, the same for every band)
double h32Q (double gainDb) noexcept
{
    const auto g = std::min (std::abs (gainDb), 13.74);
    return 0.5248794 - 0.00356832 * g + 0.00145216 * g * g;
}
float h32HpfValue (double hz) noexcept { return std::max (1e-4f, logKnotsValue (hz, kH32Hpf)); }
float h32LpfValue (double hz) noexcept { return std::max (1e-4f, 1.0f - logKnotsValue (hz, kH32Lpf)); }
float h32LmfValue (double hz) noexcept { return logKnotsValue (hz, kH32Lmf); }
float h32HmfValue (double hz) noexcept { return logKnotsValue (hz, kH32Hmf); }
float h32LfValue (double bellHz) noexcept { return logKnotsValue (bellHz, kH32LoBell); }
float h32HfValue (double bellHz) noexcept { return logKnotsValue (bellHz, kH32HiBell); }
float h32GainValue (double dialDb) noexcept
{
    const auto a = std::min (std::abs (dialDb), kH32TaperDb[5]);
    double lo = 0.0, hi = 1.0; // the taper rises: bisection
    for (int i = 0; i < 40; ++i)
    {
        const auto mid = 0.5 * (lo + hi);
        (taperDb (mid) < a ? lo : hi) = mid;
    }
    return (float) (0.5 + std::copysign (0.25 * (lo + hi), dialDb));
}
std::vector<std::pair<int, float>> linkedEdit (const EffectParams& p, int param, float value)
{
    std::vector<std::pair<int, float>> edits { { param, value } };
    if (! on (value))
        return edits;
    if (param == h32)
    {
        for (const int other : { (int) modern, (int) console4k, (int) voicing })
            if (on (p[(std::size_t) other]))
                edits.push_back ({ other, 0.0f });
    }
    else if ((param == modern || param == console4k || param == voicing) && on (p[h32]))
        edits.push_back ({ (int) h32, 0.0f });
    return edits;
}

// round 145: the Vocal strip voicing's settings (the reference's own laws, core/VoxStrip.h)
voxstrip::Settings vocalSettings (const EffectParams& p) noexcept
{
    namespace vs = voxstrip;
    vs::Settings s;
    s.inputDb = vs::gainDb (p[vInput]);
    s.outputDb = vs::gainDb (p[vOutput]);
    s.order = vs::orderOf (p[vOrder]);
    s.dsOn = on (p[vDsOn]); s.dsSplit = on (p[vDsSplit]); s.dsLookahead = on (p[vDsLookahead]); s.dsListen = on (p[vDsListen]);
    s.dsHz = vs::dsFreqHz (p[vDsFreq]); s.dsThresholdDb = vs::thresholdDb (p[vDsThreshold]);
    s.dpOn = on (p[vDpOn]); s.dpSplit = on (p[vDpSplit]); s.dpLookahead = on (p[vDpLookahead]); s.dpListen = on (p[vDpListen]);
    s.dpHz = vs::dpFreqHz (p[vDpFreq]); s.dpThresholdDb = vs::thresholdDb (p[vDpThreshold]);
    s.eqOn = on (p[vEqOn]); s.hpfOn = on (p[vHpfOn]); s.notchOn = on (p[vNotchOn]); s.highOn = on (p[vHighOn]);
    s.hpfHz = vs::hpfHz (p[vHpfFreq]); s.notchHz = vs::notchHz (p[vNotchFreq]); s.notchDb = vs::notchGainDb (p[vNotchGain]);
    s.highHz = vs::highHz (p[vHighFreq]); s.highDb = vs::highGainDb (p[vHighGain]);
    s.compOn = on (p[vCompOn]); s.softKnee = on (p[vKnee]); s.drive = on (p[vDrive]);
    s.expThresholdDb = vs::expThresholdDb (p[vExpThreshold]); s.compThresholdDb = vs::thresholdDb (p[vCompThreshold]);
    s.ratio = vs::ratio (p[vRatio]); s.attackMs = vs::attackMs (p[vAttack]); s.releaseMs = vs::releaseMs (p[vRelease]);
    s.makeupDb = vs::makeupDb (p[vMakeup]);
    return s;
}


namespace
{
constexpr double kneeDb = 6.0;

// Giannoulis et al. 2012, eq. (4): soft-knee gain computer, output level for input level x (dB)
double gainComputer (double x, double threshold, double r)
{
    const auto over = x - threshold;
    if (2.0 * over < -kneeDb)
        return x;
    if (2.0 * std::abs (over) <= kneeDb)
        return x + (1.0 / r - 1.0) * (over + kneeDb / 2.0) * (over + kneeDb / 2.0) / (2.0 * kneeDb);
    return threshold + over / r;
}

// the EQ section's filters (shared by the processor and responseDb)
struct EqDesign
{
    OnePoleHp hp1;
    Biquad hp2, lp, lf, lmf, hmf, hf;
    bool hpOn = false, lpOn = false;

    void design (const EffectParams& p, double sr)
    {
        if (h32Voicing (p)) // round 190le: the 32C voicing's own EQ
        {
            design32 (p, sr);
            return;
        }
        const bool black = on (p[curve]);
        hpOn = p[hpf] > 0.0f;
        lpOn = p[lpf] > 0.0f;
        if (hpOn)
        {
            // 3rd-order Butterworth high-pass: a first-order section and a second-order one with Q = 1
            hp1.set (sr, hpfHz (p[hpf]));
            hp2.filter (sr, 1, hpfHz (p[hpf]), 1.0);
        }
        if (lpOn)
            lp.filter (sr, 0, std::min (lpfHz (p[lpf]), sr * 0.45), 0.70710678);

        const auto nyq = sr * 0.49;
        // shelves: "brown" curves are plain (S = 1, no overshoot); "black" ones have the resonant shelf with the small
        // dip / bump before the shelf that many console EQs show (S > 1)
        const auto shelfS = black ? 1.6 : 1.0;
        const auto lg = bandGainDb (p[lfGain], black), hg = bandGainDb (p[hfGain], black);
        if (on (p[lfBell]))
            lf.peaking (sr, lfHz (p[lfFreq]), black ? propQ (0.9, lg) : 0.9, lg);
        else
            lf.shelf (sr, lfHz (p[lfFreq]), lg, false, shelfS);
        if (on (p[hfBell]))
            hf.peaking (sr, std::min (hfHz (p[hfFreq]), nyq), black ? propQ (0.9, hg) : 0.9, hg);
        else
            hf.shelf (sr, std::min (hfHz (p[hfFreq]), nyq), hg, true, shelfS);

        const auto mg = bandGainDb (p[lmfGain], black), ng = bandGainDb (p[hmfGain], black);
        lmf.peaking (sr, lmfHz (p[lmfFreq]), black ? propQ (bandQ (p[lmfQ]), mg) : bandQ (p[lmfQ]), mg);
        hmf.peaking (sr, std::min (hmfHz (p[hmfFreq]), nyq), black ? propQ (bandQ (p[hmfQ]), ng) : bandQ (p[hmfQ]), ng);
    }

    // "black" bells: proportional Q — wide for small boosts / cuts, narrower as the gain grows
    static double propQ (double q, double gainDb) { return std::max (0.2, q * (0.5 + std::abs (gainDb) / 12.0)); }

    // ---- round 190le: the 32C voicing (Harrison 32Classic, measured on tp172c's H32_eq impulse grid at 48 kHz; every
    // law below reproduced the 148 renders within 0.05 dB rms, lab /mnt/e/lynx-work/harrison190le/lab):
    //  - filters: second-order Butterworth high- / low-pass at the dial, magnitude-matched (no bilinear cramping: the
    //    20 kHz low-pass is -2.4 dB at 18 kHz, as the original's always-in default);
    //  - Lo: a first-order shelf (analog (s + wc sqrtG) / (s + wc / sqrtG)), bilinear, prewarped at its centre;
    //  - Hi: a first-order shelf whose magnitude equals the analog one at DC, at its centre and at Nyquist;
    //  - bells (the mids, and the end bands in Bell mode): magnitude-matched peaking filters at the dial, Q(|gain|).
    // M. Vicanek, "Matched Second Order Digital Filters" (2016) for the matched sections; the first-order match is the
    // same idea with one pole (three magnitude conditions, a closed-form quadratic for the pole)
    void design32 (const EffectParams& p, double sr)
    {
        hpOn = p[hpf] > 0.0f;
        lpOn = p[lpf] > 0.0f;
        hp1.bypass();
        if (hpOn)
            matchedPass (hp2, sr, h32HpfHz (p[hpf]), true);
        if (lpOn)
            matchedPass (lp, sr, h32LpfHz (p[lpf]), false);
        const bool loBell = on (p[lfBell]), hiBell = on (p[hfBell]);
        if (loBell)
            bell32 (lf, sr, h32LfHz (p[lfFreq], true), h32BellDb (p[lfGain]));
        else
            lowShelf32 (lf, sr, h32LfHz (p[lfFreq], false), h32ShelfDb (p[lfGain]));
        if (hiBell)
            bell32 (hf, sr, h32HfHz (p[hfFreq], true), h32BellDb (p[hfGain]));
        else
            highShelf32 (hf, sr, h32HfHz (p[hfFreq], false), h32ShelfDb (p[hfGain]));
        bell32 (lmf, sr, h32LmfHz (p[lmfFreq]), h32BellDb (p[lmfGain]));
        bell32 (hmf, sr, h32HmfHz (p[hmfFreq]), h32BellDb (p[hmfGain]));
    }

    // the poles of an analog second-order section (s^2 + 2 zeta s + 1 at w0) by z = e^(sT)
    static void matchedPoles (double w0, double zeta, double& a1, double& a2) noexcept
    {
        a1 = zeta <= 1.0 ? -2.0 * std::exp (-zeta * w0) * std::cos (std::sqrt (1.0 - zeta * zeta) * w0)
                         : -2.0 * std::exp (-zeta * w0) * std::cosh (std::sqrt (zeta * zeta - 1.0) * w0);
        a2 = std::exp (-2.0 * zeta * w0);
    }

    // Butterworth (Q 1/sqrt 2) high- / low-pass, magnitude-matched at DC, the corner and Nyquist (Vicanek's HP / LP)
    static void matchedPass (Biquad& b, double sr, double hz, bool high) noexcept
    {
        constexpr double q = 0.70710678118654752;
        const double w0 = 2.0 * pi * std::clamp (hz, 1.0, sr * 0.49) / sr;
        double a1, a2;
        matchedPoles (w0, 0.5 / q, a1, a2);
        const double A0 = (1.0 + a1 + a2) * (1.0 + a1 + a2), A1 = (1.0 - a1 + a2) * (1.0 - a1 + a2), A2 = -4.0 * a2;
        const double p1 = std::sin (w0 / 2.0) * std::sin (w0 / 2.0), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
        if (high)
        {
            const double b0 = q * std::sqrt (std::max (A0 * p0 + A1 * p1 + A2 * p2, 0.0)) / (4.0 * p1);
            b.set (b0, -2.0 * b0, b0, 1.0, a1, a2);
            return;
        }
        const double R1 = (A0 * p0 + A1 * p1 + A2 * p2) * q * q;
        const double B0 = A0, B1 = (R1 - B0 * p0) / p1;
        const double b0 = 0.5 * (std::sqrt (B0) + std::sqrt (std::max (B1, 0.0)));
        b.set (b0, std::sqrt (B0) - b0, 0.0, 1.0, a1, a2);
    }

    static void bell32 (Biquad& b, double sr, double hz, double db) noexcept
    {
        if (std::abs (db) < 1e-4)
            b.set (1.0, 0.0, 0.0, 1.0, 0.0, 0.0);
        else
            voxstrip::matchedPeak (b, sr, hz, h32Q (db), db);
    }

    static void lowShelf32 (Biquad& b, double sr, double centreHz, double db) noexcept
    {
        const double g = std::sqrt (dbToGain (db)), wc = 2.0 * pi * std::min (centreHz, sr * 0.45);
        const double wz = wc * g, wp = wc / g, k = wc / std::tan (wc / (2.0 * sr));
        b.set (k + wz, wz - k, 0.0, k + wp, wp - k, 0.0);
    }

    static void highShelf32 (Biquad& b, double sr, double centreHz, double db) noexcept
    {
        if (std::abs (db) < 1e-4)
        {
            b.set (1.0, 0.0, 0.0, 1.0, 0.0, 0.0);
            return;
        }
        // analog |H|^2 = G^2 (w^2 + wz^2) / (w^2 + wp^2), wz = wc / sqrtG, wp = wc sqrtG: 1 at DC, G at the centre
        const double G = dbToGain (db), sg = std::sqrt (G), wc = 2.0 * pi * std::min (centreHz, sr * 0.45);
        const double wz = wc / sg, wp = wc * sg, wn = pi * sr;
        const double hn = G * G * (wn * wn + wz * wz) / (wn * wn + wp * wp), hm = G;
        const double phi = std::sin (wc / (2.0 * sr)) * std::sin (wc / (2.0 * sr));
        // |1 + a1 z^-1|^2 = (1 + a1)^2 - 4 a1 phi (phi = sin^2 (w / 2)); the three conditions give a1^2 + B a1 + 1 = 0
        const double P = (1.0 - phi) - hm, Q = hn * phi;
        const double B = (2.0 * P - 2.0 * Q + 4.0 * hm * phi) / (P + Q);
        if (! std::isfinite (B) || B * B <= 4.0)
        {
            lowShelf32 (b, sr, centreHz, 0.0); // (never with the original's ranges) flat rather than unstable
            return;
        }
        const double big = 0.5 * (-B - std::copysign (std::sqrt (B * B - 4.0), B)), a1 = 1.0 / big;
        const double s = 1.0 + a1, d = std::sqrt (hn) * (1.0 - a1);
        b.set (0.5 * (s + d), 0.5 * (s - d), 0.0, 1.0, a1, 0.0);
    }
};
} // namespace

// E voicing: Ridge's controls in the console's units (the shared ranges use Ridge's own laws)
vmatch::echannel::Settings consoleSettingsOf (const EffectParams& p) noexcept
{
    vmatch::echannel::Settings e;
    e.inputDb = trimDb (p[input]);
    e.outputDb = trimDb (p[output]);
    e.phase = on (p[phase]);
    e.hpHz = p[hpf] > 0.0f ? hpfHz (p[hpf]) : 0.0;
    e.lpKHz = p[lpf] > 0.0f ? lpfHz (p[lpf]) / 1000.0 : 0.0;
    e.lfGain = bandGainDb (p[lfGain], false);
    e.lfHz = lfHz (p[lfFreq]);
    e.lfBell = on (p[lfBell]);
    e.lmfGain = bandGainDb (p[lmfGain], false);
    e.lmfKHz = lmfHz (p[lmfFreq]) / 1000.0;
    e.lmfQ = eQ (p[lmfQ]);
    e.hmfGain = bandGainDb (p[hmfGain], false);
    e.hmfKHz = hmfHz (p[hmfFreq]) / 1000.0;
    e.hmfQ = eQ (p[hmfQ]);
    e.hfGain = bandGainDb (p[hfGain], false);
    e.hfKHz = hfHz (p[hfFreq]) / 1000.0;
    e.hfBell = on (p[hfBell]);
    e.eqOn = on (p[eqOn]);
    e.compRatio = p[compRatio] <= 0.0005f ? 1.0 : ratio (p[compRatio]);
    e.compThreshold = eCompThresholdDb (p[compThreshold]);
    e.compRelease = releaseSeconds (p[ridge::compRelease]);
    e.compFast = on (p[compFastAttack]);
    e.expRange = eGateRangeDb (p[gateRange]);
    e.expThreshold = eGateThresholdDb (p[gateThreshold]);
    e.expRelease = releaseSeconds (p[ridge::gateRelease]);
    e.expFast = on (p[gateFastAttack]);
    e.gate = ! on (p[expander]);
    e.dynOn = on (p[dynOn]);
    e.dynamicsAfterEq = ! on (p[order]);
    e.filtersBeforeDynamics = on (p[filterSplit]);
    e.eqToSidechain = on (p[eqToSidechain]); // round 165
    if (gch::lawOn (p) && ! k4Voicing (p)) // round 190mt: the G-Channel EQ law (its own band values and ranges)
    {
        e.gLaw = 1;
        e.lfGain = gch::gainDb (p[gLfGain]);
        e.lfHz = gch::lfHz (p[gLfHz]);
        e.lmfGain = gch::gainDb (p[gLmfGain]);
        e.lmfKHz = gch::lmfKHz (p[gLmfKHz]);
        e.lmfQ = gch::q (p[gLmfQ]);
        e.hmfGain = gch::gainDb (p[gHmfGain]);
        e.hmfKHz = gch::hmfKHz (p[gHmfKHz]);
        e.hmfQ = gch::q (p[gHmfQ]);
        e.hfGain = gch::gainDb (p[gHfGain]);
        e.hfKHz = gch::hfKHz (p[gHfKHz]);
        e.lfBell = e.hfBell = false;
        e.lmfDiv3 = on (p[gLmfDiv3]);
        e.hmfMult3 = on (p[gHmfX3]); // (rollup step 13: the field shared with the Pink colour)
    }
    if (k4Voicing (p)) // round 148: the 4K console (its own Q scale, colour, mic pre, VCA, make-up, mix)
    {
        e.model = 1;
        e.colour = k4ColourIndex (p[k4Colour]);
        e.lmfQ = k4Q (p[lmfQ]);
        e.hmfQ = k4Q (p[hmfQ]);
        e.k4g = on (p[k4gLaw]); // round 190lb: the SSL 4K G's own filters and ceiling
        e.e18HighPass = on (p[k4eHpLaw]); // round 190lb: the SSL 4K E's Black / Orange high-pass
        e.lpKHz = e.lpKHz >= 15.9 && ! e.k4g ? 0.0 : e.lpKHz;
        e.filtersBeforeDynamics = true;
        e.pre = on (p[k4Pre]);
        e.micDb = k4MicDb (p[k4Mic]);
        e.vca = on (p[analog]);
        e.autoMakeup = on (p[autoMakeup]);
        e.makeupOffsetDb = k4OffsetDb (p[k4MakeupOffset]);
        e.compMix = std::clamp ((double) p[compMix], 0.0, 1.0);
        if (on (p[k4Pink])) // round 190lb: the SSL 4K G's Pink colour, its dials in their own ranges
        {
            e.pink = true;
            e.lfGain *= 18.0 / 15.0;
            e.lmfGain *= 22.0 / 15.0;
            e.hmfGain *= 22.0 / 15.0;
            e.hfGain *= 20.0 / 15.0;
            e.lmfDiv3 = on (p[k4LmfDiv3]);
            e.hmfMult3 = on (p[k4HmfMult3]);
        }
    }
    return e;
}


// round tp172c: the Modern voicing's settings (the shared controls in the reference's own units)
vmatch::strip2::Settings modernSettingsOf (const EffectParams& p) noexcept
{
    vmatch::strip2::Settings m;
    m.inputDb = trimDb (p[input]);
    m.outputDb = trimDb (p[output]);
    m.phase = on (p[phase]);
    m.hpHz = mHpfHz (p[hpf]);
    m.lpKHz = mLpfKHz (p[lpf]);
    m.typeG = on (p[curve]);
    m.lfGain = mLfGainDb (p[lfGain]);
    m.lfHz = mLfHz (p[lfFreq]);
    m.lfBell = on (p[lfBell]);
    m.lmfGain = mGainDb (p[lmfGain]);
    m.lmfKHz = mLmfKHz (p[lmfFreq]);
    m.lmfQ = mQ (p[lmfQ]);
    m.hmfGain = mGainDb (p[hmfGain]);
    m.hmfKHz = mHmfKHz (p[hmfFreq]);
    m.hmfQ = mQ (p[hmfQ]);
    m.hfGain = mGainDb (p[hfGain]);
    m.hfKHz = mHfKHz (p[hfFreq]);
    m.hfBell = on (p[hfBell]);
    m.eqOn = on (p[eqOn]);
    m.compRatio = mRatio (p[compRatio]);
    m.compThreshold = eCompThresholdDb (p[compThreshold]);
    m.compRelease = releaseSeconds (p[ridge::compRelease]);
    m.compFast = on (p[compFastAttack]);
    m.compPeak = on (p[compPeak]);
    m.compMix = std::clamp ((double) p[compMix], 0.0, 1.0);
    m.autoMakeup = on (p[autoMakeup]);
    m.makeupOffsetDb = k4OffsetDb (p[k4MakeupOffset]);
    m.expander = on (p[expander]);
    m.gateFast = on (p[gateFastAttack]);
    m.gateThreshold = eGateThresholdDb (p[gateThreshold]);
    m.gateRange = eGateRangeDb (p[gateRange]);
    m.gateRelease = releaseSeconds (p[ridge::gateRelease]);
    m.gateHold = mHoldSeconds (p[gateHold]);
    m.dynOn = on (p[dynOn]);
    m.dynamicsPreEq = on (p[order]);
    return m;
}

double responseDb (const EffectParams& p, double sampleRate, double hz)
{
    if (modernVoicing (p)) // round tp172c
        return vmatch::strip2::responseDb (modernSettingsOf (p), sampleRate, hz);
    if (k4Voicing (p) || eVoicing (p)) // round 148: the console's own curve
        return vmatch::echannel::responseDb (consoleSettingsOf (p), sampleRate, hz);
    EqDesign d;
    d.design (p, sampleRate);
    const auto w = 2.0 * pi * hz / sampleRate;
    double m = 1.0;
    if (d.hpOn)
        m *= d.hp1.mag (w) * biquadMag (d.hp2, w);
    if (d.lpOn)
        m *= biquadMag (d.lp, w);
    if (on (p[eqOn]))
        m *= biquadMag (d.lf, w) * biquadMag (d.lmf, w) * biquadMag (d.hmf, w) * biquadMag (d.hf, w);
    return gainToDb (m);
}

double compGrCapDb (float v) noexcept { return v > 1e-6f ? 60.0 * std::min (1.0f, v) : 1e9; }
double compAttackFineSeconds (float v) noexcept { return 0.25 * std::clamp (v, 0.0f, 1.0f); }

// round 190mt: the G-Channel EQ law's stored values (MixSuite.h gch)
namespace gch
{
namespace
{
float logValue (double x, double lo, double hi) noexcept { return (float) std::clamp (std::log (x / lo) / std::log (hi / lo), 0.0, 1.0); }
double logOf (float v, double lo, double hi) noexcept { return lo * std::pow (hi / lo, std::clamp ((double) v, 0.0, 1.0)); }
}
float gainValue (double db) noexcept { return (float) std::clamp ((db + 20.0) / 40.0, 0.0, 1.0); }
double gainDb (float v) noexcept { return 40.0 * std::clamp ((double) v, 0.0, 1.0) - 20.0; }
float lfValue (double hz) noexcept { return logValue (hz, 30.0, 450.0); }
double lfHz (float v) noexcept { return logOf (v, 30.0, 450.0); }
float hfValue (double khz) noexcept { return logValue (khz, 1.5, 16.0); }
double hfKHz (float v) noexcept { return logOf (v, 1.5, 16.0); }
float lmfValue (double khz) noexcept { return logValue (khz, 0.2, 2.5); }
double lmfKHz (float v) noexcept { return logOf (v, 0.2, 2.5); }
float hmfValue (double khz) noexcept { return logValue (khz, 0.6, 7.0); }
double hmfKHz (float v) noexcept { return logOf (v, 0.6, 7.0); }
float qValue (double q) noexcept { return (float) std::clamp ((q - 0.1) / 3.4, 0.0, 1.0); }
double q (float v) noexcept { return 0.1 + 3.4 * std::clamp ((double) v, 0.0, 1.0); }
bool lawOn (const EffectParams& p) noexcept { return p[(std::size_t) gEqLaw] > 0.5f; }
} // namespace gch

double compressorCurveDb (const EffectParams& p, double inputDb)
{
    if (modernVoicing (p)) // round tp172c: the Modern voicing's measured law
        return vmatch::strip2::compStaticDb (modernSettingsOf (p), inputDb);
    const auto out = gainComputer (inputDb, compThresholdDb (p[compThreshold]), ratio (p[compRatio]));
    return std::max (out, inputDb - compGrCapDb (p[compGrCap]));
}

// ---- round tp172c6: the DRIVE section ----
// Each model is a static curve per drive position, fitted black-box on the trials' stairs (a 1 kHz sine, -51 .. -9 dBFS
// RMS: fundamental, H2, H3, H5; tp172c data), and its linear tone (the impulse renders): x -> o * T f(x / T) with
// f(u) = u / (1 + |u|^p)^(1/p) (the negative half clips a dB later), the negative half scaled by k (a level-independent
// H2), + c2 y^2 (a level-dependent H2); then a low bell and a high shelf (and the amps' cabinet low-pass). The positions
// between the measured ones interpolate the fitted values. Saturate's curve moves with its dial (-24 .. +24 dB into
// the clipper, the level compensated: +0.9 dB below it, as measured).
namespace
{
struct DriveNode
{
    float tDb, p, k, oDb, aDb, c2, bellDb, shelfDb;
};
struct DriveModelDef
{
    double lo, hi;          // the dial's range in the model's units
    int nodes;              // measured positions, equally spaced over the dial
    const DriveNode* node;
    double bellHz, bellQ, shelfHz, lpHz, lpQ;
    int lpSections;
    double hpHz, hpQ, bell2Hz, bell2Q, bell2Db;
    double apHz;            // first-order all-pass (0 = none)
    // round tp172c9: the parts of the tone that sit before the curve (the amps': their sweeps compress the highs less /
    // more than the 1 kHz stair at drive): preMask = the elements run ahead of it (1 bell, 2 shelf, 8 high-pass,
    // 16 second bell); preLpHz / preLpQ = a low-pass ahead of it whose inverse the cabinet low-pass takes after it
    // (that one becomes LP(lpHz) / LP(preLpHz): the same linear tone); preShelfDb = a pre-emphasis shelf. Both halves
    // stay 0 dB at 1 kHz.
    int preMask;
    double preLpHz, preLpQ;
    double preShelfDb;      // a high shelf at shelfHz ahead of the curve (the node's own shelf stays after it)
};
#include "core/RidgeDriveTables.inc"

DriveNode driveNodeAt (int model, float v) noexcept
{
    const auto& m = kDriveModels[std::clamp (model, 0, (int) driveModels - 1)];
    if (model == driveSaturate)
    {
        auto n = m.node[0];
        n.tDb = (float) (n.tDb - lin (v, m.lo, m.hi));
        return n;
    }
    const auto x = (double) std::clamp (v, 0.0f, 1.0f) * (m.nodes - 1);
    const auto i = std::min ((int) x, m.nodes - 2);
    const auto t = (float) (x - i);
    const auto& a = m.node[i];
    const auto& b = m.node[i + 1];
    auto mix = [t] (float u, float w) { return u + (w - u) * t; };
    return { mix (a.tDb, b.tDb), mix (a.p, b.p), mix (a.k, b.k), mix (a.oDb, b.oDb), mix (a.aDb, b.aDb), mix (a.c2, b.c2),
             mix (a.bellDb, b.bellDb), mix (a.shelfDb, b.shelfDb) };
}

struct DriveShape
{
    double t = 1, p = 2, k = 1, o = 1, r = 1, c2 = 0, ip = 0.5;
    void set (const DriveNode& n) noexcept
    {
        t = std::pow (10.0, n.tDb / 20.0);
        p = std::max (0.3, (double) n.p);
        ip = 1.0 / p;
        k = n.k;
        o = std::pow (10.0, n.oDb / 20.0);
        r = std::pow (10.0, n.aDb / 20.0);
        c2 = n.c2;
    }
    double operator() (double x) const noexcept
    {
        const auto tt = x >= 0.0 ? t : t * r;
        const auto u = x / tt;
        auto y = o * tt * u / std::pow (1.0 + std::pow (std::abs (u), p), ip);
        if (y < 0.0)
            y *= k;
        return y + c2 * y * y;
    }
};
} // namespace

int driveModelIndex (float v) noexcept { return std::clamp ((int) std::lround (v * (float) (driveModels - 1)), 0, (int) driveModels - 1); }
float driveModelValue (int model) noexcept { return (float) std::clamp (model, 0, (int) driveModels - 1) / (float) (driveModels - 1); }
const char* driveModelName (int model) noexcept
{
    static const char* names[driveModels] { "Saturate", "Console E", "Console G", "Console A", "Console N", "Console Y", "Tube",
                                            "Guitar amp", "Bass amp" };
    return names[std::clamp (model, 0, (int) driveModels - 1)];
}
double driveAmountUnits (int model, float v) noexcept
{
    const auto& m = kDriveModels[std::clamp (model, 0, (int) driveModels - 1)];
    return lin (v, m.lo, m.hi);
}
float driveAmountValue (int model, double units) noexcept
{
    const auto& m = kDriveModels[std::clamp (model, 0, (int) driveModels - 1)];
    return (float) std::clamp ((units - m.lo) / (m.hi - m.lo), 0.0, 1.0);
}
double driveInputDb (float v) noexcept { return lin (v, -24.0, 24.0); }
double driveTrimDb (float v) noexcept { return lin (v, -24.0, 24.0); }
double driveCurve (const EffectParams& p, double x) noexcept
{
    DriveShape s;
    const auto model = driveModelIndex (p[driveModel]);
    s.set (driveNodeAt (model, p[driveAmount]));
    return s (x * dbToGain (driveInputDb (p[driveInput]))) * dbToGain (driveTrimDb (p[driveTrim]));
}

namespace
{
// the stage: input gain -> curve (4x oversampled, a lookup table rebuilt when the settings move) -> 2 Hz DC blocker ->
// tone -> trim, mixed with the dry signal (delayed by the oversampler's latency)
class DriveStage
{
public:
    static int latency() noexcept { return Oversampler::latency(); }

    void prepare (double rate) noexcept
    {
        sr = rate;
        dcCoef = std::exp (-2.0 * 3.141592653589793 * 2.0 / sr);
        for (auto& o : os)
            o.setFactor (4);
        reset();
    }

    void reset() noexcept
    {
        for (auto& o : os)
            o.reset();
        for (auto* b : { &bell, &bell2, &shelf, &lp, &lp2, &hp, &ap, &preLp, &emphShelf })
            b->reset();
        dc[0] = dc[1] = dcIn[0] = dcIn[1] = 0.0;
        for (auto& ring : dry)
            ring.fill (0.0f);
        dryPos = 0;
        built = false;
    }

    void process (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        process (l, r, n, driveModelIndex (p[driveModel]), p[driveAmount], (float) dbToGain (driveInputDb (p[driveInput])),
                 (float) dbToGain (driveTrimDb (p[driveTrim])), std::clamp (p[driveMix], 0.0f, 1.0f));
    }

    // round tp172c7: the same with explicit settings (Kiln Channel drives the models with its own controls)
    void process (float* l, float* r, int n, int model, float amount, float inGain, float trim, float mix) noexcept
    {
        if (! built || model != lastModel || std::abs (amount - lastAmount) > 2e-4f)
            rebuild (model, amount);
        for (int start = 0; start < n; start += chunk)
            run (l + start, r + start, std::min (chunk, n - start), inGain, trim, mix);
    }

private:
    void rebuild (int model, float amount) noexcept
    {
        lastModel = model;
        lastAmount = amount;
        built = true;
        const auto node = driveNodeAt (model, amount);
        DriveShape s;
        s.set (node);
        for (int i = 0; i < tableSize; ++i)
            table[(std::size_t) i] = (float) s (-tableRange + 2.0 * tableRange * i / (tableSize - 1));
        shape = s;
        const auto& m = kDriveModels[(std::size_t) model];
        bell.peaking (sr, std::min (m.bellHz, sr * 0.45), m.bellQ, node.bellDb);
        shelf.shelf (sr, std::min (m.shelfHz, sr * 0.45), node.shelfDb, true);
        bell2On = std::abs (m.bell2Db) > 1e-6;
        bell2.peaking (sr, std::min (m.bell2Hz, sr * 0.45), m.bell2Q, m.bell2Db);
        lpSections = m.lpHz > 0.0 ? m.lpSections : 0;
        lp.filter (sr, 0, std::min (m.lpHz > 0.0 ? m.lpHz : 20000.0, sr * 0.45), m.lpQ);
        lp2 = lp;
        preLpOn = m.preLpHz > 0.0 && lpSections == 1;
        if (preLpOn)
        {
            // LP(lpHz) / LP(preLpHz): both share the (1 + z^-1)^2 numerator, so the quotient is a stable biquad
            preLp.filter (sr, 0, std::min (m.preLpHz, sr * 0.45), m.preLpQ);
            const auto gain = (lp.b0) / preLp.b0;
            lp.b0 = gain;
            lp.b1 = gain * preLp.a1;
            lp.b2 = gain * preLp.a2;
        }
        pre = m.preMask;
        preShelfOn = std::abs (m.preShelfDb) > 1e-6;
        emphShelf.shelf (sr, std::min (m.shelfHz, sr * 0.45), m.preShelfDb, true);
        hpOn = m.hpHz > 0.0;
        hp.filter (sr, 1, std::max (m.hpHz, 1.0), m.hpQ);
        // first-order all-pass (s - a) / (s + a) by the bilinear transform: unit gain, so the tone's 1 kHz norm ignores it
        apOn = m.apHz > 0.0;
        if (apOn)
        {
            const auto k = std::tan (3.141592653589793 * std::min (m.apHz, sr * 0.45) / sr);
            ap.b0 = (1.0 - k) / (1.0 + k);
            ap.b1 = -1.0;
            ap.b2 = 0.0;
            ap.a1 = (k - 1.0) / (k + 1.0);
            ap.a2 = 0.0;
        }
        // the curve's gain was measured at 1 kHz: the tone (each half) is 0 dB there
        const auto w = 2.0 * 3.141592653589793 * 1000.0 / sr;
        double g = 1.0, gp = 1.0;
        auto part = [&] (const Biquad& b, int bit) { (pre & bit ? gp : g) *= biquadMag (b, w); };
        part (bell, preBell);
        part (shelf, preShelf);
        if (bell2On) part (bell2, preBell2);
        for (int k = 0; k < lpSections; ++k) g *= biquadMag (lp, w);
        if (preLpOn) gp *= biquadMag (preLp, w);
        if (preShelfOn) gp *= biquadMag (emphShelf, w);
        if (hpOn) part (hp, preHp);
        toneNorm = (float) (1.0 / std::max (1e-6, g));
        preNorm = (float) (1.0 / std::max (1e-6, gp));
    }

    void run (float* l, float* r, int n, float inGain, float trim, float mix) noexcept
    {
        const auto lat = latency();
        float* ch[2] = { l, r };
        float dryChunk[2][chunk];
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                // the dry signal, delayed by the oversampler's latency (aligned with the driven path)
                auto& ring = dry[(std::size_t) c];
                ring[(std::size_t) ((dryPos + i) & (ringSize - 1))] = ch[c][i];
                dryChunk[c][i] = ring[(std::size_t) ((dryPos + i - lat) & (ringSize - 1))];
                ch[c][i] *= inGain;
            }
        dryPos = (dryPos + n) & (ringSize - 1);
        if (pre != 0 || preLpOn || preShelfOn)
        {
            if (preShelfOn) emphShelf.processBlock (l, r, n);
            if (pre & preBell) bell.processBlock (l, r, n);
            if (pre & preShelf) shelf.processBlock (l, r, n);
            if (bell2On && (pre & preBell2)) bell2.processBlock (l, r, n);
            if (preLpOn) preLp.processBlock (l, r, n);
            if (hpOn && (pre & preHp)) hp.processBlock (l, r, n);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    ch[c][i] *= preNorm;
        }
        for (int c = 0; c < 2; ++c)
            os[(std::size_t) c].process (ch[c], n, LookupFn { this }); // (round 191a-C: with its block form)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                // 2 Hz DC blocker (the asymmetric halves and c2 leave an offset): y[n] = x[n] - x[n-1] + R y[n-1]
                const double x = ch[c][i];
                const auto y = x - dcIn[c] + dcCoef * dc[c];
                dcIn[c] = x;
                dc[c] = y;
                ch[c][i] = (float) y;
            }
        if (! (pre & preBell))
            bell.processBlock (l, r, n);
        if (! (pre & preShelf))
            shelf.processBlock (l, r, n);
        if (bell2On && ! (pre & preBell2))
            bell2.processBlock (l, r, n);
        if (lpSections > 0)
            lp.processBlock (l, r, n);
        if (lpSections > 1)
            lp2.processBlock (l, r, n);
        if (hpOn && ! (pre & preHp))
            hp.processBlock (l, r, n);
        if (apOn)
            ap.processBlock (l, r, n);
        const auto wet = trim * toneNorm * mix;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                ch[c][i] = ch[c][i] * wet + (1.0f - mix) * dryChunk[c][i];
    }

    float lookup (float x) const noexcept
    {
        const auto pos = ((double) x + tableRange) * ((tableSize - 1) / (2.0 * tableRange));
        if (pos <= 0.0 || pos >= tableSize - 1)
            return (float) shape (x); // beyond +-4 (+12 dBFS): the curve itself
        const auto i = (int) pos;
        const auto t = (float) (pos - i);
        return table[(std::size_t) i] + (table[(std::size_t) i + 1] - table[(std::size_t) i]) * t;
    }

    // Round 191a-C (CPU, the same bits): lookup() over the oversampler's block, two values per SSE2 double vector for the
    // position (its double arithmetic, cvttpd = the (int) cast, the float of the fraction), the table reads scalar and the
    // interpolation in float lanes; a pair with a value beyond the table takes lookup() value by value
    void lookupBlock (float* x, int n) const noexcept
    {
        int i = 0;
       #if LYNX_BIQUAD_SSE2
        const auto range = _mm_set1_pd (tableRange), scale = _mm_set1_pd ((tableSize - 1) / (2.0 * tableRange));
        const auto zero = _mm_setzero_pd(), top = _mm_set1_pd ((double) (tableSize - 1));
        const float* const tb = table.data();
        for (; i + 2 <= n; i += 2)
        {
            const auto pos = _mm_mul_pd (_mm_add_pd (_mm_cvtps_pd (_mm_castpd_ps (_mm_load_sd ((const double*) (const void*) (x + i)))), range), scale);
            const auto inside = _mm_and_pd (_mm_cmpgt_pd (pos, zero), _mm_cmplt_pd (pos, top));
            if (_mm_movemask_pd (inside) != 3)
            {
                x[i] = lookup (x[i]);
                x[i + 1] = lookup (x[i + 1]);
                continue;
            }
            const auto idx = _mm_cvttpd_epi32 (pos);
            const auto t = _mm_cvtpd_ps (_mm_sub_pd (pos, _mm_cvtepi32_pd (idx)));
            alignas (16) int k[4];
            _mm_store_si128 ((__m128i*) (void*) k, idx);
            const auto a = _mm_setr_ps (tb[k[0]], tb[k[1]], 0.0f, 0.0f), b = _mm_setr_ps (tb[k[0] + 1], tb[k[1] + 1], 0.0f, 0.0f);
            _mm_store_sd ((double*) (void*) (x + i), _mm_castps_pd (_mm_add_ps (a, _mm_mul_ps (_mm_sub_ps (b, a), t))));
        }
       #endif
        for (; i < n; ++i)
            x[i] = lookup (x[i]);
    }
    struct LookupFn
    {
        const DriveStage* d;
        float operator() (float x) const noexcept { return d->lookup (x); }
        void block (float* x, int n) const noexcept { d->lookupBlock (x, n); }
    };

    static constexpr int chunk = 256, ringSize = 1024;
    static constexpr int tableSize = 4097;
    static constexpr double tableRange = 4.0;
    double sr = 44100.0;
    std::array<Oversampler, 2> os;
    std::array<float, tableSize> table {};
    DriveShape shape;
    Biquad bell, bell2, shelf, lp, lp2, hp, ap, preLp, emphShelf;
    bool bell2On = false, hpOn = false, apOn = false, preLpOn = false, preShelfOn = false, built = false;
    int lpSections = 0, pre = 0;
    float toneNorm = 1.0f, preNorm = 1.0f;
    static constexpr int preBell = 1, preShelf = 2, preHp = 8, preBell2 = 16;
    int lastModel = -1;
    float lastAmount = -1.0f;
    double dc[2] {}, dcIn[2] {}, dcCoef = 0.9997;
    std::array<std::array<float, ringSize>, 2> dry {};
    int dryPos = 0;
};
} // namespace

namespace
{
// ---- round tp172c7: Kiln Channel — a single console channel (input, console model, drive, output, the console's
// noise) on the DRIVE section's measured console models; the role: Slate Digital's VCC Channel, measured black-box on
// its trial (VCC_bank / VCC_usa / VCC_x / VCC_nr): its Group had no effect on one channel's sound, its noise reduction
// off adds white, uncorrelated noise at a level per console (measured at 9 dB drive)
std::atomic<int> kilnGroupBypassVotes[9] {};

class KilnChannel final : public Effect
{
    fxsleep::Guard restGuard; // round 190yf: core/FxSleep.h

public:
    ~KilnChannel() override { vote (0, false); }

    void prepare (double rate) noexcept override
    {
        restGuard.prepare (rate); // round 190yf
        drive.prepare (rate);
        reset();
    }
    void reset() noexcept override
    {
        restGuard.reset(); // round 190yf
        drive.reset();
    }
    int latencySamples() const noexcept override { return DriveStage::latency(); }
    // 0..3 = the suite's meters (2 / 3: input / output peaks), 4..7 = input L / R and output L / R (the side columns)
    float controlOutput (int k) const noexcept override { return k >= 4 && k < 8 ? sides[k - 4].load (std::memory_order_relaxed) : meters.read (k); }

    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0); // round 190yf: asleep in silence, bit for bit
        if (restPass.skip())
            return;
        namespace k = kiln;
        const auto group = k::groupOf (p[k::group]);
        const bool ownBypass = p[k::groupBypass] >= 0.5f;
        vote (group, ownBypass);
        const bool bypassed = group > 0 ? kilnGroupBypassVotes[group].load (std::memory_order_relaxed) > 0 : ownBypass;
        const auto mainIn = (float) dbToGain (k::mainDb (p[k::mainIn])), mainOut = (float) dbToGain (k::mainDb (p[k::mainOut]));
        for (int i = 0; i < n; ++i)
        {
            l[i] *= mainIn;
            r[i] *= mainIn;
        }
        const auto inPeak = Meters::peak (l, r, n);
        sides[0].store (Meters::peak (l, l, n), std::memory_order_relaxed);
        sides[1].store (Meters::peak (r, r, n), std::memory_order_relaxed);
        const auto step = k::consoleStep (p[k::console]);
        const auto model = driveConsoleE + step;
        // the console in or out (out: the same latency, so a group bypass never moves the timing)
        drive.process (l, r, n, model, bypassed ? 0.0f : p[k::drive], bypassed ? 1.0f : (float) dbToGain (k::trimDb (p[k::input])),
                       bypassed ? 1.0f : (float) dbToGain (k::trimDb (p[k::output])), bypassed ? 0.0f : 1.0f);
        if (! bypassed && p[k::noiseReduction] < 0.5f)
        {
            static constexpr double noiseDb[6] { -113.9, -113.9, -110.0, -109.8, -101.6, -101.9 };
            const auto sigma = (float) dbToGain (noiseDb[step] + k::trimDb (p[k::output]));
            for (int i = 0; i < n; ++i)
            {
                l[i] += sigma * gauss (noiseL);
                r[i] += sigma * gauss (noiseR);
            }
        }
        for (int i = 0; i < n; ++i)
        {
            l[i] *= mainOut;
            r[i] *= mainOut;
        }
        meters.set (0.0f, 0.0f, inPeak, Meters::peak (l, r, n));
        sides[2].store (Meters::peak (l, l, n), std::memory_order_relaxed);
        sides[3].store (Meters::peak (r, r, n), std::memory_order_relaxed);
    }

private:
    static float gauss (std::uint32_t& st) noexcept
    {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k)
        {
            st ^= st << 13; st ^= st >> 17; st ^= st << 5;
            sum += (float) (st >> 8) * (1.0f / 16777216.0f);
        }
        return (sum - 2.0f) * 1.7320508f; // variance 4/12 -> 1
    }
    // a group's bypass: any channel of the group with its Group bypass on bypasses them all (the original's buttons
    // move together); this channel's vote follows its group and switch
    void vote (int group, bool on) noexcept
    {
        if (group == votedGroup && on == votedOn)
            return;
        if (votedOn && votedGroup > 0)
            kilnGroupBypassVotes[votedGroup].fetch_sub (1, std::memory_order_relaxed);
        if (on && group > 0)
            kilnGroupBypassVotes[group].fetch_add (1, std::memory_order_relaxed);
        votedGroup = group;
        votedOn = on;
    }

    DriveStage drive;
    Meters meters;
    std::array<std::atomic<float>, 4> sides {};
    std::uint32_t noiseL = 0x9e3779b9u, noiseR = 0x7f4a7c15u;
    int votedGroup = 0;
    bool votedOn = false;
};
} // namespace

std::unique_ptr<Effect> makeKiln() { return std::make_unique<KilnChannel>(); }

namespace
{
#include "core/OmniStrip.inc" // round 190mm (scheps): the hidden omni law

class Strip final : public Effect
{
    fxsleep::Guard restGuard { fxsleep::Guard::FreshOnly {} }; // round 190yf: core/FxSleep.h (clean only when new)

public:
    // `initial` (may be null): the slot's parameters, so the latency (the Vocal voicing's look-ahead, the DRIVE
    // section) is known after prepare(), before the first block (issue #113)
    explicit Strip (const EffectParams* initial = nullptr)
    {
        if (initial != nullptr)
            params0 = *initial;
        hasParams0 = initial != nullptr;
    }

    void prepare (double rate) noexcept override
    {
        restGuard.prepare (rate); // round 190yf
        sr = rate;
        console.prepare (rate);
        modernEngine.prepare (rate);
        vocalEngine.prepare (rate);
        drive.prepare (rate);
        omniEngine.prepare (rate);
        reset();
        if (hasParams0)
        {
            vocalLatency = 0;
            if (vocalVoicing (params0))
            {
                vocalEngine.set (vocalSettings (params0));
                vocalLatency = vocalEngine.latencySamples();
            }
            driveLatency = on (params0[driveOn]) ? DriveStage::latency() : 0;
            if (omni::omniLawOn (params0)) // (rollup step 12: the omni law plays without latency, as process() says)
                vocalLatency = driveLatency = 0;
        }
    }

    // round 145: only the Vocal strip voicing's look-ahead adds latency (known from the last block's settings);
    // round tp172c6: + the DRIVE section's oversampler while it is in
    int latencySamples() const noexcept override { return vocalLatency + driveLatency; }

    void reset() noexcept override
    {
        restGuard.reset(); // round 190yf
        console.reset();
        modernEngine.reset();
        vocalEngine.reset();
        drive.reset();
        omniEngine.reset();
        for (auto* d : { &audio, &side })
        {
            d->hp1.reset(); d->hp2.reset(); d->lp.reset(); d->lf.reset(); d->lmf.reset(); d->hmf.reset(); d->hf.reset();
        }
        compGr = 0.0;
        gateGr = 0.0;
        levelEnv = 0.0;
        gateOpen = false;
    }

    float controlOutput (int k) const noexcept override { return meters.read (k); }

    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0); // round 190yf: asleep in silence, bit for bit
        if (restPass.skip())
            return;
        if (omni::omniLawOn (p)) // round 190mm (scheps): the hidden omni law (off = everything below, unchanged)
        {
            const auto inPeak = Meters::peak (l, r, n);
            vocalLatency = 0;
            driveLatency = 0; // (rollup step 12: the omni law has no latency; the DRIVE section is not used)
            omniEngine.process (l, r, n, p);
            meters.set (omniEngine.compGrDb(), omniEngine.gateGrDb(), inPeak, Meters::peak (l, r, n));
            return;
        }
        if (vocalVoicing (p))
        {
            const auto inPeak = Meters::peak (l, r, n);
            vocalEngine.set (vocalSettings (p));
            vocalLatency = vocalEngine.latencySamples();
            vocalEngine.process (l, r, n);
            driveAfterVoicing (l, r, n, p);
            meters.set (vocalEngine.compReductionDb(), std::max (vocalEngine.deEssReductionDb(), vocalEngine.dePlosReductionDb()),
                        inPeak, Meters::peak (l, r, n));
            return;
        }
        vocalLatency = 0;
        if (modernVoicing (p)) // round tp172c
        {
            const auto inPeak = Meters::peak (l, r, n);
            modernEngine.process (l, r, n, modernSettingsOf (p));
            driveAfterVoicing (l, r, n, p);
            meters.set (modernEngine.compReductionDb(), modernEngine.gateReductionDb(), inPeak, Meters::peak (l, r, n));
            return;
        }
        if (k4Voicing (p)) // round 148
        {
            const auto inPeak = Meters::peak (l, r, n);
            console.process (l, r, n, consoleSettingsOf (p));
            driveAfterVoicing (l, r, n, p);
            meters.set (console.compReductionDb(), console.gateReductionDb(), inPeak, Meters::peak (l, r, n));
            return;
        }
        if (eVoicing (p))
        {
            const auto inPeak = Meters::peak (l, r, n);
            console.process (l, r, n, consoleSettingsOf (p));
            driveAfterVoicing (l, r, n, p);
            if (on (p[analog]))
                addAnalogNoise (l, r, n);
            meters.set (console.compReductionDb(), console.gateReductionDb(), inPeak, Meters::peak (l, r, n));
            return;
        }
        audio.design (p, sr);
        side.design (p, sr);
        const auto inPeak = Meters::peak (l, r, n);
        const auto inGain = (float) dbToGain (trimDb (p[input]));
        // round 147b: + the console's automatic make-up when switched on
        const auto outGain = (float) (dbToGain (trimDb (p[output]) + (on (p[autoMakeup]) ? autoMakeupDb (p) : 0.0)) * (on (p[phase]) ? -1.0 : 1.0));
        const bool eq = on (p[eqOn]), dyn = on (p[dynOn]), eqFirst = ! on (p[order]), fts = on (p[filtersToSidechain]);
        const bool eqSc = on (p[eqToSidechain]); // round 165: the filters and the EQ in the side chain only
        // round tp172c6: with the DRIVE section in, the output gain waits until after it
        const bool driveIn = on (p[driveOn]);
        driveLatency = driveIn ? DriveStage::latency() : 0;
        if (driveIn && ! driveWasIn)
            drive.reset();
        driveWasIn = driveIn;
        const auto driveOutGain = driveIn ? 1.0f : outGain;

        // compressor
        const auto thr = compThresholdDb (p[compThreshold]), rat = ratio (p[compRatio]);
        const auto grCap = compGrCapDb (p[compGrCap]);
        const auto compAttack = coef (p[compAttackFine] > 1e-6f ? compAttackFineSeconds (p[compAttackFine]) : (on (p[compFastAttack]) ? 0.001 : 0.010), sr);
        const auto compRel = coef (releaseSeconds (p[ridge::compRelease]), sr);
        const auto cmix = (float) std::clamp (p[compMix], 0.0f, 1.0f);
        const bool compOn = p[compRatio] > 0.0005f;
        // gate / expander
        const auto range = gateRangeDb (p[gateRange]), gthr = gateThresholdDb (p[gateThreshold]);
        const bool gateOn = range > 0.05, expand = on (p[expander]);
        const auto gateAttack = coef (on (p[gateFastAttack]) ? 0.0001 : 0.0015, sr);
        const auto gateRel = coef (releaseSeconds (p[ridge::gateRelease]), sr);
        const auto levelRelease = coef (0.030, sr);
        float maxComp = 0.0f, maxGate = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float a = l[i] * inGain, b = r[i] * inGain;
            if (! fts && ! eqSc)
                filters (audio, a, b);
            if (eq && eqFirst && ! eqSc)
                bands (audio, a, b);

            if (dyn && (compOn || gateOn))
            {
                float sa = a, sb = b;
                if (fts || eqSc)
                    filters (side, sa, sb);
                if (eqSc && eq)
                    bands (side, sa, sb);
                const auto rect = (double) std::max (std::abs (sa), std::abs (sb));
                // level detector: instant attack, 30 ms release (keeps the ripple of low notes out of the gain)
                levelEnv = rect > levelEnv ? rect : levelRelease * levelEnv + (1.0 - levelRelease) * rect;
                const auto peak = levelEnv;

                // gate / expander first (as in console channel dynamics), then the compressor
                if (gateOn)
                {
                    const auto lvl = gainToDb (peak);
                    double target;
                    if (expand) // 1:2 downward expansion below the threshold, limited to the range
                        target = lvl < gthr ? std::min (range, (gthr - lvl)) : 0.0;
                    else
                    {
                        // hysteresis: opens at the threshold, closes 4 dB below it
                        if (lvl >= gthr)
                            gateOpen = true;
                        else if (lvl < gthr - 4.0)
                            gateOpen = false;
                        target = gateOpen ? 0.0 : range;
                    }
                    gateGr = target < gateGr ? gateAttack * gateGr + (1.0 - gateAttack) * target
                                             : gateRel * gateGr + (1.0 - gateRel) * target;
                }
                else
                    gateGr = 0.0;

                if (compOn)
                {
                    const auto x = gainToDb (peak) - gateGr;
                    const auto want = std::min (x - gainComputer (x, thr, rat), grCap);
                    compGr = want > compGr ? compAttack * compGr + (1.0 - compAttack) * want
                                           : compRel * compGr + (1.0 - compRel) * want;
                }
                else
                    compGr = 0.0;

                const auto g = (float) dbToGain (-gateGr);
                const auto c = (float) dbToGain (-compGr);
                const auto wet = g * (cmix * c + (1.0f - cmix));
                a *= wet;
                b *= wet;
                maxComp = std::max (maxComp, (float) compGr);
                maxGate = std::max (maxGate, (float) gateGr);
            }

            if (eq && ! eqFirst && ! eqSc)
                bands (audio, a, b);
            l[i] = a * driveOutGain;
            r[i] = b * driveOutGain;
        }
        // round tp172c6: the DRIVE section sits before the output trim (the strip's own make-up and phase)
        if (driveIn)
        {
            drive.process (l, r, n, p);
            for (int i = 0; i < n; ++i)
            {
                l[i] *= outGain;
                r[i] *= outGain;
            }
        }
        if (on (p[analog]))
            addAnalogNoise (l, r, n);
        meters.set (maxComp, maxGate, inPeak, Meters::peak (l, r, n));
    }

private:
    // round 147b: ANALOG — [EXEC] the reference console with Analog on adds, at its very output (whatever the input,
    // output or compressor settings), white noise of −110.7 dBFS RMS per channel, the two channels uncorrelated; its
    // harmonics are unchanged (H2 … H5 of a 1 kHz / −20 dBFS and a 100 Hz / −6 dBFS sine within 0.4 dB). Gaussian
    // (Irwin–Hall, four uniforms) from a small xorshift generator, one per channel.
    void addAnalogNoise (float* l, float* r, int n) noexcept
    {
        constexpr float sigma = 2.91e-6f; // 10^(−110.73 / 20)
        const auto gauss = [] (std::uint32_t& st) noexcept {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                st ^= st << 13; st ^= st >> 17; st ^= st << 5;
                sum += (float) (st >> 8) * (1.0f / 16777216.0f);
            }
            return (sum - 2.0f) * 1.7320508f; // variance 4/12 → 1
        };
        for (int i = 0; i < n; ++i)
        {
            l[i] += sigma * gauss (noiseL);
            r[i] += sigma * gauss (noiseR);
        }
    }
    std::uint32_t noiseL = 0x9e3779b9u, noiseR = 0x85ebca6bu;


    // round tp172c6: the DRIVE section after a voicing (their output trims are inside them)
    void driveAfterVoicing (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        const bool driveIn = on (p[driveOn]);
        driveLatency = driveIn ? DriveStage::latency() : 0;
        if (driveIn && ! driveWasIn)
            drive.reset();
        driveWasIn = driveIn;
        if (driveIn)
            drive.process (l, r, n, p);
    }

    vmatch::echannel::Channel console;
    vmatch::strip2::Strip modernEngine; // round tp172c
    voxstrip::Engine vocalEngine;
    int vocalLatency = 0;
    DriveStage drive; // round tp172c6
    int driveLatency = 0;
    omnistrip::Engine omniEngine; // round 190mm (scheps): the hidden omni law
    bool driveWasIn = false;
    EffectParams params0 {};
    bool hasParams0 = false;

    static void filters (EqDesign& d, float& a, float& b) noexcept
    {
        if (d.hpOn)
        {
            a = d.hp2.process (d.hp1.process (a, 0), 0);
            b = d.hp2.process (d.hp1.process (b, 1), 1);
        }
        if (d.lpOn)
        {
            a = d.lp.process (a, 0);
            b = d.lp.process (b, 1);
        }
    }

    static void bands (EqDesign& d, float& a, float& b) noexcept
    {
        a = d.hf.process (d.hmf.process (d.lmf.process (d.lf.process (a, 0), 0), 0), 0);
        b = d.hf.process (d.hmf.process (d.lmf.process (d.lf.process (b, 1), 1), 1), 1);
    }

    double sr = 44100.0;
    EqDesign audio, side;
    double compGr = 0.0, gateGr = 0.0, levelEnv = 0.0;
    bool gateOpen = false;
    Meters meters;
};
} // namespace
} // namespace ridge

// ================================================================== Glow Leveler

namespace glow
{
double gainDb (float v) noexcept { return lin (v, 0.0, 30.0); }
double sidechainDb (float v) noexcept { return lin (v, -20.0, 40.0); }
bool classic (const EffectParams& p) noexcept { return on (p[voicing]); }
double trimDb (float v) noexcept { return lin (v, -18.0, 18.0); }
std::vector<std::pair<int, float>> linkedEdit (const EffectParams& p, int param, float value)
{
    std::vector<std::pair<int, float>> edits { { param, value } };
    if (param != autoMakeup || ! classic (p) || ! on (p[optoLaw]) || on (value) == on (p[autoMakeup]))
        return edits;
    const double pr = 100.0 * std::clamp ((double) p[peakReduction], 0.0, 1.0);
    if (on (value)) // switched on: the dial as it is now is the reference
        edits.push_back ({ makeupRef, p[peakReduction] });
    else // switched off: the trial keeps the make-up (its Gain knob moved); LYNX moves the Gain dial by as much
    {
        const double ref = 100.0 * std::clamp ((double) p[makeupRef], 0.0, 1.0);
        const double db = vmatch::opto::makeupDb (100.0 * p[gain]) + vmatch::opto::autoMakeupDb (pr) - vmatch::opto::autoMakeupDb (ref);
        edits.push_back ({ gain, (float) (vmatch::opto::gainForMakeupDb (db) / 100.0) });
    }
    return edits;
}
int analogHz (float v) noexcept { return v < 0.25f ? 0 : v < 0.75f ? 50 : 60; }

namespace
{
class Leveler final : public Effect
{
    fxsleep::Guard restGuard; // round 190yf: core/FxSleep.h

public:
    void prepare (double rate) noexcept override
    {
        restGuard.prepare (rate); // round 190yf
        sr = rate;
        panelAttack = coef (0.001, sr);
        panelRelease = coef (0.030, sr);
        fastAttack = coef (0.010, sr);
        fastRelease = coef (0.050, sr);
        slowAttack = coef (0.400, sr);
        memoryUp = coef (2.0, sr);
        memoryDown = coef (8.0, sr);
        autoCoef = coef (0.5, sr);
        classicEngine.prepare (rate);
        reset();
    }

    void reset() noexcept override
    {
        restGuard.reset(); // round 190yf
        emph.reset();
        classicEngine.reset();
        panel = cellFast = cellSlow = memory = autoGr = 0.0;
        lastL = lastR = 0.0f;
    }

    float controlOutput (int k) const noexcept override { return meters.read (k); }
    void setEngineRev (int rev) noexcept override { engineRev = rev; } // (round 190yu)

    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0); // round 190yf: asleep in silence, bit for bit
        if (restPass.skip())
            return;
        const auto inPeak = Meters::peak (l, r, n);
        if (classic (p))
        {
            vmatch::opto::Settings c;
            c.peakReduction = 100.0 * std::clamp ((double) p[peakReduction], 0.0, 1.0);
            c.gain = 100.0 * std::clamp ((double) p[gain], 0.0, 1.0);
            c.hiFreq = 100.0 * std::clamp ((double) p[emphasis], 0.0, 1.0);
            c.limit = on (p[mode]);
            c.measured = on (p[optoLaw]);
            c.autoMakeup = on (p[autoMakeup]);
            c.measuredRelease = on (p[releaseLaw]);
            c.makeupRef = 100.0 * std::clamp ((double) p[makeupRef], 0.0, 1.0);
            c.memory = on (p[optoMemory]);
            c.scWeighting = on (p[scWeighting]) ? 1 : 0;
            c.cellLaw = on (p[cellLaw]) ? 1 : 0; // round 190lf (hidden)
            c.rateIdle = engineRev >= 18; // round 190yu: the idle response at the running rate (VoiceMatch.h)
            c.rateSideChain = engineRev >= 28; // round 191g-A: the side chain's 48 kHz response at every rate (VoiceMatch.h)
            const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
            const int hz = analogHz (p[analog]);
            const auto trimGain = (float) dbToGain (trimDb (p[trim]));
            for (int off = 0; off < n; off += maxBlock)
            {
                const int m = std::min (maxBlock, n - off);
                std::copy (l + off, l + off + m, dryL.begin());
                std::copy (r + off, r + off + m, dryR.begin());
                classicEngine.process (l + off, r + off, m, c);
                if (hz > 0)
                    addAnalog (l + off, r + off, m, hz);
                for (int i = 0; i < m; ++i)
                {
                    l[off + i] = (l[off + i] * mx + dryL[(std::size_t) i] * (1.0f - mx)) * trimGain;
                    r[off + i] = (r[off + i] * mx + dryR[(std::size_t) i] * (1.0f - mx)) * trimGain;
                }
            }
            meters.set (classicEngine.reductionDb(), 0.0f, inPeak, Meters::peak (l, r, n));
            return;
        }
        const auto sc = p[peakReduction] <= 0.0f ? 0.0 : dbToGain (sidechainDb (p[peakReduction]));
        const auto gamma = on (p[mode]) ? 9.0 : 2.0; // asymptotic ratio 1 + gamma: about 3:1 (compress), 10:1 (limit)
        emph.shelf (sr, 2500.0, 10.0 * std::clamp ((double) p[emphasis], 0.0, 1.0), true, 0.7);
        const auto makeup = (float) dbToGain (gainDb (p[gain]));
        const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
        const auto trimGain = (float) dbToGain (trimDb (p[trim]));
        const auto autoUp = on (p[autoMakeup]);
        const int hz = analogHz (p[analog]);
        double maxGr = 0.0;

        for (int i = 0; i < n; ++i)
        {
            // feedback detection: the cell sees the leveler's own output (the previous sample)
            const auto s = std::max (std::abs (emph.process (lastL, 0)), std::abs (emph.process (lastR, 1)));
            panel = s > panel ? panelAttack * panel + (1.0 - panelAttack) * s : panelRelease * panel + (1.0 - panelRelease) * s;
            const auto light = std::pow (sc * panel, gamma);

            // the cell: a fast conductance (attack ~10 ms, release ~50 ms) and a slow one whose release lengthens
            // with the memory of past reduction (0.4 s fresh, up to 5 s after long, heavy leveling)
            cellFast = light > cellFast ? fastAttack * cellFast + (1.0 - fastAttack) * light
                                        : fastRelease * cellFast + (1.0 - fastRelease) * light;
            const auto slowRelease = coef (0.4 + 4.6 * memory, sr);
            cellSlow = light > cellSlow ? slowAttack * cellSlow + (1.0 - slowAttack) * light
                                        : slowRelease * cellSlow + (1.0 - slowRelease) * light;
            const auto busy = light > 0.1 ? 1.0 : 0.0;
            memory = busy > memory ? memoryUp * memory + (1.0 - memoryUp) * busy : memoryDown * memory + (1.0 - memoryDown) * busy;

            const auto conductance = 0.7 * cellFast + 0.3 * cellSlow;
            const auto g = (float) (1.0 / (1.0 + conductance));
            lastL = l[i] * g;
            lastR = r[i] * g;
            // auto make-up (round 129) [model]: gives back ~2/3 of the slow average reduction, so turning PEAK REDUCTION
            // up keeps the level roughly where it was (the reference's AUTO MAKEUP; its law is not measured)
            auto wet = makeup;
            if (autoUp)
            {
                const auto grDb = -gainToDb (g);
                autoGr = autoCoef * autoGr + (1.0 - autoCoef) * grDb;
                wet *= (float) dbToGain (0.66 * autoGr);
            }
            auto wl = lastL * wet, wr = lastR * wet;
            if (hz > 0)
                addAnalog (&wl, &wr, 1, hz);
            l[i] = (wl * mx + l[i] * (1.0f - mx)) * trimGain;
            r[i] = (wr * mx + r[i] * (1.0f - mx)) * trimGain;
            maxGr = std::max (maxGr, -gainToDb (g));
        }
        meters.set ((float) maxGr, 0.0f, inPeak, Meters::peak (l, r, n));
    }

private:
    // round 152: ANALOG [EXEC] (REA_rodada152a §2) — the reference adds, in its wet path after the make-up (Trim moves it,
    // Mix 0 % removes it, Gain and Peak reduction do not), pink-like noise of −89.5 dBFS RMS per channel (the two
    // uncorrelated, flat per third octave within 3 dB) and mains hum on both channels alike: harmonics of 50 or 60 Hz,
    // the 2nd strongest (−98.7 dBFS peak), as measured on silence. Pink: Paul Kellet's economy filter over Gaussian
    // (Irwin–Hall) noise from a small xorshift per channel.
    void addAnalog (float* l, float* r, int n, int hz) noexcept
    {
        static constexpr double hum50[12] { -117.2, -98.7, -118.2, -105.2, -122.5, -120.6, -126.6, -126.4, -127.7, -123.8, -125.5, -125.5 };
        static constexpr double hum60[12] { -117.8, -98.5, -118.7, -104.9, -121.8, -120.1, -121.8, -123.1, -128.7, -121.4, -127.7, -132.1 };
        constexpr float sigma = 1.1322e-5f; // 10^(−89.5 / 20) / the filter's RMS gain (2.9586)
        if (humHz != hz)
        {
            humHz = hz;
            for (int k = 0; k < 12; ++k)
                humAmp[k] = dbToGain ((hz == 50 ? hum50 : hum60)[k]);
        }
        const auto gauss = [] (std::uint32_t& st) noexcept {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                st ^= st << 13; st ^= st >> 17; st ^= st << 5;
                sum += (float) (st >> 8) * (1.0f / 16777216.0f);
            }
            return (sum - 2.0f) * 1.7320508f;
        };
        const double dphi = (double) hz / sr;
        for (int i = 0; i < n; ++i)
        {
            float* ch[2] { &l[i], &r[i] };
            for (int c = 0; c < 2; ++c)
            {
                const auto w = gauss (seed[c]);
                auto* b = pink[c];
                b[0] = 0.99765f * b[0] + w * 0.0990460f;
                b[1] = 0.96300f * b[1] + w * 0.2965164f;
                b[2] = 0.57000f * b[2] + w * 1.0526913f;
                *ch[c] += sigma * (b[0] + b[1] + b[2] + w * 0.1848f);
            }
            double hum = 0.0;
            for (int k = 0; k < 12; ++k)
                hum += humAmp[k] * std::sin (2.0 * pi * (double) (k + 1) * humPhase);
            humPhase += dphi;
            if (humPhase >= 1.0) humPhase -= 1.0;
            l[i] += (float) hum;
            r[i] += (float) hum;
        }
    }
    std::uint32_t seed[2] { 0x9e3779b9u, 0x85ebca6bu };
    float pink[2][3] {};
    double humPhase = 0.0, humAmp[12] {};
    int humHz = 0;

    static constexpr int maxBlock = 1024;
    double sr = 44100.0;
    vmatch::opto::Leveler classicEngine;
    std::array<float, maxBlock> dryL {}, dryR {};
    Biquad emph;
    double panel = 0, cellFast = 0, cellSlow = 0, memory = 0;
    double panelAttack = 0, panelRelease = 0, fastAttack = 0, fastRelease = 0, slowAttack = 0, memoryUp = 0, memoryDown = 0;
    double autoGr = 0, autoCoef = 0;
    float lastL = 0, lastR = 0;
    Meters meters;
    int engineRev = 0;
};
} // namespace
} // namespace glow

// ================================================================== Hush

namespace hush
{
double hz (float v) noexcept { return logMap (v, 2000.0, 16000.0); }
double lowPassHz (float v) noexcept { return logMap (v, 2000.0, 20000.0); }
double thresholdDb (float v) noexcept { return lin (v, -60.0, 0.0); }
double rangeDb (float v) noexcept { return lin (v, 0.0, 24.0); }
double releaseMs (float v) noexcept { return logMap (v, 10.0, 250.0); }
double lookaheadMs() noexcept { return 2.0; }
double lookaheadTimeMs (float v) noexcept { return std::round (lin (v, 0.0, 15.0) * 100.0) / 100.0; } // (0.01 ms steps: the default is exactly 2 ms)
float lookaheadTimeValue (double ms) noexcept { return (float) std::clamp (ms / 15.0, 0.0, 1.0); }
double classicThresholdDb (float v) noexcept { return lin (v, -80.0, 0.0); }
double panValue (float v) noexcept { return lin (v, -1.0, 1.0); }
// round 165x [EXEC] (REA_rodada165x §2, the trial's value texts at 1000 steps): the reference's Input / Output Level reads
// 72 dB per unit above 0.2 (0.5 = 0 dB, 1 = +36 dB) and 40 log10 (v) + 6.36 dB below (−21.6 dB at 0.2, −∞ at 0); its
// high-pass 2000 · 10^v Hz (2 … 20 kHz)
double levelDb (float v, bool ext) noexcept
{
    if (! ext)
        return lin (v, -12.0, 12.0);
    const double x = std::clamp ((double) v, 0.0, 1.0);
    return x >= 0.2 ? 72.0 * x - 36.0 : x <= 0.0 ? -200.0 : 40.0 * std::log10 (x) + 6.3588;
}
float levelValue (double db, bool ext) noexcept
{
    if (! ext)
        return (float) std::clamp ((db + 12.0) / 24.0, 0.0, 1.0);
    if (db >= -21.6)
        return (float) std::clamp ((db + 36.0) / 72.0, 0.0, 1.0);
    return db <= -199.0 ? 0.0f : (float) std::clamp (std::pow (10.0, (db - 6.3588) / 40.0), 0.0, 0.2);
}
double hpHz (float v, bool ext) noexcept { return ext ? 2000.0 * std::pow (10.0, std::clamp ((double) v, 0.0, 1.0)) : hz (v); }
float hpValue (double f, bool ext) noexcept
{
    const double x = std::max (f, 1.0) / 2000.0;
    return (float) std::clamp (ext ? std::log10 (x) : std::log (x) / std::log (8.0), 0.0, 1.0);
}
bool extended (const EffectParams& p) noexcept { return on (p[rangeLaw]) && ! on (p[voicing]); }
// round 165x [EXEC] (REA_rodada165x §2; L / R test tones, sibilance in one channel, both in phase, in anti-phase):
// the reference's Stereo Link k (0 … 1 = 0 … 100 %) detects each channel on (1 − k/2) · own + k/2 · other — 100 % is
// the mid signal, so side-only sibilance does not trigger; above 100 % a share m of the output is processed on the mid
// signal only (Mid-only: the side passes) with the same gain. Side-only (the same test material, 125 / 150 / 200 %):
// each channel detects on (1 − m) · mid ∓ m · side (L −, R +) and processes (1 − m) · itself ± m · side (L +, R −).
struct ProLink
{
    double k = 1.0, m = 0.0;
    bool side = false;
    bool twoLanes() const noexcept { return (m <= 0.0 && k < 1.0) || (m > 0.0 && side); }
    // the detector's input(s) for the channels' samples a / b
    void lanes (double a, double b, double& d0, double& d1) const noexcept
    {
        if (m <= 0.0 && k < 1.0) { d0 = (1.0 - 0.5 * k) * a + 0.5 * k * b; d1 = 0.5 * k * a + (1.0 - 0.5 * k) * b; }
        else if (! side) d0 = d1 = 0.5 * (a + b);
        else { const double mid = 0.5 * (a + b), sd = 0.5 * (a - b); d0 = (1.0 - m) * mid - m * sd; d1 = (1.0 - m) * mid + m * sd; }
    }
    // the change to add to the channels given their band signals ba / bb and the lanes' gains
    void delta (double g0, double g1, double ba, double bb, double& oa, double& ob) const noexcept
    {
        if (m <= 0.0) { oa = (g0 - 1.0) * ba; ob = ((k < 1.0 ? g1 : g0) - 1.0) * bb; return; }
        if (! side)
        {
            const double mid = 0.5 * (ba + bb);
            oa = (g0 - 1.0) * ((1.0 - m) * ba + m * mid);
            ob = (g0 - 1.0) * ((1.0 - m) * bb + m * mid);
            return;
        }
        const double sd = 0.5 * (ba - bb);
        oa = (g0 - 1.0) * ((1.0 - m) * ba + m * sd);
        ob = (g1 - 1.0) * ((1.0 - m) * bb - m * sd);
    }
};
static ProLink proLinkOf (const EffectParams& p) noexcept
{
    ProLink l;
    l.k = std::clamp ((double) p[stereoLink], 0.0, 1.0);
    l.m = l.k >= 1.0 ? std::clamp ((double) p[linkOnly], 0.0, 1.0) : 0.0;
    l.side = on (p[linkSide]);
    return l;
}
// round 165w [EXEC] (REA_rodada165w §5): the reference's input / output pan is a balance — the far channel × (1 − |pan|),
// the near one untouched (both 1 kHz / 1.5 kHz test tones, every quarter step)
static void balance (float* l, float* r, int n, double pan) noexcept
{
    if (pan == 0.0)
        return;
    const auto g = (float) (1.0 - std::min (1.0, std::abs (pan)));
    auto* far = pan > 0.0 ? l : r;
    for (int i = 0; i < n; ++i)
        far[i] *= g;
}
bool classic (const EffectParams& p) noexcept { return on (p[voicing]); }
bool vocal (const EffectParams& p) noexcept { return on (p[vocalVoicing]) && ! on (p[voicing]); }
double airDb (float v) noexcept { return lin (std::clamp (v, 0.0f, 1.0f), 0.0, 12.0); }

// Round 190zf (EffectSlot::engineRev 20; 190yu's owner decision 10a): the default split (x − LP(x)) and the detector
// keep the 48 kHz response at every rate. The cookbook's bilinear filters warp towards Nyquist, so at 44.1 / 96 kHz the
// split's low part had another level and phase at 10–15 kHz and the reduced band moved by up to 1.4 dB (yu health).
// From 20 every filter of the effect's own engine is the 48 kHz cookbook filter, run at the rate as follows:
//   rate = m · 48 kHz (48 / 96 / 192 / 384): the 48 kHz filter on every m-th sample (H(z^m), m interleaved states), the
//     48 kHz response exactly below 24 kHz (at 48 kHz bit for bit the old filter);
//   rate = m · fb, fb in 42 … 54 kHz (44.1 / 88.2 / 176.4): a biquad at fb fitted to the 48 kHz response (complex, so
//     level and phase: what x − LP(x) needs) on 16 points from 500 Hz to 19 kHz, by three Steiglitz-McBride passes with the
//     value at DC kept exact; used when its corner is ≤ 0.33 · fb and the fit is stable, else the cookbook at fb;
//   any other rate (32 / 64 kHz …): the cookbook at the rate, as before.
namespace hush48
{
constexpr int maxGrid = 8;
// m for a rate (1 when the rate has no 42 … 54 kHz base)
inline int gridOf (double rate) noexcept
{
    const auto m = (int) std::lround (rate / 48000.0);
    if (m < 1 || m > maxGrid)
        return 1;
    const auto fb = rate / m;
    return fb >= 42000.0 && fb <= 54000.0 ? m : 1;
}
// the fit's frequency points for a base rate `fb`: z = e^(−jω) at fb and at 48 kHz, and their squares (made once per
// rate: a moving setting then costs the fit's arithmetic only)
struct Points
{
    static constexpr int count = 16;
    double fb = 0.0;
    double zr[count] {}, zi[count] {}, z2r[count] {}, z2i[count] {}, wr[count] {}, wi[count] {}, w2r[count] {}, w2i[count] {};
    void prepare (double baseRate) noexcept
    {
        if (baseRate == fb)
            return;
        fb = baseRate;
        constexpr double twoPi = 6.283185307179586;
        const auto top = std::min ({ 0.45 * fb, 0.45 * 48000.0, 19000.0 });
        for (int k = 0; k < count; ++k)
        {
            const auto f = 500.0 * std::pow (top / 500.0, (double) k / (count - 1));
            zr[k] = std::cos (twoPi * f / fb), zi[k] = -std::sin (twoPi * f / fb);
            wr[k] = std::cos (twoPi * f / 48000.0), wi[k] = -std::sin (twoPi * f / 48000.0);
            z2r[k] = zr[k] * zr[k] - zi[k] * zi[k], z2i[k] = 2.0 * zr[k] * zi[k];
            w2r[k] = wr[k] * wr[k] - wi[k] * wi[k], w2i[k] = 2.0 * wr[k] * wi[k];
        }
    }
};
// Steiglitz-McBride fit of a biquad at `pts.fb` to `ref` (a 48 kHz biquad); false when it does not converge to a
// stable one. (Complex arithmetic written out: std::complex's multiply and divide go through the slow C99 checks.)
inline bool fit (const Biquad& ref, const Points& pts, Biquad& out) noexcept
{
    constexpr int points = Points::count, passes = 2;
    const auto t0 = (ref.b0 + ref.b1 + ref.b2) / (1.0 + ref.a1 + ref.a2); // (the value at DC: 1 low-pass, 0 high / band-pass)
    double tr[points], ti[points];
    for (int k = 0; k < points; ++k) // the 48 kHz response T at each point
    {
        const auto nr = ref.b0 + ref.b1 * pts.wr[k] + ref.b2 * pts.w2r[k], ni = ref.b1 * pts.wi[k] + ref.b2 * pts.w2i[k];
        const auto dr = 1.0 + ref.a1 * pts.wr[k] + ref.a2 * pts.w2r[k], di = ref.a1 * pts.wi[k] + ref.a2 * pts.w2i[k];
        const auto dd = dr * dr + di * di;
        tr[k] = (nr * dr + ni * di) / dd;
        ti[k] = (ni * dr - nr * di) / dd;
    }
    // unknowns b0, b1, a1, a2 (b2 from the DC value): B(z) − T·A(z) = 0 on the points, weighted by 1 / |A_previous(z)|
    double x[4] {};
    for (int pass = 0; pass < passes; ++pass)
    {
        double m[4][5] {};
        for (int k = 0; k < points; ++k)
        {
            const auto zr = pts.zr[k], zi = pts.zi[k], z2r = pts.z2r[k], z2i = pts.z2i[k], t_r = tr[k], t_i = ti[k];
            double w2 = 1.0; // (the weight squared: it scales each product of two rows)
            if (pass > 0)
            {
                const auto ar = 1.0 + x[2] * zr + x[3] * z2r, ai = x[2] * zi + x[3] * z2i;
                w2 = 1.0 / (ar * ar + ai * ai);
            }
            // rows: 1 − z², z − z², t0·z² − T·z, (t0 − T)·z²; right side T − t0·z²
            const auto tzr = t_r * zr - t_i * zi, tzi = t_r * zi + t_i * zr;
            const auto tz2r = t_r * z2r - t_i * z2i, tz2i = t_r * z2i + t_i * z2r;
            const double rr[4] { 1.0 - z2r, zr - z2r, t0 * z2r - tzr, t0 * z2r - tz2r };
            const double ri[4] { -z2i, zi - z2i, t0 * z2i - tzi, t0 * z2i - tz2i };
            const auto hr = t_r - t0 * z2r, hi = t_i - t0 * z2i;
            for (int a = 0; a < 4; ++a)
            {
                const auto ar = rr[a] * w2, ai = ri[a] * w2;
                for (int b = a; b < 4; ++b)
                    m[a][b] += ar * rr[b] + ai * ri[b];
                m[a][4] += ar * hr + ai * hi;
            }
        }
        for (int a = 1; a < 4; ++a)
            for (int b = 0; b < a; ++b)
                m[a][b] = m[b][a];
        for (int c = 0; c < 4; ++c) // (Gaussian elimination, partial pivoting)
        {
            int piv = c;
            for (int a = c + 1; a < 4; ++a)
                if (std::abs (m[a][c]) > std::abs (m[piv][c]))
                    piv = a;
            if (! (std::abs (m[piv][c]) > 1e-300))
                return false;
            if (piv != c)
                for (int b = 0; b < 5; ++b)
                    std::swap (m[c][b], m[piv][b]);
            for (int a = c + 1; a < 4; ++a)
            {
                const auto f = m[a][c] / m[c][c];
                for (int b = c; b < 5; ++b)
                    m[a][b] -= f * m[c][b];
            }
        }
        for (int a = 3; a >= 0; --a)
        {
            auto v = m[a][4];
            for (int b = a + 1; b < 4; ++b)
                v -= m[a][b] * x[b];
            x[a] = v / m[a][a];
        }
    }
    const auto b2 = t0 * (1.0 + x[2] + x[3]) - x[0] - x[1];
    if (! (std::isfinite (x[0]) && std::isfinite (x[1]) && std::isfinite (b2) && std::abs (x[3]) < 0.9999 && std::abs (x[2]) < 1.0 + x[3] - 1e-6))
        return false;
    out.b0 = x[0];
    out.b1 = x[1];
    out.b2 = b2;
    out.a1 = x[2];
    out.a2 = x[3];
    return true;
}
// the coefficients of the cookbook filter (type, hz, q) as run at `rate` on the grid m = gridOf (rate); `pts` the
// fit's points for that grid's base rate
inline void design (Biquad& out, double rate, int type, double hz, double q, Points& pts) noexcept
{
    const auto m = gridOf (rate);
    const auto fb = rate / m;
    if (m == 1 && (fb < 42000.0 || fb > 54000.0))
    {
        out.filter (rate, type, hz, q);
        return;
    }
    Biquad ref;
    ref.filter (48000.0, type, hz, q);
    if (std::abs (fb - 48000.0) < 0.5)
    {
        out = ref;
        return;
    }
    if (std::min (hz, 0.45 * 48000.0) > 0.33 * fb)
    {
        out.filter (fb, type, hz, q);
        return;
    }
    pts.prepare (fb);
    if (! fit (ref, pts, out))
        out.filter (fb, type, hz, q);
}
// the coefficients of `from` into `to` (its state stays)
inline void take (Biquad& to, const Biquad& from) noexcept
{
    to.b0 = from.b0, to.b1 = from.b1, to.b2 = from.b2, to.a1 = from.a1, to.a2 = from.a2;
}
// one filter on the grid: m interleaved states (Biquad's own z1 / z2 each); the coefficients designed only when a
// setting changes
struct Filter
{
    std::array<Biquad, maxGrid> at {};
    double rate = 0.0, hz = -1.0, q = -1.0;
    int type = -1;
    // (returns whether the design moved)
    bool set (double r, int t, double h, double qq, Points& pts) noexcept
    {
        if (r == rate && t == type && h == hz && qq == q)
            return false;
        rate = r, type = t, hz = h, q = qq;
        Biquad c;
        design (c, r, t, h, qq, pts);
        for (auto& b : at)
            b.b0 = c.b0, b.b1 = c.b1, b.b2 = c.b2, b.a1 = c.a1, b.a2 = c.a2;
        return true;
    }
    // another filter's design (its coefficients; the states stay)
    void takeFrom (const Filter& o) noexcept
    {
        for (auto& b : at)
            take (b, o.at[0]);
    }
    void reset() noexcept
    {
        for (auto& b : at)
            b.reset();
    }
};
} // namespace hush48

namespace
{
// The look-ahead line (as Delay2): 4096 samples as made, longer once hold() asks for it (round 192f: 15 ms above 192 kHz)
struct LookAhead
{
    std::vector<float> l = std::vector<float> (4096), r = std::vector<float> (4096);
    int pos = 0, len = 0;
    int size() const noexcept { return (int) l.size(); }
    void hold (int longest)
    {
        if (longest >= size())
            l.assign ((std::size_t) longest + 1, 0.0f), r.assign ((std::size_t) longest + 1, 0.0f), pos = 0;
    }
    void setLength (int n) noexcept { len = std::clamp (n, 0, size() - 1); }
    void reset() noexcept { std::fill (l.begin(), l.end(), 0.0f), std::fill (r.begin(), r.end(), 0.0f), pos = 0; }
    void process (float& a, float& b) noexcept
    {
        if (len == 0)
            return;
        auto *x = l.data(), *y = r.data();
        x[pos] = a;
        y[pos] = b;
        auto rd = pos - len;
        if (rd < 0)
            rd += size();
        a = x[rd];
        b = y[rd];
        if (++pos == size())
            pos = 0;
    }
};

class DeEsser final : public LineEffect
{
    fxsleep::Guard restGuard; // round 190yf: core/FxSleep.h

public:
    // `p` (may be null): the slot's parameters, so the latency (voicing, look-ahead, oversampling) is known before the
    // first block (issue #113: a Patcher plans its delay compensation right after building its nodes)
    explicit DeEsser (const EffectParams* p = nullptr)
        : primedMs (p != nullptr ? lookaheadTimeMs ((*p)[lookaheadTime]) : lookaheadMs()),
          vocalOn (p != nullptr && (vocal (*p) || (extended (*p) && on ((*p)[allround]) && ! classic (*p)))),
          classicOn (p != nullptr && classic (*p)),
          essOn (p != nullptr && (*p)[essLaw] >= 0.5f)
    {
        // (the same as processCore does when the factor moves)
        if (const auto factor = p != nullptr && ! classic (*p) ? oversamplingOf ((*p)[oversampling]) : 1; factor != osFactor)
        {
            osFactor = factor;
            for (auto* bank : { &os, &osBand, &osGain })
                for (auto& o : *bank) { o.setFactor (std::max (2, factor)); o.reset(); }
        }
    }

    void holdLines (double rate) override
    {
        const auto longest = (int) std::ceil (0.015 * rate) + 1; // (Lookahead time's 15 ms)
        delay.hold (longest), scDelay.hold (longest);
    }

    void prepareInPlace (double rate) noexcept override
    {
        restGuard.prepare (rate); // round 190yf
        sr = rate;
        gridM = hush48::gridOf (rate); // round 190zf
        setDelay (primedMs);
        classicEngine.prepare (rate);
        vocalEngine.prepare (rate);
        essEngine.prepare (rate);
        reset();
    }

    void reset() noexcept override
    {
        restGuard.reset(); // round 190yf
        delay.reset();
        scDelay.reset();
        classicEngine.reset();
        vocalEngine.reset();
        essEngine.reset();
        detect.reset();
        detectLp.reset();
        listenF.reset();
        listenLp.reset();
        split.reset();
        bandLp.reset();
        bandLp2.reset();
        topHp.reset();
        topHp2.reset();
        for (auto* g : { &gDetect, &gDetectLp, &gListenF, &gListenLp, &gSplit, &gBandLp, &gBandLp2, &gTopHp, &gTopHp2 })
            g->reset();
        gridPos = 0;
        env = 0.0;
        gr = 0.0;
        envCh[0] = envCh[1] = grCh[0] = grCh[1] = 0.0;
        fullEnv = 0.0;
        airShelf.reset();
        for (auto& d : dryLine) d.fill (0.0f);
        dryPos = 0;
        for (auto& o : os) o.reset();
        for (auto& o : osBand) o.reset();
        for (auto& o : osGain) o.reset();
    }

    int latencySamples() const noexcept override
    {
        if (essOn)
            return essEngine.latency();
        if (vocalOn)
            return vocalEngine.latencySamples();
        if (classicOn) // round 165 [EXEC]: the reference reports 0 samples, so the classic voicing has no latency
            return 0;
        return delay.len + (osFactor > 1 ? Oversampler::latency() : 0);
    }
    float controlOutput (int k) const noexcept override { return meters.read (k); }
    void setSidechain (const float* l, const float* r) noexcept override { restGuard.side (0, l, r); /* round 190yf */ scL = l; scR = r; }
    void setEngineRev (int rev) noexcept override { engineRev = rev; } // (round 190zf: 20 = the 48 kHz grid, hush48)

    void process (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept override
    {
        fxsleep::Pass restPass (restGuard, l, r, n, p, bpm); // round 190yf: asleep in silence, bit for bit
        if (restPass.skip())
            return;
        if (p[essLaw] >= 0.5f)
        {
            // round 190mm (dyn): the Renaissance de-esser law (set only by the RDeEsser translator); its own controls
            essOn = true;
            rendyn::EssSettings st;
            st.thresholdDb = -80.0 * std::clamp ((double) p[essThreshold], 0.0, 1.0);
            st.rangeDb = -48.0 * std::clamp ((double) p[essRange], 0.0, 1.0);
            st.freqHz = 2000.0 + 14000.0 * std::clamp ((double) p[essFreq], 0.0, 1.0);
            st.bandPass = p[essBandPass] >= 0.5f;
            st.wideBand = p[essWideBand] >= 0.5f;
            const auto inPeak = Meters::peak (l, r, n);
            essEngine.process (l, r, n, st);
            meters.set (essEngine.reductionDb(), 0.0f, inPeak, Meters::peak (l, r, n));
            return;
        }
        essOn = false;
        if (n > maxBlock) // the oversampled path works on blocks of at most maxBlock samples
        {
            const auto* sl = scL;
            const auto* sr2 = scR;
            for (int i = 0; i < n; i += maxBlock)
            {
                if (sl != nullptr && sr2 != nullptr) { scL = sl + i; scR = sr2 + i; }
                processBlock (l + i, r + i, std::min (maxBlock, n - i), p, bpm);
            }
            scL = scR = nullptr;
            return;
        }
        processBlock (l, r, n, p, bpm);
    }

private:
    void processBlock (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        // round 190dm: Air and Mix (off and 100 %: nothing below runs, the sound before)
        const auto aDb = airDb (p[air]);
        const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
        const bool post = aDb > 0.0 || mx < 1.0f;
        if (post)
        {
            std::copy (l, l + n, dryBuf[0].begin());
            std::copy (r, r + n, dryBuf[1].begin());
        }
        // round 190zf: revision 20 runs the filters on the 48 kHz grid (hush48); law 1 = one state (48 kHz and the
        // fitted / other rates), 2 = m interleaved states
        const auto law = engineRev < 20 ? 0 : gridM == 1 ? 1 : 2;
        if (law != lastLaw) // (the old law designs into the same filters as law 1: the cached designs start over)
        {
            for (auto* g : { &gDetect, &gDetectLp, &gSplit, &gTopHp })
                g->rate = 0.0;
            lastLaw = law;
        }
        grid1 = law == 1;
        if (law <= 1)
            processCore<0> (l, r, n, p, bpm); // (law 1 runs the same sample loop, see grid1)
        else
            processCore<2> (l, r, n, p, bpm);
        if (post)
            airAndMix (l, r, n, aDb, mx);
        balance (l, r, n, panValue (p[outputPan])); // round 165w: after the output level, every voicing
    }

    // round 190dm: the air shelf on the processed signal, then the dry signal (delayed by the latency) mixed back
    void airAndMix (float* l, float* r, int n, double aDb, float mx) noexcept
    {
        if (aDb != airDesignDb || sr != airDesignRate)
        {
            airDesignDb = aDb;
            airDesignRate = sr;
            airShelf.shelf (sr, std::min (airHz, 0.45 * sr), aDb, true, airSlope);
        }
        if (aDb > 0.0)
            for (int i = 0; i < n; ++i)
            {
                l[i] = airShelf.process (l[i], 0);
                r[i] = airShelf.process (r[i], 1);
            }
        else
            airShelf.reset();
        const int lat = std::clamp (latencySamples(), 0, dryLen - 1);
        for (int i = 0; i < n; ++i)
        {
            dryLine[0][(std::size_t) dryPos] = dryBuf[0][(std::size_t) i];
            dryLine[1][(std::size_t) dryPos] = dryBuf[1][(std::size_t) i];
            const auto rd = (std::size_t) ((dryPos - lat + dryLen) % dryLen);
            dryPos = (dryPos + 1) % dryLen;
            if (mx < 1.0f)
            {
                l[i] = l[i] * mx + dryLine[0][rd] * (1.0f - mx);
                r[i] = r[i] * mx + dryLine[1][rd] * (1.0f - mx);
            }
        }
    }

    // round 190zf: revision 20's filter designs (out of line: the sample loop of processCore stays as the old law's)
    template <int law>
    [[gnu::noinline]] void designGrid (const EffectParams& p, double f, bool band, bool lpOn) noexcept
    {
        // (each design only when a setting moves; the listen filter and the Linkwitz-Riley halves take the
        // coefficients only, not the other filter's state as the old law's copies at every block do)
        const auto t = band ? 2 : 1;
        const auto qd = band ? 1.4 : 0.70710678;
        if constexpr (law == 1) // (one filter per channel: the old law's own Biquads, the designs cached in the grid twins)
        {
            if (gDetect.set (sr, t, f, qd, gridPoints))
                for (auto* b : { &detect, &listenF })
                    hush48::take (*b, gDetect.at[0]);
            if (gSplit.set (sr, 0, f, 0.70710678, gridPoints))
                hush48::take (split, gSplit.at[0]);
            if (lpOn)
            {
                const auto lpHz = std::min (std::max (lowPassHz (p[lowPass]), f * 1.05), sr * 0.45);
                if (gDetectLp.set (sr, 0, lpHz, 0.70710678, gridPoints))
                    for (auto* b : { &detectLp, &listenLp, &bandLp, &bandLp2 })
                        hush48::take (*b, gDetectLp.at[0]);
                if (gTopHp.set (sr, 1, lpHz, 0.70710678, gridPoints))
                    for (auto* b : { &topHp, &topHp2 })
                        hush48::take (*b, gTopHp.at[0]);
            }
        }
        else
        {
            if (gDetect.set (sr, t, f, qd, gridPoints))
                gListenF.takeFrom (gDetect);
            gSplit.set (sr, 0, f, 0.70710678, gridPoints);
            if (lpOn)
            {
                const auto lpHz = std::min (std::max (lowPassHz (p[lowPass]), f * 1.05), sr * 0.45);
                if (gDetectLp.set (sr, 0, lpHz, 0.70710678, gridPoints))
                    for (auto* g : { &gListenLp, &gBandLp, &gBandLp2 })
                        g->takeFrom (gDetectLp);
                if (gTopHp.set (sr, 1, lpHz, 0.70710678, gridPoints))
                    gTopHp2.takeFrom (gTopHp);
            }
        }
    }

    // round 190zf: the filter a law runs (0: the effect's own Biquad as before; 1 / 2: its 48 kHz grid twin, see hush48)
    template <int law>
    [[gnu::always_inline]] inline Biquad& fl (Biquad& old, hush48::Filter& g) noexcept
    {
        if constexpr (law <= 1) // (law 1: the filter of the old law, its coefficients set in designGrid)
        {
            (void) g;
            return old;
        }
        else
            return g.at[(std::size_t) gridPos];
    }

    template <int law>
    void processCore (float* l, float* r, int n, const EffectParams& p, double) noexcept
    {
        // round 128: the look-ahead time is the delay (and the reported latency; the engine re-plans the delay
        // compensation when it moves). The default 2 ms is the old fixed value.
        if (const auto ms = lookaheadTimeMs (p[lookaheadTime]); std::abs (ms - delayMs) > 1e-9)
            setDelay (ms);
        const bool extLaw = extended (p); // round 165x: the reference's ranges and stereo link
        const auto inGainDb = classic (p) ? lin (p[input], -12.0, 12.0) : levelDb (p[input], extLaw);
        if (inGainDb != 0.0)
        {
            const auto gIn = (float) dbToGain (inGainDb);
            for (int i = 0; i < n; ++i) { l[i] *= gIn; r[i] *= gIn; }
        }
        balance (l, r, n, panValue (p[inputPan])); // round 165w: after the input level, before the detector
        const auto inPeak = Meters::peak (l, r, n);
        // round 135: oversampling (Hush's own voicing): the gain and the band it acts on are upsampled with the audio
        const auto factor = classic (p) ? 1 : oversamplingOf (p[oversampling]);
        if (factor != osFactor)
        {
            osFactor = factor;
            for (auto* bank : { &os, &osBand, &osGain })
                for (auto& o : *bank) { o.setFactor (std::max (2, factor)); o.reset(); }
        }
        const bool over = osFactor > 1;
        // round tp172b [EXEC] (Pro-DS trial, 1 / 7 kHz sine and pink / white noise stairs, threshold −40, range 8): the
        // reference's Allround follows the single-vocal level law (0.2 dB per dB here, range × over / −threshold) without
        // the vocal gate, where the old law reached the full range ~6 dB over the threshold
        const bool proAllround = extLaw && on (p[allround]) && ! classic (p);
        vocalOn = vocal (p) || proAllround;
        if (vocalOn) // round 148: the measured single-vocal de-esser
        {
            vmatch::vocalds::Settings v;
            v.gate = ! proAllround || vocal (p);
            v.thresholdDb = thresholdDb (p[threshold]);
            v.rangeDb = rangeDb (p[hush::range]);
            v.hpHz = hpHz (p[frequency], extLaw);
            v.lpHz = p[lowPass] < 0.999f ? lowPassHz (p[lowPass]) : 20000.0;
            if (extLaw)
            {
                const auto pl = proLinkOf (p);
                v.proLink = true;
                v.link = pl.k;
                v.linkOnly = pl.m;
                v.linkSide = pl.side;
            }
            v.lookahead = on (p[lookahead]);
            v.lookaheadMs = lookaheadTimeMs (p[lookaheadTime]);
            v.wideband = on (p[mode]);
            v.listen = on (p[listen]);
            v.timing = on (p[timing]) ? 1 : 0; // round 190iq
            v.vocalRevision = on (p[vocalRevision]) ? 1 : 0; // round 190js
#ifdef LYNX_LAB190JS
            if (const char* e = std::getenv ("LYNX_LAB_SVON"))
                v.vocalRevision = std::atoi (e);
#endif
            vocalEngine.process (l, r, n, v);
            const auto out = (float) dbToGain (levelDb (p[output], extLaw));
            for (int i = 0; i < n; ++i) { l[i] *= out; r[i] *= out; }
            meters.set (vocalEngine.reductionDb(), 0.0f, inPeak, Meters::peak (l, r, n));
            meters.setDetector (vocalEngine.detectorDb());
            scL = scR = nullptr;
            return;
        }
        classicOn = classic (p);
        if (classicOn)
        {
            // the measured classic de-esser has no look-ahead and (round 165) no latency, as the reference
            vmatch::deesser::Settings c;
            c.hz = hz (p[frequency]);
            c.thresholdDb = classicThresholdDb (p[threshold]);
            c.bandPass = on (p[detector]);
            c.wideband = on (p[mode]);
            c.listen = on (p[listen]);
            c.outputDb = lin (p[output], -12.0, 12.0);
            classicEngine.process (l, r, n, c);
            meters.set (classicEngine.reductionDb(), 0.0f, inPeak, Meters::peak (l, r, n));
            meters.setDetector (classicEngine.detectorDb());
            return;
        }
        const auto f = std::min (hpHz (p[frequency], extLaw), sr * 0.45);
        const bool band = on (p[detector]);
        const bool lpOn = p[lowPass] < 0.999f;
        if (law == 0 && grid1) // (revision 20 at a rate of one state: the old law's filters and sample loop)
            designGrid<1> (p, f, band, lpOn);
        else if constexpr (law == 0)
        {
            if (band)
                detect.filter (sr, 2, f, 1.4);
            else
                detect.filter (sr, 1, f, 0.70710678);
            listenF = detect;
            split.filter (sr, 0, f, 0.70710678);
            if (lpOn)
            {
                const auto lpHz = std::min (std::max (lowPassHz (p[lowPass]), f * 1.05), sr * 0.45);
                detectLp.filter (sr, 0, lpHz, 0.70710678);
                listenLp.filter (sr, 0, lpHz, 0.70710678);
                bandLp.filter (sr, 0, lpHz, 0.70710678); // Linkwitz-Riley 4th order at the low-pass: band = LP², above = HP²
                bandLp2 = bandLp;
                topHp.filter (sr, 1, lpHz, 0.70710678);
                topHp2 = topHp;
            }
        }
        else
            designGrid<law> (p, f, band, lpOn);
        const auto thr = thresholdDb (p[threshold]), range = rangeDb (p[hush::range]);
        const bool wide = on (p[mode]), listening = on (p[listen]), ahead = on (p[lookahead]);
        const bool allroundMode = on (p[allround]), mid = on (p[linkMid]);
        const bool ext = on (p[external]) && scL != nullptr && scR != nullptr;
        const auto link = std::clamp ((double) p[stereoLink], 0.0, 1.0);
        const bool linked = link >= 1.0 || mid;
        const auto release = coef (releaseMs (p[hush::release]) * 0.001, sr);
        const auto attack = coef (ahead ? std::max (delayMs, 0.03) * 0.001 / 3.0 : 0.0005, sr);
        const auto out = (float) dbToGain (levelDb (p[output], extLaw));
        const auto pl = proLinkOf (p);
        const bool pro = extLaw; // round 165x: the reference's link (detection on the blended signals)
        constexpr double knee = 3.0;
        double maxGr = 0.0, maxDet = 0.0;

        // round 191g-A (CPU, the same bits): under the knee's foot (over ≤ −knee) nothing is wanted whatever `full` is
        // (allround only lowers `over`): a level surely there skips both log10s (see surelyBelowDb)
        const auto kneeFoot = surelyBelowDb (thr - knee);

        // gain reduction (dB) wanted for a detected level `s` (and the full-band level in allround mode)
        auto wanted = [&] (double s, double full) {
            if (s < kneeFoot)
                return std::min (0.0, range);
            auto over = gainToDb (s) - thr;
            if (allroundMode) // the sibilance must also stand out from the whole signal (steady highs in a mix trigger less)
                over -= 0.5 * std::max (0.0, gainToDb (full) - gainToDb (s) - 6.0);
            double want = 0.0;
            if (over > knee)
                want = over;
            else if (over > -knee)
                want = (over + knee) * (over + knee) / (4.0 * knee);
            return std::min (want, range);
        };

        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i];
            float da = a, db = b;
            delay.process (da, db);
            // with lookahead the detector hears the signal before it is played; without, both see the delayed one
            auto xa = ahead ? a : da, xb = ahead ? b : db;
            if (ext)
            {
                float sa = scL[i], sb = scR[i];
                float dsa = sa, dsb = sb;
                scDelay.process (dsa, dsb);
                xa = ahead ? sa : dsa;
                xb = ahead ? sb : dsb;
            }
            double sA, sB;
            if (pro)
            {
                double d0, d1;
                pl.lanes (xa, xb, d0, d1);
                auto ya = fl<law> (detect, gDetect).process ((float) d0, 0), yb = fl<law> (detect, gDetect).process ((float) d1, 1);
                if (lpOn) { ya = fl<law> (detectLp, gDetectLp).process (ya, 0); yb = fl<law> (detectLp, gDetectLp).process (yb, 1); }
                sA = std::abs (ya);
                sB = std::abs (yb);
            }
            else if (mid)
            {
                auto m = fl<law> (detect, gDetect).process (0.5f * (xa + xb), 0);
                if (lpOn) m = fl<law> (detectLp, gDetectLp).process (m, 0);
                sA = sB = std::abs (m);
            }
            else
            {
                auto ya = fl<law> (detect, gDetect).process (xa, 0), yb = fl<law> (detect, gDetect).process (xb, 1);
                if (lpOn) { ya = fl<law> (detectLp, gDetectLp).process (ya, 0); yb = fl<law> (detectLp, gDetectLp).process (yb, 1); }
                sA = std::abs (ya);
                sB = std::abs (yb);
            }
            double full = 0.0;
            if (allroundMode)
            {
                const double fa = std::max (std::abs (xa), std::abs (xb));
                fullEnv = fa > fullEnv ? fa : release * fullEnv + (1.0 - release) * fa;
                full = fullEnv;
            }
            float gA, gB;
            if (pro)
            {
                // each lane its own envelope and gain (one lane when both hear the same signal)
                const int lanes = pl.twoLanes() ? 2 : 1;
                const double ss[2] { sA, sB };
                for (int c = 0; c < lanes; ++c)
                {
                    envCh[c] = ss[c] > envCh[c] ? ss[c] : release * envCh[c] + (1.0 - release) * ss[c];
                    maxDet = std::max (maxDet, envCh[c]);
                    const auto want = wanted (envCh[c], full);
                    grCh[c] = want > grCh[c] ? attack * grCh[c] + (1.0 - attack) * want : release * grCh[c] + (1.0 - release) * want;
                    maxGr = std::max (maxGr, grCh[c]);
                }
                gA = reductionGainF (grCh[0]);
                gB = lanes == 2 ? reductionGainF (grCh[1]) : gA; // (round 190zf, CPU: one lane, one pow)
            }
            else if (linked)
            {
                const auto s = std::max (sA, sB);
                env = s > env ? s : release * env + (1.0 - release) * s;
                maxDet = std::max (maxDet, env);
                const auto want = wanted (env, full);
                gr = want > gr ? attack * gr + (1.0 - attack) * want : release * gr + (1.0 - release) * want;
                gA = gB = reductionGainF (gr);
                maxGr = std::max (maxGr, gr);
            }
            else
            {
                const auto s = std::max (sA, sB);
                const double ss[2] { link * s + (1.0 - link) * sA, link * s + (1.0 - link) * sB };
                for (int c = 0; c < 2; ++c)
                {
                    envCh[c] = ss[c] > envCh[c] ? ss[c] : release * envCh[c] + (1.0 - release) * ss[c];
                    maxDet = std::max (maxDet, envCh[c]);
                    const auto want = wanted (envCh[c], full);
                    grCh[c] = want > grCh[c] ? attack * grCh[c] + (1.0 - attack) * want : release * grCh[c] + (1.0 - release) * want;
                    maxGr = std::max (maxGr, grCh[c]);
                }
                gA = reductionGainF (grCh[0]);
                gB = reductionGainF (grCh[1]);
            }

            if (listening)
            {
                a = fl<law> (listenF, gListenF).process (da, 0);
                b = fl<law> (listenF, gListenF).process (db, 1);
                if (lpOn) { a = fl<law> (listenLp, gListenLp).process (a, 0); b = fl<law> (listenLp, gListenLp).process (b, 1); }
            }
            else if (pro)
            {
                // round 165x: output = the pass-through + the link's change of the band (whole signal, above the
                // split, or between the two handles)
                double pa = da, pb = db, ba = da, bb = db;
                if (! wide)
                {
                    const auto la = fl<law> (split, gSplit).process (da, 0), lb = fl<law> (split, gSplit).process (db, 1);
                    ba = da - la;
                    bb = db - lb;
                    if (lpOn)
                    {
                        const auto ma = fl<law> (bandLp2, gBandLp2).process (fl<law> (bandLp, gBandLp).process ((float) ba, 0), 0), mb = fl<law> (bandLp2, gBandLp2).process (fl<law> (bandLp, gBandLp).process ((float) bb, 1), 1);
                        const auto ta = fl<law> (topHp2, gTopHp2).process (fl<law> (topHp, gTopHp).process ((float) ba, 0), 0), tb = fl<law> (topHp2, gTopHp2).process (fl<law> (topHp, gTopHp).process ((float) bb, 1), 1);
                        pa = la + ma + ta;
                        pb = lb + mb + tb;
                        ba = ma;
                        bb = mb;
                    }
                }
                double oa, ob;
                pl.delta (gA, gB, ba, bb, oa, ob);
                if (over)
                {
                    // the change goes to the high rate as a band with a unit gain (the gain moves at the base rate)
                    bandBuf[0][(std::size_t) i] = (float) oa;
                    bandBuf[1][(std::size_t) i] = (float) ob;
                    gainBuf[0][(std::size_t) i] = gainBuf[1][(std::size_t) i] = 1.0f;
                    a = (float) pa; // (the pass-through; the oversampler adds the change)
                    b = (float) pb;
                }
                else
                {
                    a = (float) (pa + oa);
                    b = (float) (pb + ob);
                }
            }
            else if (over)
            {
                // output = input + band × (gain − 1): the band (whole signal, above the split, or between the two
                // handles) and the gain go to the high rate below
                float ba = da, bb = db;
                if (! wide)
                {
                    const auto la = fl<law> (split, gSplit).process (da, 0), lb = fl<law> (split, gSplit).process (db, 1);
                    ba = da - la;
                    bb = db - lb;
                    if (lpOn)
                    {
                        ba = fl<law> (bandLp2, gBandLp2).process (fl<law> (bandLp, gBandLp).process (ba, 0), 0);
                        bb = fl<law> (bandLp2, gBandLp2).process (fl<law> (bandLp, gBandLp).process (bb, 1), 1);
                        fl<law> (topHp2, gTopHp2).process (fl<law> (topHp, gTopHp).process (da - la, 0), 0); // (kept running: switching back stays smooth)
                        fl<law> (topHp2, gTopHp2).process (fl<law> (topHp, gTopHp).process (db - lb, 1), 1);
                    }
                }
                bandBuf[0][(std::size_t) i] = ba;
                bandBuf[1][(std::size_t) i] = bb;
                gainBuf[0][(std::size_t) i] = gA - 1.0f;
                gainBuf[1][(std::size_t) i] = gB - 1.0f;
                a = da;
                b = db;
            }
            else if (wide)
            {
                a = da * gA;
                b = db * gB;
            }
            else if (! lpOn)
            {
                // complementary split: low = 2nd-order low-pass, high = input − low (sums back exactly)
                const auto la = fl<law> (split, gSplit).process (da, 0), lb = fl<law> (split, gSplit).process (db, 1);
                a = la + (da - la) * gA;
                b = lb + (db - lb) * gB;
            }
            else
            {
                // round 128: only the band between the two handles is turned down; above the low-pass it passes
                // (the high part is split again at the low-pass by a Linkwitz-Riley pair: flat sum, no notch)
                const auto la = fl<law> (split, gSplit).process (da, 0), lb = fl<law> (split, gSplit).process (db, 1);
                const auto ha = da - la, hb = db - lb;
                const auto ma = fl<law> (bandLp2, gBandLp2).process (fl<law> (bandLp, gBandLp).process (ha, 0), 0), mb = fl<law> (bandLp2, gBandLp2).process (fl<law> (bandLp, gBandLp).process (hb, 1), 1);
                const auto ta = fl<law> (topHp2, gTopHp2).process (fl<law> (topHp, gTopHp).process (ha, 0), 0), tb = fl<law> (topHp2, gTopHp2).process (fl<law> (topHp, gTopHp).process (hb, 1), 1);
                a = la + ma * gA + ta;
                b = lb + mb * gB + tb;
            }
            l[i] = a * out;
            r[i] = b * out;
            if constexpr (law == 2)
                gridPos = gridPos + 1 == gridM ? 0 : gridPos + 1;
        }
        if (over)
        {
            const auto m = n * osFactor;
            for (int c = 0; c < 2; ++c)
            {
                auto* x = c == 0 ? l : r;
                if (listening)
                {
                    os[(std::size_t) c].process (x, n, [] (float v) noexcept { return v; });
                    continue;
                }
                auto& ub = upBand[(std::size_t) c];
                auto& ug = upGain[(std::size_t) c];
                int k = 0, j = 0, q = 0;
                osBand[(std::size_t) c].process (bandBuf[(std::size_t) c].data(), n, [&] (float v) noexcept { ub[(std::size_t) std::min (k++, m - 1)] = v; return 0.0f; });
                osGain[(std::size_t) c].process (gainBuf[(std::size_t) c].data(), n, [&] (float v) noexcept { ug[(std::size_t) std::min (j++, m - 1)] = v; return 0.0f; });
                os[(std::size_t) c].process (x, n, [&] (float v) noexcept {
                    const auto at = (std::size_t) std::min (q++, m - 1);
                    return v + ub[at] * ug[at] * out;
                });
            }
        }
        meters.set ((float) maxGr, 0.0f, inPeak, Meters::peak (l, r, n));
        meters.setDetector ((float) gainToDb (maxDet)); // round 147: the energy the threshold is compared with
        scL = scR = nullptr;
    }

    void setDelay (double ms) noexcept
    {
        delayMs = ms;
        const auto len = (int) std::lround (ms * 0.001 * sr);
        delay.setLength (len);
        scDelay.setLength (len);
    }

    static constexpr int maxBlock = 1024, maxFactor = 8;
    int osFactor = 1;
    std::array<Oversampler, 2> os, osBand, osGain;
    std::array<std::array<float, maxBlock>, 2> bandBuf {}, gainBuf {};
    std::array<std::array<float, maxBlock * maxFactor>, 2> upBand {}, upGain {};
    double sr = 44100.0;
    double primedMs = 2.0, delayMs = 2.0;
    LookAhead delay, scDelay;
    vmatch::deesser::DeEsser classicEngine;
    vmatch::vocalds::DeEsser vocalEngine;
    bool vocalOn = false;
    bool classicOn = false; // round 165: the classic voicing has no latency
    bool essOn = false;     // round 190mm (dyn): the Renaissance de-esser law
    rendyn::DeEsser essEngine;
    Biquad detect, detectLp, listenF, listenLp, split, bandLp, bandLp2, topHp, topHp2;
    // round 190zf (revision 20): the same filters on the 48 kHz grid (hush48), m = gridM states, the sample's at gridPos
    hush48::Filter gDetect, gDetectLp, gListenF, gListenLp, gSplit, gBandLp, gBandLp2, gTopHp, gTopHp2;
    int gridM = 1, gridPos = 0, lastLaw = -1;
    bool grid1 = false;
    hush48::Points gridPoints; // (the fit's frequency points, made at the first fit at a rate)
    int engineRev = 0;
    // round 190dm: Air and Mix — the shelf, the block's dry input and the dry line (latency ≤ 8191 samples)
    static constexpr int dryLen = 8192;
    Biquad airShelf;
    double airDesignDb = -1.0, airDesignRate = 0.0;
    std::array<std::array<float, maxBlock>, 2> dryBuf {};
    std::array<std::array<float, dryLen>, 2> dryLine {};
    int dryPos = 0;
    double env = 0.0, gr = 0.0, fullEnv = 0.0;
    double envCh[2] {}, grCh[2] {};
    const float* scL = nullptr;
    const float* scR = nullptr;
    Meters meters;
};
} // namespace
} // namespace hush

// ================================================================== Aether

namespace kiln
{
double trimDb (float v) noexcept { return lin (v, -18.0, 18.0); }
double mainDb (float v) noexcept { return lin (v, -24.0, 24.0); }
double driveDb (float v) noexcept { return lin (v, 0.0, 18.0); }
int consoleStep (float v) noexcept { return std::clamp ((int) std::lround (v * 5.0f), 0, 5); }
float consoleValue (int step) noexcept { return (float) std::clamp (step, 0, 5) / 5.0f; }
int groupOf (float v) noexcept { return std::clamp ((int) std::lround (v * 8.0f), 0, 8); }
const char* consoleName (int step) noexcept
{
    static const char* names[6] { "British E", "British G", "American A", "British N", "Y", "Tube" };
    return names[std::clamp (step, 0, 5)];
}
std::vector<std::pair<int, float>> linkedEdit (const EffectParams& p, int param, float value)
{
    std::vector<std::pair<int, float>> edits { { param, value } };
    if (param == input && p[ioLink] >= 0.5f) // both trims are -18 .. +18 dB, linear in the value: the same step down
        edits.push_back ({ output, std::clamp (p[output] - (value - p[input]), 0.0f, 1.0f) });
    return edits;
}
} // namespace kiln

namespace aether
{
double vitDirectDb (float v) noexcept
{
    if (v <= 0.0f)
        return 0.0;
    return v >= 0.999f ? -200.0 : (double) v * 96.0 - 72.0;
}
float vitDirectValue (double db) noexcept
{
    if (db <= -71.9)
        return 1.0f;
    return db == 0.0 ? 0.0f : (float) std::clamp ((db + 72.0) / 96.0, 1.0e-4, 0.998);
}
double vitCrossHz (float v) noexcept { return 16.0 * std::pow (21357.0 / 16.0, (double) std::clamp (v, 0.0f, 1.0f)); }
float vitCrossValue (double hz) noexcept { return (float) std::clamp (std::log (std::max (hz, 16.0) / 16.0) / std::log (21357.0 / 16.0), 1.0e-4, 1.0); }

double airDb (float v) noexcept { return lin (v, 0.0, 15.0); }
double airHz (float v) noexcept { return logMap (v, 5000.0, 20000.0); }
double exciterHz (float v) noexcept { return logMap (v, 1000.0, 12000.0); }

namespace
{
// ---- the dynamic air model (round 124) ------------------------------------------------------------------------------
// Black-box measurements of the official Fresh Air trial (docs/analise/REA_rodada124.md §3), our own code:
//   y = s(mid, high) * x + kMid(mid) * gMid(t) * HPmid(x) + kHigh(high) * gHigh(t) * HPhigh(x)
// HPmid / HPhigh: RBJ 2nd-order high-passes (2993 Hz, Q 0.629 / 9000 Hz, Q 0.707; the same analog corners at 44.1
// and 48 kHz); s, kMid, kHigh: measured on a 0.025 grid (small-signal transfer functions, residual < 0.4 %).
// gMid: a linked peak detector (instant attack, 5 ms hold, 96 ms release) of the band, 4:1 above -30.1 dBFS,
// released through a 7.7 ms one-pole. gHigh: two 4:1 stages — a peak detector with 2-pole gain smoothing, then a
// feedback stage on the band after the first one, whose threshold rises as High air goes down (T + c (1 - high)^2).
namespace dyn
{
constexpr double gridMidS[41] { 1.00237, 1.02960, 1.04368, 1.05483, 1.06431, 1.07263, 1.08006, 1.08676, 1.09284, 1.09838, 1.10343,
    1.10804, 1.11224, 1.11606, 1.11952, 1.12264, 1.12542, 1.12788, 1.13004, 1.13189, 1.13345, 1.13472, 1.13571, 1.13642, 1.13685,
    1.13700, 1.13689, 1.13650, 1.13584, 1.13492, 1.13373, 1.13227, 1.13055, 1.12855, 1.12629, 1.12376, 1.12097, 1.11790, 1.11456,
    1.11095, 1.10707 };
constexpr double gridMidK[41] { 0.00000, 0.13781, 0.22533, 0.30473, 0.38070, 0.45506, 0.52874, 0.60230, 0.67608, 0.75035, 0.82529,
    0.90102, 0.97767, 1.05531, 1.13403, 1.21388, 1.29491, 1.37717, 1.46071, 1.54556, 1.63175, 1.71932, 1.80829, 1.89870, 1.99056,
    2.08391, 2.17877, 2.27515, 2.37309, 2.47260, 2.57371, 2.67643, 2.78079, 2.88681, 2.99451, 3.10390, 3.21501, 3.32786, 3.44246,
    3.55884, 3.67701 };
constexpr double gridHighS[41] { 1.00237, 1.03339, 1.04999, 1.06349, 1.07527, 1.08587, 1.09559, 1.10462, 1.11306, 1.12100, 1.12851,
    1.13562, 1.14238, 1.14881, 1.15493, 1.16077, 1.16634, 1.17166, 1.17673, 1.18156, 1.18616, 1.19055, 1.19472, 1.19867, 1.20242,
    1.20597, 1.20932, 1.21247, 1.21543, 1.21820, 1.22077, 1.22316, 1.22535, 1.22736, 1.22918, 1.23082, 1.23227, 1.23353, 1.23461,
    1.23550, 1.23620 };
constexpr double gridHighK[41] { 0.00000, 0.26995, 0.45609, 0.63358, 0.81042, 0.98969, 1.17298, 1.36128, 1.55524, 1.75537, 1.96206,
    2.17564, 2.39639, 2.62458, 2.86045, 3.10422, 3.35611, 3.61634, 3.88510, 4.16260, 4.44906, 4.74466, 5.04961, 5.36411, 5.68837,
    6.02260, 6.36699, 6.72176, 7.08712, 7.46329, 7.85048, 8.24890, 8.65879, 9.08036, 9.51384, 9.95946, 10.41747, 10.88807, 11.37154,
    11.86810, 12.37801 };
inline double grid (const double (&t)[41], double v) noexcept
{
    const auto x = std::clamp (v, 0.0, 1.0) * 40.0;
    const auto i = std::min (39, (int) x);
    return t[i] + (t[i + 1] - t[i]) * (x - i);
}
// the dry gain with both bands at 0
constexpr double baseGain = 1.00237;

// the fitted dynamics (REA_rodada124 §3)
struct Tuning
{
    double midThreshold = -30.13, midHoldMs = 5.0, midReleaseMs = 96.03, midGainReleaseMs = 7.706;
    double highThreshold = -38.03, highReleaseMs = 0.5354, highGainAttackMs = 2.1428, highGainReleaseMs = 55.52;
    double high2ReleaseMs = 0.0190, high2GainAttackMs = 56.73, high2GainReleaseMs = 53.45, high2Slope = 8.257;
    double high2Threshold = -41.13, high2Curve = 15.585;
};

class Engine
{
public:
    void prepare (double rate) noexcept
    {
        sr = rate;
        mid.hp (rate, 2993.0, 0.6291);
        high.hp (rate, 9000.0, 0.7069);
        reset();
    }
    void reset() noexcept
    {
        mid.reset();
        high.reset();
        envM = holdM = gM = envH = g1a = g1b = env2 = g2a = g2b = 0.0;
    }
    // processes in place; `out` is the output gain (linear)
    void process (float* l, float* r, int n, double midAmount, double highAmount, double out) noexcept
    {
        const Tuning t;
        const auto c = [this] (double ms) { return ms <= 0.0 ? 0.0 : std::exp (-1000.0 / (ms * sr)); };
        const auto s = (grid (gridMidS, midAmount) + grid (gridHighS, highAmount) - baseGain) * out;
        const auto km = grid (gridMidK, midAmount) * out, kh = grid (gridHighK, highAmount) * out;
        const auto mRel = c (t.midReleaseMs), mGr = c (t.midGainReleaseMs), mHold = t.midHoldMs * sr / 1000.0;
        const auto hRel = c (t.highReleaseMs), h1a = c (t.highGainAttackMs), h1r = c (t.highGainReleaseMs);
        const auto h2Rel = c (t.high2ReleaseMs), h2a = c (t.high2GainAttackMs), h2r = c (t.high2GainReleaseMs);
        const auto t2 = t.high2Threshold + t.high2Curve * (1.0 - highAmount) * (1.0 - highAmount);
        // round 191g-A (CPU, the same bits): a detector surely under its threshold gives max (0, ·) = 0 without its log10
        // (surelyBelowDb: 20 log10 (e) − threshold is then negative, whatever log10's last bits)
        const auto belowM = surelyBelowDb (t.midThreshold), belowH = surelyBelowDb (t.highThreshold), below2 = surelyBelowDb (t2);
        const auto over = [] (double e, double below, double threshold) noexcept {
            return e < below ? -1.0 : 20.0 * std::log10 (e) - threshold;
        };
        for (int i = 0; i < n; ++i)
        {
            const double xl = l[i], xr = r[i];
            const double ml = mid.process ((float) xl, 0), mr = mid.process ((float) xr, 1);
            const double hl = high.process ((float) xl, 0), hr = high.process ((float) xr, 1);
            // mid: peak with hold, 4:1
            const auto pm = std::max (std::fabs (ml), std::fabs (mr));
            if (pm >= envM) { envM = pm; holdM = mHold; }
            else if (holdM > 0.0) holdM -= 1.0;
            else envM = pm + (envM - pm) * mRel;
            const auto gmTarget = -0.75 * std::max (0.0, over (envM + 1e-30, belowM, t.midThreshold));
            gM = gmTarget < gM ? gmTarget : gmTarget + (gM - gmTarget) * mGr;
            // high, stage 1: peak, 4:1, 2-pole gain smoothing
            const auto ph = std::max (std::fabs (hl), std::fabs (hr));
            envH = ph > envH ? ph : ph + (envH - ph) * hRel;
            const auto g1Target = -0.75 * std::max (0.0, over (envH + 1e-30, belowH, t.highThreshold));
            const auto k1 = g1Target < g1b ? h1a : h1r;
            g1a = g1Target + (g1a - g1Target) * k1;
            g1b = g1a + (g1b - g1a) * k1;
            const auto g1 = std::pow (10.0, g1b / 20.0);
            // high, stage 2: feedback (detector after both stages), peak, 2-pole gain smoothing
            const auto g2 = std::pow (10.0, g2b / 20.0);
            const auto p2 = ph * g1 * g2;
            env2 = p2 >= env2 ? p2 : p2 + (env2 - p2) * h2Rel;
            const auto g2Target = -t.high2Slope * std::max (0.0, over (env2 + 1e-30, below2, t2));
            const auto k2 = g2Target < g2b ? h2a : h2r;
            g2a = g2Target + (g2a - g2Target) * k2;
            g2b = g2a + (g2b - g2a) * k2;
            const auto gm = km * std::pow (10.0, gM / 20.0), gh = kh * g1 * g2;
            l[i] = (float) (s * xl + gm * ml + gh * hl);
            r[i] = (float) (s * xr + gm * mr + gh * hr);
        }
    }
    float reductionDb() const noexcept { return (float) std::min (gM, g1b + g2b); }

private:
    struct Hp2 : Biquad
    {
        void hp (double rate, double fc, double q) noexcept
        {
            const auto w = 2.0 * 3.14159265358979323846 * fc / rate, a = std::sin (w) / (2.0 * q), cw = std::cos (w);
            set ((1.0 + cw) / 2.0, -(1.0 + cw), (1.0 + cw) / 2.0, 1.0 + a, -2.0 * cw, 1.0 - a);
        }
        double process (float x, int ch) noexcept
        {
            const auto y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }
    };
    double sr = 48000.0;
    Hp2 mid, high;
    double envM = 0, holdM = 0, gM = 0, envH = 0, g1a = 0, g1b = 0, env2 = 0, g2a = 0, g2b = 0;
};
} // namespace dyn

class Air final : public Effect
{
    fxsleep::Guard restGuard; // round 190yf: core/FxSleep.h

public:
    // `initial` (may be null): the slot's parameters, so the model (the exciter path's latency) is known before the
    // first block (issue #113)
    explicit Air (const EffectParams* initial = nullptr)
    {
        for (auto& o : os)
            o.setFactor (4);
        if (initial != nullptr)
            dynamicMode = (*initial)[dynamic] >= 0.5f;
    }

    void prepare (double rate) noexcept override
    {
        restGuard.prepare (rate); // round 190yf
        sr = rate;
        dry.setLength (Oversampler::latency());
        dynEngine.prepare (rate);
        reset();
    }

    void reset() noexcept override
    {
        restGuard.reset(); // round 190yf
        for (auto& o : os)
            o.reset();
        dry.reset();
        shelf.reset();
        pre.reset();
        post.reset();
        dynEngine.reset();
    }

    // the dynamic model has no latency (as the measured reference); the exciter path is oversampled
    int latencySamples() const noexcept override { return dynamicMode ? 0 : Oversampler::latency(); }
    float controlOutput (int k) const noexcept override { return meters.read (k); }

    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0); // round 190yf: asleep in silence, bit for bit
        if (restPass.skip())
            return;
        if (p[vitLaw] >= 0.5f)
        {
            // round 190mm (dyn): the five-band harmonic enhancer law (set only by the Waves Vitamin translator)
            static constexpr double defaults[4] { 90.0, 500.0, 2594.0, 9310.0 };
            vitamin::Settings st;
            for (int k = 0; k < 4; ++k)
                st.crossHz[k] = p[vitCross0 + k] > 0.0f ? vitCrossHz (p[vitCross0 + k]) : defaults[k];
            for (int b = 0; b < 5; ++b)
                st.bandGainDb[b] = p[vitGain0 + b] > 0.0f ? 48.0 * std::clamp ((double) p[vitGain0 + b], 0.0, 1.0) : -200.0;
            st.directDb = vitDirectDb (p[vitDirect]);
            if (! vitOn)
            {
                vitEngine.prepare (sr);
                vitOn = true;
            }
            const auto inPeak = Meters::peak (l, r, n);
            vitEngine.process (l, r, n, st);
            meters.set (0.0f, 0.0f, inPeak, Meters::peak (l, r, n));
            return;
        }
        vitOn = false;
        const bool dynamicNow = p[dynamic] >= 0.5f;
        if (dynamicNow != dynamicMode)
        {
            dynamicMode = dynamicNow;
            reset();
        }
        for (int off = 0; off < n; off += maxBlock)
            if (dynamicMode)
                dynamicChunk (l + off, r + off, std::min (maxBlock, n - off), p);
            else
                chunk (l + off, r + off, std::min (maxBlock, n - off), p);
    }

private:
    void dynamicChunk (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        const auto inPeak = Meters::peak (l, r, n);
        const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
        if (mx < 1.0f)
            for (int i = 0; i < n; ++i)
                hl[(std::size_t) i] = l[i], hr[(std::size_t) i] = r[i];
        dynEngine.process (l, r, n, std::clamp (p[midAir], 0.0f, 1.0f), std::clamp (p[highAir], 0.0f, 1.0f), dbToGain (lin (p[output], -12.0, 12.0)));
        if (mx < 1.0f)
            for (int i = 0; i < n; ++i)
            {
                l[i] = hl[(std::size_t) i] + (l[i] - hl[(std::size_t) i]) * mx;
                r[i] = hr[(std::size_t) i] + (r[i] - hr[(std::size_t) i]) * mx;
            }
        meters.set (0.0f, -dynEngine.reductionDb(), inPeak, Meters::peak (l, r, n));
    }

    void chunk (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        const auto inPeak = Meters::peak (l, r, n);
        shelf.shelf (sr, std::min (airHz (p[airFreq]), sr * 0.45), airDb (p[air]), true, 0.6);
        const auto ex = std::min (exciterHz (p[exciterFreq]), sr * 0.45);
        pre.filter (sr, 1, ex, 0.70710678);
        post.filter (sr, 1, ex, 0.70710678);
        const auto amount = 2.0f * std::clamp (p[harmonics], 0.0f, 1.0f);
        const auto odd = std::clamp (p[character], 0.0f, 1.0f);
        const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
        const auto out = (float) dbToGain (lin (p[output], -12.0, 12.0));

        // harmonic generator (DAFX ch. 4, exciters): only the band above the exciter frequency is shaped, at 4x;
        // an even part (x² -like, 2nd harmonic) and an odd part (tanh − x, 3rd harmonic), blended by `character`
        auto gen = [odd] (float x) noexcept
        {
            const auto k = 4.0f * x;
            const auto even = (std::sqrt (1.0f + k * k) - 1.0f) * 0.25f;
            const auto oddPart = std::tanh (3.0f * x) / 3.0f - x;
            return (1.0f - odd) * even - odd * oddPart * 3.0f;
        };

        for (int i = 0; i < n; ++i)
        {
            hl[(std::size_t) i] = pre.process (l[i], 0);
            hr[(std::size_t) i] = pre.process (r[i], 1);
        }
        if (amount > 0.0f)
        {
            os[0].process (hl.data(), n, gen);
            os[1].process (hr.data(), n, gen);
        }
        else
        {
            // keep the oversamplers' state moving so turning the harmonics up does not click with stale history
            auto zero = [] (float) noexcept { return 0.0f; };
            os[0].process (hl.data(), n, zero);
            os[1].process (hr.data(), n, zero);
        }

        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i];
            dry.process (a, b);
            const auto wa = shelf.process (a, 0) + amount * post.process (hl[(std::size_t) i], 0);
            const auto wb = shelf.process (b, 1) + amount * post.process (hr[(std::size_t) i], 1);
            l[i] = (a + (wa - a) * mx) * out;
            r[i] = (b + (wb - b) * mx) * out;
        }
        meters.set (0.0f, 0.0f, inPeak, Meters::peak (l, r, n));
    }

    static constexpr int maxBlock = 2048;
    double sr = 44100.0;
    std::array<Oversampler, 2> os;
    Delay2<256> dry;
    Biquad shelf, pre, post;
    dyn::Engine dynEngine;
    bool dynamicMode = true; // issue #77: the default model (its latency is known before the first block)
    std::array<float, maxBlock> hl {}, hr {};
    Meters meters;
    vitamin::Engine vitEngine; // round 190mm (dyn)
    bool vitOn = false;
};
} // namespace
} // namespace aether

// ================================================================== Ember

namespace ember
{
Style styleOf (float v) noexcept { return (Style) std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * (styles - 1)), 0, styles - 1); }
double driveDb (float v) noexcept { return lin (v, 0.0, 36.0); }
double toneTilt (float v) noexcept { return lin (v, -1.0, 1.0); }
double lowCutHz (float v) noexcept { return v <= 0.0f ? 0.0 : logMap (v, 20.0, 500.0); }
double highCutHz (float v) noexcept { return v >= 1.0f ? 0.0 : logMap (v, 2000.0, 20000.0); }
int oversampling (float v) noexcept { return v < 0.25f ? 2 : (v < 0.75f ? 4 : 8); }
int voiceIndex (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * voices), 0, voices); }
int tapeSpeedIndex (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * (tapeSpeeds - 1)), 0, tapeSpeeds - 1); }
const char* tapeSpeedName (int k) noexcept
{
    static const char* const names[tapeSpeeds] { "30 ips", "15 ips", "7.5 ips", "3.75 ips", "1.875 ips" };
    return names[std::clamp (k, 0, tapeSpeeds - 1)];
}
const char* voiceName (int k) noexcept
{
    static const char* const names[voices + 1] { "Off", "Tape pre", "Console", "Grit", "Triode", "Pentode" };
    return names[std::clamp (k, 0, voices)];
}
Style voiceStyle (int k) noexcept
{
    static const Style st[voices + 1] { Style::tube, Style::tubeBiased, Style::console, Style::transistor, Style::tubeBiased, Style::tape };
    return st[std::clamp (k, 0, voices)];
}
double lowCutWideHz (float v) noexcept { return v <= 0.0f ? 0.0 : logMap (v, 20.0, 1000.0); }
double highCutWideHz (float v) noexcept { return v >= 1.0f ? 0.0 : logMap (v, 1000.0, 20000.0); }
double driveSteps (float v) noexcept { return driveDb (v) / 3.6; }
int bandCount (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 3.0f), 0, 3) + 1; }
double crossoverHz (float v) noexcept { return logMap (v, 30.0, 18000.0); }
float crossoverValue (double hz) noexcept { return (float) std::clamp (std::log (hz / 30.0) / std::log (600.0), 0.0, 1.0); }
int slopeDbOct (float v) noexcept { return v < 0.25f ? 12 : (v < 0.75f ? 24 : 48); }
double bandLevelDb (float v) noexcept { return lin (v, -18.0, 18.0); }
BandState bandState (float v) noexcept { return (BandState) std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 2.0f), 0, 2); }
double inputDb (float v) noexcept { return lin (v, -24.0, 24.0); }
double toneDb (float v) noexcept { return lin (v, -18.0, 18.0); }
double feedbackAmount (float v) noexcept { return lin (v, 0.0, 1.0); }
double feedbackHz (float v) noexcept { return logMap (v, 10.0, 1000.0); }
double dynamicsAmount (float v) noexcept { return lin (v, -1.0, 1.0); }
double panOf (float v) noexcept { return std::clamp ((double) v * 2.0 - 1.0, -1.0, 1.0); }
std::pair<float, float> panScales (double pan) noexcept
{
    pan = std::clamp (pan, -1.0, 1.0);
    return { (float) (pan > 0.0 ? 1.0 - pan : 1.0), (float) (pan < 0.0 ? 1.0 + pan : 1.0) };
}
bool midSide (const EffectParams& p) noexcept { return on (p[channelMode]); }
int bandParam (int band, int field) noexcept
{
    if (band <= 0)
    {
        static constexpr int first[] { style, drive, band1Mix, band1Level };
        return first[std::clamp (field, 0, 3)];
    }
    if (band < firstBands)
        return band2Style + (band - 1) * 4 + std::clamp (field, 0, 3);
    return band5Style + (std::min (band, maxBands - 1) - firstBands) * 4 + std::clamp (field, 0, 3); // round 150
}
int activeBands (const EffectParams& p) noexcept
{
    const auto more = std::clamp ((int) std::lround (std::clamp (p[bandsMore], 0.0f, 1.0f) * 2.0f), 0, 2);
    return more > 0 ? firstBands + more : bandCount (p[bands]);
}
std::pair<float, float> bandCountValues (int n) noexcept
{
    n = std::clamp (n, 1, maxBands);
    return { (float) (std::min (n, firstBands) - 1) / 3.0f, n <= firstBands ? 0.0f : (float) (n - firstBands) / 2.0f };
}
int characterIndex (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * characters), 0, characters); }
bool measuredTape (const EffectParams& p) noexcept
{
    return on (p[law]) && ! on (p[voicing]) && activeBands (p) <= 1 && styleOf (p[style]) == Style::tape
        && voiceIndex (p[voice]) == 0 && characterIndex (p[characterParam (0)]) == 0
        && feedbackAmount (p[bandExtra (0, 6)]) <= 0.0;
}

// ---- round 152 (REA_rodada152b): own crossover slopes, linear phase, modulation, the effect characters' law ----
namespace
{
// a knob law given as a table at equal steps of the value (the reference's value texts, read black-box)
template <std::size_t N>
double tableLaw (const double (&t)[N], float v) noexcept
{
    const auto x = std::clamp ((double) v, 0.0, 1.0) * (double) (N - 1);
    const auto i = std::min ((std::size_t) x, N - 2);
    return t[i] + (t[i + 1] - t[i]) * (x - (double) i);
}
template <std::size_t N>
float tableInverse (const double (&t)[N], double y) noexcept
{
    if (y <= t[0]) return 0.0f;
    for (std::size_t i = 0; i + 1 < N; ++i)
        if (y <= t[i + 1])
            return (float) (((double) i + (y - t[i]) / std::max (t[i + 1] - t[i], 1e-12)) / (double) (N - 1));
    return 1.0f;
}
// XLFO Frequency (21 texts, 0.05 apart) [EXEC]
constexpr double rateTable[21] { 0.02, 0.145, 0.27, 0.395, 0.52, 1.02, 1.52, 2.02, 2.52, 3.02, 3.52, 6.395, 9.27, 12.145,
                                 15.019, 32.519, 50.018, 100.02, 150.01, 250.01, 500.0 };
// Slot Level (21 texts) [EXEC]
constexpr double levelTable[21] { 0.0, 0.001, 0.002, 0.018, 0.034, 0.05, 0.072, 0.094, 0.116, 0.138, 0.16, 0.21, 0.26, 0.31,
                                  0.36, 0.498, 0.635, 0.773, 0.91, 0.955, 1.0 };
// EF Attack / Release (41 texts, 0.025 apart) [EXEC]
constexpr double attackTable[41] { 1, 4.33, 7.66, 10.99, 14.32, 17.65, 20.98, 25.97, 30.97, 34.81, 38.65, 42.5, 46.34, 50.18,
                                   56.66, 63.79, 70.93, 78.42, 85.92, 93.41, 100.9, 108.4, 115.9, 123.4, 130.9, 143.4, 155.8,
                                   168.3, 185.1, 202.9, 220.8, 253.2, 285.7, 318.2, 350.6, 405.6, 460.5, 560.4, 660.3, 793.5, 1000 };
constexpr double releaseTable[41] { 50, 66.5, 83, 99.5, 116, 132.5, 149, 173.7, 198.5, 217.5, 236.6, 255.6, 274.7, 293.7,
                                    325.8, 361.1, 396.5, 433.6, 470.7, 507.9, 545, 582.1, 619.2, 656.4, 693.5, 755.4, 817.2,
                                    879.1, 962.2, 1051, 1139, 1300, 1461, 1622, 1782, 2055, 2327, 2822, 3317, 3977, 5000 };
} // namespace

int ownSlopeDbOct (float v) noexcept
{
    static constexpr int s[ownSlopes + 1] { 0, 6, 12, 24, 36, 48 };
    return s[std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * ownSlopes), 0, ownSlopes)];
}
float ownSlopeValue (int dbOct) noexcept
{
    static constexpr int s[ownSlopes] { 6, 12, 24, 36, 48 };
    for (int k = 0; k < ownSlopes; ++k)
        if (dbOct <= s[k]) return (float) (k + 1) / (float) ownSlopes;
    return 1.0f;
}
int crossoverSlopeDbOct (const EffectParams& p, int k) noexcept
{
    const auto own = ownSlopeDbOct (p[(std::size_t) (crossSlope1 + std::clamp (k, 0, maxBands - 2))]);
    return own > 0 ? own : slopeDbOct (p[xoverSlope]);
}
bool linearPhase (const EffectParams& p) noexcept { return on (p[processing]); }
int linearLatency (double sampleRate) noexcept { return dyn::prism::linearLatency (sampleRate); }
double linearLow (double hz, double crossoverHz, int slopeDbOct) noexcept
{
    const auto x = std::max (hz, 0.0) / std::max (crossoverHz, 1.0);
    return 1.0 / (1.0 + std::pow (x, (double) std::max (slopeDbOct, 6) / 6.0));
}
ModSource modSourceOf (float v) noexcept { return (ModSource) std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * (modSources - 1)), 0, modSources - 1); }
int modTargetOf (float v) noexcept { return std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * (modTargets - 1)), 0, modTargets - 1); }
const char* modTargetName (int t) noexcept
{
    static const char* const names[modTargets] { "None", "Input gain", "Output gain", "Mix",
                                                 "B1 drive", "B2 drive", "B3 drive", "B4 drive", "B5 drive", "B6 drive",
                                                 "B1 level", "B2 level", "B3 level", "B4 level", "B5 level", "B6 level",
                                                 "B1 mix", "B2 mix", "B3 mix", "B4 mix", "B5 mix", "B6 mix",
                                                 "Crossover 1", "Crossover 2", "Crossover 3", "Crossover 4", "Crossover 5" };
    return names[std::clamp (t, 0, modTargets - 1)];
}
int modTargetParam (int t) noexcept
{
    if (t <= 0 || t >= modTargets) return -1;
    if (t == 1) return inputGain;
    if (t == 2) return output;
    if (t == 3) return mix;
    if (t < 10) return bandParam (t - 4, 1);
    if (t < 16) return bandParam (t - 10, 3);
    if (t < 22) return bandParam (t - 16, 2);
    return crossoverParam (t - 22);
}
double modDelta (int t, double units) noexcept
{
    // the reference's target ranges (its parameters' value texts) in Ember's parameter units [EXEC: a slot of level L
    // moves its target by L × the source in the target's own 0 … 1 range — e.g. B1 Output Level: 72 dB × L]
    if (t <= 0 || t >= modTargets) return 0.0;
    if (t == 1) return units * 72.0 / 48.0;            // ±36 dB → Ember's input ±24 dB
    if (t == 2) return units * 72.0 / 36.0;            // ±36 dB → Ember's output ±18 dB
    if (t == 3 || (t >= 16 && t < 22)) return units;   // 0 … 100 %
    if (t < 10) return units * 30.0 / 36.0;            // 0 … 100 % = 0 … 30 dB of Ember's 0 … 36 dB drive
    if (t < 16) return units * 72.0 / 36.0;            // −∞ … +36 dB (0.5 = 0 dB) → Ember's ±18 dB
    return units * std::log (450.0) / std::log (600.0); // 40 Hz … 18 kHz → Ember's 30 Hz … 18 kHz (log)
}
double modAmount (float v) noexcept
{
    const auto d = 2.0 * (double) std::clamp (v, 0.0f, 1.0f) - 1.0;
    const auto m = tableLaw (levelTable, (float) std::abs (d));
    return d < 0.0 ? -m : m;
}
float modAmountValue (double level) noexcept
{
    const auto m = tableInverse (levelTable, std::min (std::abs (level), 1.0));
    return (float) (0.5 + (level < 0.0 ? -0.5 : 0.5) * (double) m);
}
double lfoRateHz (float v) noexcept { return tableLaw (rateTable, v); }
float lfoRateValue (double hz) noexcept { return tableInverse (rateTable, hz); }
LfoShape lfoShapeOf (float v) noexcept { return (LfoShape) std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * (lfoShapes - 1)), 0, lfoShapes - 1); }
double lfoValue (LfoShape s, double phase) noexcept
{
    // the reference's step LFO with two steps (+1, −1): each step glides from the other value over the whole step with
    // its glide function (linear, squared, square root, sine), or jumps (square) [EXEC: the four functions measured]
    phase -= std::floor (phase);
    const bool first = phase < 0.5;
    const auto u = (first ? phase : phase - 0.5) * 2.0;
    if (s == LfoShape::square) return first ? 1.0 : -1.0;
    double f = u;
    switch (s)
    {
        case LfoShape::sine: f = 0.5 - 0.5 * std::cos (pi * u); break;
        case LfoShape::easeIn: f = u * u; break;
        case LfoShape::easeOut: f = std::sqrt (u); break;
        default: break;
    }
    const auto from = first ? -1.0 : 1.0;
    return from + (-2.0 * from) * f;
}
double envAttackMs (float v) noexcept { return tableLaw (attackTable, v); }
double envReleaseMs (float v) noexcept { return tableLaw (releaseTable, v); }
double envSource (double followerDb) noexcept { return std::max (0.0, (followerDb + 60.7) / 30.0); }
bool modulated (const EffectParams& p) noexcept
{
    for (int k = 0; k < modSlots; ++k)
        if (modSourceOf (p[(std::size_t) (mod1Source + 3 * k)]) != ModSource::off
            && modTargetOf (p[(std::size_t) (mod1Target + 3 * k)]) != 0 && std::abs (modAmount (p[(std::size_t) (mod1Amount + 3 * k)])) > 1e-9)
            return true;
    return false;
}
bool measuredEffects (const EffectParams& p) noexcept { return on (p[effectLaw]); }

std::vector<std::pair<int, float>> linkedEdit (const EffectParams& p, int param, float value)
{
    std::vector<std::pair<int, float>> edits { { param, value } };
    if (param == classicDrive && on (p[classicAuto]))
        edits.push_back ({ classicOutput, emberclassic::autoOutput (p[classicOutput], p[classicDrive], value) });
    return edits;
}
double collapseRatio (double referenceDrive) noexcept { return std::exp2 (-2.0 * std::clamp (referenceDrive, 0.0, 1.0)); }

float shape (Style s, float x) noexcept
{
    switch (s)
    {
        case Style::tube:
        {
            // round 170c: a biased tanh with its knee at 2 (6 dB more headroom) and a milder bias (0.15): at +10 dB of
            // drive a −12 dBFS tone gets 3 % THD with the 2nd harmonic leading (was 12 %), the 3 kHz / 50 Hz
            // intermodulation drops from −6 to −15 dB (the "garbly" sound of a beat through it), unit slope at 0
            constexpr float bias = 0.15f, knee = 2.0f;
            const float tb = std::tanh (bias);
            return knee * (std::tanh (x / knee + bias) - tb) / (1.0f - tb * tb);
        }
        case Style::tubeBiased:
        {
            // asymmetric: a biased tanh (even and odd harmonics, like a single-ended triode stage), unit slope at 0
            constexpr float bias = 0.35f;
            const float tb = std::tanh (bias);
            return (std::tanh (x + bias) - tb) / (1.0f - tb * tb);
        }
        case Style::tape: return x / std::sqrt (1.0f + x * x); // gentle symmetric (odd) saturation
        case Style::transistor:
        {
            const auto a = std::abs (x);
            const auto a2 = a * a;
            return x / std::sqrt (std::sqrt (1.0f + a2 * a2)); // harder knee: x / (1 + x⁴)^¼
        }
        case Style::console:
        {
            // round 135: a softer, mostly symmetric knee with a little even content (x / (1 + |x|^2.5)^0.4 + a small bias)
            constexpr float bias = 0.12f;
            auto f = [] (float u) { const auto a = std::abs (u); return u / std::pow (1.0f + std::pow (a, 2.5f), 0.4f); };
            const auto fb = f (bias);
            return f (x + bias) - fb;
        }
        case Style::fuzz:
        default:
            if (x >= 0.0f)
            {
                const auto y = x / 0.6f, y2 = y * y, y4 = y2 * y2;
                return 0.6f * y / std::sqrt (std::sqrt (std::sqrt (1.0f + y4 * y4))); // near-hard positive clip at 0.6
            }
            return std::tanh (1.5f * x) / 1.5f;
    }
}

// round 190ok (D3): the curves that call tanh, with FastMath's (inline and branch-free: a block of them vectorises)
namespace
{
inline float tubeFast (float x) noexcept
{
    constexpr float bias = 0.15f, knee = 2.0f;
    const float tb = std::tanh (bias); // (a constant: folded by the compiler, the same value shape() uses)
    return knee * (fastmath::tanh (x / knee + bias) - tb) / (1.0f - tb * tb);
}
inline float tubeBiasedFast (float x) noexcept
{
    constexpr float bias = 0.35f;
    const float tb = std::tanh (bias);
    return (fastmath::tanh (x + bias) - tb) / (1.0f - tb * tb);
}
} // namespace

float shapeFast (Style s, float x) noexcept
{
    switch (s)
    {
        case Style::tube: return tubeFast (x);
        case Style::tubeBiased: return tubeBiasedFast (x);
        case Style::fuzz:
            if (x < 0.0f)
                return fastmath::tanh (1.5f * x) / 1.5f;
            return shape (s, x);
        default: return shape (s, x);
    }
}

// ---- round 150: the measured characters (REA_rodada150b) ----
namespace
{
struct CharacterData
{
    const char* name;
    int family;              // 0 soft knee u / (1 + |u|^p)^(1/p) around a bias, 1 sine fold, 2 full-wave rectifier
    float p, bias;
    float driveDb[6], gainDb[6]; // at the reference's drive 0, 20, 40, 60, 80, 100 %: the curve's input / output gain
    int highPasses, lowPasses;   // identical cookbook sections (n × the same filter)
    float hpHz, hpQ, lpHz, lpQ;
    float bellHz[3], bellDb[3], bellQ[3];
    float eqDb;                  // the EQ's gain (0 dB at 1 kHz overall)
};
constexpr CharacterData characterTable[characters] {
#include "core/EmberCharacters.inc"
};

float softKnee (float u, float p) noexcept
{
    const auto a = std::abs (u);
    if (p == 2.0f) return u / std::sqrt (1.0f + a * a);
    if (p == 1.0f) return u / (1.0f + a);
    return u / std::pow (1.0f + std::pow (a, p), 1.0f / p);
}

double interpDrive (const float* table, double drive) noexcept
{
    const auto x = std::clamp (drive, 0.0, 1.0) * 5.0;
    const auto i = std::min ((int) x, 4);
    return table[i] + (table[i + 1] - table[i]) * (x - i);
}
} // namespace

const char* characterName (int k) noexcept
{
    if (k <= 0 || k > characters) return "Off";
    return characterTable[k - 1].name;
}

float characterShape (int k, double drive, float x) noexcept
{
    if (k <= 0 || k > characters) return x;
    const auto& c = characterTable[k - 1];
    const auto d = (float) dbToGain (interpDrive (c.driveDb, drive));
    const auto a = (float) dbToGain (interpDrive (c.gainDb, drive)) / d; // A is the small-signal gain: A · g (D x) / D
    const auto u = d * x;
    if (c.family == 1) return a * std::sin (u);
    if (c.family == 2) return a * std::abs (u);
    const auto f0 = softKnee (c.bias, c.p);
    const auto slope = std::pow (1.0f + std::pow (std::abs (c.bias), c.p), -1.0f / c.p - 1.0f);
    return a * (softKnee (u + c.bias, c.p) - f0) / slope;
}

// ---- round 190kw: the Saturn styles' own laws (docs/PARITY.md "Round 190kw"; recovered by static analysis) ----
namespace
{
struct SaturnFilter
{
    int type;            // 0 low pass, 2 low shelf, 3 high pass, 5 high shelf, 7 bell
    float hz, db, q;
    int slope;           // cuts: 0 … 6 = 6, 12, 18, 24, 30, 36, 48 dB/oct
};
struct SaturnStyle
{
    int curve;           // 0 arctan, 2 x / (1 + x), 4 tanh, 6 sine, 7 2nd-order, 8 3rd-order, 11 tube, 13 rectifier
    float power, negScale, driveLoDb, driveHiDb, refDb, trimDb;
    int dynamicKnee, amp, pres, posts;
    SaturnFilter pre[4], post[4];
};
constexpr SaturnStyle saturnStyles[characters] {
#include "core/EmberSaturnStyles.inc"
};
// the curve on t ≥ 0 (the tube curve takes the signed input)
inline float saturnBase (int curve, float t) noexcept
{
    constexpr float halfPi = 1.57079632679489662f;
    switch (curve)
    {
        case 0: return std::atan (halfPi * t) / halfPi;
        case 2: return t / (1.0f + t);
        case 4: return std::tanh (t);
        case 6: return t < 1.0f ? std::sin (halfPi * t) : 1.0f;
        case 7: return t < 1.0f ? t * (2.0f - t) : 1.0f;
        case 8: return t < 1.0f ? t * (1.5f - 0.5f * t * t) : 1.0f;
        case 11: // asymmetric: a hard positive ceiling, a softer negative side
        {
            if (t >= 0.32002f) return 0.62993f;
            if (t >= -0.08905f) return t * (3.9375f - 6.153f * t);
            if (t >= -1.75482f)
            {
                const auto v = -t - 0.032847f;
                const auto w = 1.0f - v, w2 = w * w, w4 = w2 * w2;
                return -(0.75f * (1.0f - w4 * w4 * w4) + 0.25f * v + 0.01f);
            }
            return -1.17545f;
        }
        default: return t; // 13: the rectifier's |x| (its sign dropped below)
    }
}
} // namespace

float saturnCurve (int s, float x) noexcept
{
    const auto& st = saturnStyles[std::clamp (s, 0, characters - 1)];
    if (st.curve == 13) return std::abs (x);
    const bool neg = x < 0.0f;
    const auto beta = neg ? st.negScale : 1.0f;
    if (st.curve == 11 && st.power == 1.0f && beta == 1.0f) return saturnBase (11, x);
    auto t = beta * std::abs (x);
    if (st.power != 1.0f) t = std::pow (t, st.power);
    auto y = st.curve == 11 ? std::abs (saturnBase (11, neg ? -t : t)) : saturnBase (st.curve, t);
    if (st.power != 1.0f) y = std::pow (y, 1.0f / st.power);
    y /= beta;
    return neg ? -y : y;
}
double saturnPreDb (int s, double d) noexcept
{
    const auto& st = saturnStyles[std::clamp (s, 0, characters - 1)];
    return st.driveLoDb + (st.driveHiDb - st.driveLoDb) * std::clamp (d, 0.0, 1.0);
}
double saturnPostGain (int s, double d) noexcept
{
    const auto& st = saturnStyles[std::clamp (s, 0, characters - 1)];
    const auto c = dbToGain (st.refDb), gc = dbToGain (saturnPreDb (s, d)) * c;
    const auto span = (double) saturnCurve (s, (float) gc) - std::min ((double) saturnCurve (s, (float) -gc), 0.0);
    return span > 1e-30 ? dbToGain (st.trimDb) * 2.0 * c / span : 1.0;
}
static_assert (lawRate < maxEffectParams, "Ember's hidden parameters must fit the slot");
bool saturnLaw (const EffectParams& p) noexcept { return on (p[revision]); }
bool saturnRaw (const EffectParams& p) noexcept { return on (p[lawRate]); }
int liveCurveIndex (float v) noexcept { return std::clamp ((int) std::lround (v * 8.0f), 0, liveCurves); }
float liveCurveValue (int k) noexcept { return (float) std::clamp (k, 0, liveCurves) / 8.0f; }
float liveCurveShape (int k, float x) noexcept
{
    constexpr float halfPi = 1.57079632679489662f;
    const auto a = std::abs (x);
    switch (k)
    {
        case 1: return a >= 1.0f ? std::copysign (1.0f, x) : std::sin (halfPi * x); // Soft Sine
        case 2: return std::sin (halfPi * x);                                         // Sinoid Fold
        case 3:                                                                       // Medium Curve
        {
            if (a < 1.0f / 3.0f) return 2.0f * x;
            if (a >= 2.0f / 3.0f) return std::copysign (1.0f, x);
            const auto u = 2.0f - 3.0f * a;
            return std::copysign ((3.0f - u * u) / 3.0f, x);
        }
        case 4: return std::clamp (x, -1.0f, 1.0f);                                   // Digital Clip
        // round 190ym: Waveshaper with the device's default Ws values (Drive 1, Lin 0.5, Curve 0.05, Damp / Depth /
        // Period 0) [FITTED on live190cz sat-curves.csv x70 / x71, one law for both drives (u = the driven input):
        // rms error 0.00065, max 0.0028; the curve's DC is removed after it, as Live's (the fitted offsets are the
        // sine's mean of the even term to 1e-3)]
        case 5: return 0.49312f * x + 0.99895f * std::sin (0.314f * x * x);
        default: return x;
    }
}
bool lawCharacter (int k) noexcept
{
    // the styles whose law scored up on the refcap030 lab files and net up on the whole bank (docs/PARITY.md "Round
    // 190kw"; round 190lg: + Clean Tape, Gentle and Heavy Saturation, whose steady ~1 dB offset was the reference's
    // channel soft clipper). The others keep round 150 / 152's measured characters: Power Amp and Breakdown (net level /
    // down on the bank), the effect styles (their smudger, foldback and destroy stages were not recovered), the
    // transformers (their dynamic knee was not recovered), Brit Rock, Smooth / Crunchy Amp and the rectifier (their EQ /
    // curve conventions do not reproduce the reference yet)
    static constexpr bool on[characters] { true, true, true, true, true, true, true, true, true, true, false, true,
                                           false, false, true, true, false, true, true, true, false, false, false, false,
                                           false, false, false, false };
    return k >= 1 && k <= characters && on[k - 1];
}
// round 190lg: the reference's channel output soft clipper (found statically: a cubic 1.5u − 0.5u³ on u = clamp (k·x, ±1),
// k = (1 / (12T²) + 2/3) / T, times T, threshold T = 0 dB): small-signal gain 1 + 1 / (8T²) = 9/8 (+1.02 dB), ceiling 0 dBFS
// from |x| ≥ 4/3. It is the ~1 dB the law missed and the extra compression near 0 dBFS at low drive (the refcap030 level
// sweeps of Clean / Warm Tube, Clean Tape, Gentle Saturation fit within 0.03 dB at every level and drive with it). The
// Subtle styles and the transformers measure without it (small-signal gain exactly the compensation's, no compression).
bool saturnClipStyle (int s) noexcept
{
    return ! (s == 0 || s == 4 || s == 17 || s == 20 || s == 21 || s == 22);
}
float saturnClip (float x) noexcept
{
    const auto u = std::clamp (0.75f * x, -1.0f, 1.0f);
    return u * (1.5f - 0.5f * u * u);
}

namespace
{
// RBJ cookbook sections at the reference's Q (shelves with the Q form), a cut of slope index n as Butterworth sections
// (an odd order's first-order section first) with the last pair's Q scaled by q (round 190lg: q = 1 is Butterworth, as the reference)
int saturnSections (lynx::Biquad* out, int room, const SaturnFilter& f, double sr) noexcept
{
    constexpr double pi = 3.141592653589793;
    const auto hz = std::min ((double) f.hz, 0.48 * sr);
    const auto w = 2.0 * pi * hz / sr, cw = std::cos (w), sw = std::sin (w);
    int n = 0;
    auto add = [&] () -> lynx::Biquad* { return n < room ? &out[n++] : nullptr; };
    if (f.type == 7 || f.type == 2 || f.type == 5)
    {
        auto* b = add();
        if (b == nullptr) return n;
        const auto a = std::pow (10.0, f.db / 40.0);
        const auto alpha = sw / (2.0 * std::max ((double) f.q, 0.01));
        if (f.type == 7)
            b->set (1 + alpha * a, -2 * cw, 1 - alpha * a, 1 + alpha / a, -2 * cw, 1 - alpha / a);
        else
        {
            const auto sq = 2.0 * std::sqrt (a) * alpha;
            if (f.type == 5)
                b->set (a * ((a + 1) + (a - 1) * cw + sq), -2 * a * ((a - 1) + (a + 1) * cw), a * ((a + 1) + (a - 1) * cw - sq),
                        (a + 1) - (a - 1) * cw + sq, 2 * ((a - 1) - (a + 1) * cw), (a + 1) - (a - 1) * cw - sq);
            else
                b->set (a * ((a + 1) - (a - 1) * cw + sq), 2 * a * ((a - 1) - (a + 1) * cw), a * ((a + 1) - (a - 1) * cw - sq),
                        (a + 1) + (a - 1) * cw + sq, -2 * ((a - 1) + (a + 1) * cw), (a + 1) + (a - 1) * cw - sq);
        }
        return n;
    }
    const bool high = f.type == 3;
    static constexpr int orders[7] { 1, 2, 3, 4, 5, 6, 8 };
    const int order = orders[std::clamp (f.slope, 0, 6)];
    if (order % 2 == 1)
    {
        auto* b = add();
        if (b == nullptr) return n;
        const auto k = std::tan (w / 2.0);
        if (high) b->set (1.0, -1.0, 0.0, 1.0 + k, k - 1.0, 0.0);
        else b->set (k, k, 0.0, 1.0 + k, k - 1.0, 0.0);
    }
    const int pairs = order / 2;
    for (int j = 0; j < pairs; ++j)
    {
        auto* b = add();
        if (b == nullptr) return n;
        // Butterworth pole pair j (the last one is the most resonant)
        double q = 1.0 / (2.0 * std::cos (pi * (2.0 * (pairs - 1 - j) + 1.0 + (order % 2)) / (2.0 * order)));
        if (j == pairs - 1) q *= (double) f.q; // round 190lg: the reference's Q 1 is the Butterworth response (was × q / √½)
        const auto alpha = sw / (2.0 * q);
        if (high) b->set ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
        else b->set ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
    }
    return n;
}
} // namespace

namespace
{
// a band's character: the curve (run oversampled by the caller), its input / output gain from the drive and the EQ after
// it (at the base rate, after the band's DC blocker)
struct CharacterStage
{
    int k = 0, lastK = -1, sections = 0;
    double lastSr = 0.0;
    int family = 0;
    float p = 2.0f, bias = 0.0f, f0 = 0.0f, slope = 1.0f, eqGain = 1.0f;
    std::array<Biquad, 9> eq;
    // round 190kw: the Saturn law (`sat`, set by the engine before configure): the style's EQ before and after its curve
    bool sat = false, lastSat = false;
    int satStyle = 0, preN = 0, postN = 0;
    std::array<Biquad, 12> satPre, satPost;
    // a style with a power (P ≠ 1) runs its curve from a table built at configure (two pow calls per oversampled sample
    // cost twice the old character): |F (±a)| at 64 points per octave of a over 2^−24 … 2^16, linear between them
    // (relative error < 3e-5), the small-signal slope below, the last value above
    static constexpr int tableLo = -24, tableOctaves = 40, tableSteps = 64;
    bool satTable = false;
    std::array<std::array<float, tableOctaves * tableSteps + 1>, 2> satT {};
    float smallPos = 1.0f, smallNeg = 1.0f;

    static float tablePoint (int idx) noexcept
    {
        const std::uint32_t u = ((std::uint32_t) (idx / tableSteps + tableLo + 127) << 23) | ((std::uint32_t) (idx % tableSteps) << 17);
        float a;
        std::memcpy (&a, &u, 4);
        return a;
    }
    void buildTable() noexcept
    {
        for (int i = 0; i <= tableOctaves * tableSteps; ++i)
        {
            const auto a = tablePoint (i);
            satT[0][(std::size_t) i] = std::abs (saturnCurve (satStyle, a));
            satT[1][(std::size_t) i] = std::abs (saturnCurve (satStyle, -a));
        }
        const auto a0 = tablePoint (0);
        smallPos = satT[0][0] / a0;
        smallNeg = satT[1][0] / a0;
    }
    float tableCurve (float x) const noexcept
    {
        const int side = x < 0.0f ? 1 : 0;
        const auto a = std::abs (x);
        std::uint32_t u;
        std::memcpy (&u, &a, 4);
        const int e = (int) (u >> 23) - 127;
        float h;
        if (e < tableLo) h = a * (side ? smallNeg : smallPos);
        else if (e >= tableLo + tableOctaves) h = satT[(std::size_t) side][(std::size_t) (tableOctaves * tableSteps)];
        else
        {
            const int idx = (e - tableLo) * tableSteps + (int) ((u >> 17) & (tableSteps - 1));
            const std::uint32_t u0 = u & ~0x1ffffu, us = (std::uint32_t) (127 - e + 6) << 23; // segment start, 64 / 2^e
            float a0, inv;
            std::memcpy (&a0, &u0, 4);
            std::memcpy (&inv, &us, 4);
            const auto& t = satT[(std::size_t) side];
            h = t[(std::size_t) idx] + (a - a0) * inv * (t[(std::size_t) idx + 1] - t[(std::size_t) idx]);
        }
        return side ? -h : h;
    }

    void reset() noexcept
    {
        for (auto& q : eq) q.reset();
        for (auto& q : satPre) q.reset();
        for (auto& q : satPost) q.reset();
    }

    void configure (int kk, double sr) noexcept
    {
        k = std::clamp (kk, 0, characters);
        sat = sat && lawCharacter (k);
        if (k == 0 || (k == lastK && sr == lastSr && sat == lastSat)) return;
        if (sat)
        {
            satStyle = k - 1;
            const auto& st = saturnStyles[satStyle];
            preN = postN = 0;
            for (int i = 0; i < st.pres; ++i)
                preN += saturnSections (satPre.data() + preN, (int) satPre.size() - preN, st.pre[i], sr);
            for (int i = 0; i < st.posts; ++i)
                postN += saturnSections (satPost.data() + postN, (int) satPost.size() - postN, st.post[i], sr);
            satTable = st.power != 1.0f;
            if (satTable && (k != lastK || sat != lastSat)) buildTable();
            if (k != lastK || sat != lastSat) reset();
            lastK = k;
            lastSr = sr;
            lastSat = sat;
            return;
        }
        lastSat = false;
        const auto& c = characterTable[k - 1];
        family = c.family;
        p = c.p;
        bias = c.bias;
        f0 = softKnee (bias, p);
        slope = std::pow (1.0f + std::pow (std::abs (bias), p), -1.0f / p - 1.0f);
        sections = 0;
        for (int i = 0; i < c.highPasses && sections < 9; ++i) eq[(std::size_t) sections++].filter (sr, 1, c.hpHz, c.hpQ);
        for (int i = 0; i < c.lowPasses && sections < 9; ++i) eq[(std::size_t) sections++].filter (sr, 0, c.lpHz, c.lpQ);
        for (int i = 0; i < 3 && sections < 9; ++i)
            if (std::abs (c.bellDb[i]) > 0.01f)
                eq[(std::size_t) sections++].peaking (sr, std::min ((double) c.bellHz[i], sr * 0.45), c.bellQ[i], c.bellDb[i]);
        eqGain = (float) dbToGain (c.eqDb);
        if (k != lastK) reset();
        lastK = k;
        lastSr = sr;
    }

    // the input (drive) and output gains for Ember's drive in dB on one channel (+ PUNISH's extra input gain)
    std::pair<float, float> gains (double driveDb, double extraDb) const noexcept
    {
        const auto& c = characterTable[std::max (k, 1) - 1];
        const auto d = referenceDrive (driveDb);
        if (sat) // round 190kw: the reference's drive range and level compensation
            return { (float) dbToGain (saturnPreDb (satStyle, d) + extraDb), (float) saturnPostGain (satStyle, d) };
        // round 152: Collapse with the measured law — the pitch drop's own level curve (the output's rms at seven input
        // levels per drive step, fitted with the same knee: 0.02 … 0.37 dB rms) [EXEC]
        static constexpr float collapseD[6] { -1.5f, 1.5f, 11.0f, 22.0f, 35.25f, 47.0f };
        static constexpr float collapseA[6] { 0.82f, 1.5f, 1.25f, 3.21f, 12.76f, 24.96f };
        const bool measured = law && k == collapseCharacter;
        const auto dDb = interpDrive (measured ? collapseD : c.driveDb, d);
        return { (float) dbToGain (dDb + extraDb), (float) dbToGain (interpDrive (measured ? collapseA : c.gainDb, d) - dDb) }; // A · g (D x) / D
    }
    bool law = false; // round 152: the effect characters' measured law (set by the engine per block)

    float curve (float u) const noexcept
    {
        if (sat) return satTable ? tableCurve (u) : saturnCurve (satStyle, u);
        if (family == 1) return std::sin (u);
        if (family == 2) return std::abs (u);
        return (softKnee (u + bias, p) - f0) / slope;
    }

    // round 190kw: the law's EQ before the drive (base rate)
    void pre (float& a, float& b) noexcept
    {
        for (int i = 0; i < preN; ++i)
        {
            a = satPre[(std::size_t) i].process (a, 0);
            b = satPre[(std::size_t) i].process (b, 1);
        }
    }

    void post (float& a, float& b) noexcept
    {
        if (sat)
        {
            for (int i = 0; i < postN; ++i)
            {
                a = satPost[(std::size_t) i].process (a, 0);
                b = satPost[(std::size_t) i].process (b, 1);
            }
            return;
        }
        for (int i = 0; i < sections; ++i)
        {
            a = eq[(std::size_t) i].process (a, 0);
            b = eq[(std::size_t) i].process (b, 1);
        }
        a *= eqGain;
        b *= eqGain;
    }
};
} // namespace

namespace
{
// A band's round-128 stages (Saturn parity): tone after the shaper, a feedback loop around it, dynamics on its level.
// Each is skipped while it is at its neutral setting, so the old sound is untouched.
struct BandExtras
{
    std::array<Biquad, 4> tone;   // bass, mid, treble, presence
    bool toneOn = false;
    Biquad fbBand;                // the feedback band (at the oversampled rate)
    double fbGain = 0.0;
    float fbLast[2] {};
    double dyn = 0.0, env = 0.0, envAtk = 0.0, envRel = 0.0;
    std::array<float, 4> lastTone { -1.0f, -1.0f, -1.0f, -1.0f };
    int lastToneMode = 0;
    float lastFbHz = -1.0f;
    int lastFactor = 0;

    void reset() noexcept
    {
        for (auto& t : tone) t.reset();
        fbBand.reset();
        fbLast[0] = fbLast[1] = 0.0f;
        env = 0.0;
    }

    // toneMode (round 190kw): 0 = Ember's tone stages, 1 = the reference's band tone stack (low shelf 120 Hz, bell 600 Hz,
    // high shelves 2.5 and 7 kHz), 2 = its amps' (170 Hz, 500 Hz, 1.5 kHz, 4.5 kHz)
    void configure (const EffectParams& p, int band, double sr, int factor, int toneMode = 0) noexcept
    {
        std::array<float, 4> tv;
        for (int k = 0; k < 4; ++k) tv[(std::size_t) k] = p[(std::size_t) bandExtra (band, 2 + k)];
        if (tv != lastTone || toneMode != lastToneMode)
        {
            if (toneMode == 0)
            {
                tone[0].shelf (sr, 120.0, toneDb (tv[0]), false, 0.7);
                tone[1].peaking (sr, 800.0, 0.8, toneDb (tv[1]));
                tone[2].shelf (sr, 3500.0, toneDb (tv[2]), true, 0.7);
                tone[3].peaking (sr, 6000.0, 1.0, toneDb (tv[3]));
            }
            else
            {
                static constexpr float hz[2][4] { { 120.0f, 600.0f, 2500.0f, 7000.0f }, { 170.0f, 500.0f, 1500.0f, 4500.0f } };
                static constexpr int types[4] { 2, 7, 5, 5 };
                static constexpr float qs[4] { 0.415854f, 0.471405f, 0.603418f, 1.0f };
                for (int k = 0; k < 4; ++k)
                    saturnSections (&tone[(std::size_t) k], 1,
                                    SaturnFilter { types[k], hz[toneMode - 1][k], (float) toneDb (tv[(std::size_t) k]), qs[k], 1 }, sr);
            }
            lastTone = tv;
            lastToneMode = toneMode;
        }
        toneOn = false;
        for (const auto v : tv) toneOn = toneOn || std::abs (toneDb (v)) > 1e-6;
        fbGain = 0.9 * feedbackAmount (p[(std::size_t) bandExtra (band, 6)]);
        const auto fhz = p[(std::size_t) bandExtra (band, 7)];
        if (fbGain > 0.0 && (fhz != lastFbHz || factor != lastFactor))
        {
            fbBand.filter (sr * factor, 2, feedbackHz (fhz), 1.4);
            lastFbHz = fhz;
            lastFactor = factor;
        }
        dyn = dynamicsAmount (p[(std::size_t) bandExtra (band, 8)]);
        envAtk = coef (0.005, sr);
        envRel = coef (0.080, sr);
    }

    // the shaper with the feedback loop: the band-passed last output added to the input (channel ch)
    float shapeWithFeedback (Style s, float x, int ch) noexcept
    {
        return feedbackShape ([s] (float u) noexcept { return shape (s, u); }, x, ch);
    }

    template <typename Curve>
    float feedbackShape (Curve&& curve, float x, int ch) noexcept
    {
        const auto y = curve (x + (float) fbGain * fbLast[ch]);
        fbLast[ch] = fbBand.process (y, ch);
        return y;
    }

    // after the shaper: the level follows the band's input level (dynamics), then the tone
    void post (float& a, float& b, float inA, float inB) noexcept
    {
        if (dyn != 0.0)
        {
            const double x = std::max (std::abs (inA), std::abs (inB));
            env = x > env ? envAtk * env + (1.0 - envAtk) * x : envRel * env + (1.0 - envRel) * x;
            const double over = gainToDb (env + 1e-9) + 18.0; // dB above −18 dBFS
            const auto g = (float) dbToGain (std::clamp (dyn * 0.5 * over, -18.0, 18.0));
            a *= g;
            b *= g;
        }
        if (toneOn)
            for (auto& t : tone)
            {
                a = t.process (a, 0);
                b = t.process (b, 1);
            }
    }
};

// round 152: the measured "breakdown" effect's pitch drop (Collapse with the measured law): a two-tap delay-line pitch
// shifter (taps half a window apart, sin² cross-fade) whose delay grows at 1 − ratio per sample [EXEC: the output
// frequency is the input's × 2^(−2 · drive) at every level and input frequency; the window length is LYNX's]
struct PitchDown
{
    std::vector<float> buf[2];
    int size = 0, w = 0;
    double phase = 0.0, window = 2400.0;

    void prepare (double sr)
    {
        window = std::max (64.0, 0.05 * sr);
        size = 1;
        while (size < (int) window + 8) size <<= 1;
        for (auto& b : buf) b.assign ((std::size_t) size, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        w = 0;
        phase = 0.0;
    }
    float tap (int c, double d) const noexcept
    {
        const auto pos = (double) w - d;
        const auto i0 = (int) std::floor (pos);
        const auto f = (float) (pos - (double) i0);
        const auto& b = buf[c];
        const auto a = b[(std::size_t) (i0 & (size - 1))], bb = b[(std::size_t) ((i0 + 1) & (size - 1))];
        return a + (bb - a) * f;
    }
    void run (float& l, float& r, double ratio) noexcept
    {
        if (size == 0) return;
        buf[0][(std::size_t) w] = l;
        buf[1][(std::size_t) w] = r;
        if (ratio < 0.9999)
        {
            const auto ph2 = phase + 0.5 - std::floor (phase + 0.5);
            const auto g1 = std::sin (pi * phase), g2 = std::sin (pi * ph2);
            const auto d1 = phase * window, d2 = ph2 * window;
            l = (float) (g1 * g1) * tap (0, d1) + (float) (g2 * g2) * tap (0, d2);
            r = (float) (g1 * g1) * tap (1, d1) + (float) (g2 * g2) * tap (1, d2);
            phase += (1.0 - ratio) / window;
            phase -= std::floor (phase);
        }
        else
            phase = 0.0;
        w = (w + 1) & (size - 1);
    }
};

// round 152: a plain stereo delay of a fixed length (the linear-phase mode's dry paths), allocated in prepare()
struct LongDelay
{
    std::vector<float> buf[2];
    int n = 0, pos = 0;
    void allocate (int length)
    {
        n = std::max (length, 0);
        for (auto& b : buf) b.assign ((std::size_t) std::max (n, 1), 0.0f);
        pos = 0;
    }
    void reset() noexcept
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        pos = 0;
    }
    void process (float& l, float& r) noexcept
    {
        if (n <= 0) return;
        std::swap (buf[0][(std::size_t) pos], l);
        std::swap (buf[1][(std::size_t) pos], r);
        pos = pos + 1 == n ? 0 : pos + 1;
    }
};

// round 190fj: the measured tape core's constants per tape speed (30, 15, 7½, 3¾, 1⅞ ips), fitted black-box with
// /mnt/e/lynx-work/ember190fj/fit/tapefit on the reference tape saturator's recorded renders: the loop, record EQ and
// drive law at 15 ips on round tp172c's stairs, sweeps, drums and music at its default and Drive +10; 1⅞ ips on its
// Drive +15 takes and round 182's programme; 30 ips and 7½ ips on round 182's programme (7½ ips: a take with "Average"
// tape and flutter on — its level law, not its flutter); 3¾ ips interpolated between 7½ and 1⅞ (log speed). The
// record level is gain0Db + gainPerDb × (Ember drive − 18 dB): Ember's drive 18 dB is the reference's 0 dB.
constexpr double tapeDriveCentreDb = 18.0;
const embertape::Model& tapeModel (int speed) noexcept
{
    static const embertape::Model models[tapeSpeeds] {
        embertape::Model { .a = 1, .k = 0.263145, .c = 0.994581, .alpha = 0.00063721, .gain0Db = 5.93642, .gainPerDb = 1.38367, .clip = 0, .preLowHz = 678.98, .preLowDb = 1.11462, .preHighHz = 353.281, .preHighDb = -0.23233, .lossHz = 18118.8, .dcHz = 0, .relaxMs = 5, .bumpHz = 0, .bumpDb = 0, .bumpQ = 1, .postHighHz = 10000, .postHighDb = 0, .trimDb = 0.123784 }, // 30 ips
        embertape::Model { .a = 1, .k = 0.263145, .c = 0.994581, .alpha = 0.00063721, .gain0Db = 5.94306, .gainPerDb = 1.38367, .clip = 0, .preLowHz = 678.98, .preLowDb = 1.11462, .preHighHz = 640.246, .preHighDb = -1.03777, .lossHz = 0, .dcHz = 0, .relaxMs = 5, .bumpHz = 0, .bumpDb = 0, .bumpQ = 1, .postHighHz = 10000, .postHighDb = 0, .trimDb = -0.0842768 }, // 15 ips
        embertape::Model { .a = 1, .k = 0.263145, .c = 0.994581, .alpha = 0.00063721, .gain0Db = 14.4142, .gainPerDb = 1.38367, .clip = 0, .preLowHz = 678.98, .preLowDb = 1.11462, .preHighHz = 306.064, .preHighDb = -2.4425, .lossHz = 2053.87, .dcHz = 0, .relaxMs = 5, .bumpHz = 0, .bumpDb = 0, .bumpQ = 1, .postHighHz = 10000, .postHighDb = 0, .trimDb = 1.05349 }, // 7.5 ips
        embertape::Model { .a = 1, .k = 0.263145, .c = 0.994581, .alpha = 0.00063721, .gain0Db = 9.15819, .gainPerDb = 1.38367, .clip = 2.60431, .preLowHz = 678.98, .preLowDb = 1.11462, .preHighHz = 361.372, .preHighDb = -1.95647, .lossHz = 2299, .dcHz = 0, .relaxMs = 5, .bumpHz = 0, .bumpDb = 0, .bumpQ = 1, .postHighHz = 10000, .postHighDb = 0, .trimDb = 0.757945 }, // 3.75 ips (interpolated)
        embertape::Model { .a = 1, .k = 0.263145, .c = 0.994581, .alpha = 0.00063721, .gain0Db = 3.90216, .gainPerDb = 1.38367, .clip = 2.60431, .preLowHz = 678.98, .preLowDb = 1.11462, .preHighHz = 426.675, .preHighDb = -1.47044, .lossHz = 2573.39, .dcHz = 0, .relaxMs = 5, .bumpHz = 0, .bumpDb = 0, .bumpQ = 1, .postHighHz = 10000, .postHighDb = 0, .trimDb = 0.462396 }, // 1.875 ips
    };
    return models[std::clamp (speed, 0, tapeSpeeds - 1)];
}

class Saturator final : public Effect
{
    // round 190yf: core/FxSleep.h; asleep only while not modulated (its LFOs and follower run), clean only when new
    fxsleep::Guard restGuard { fxsleep::Guard::FreshOnly {} };

public:
    explicit Saturator (const EffectParams* initial = nullptr) noexcept
    {
        if (initial != nullptr) linOn = linearPhase (*initial);
    }
    // round 190ok (D3): 2 = the tube curves with core/FastMath.h's tanh (0 / 1: std::tanh, as projects saved before)
    void setEngineRev (int rev) noexcept override { engineRev = rev; }
    int engineRev = 0;

    void prepare (double rate) noexcept override
    {
        restGuard.prepare (rate); // round 190yf
        sr = rate;
        // round 152: the linear-phase crossovers (FFT convolvers) and their dry delays, the pitch drop, allocated here
        linLatency = linearLatency (rate);
        const auto size = dyn::prism::linearFftSize (rate);
        if (size != linSize)
        {
            linSize = size;
            for (auto& c : linConv)
                c.init (size);
            linTable.assign ((std::size_t) (size / 2 + 1), 0.0f);
        }
        linDry.allocate (linLatency);
        linTop.allocate (linLatency);
        linDesigned = false;
        for (auto& pd : pitch)
            pd.prepare (rate);
        dry.setLength (Oversampler::latency());
        dc.set (sr, 8.0);
        classic.prepare (sr); // round 136: the Classic voicing (allocates here, never in process)
        classicOn = false;
        for (auto& d : bandDry)
            d.setLength (Oversampler::latency());
        for (auto& d : rawDelay) // round 190kw
            d.setLength (Oversampler::latency());
        for (auto& d : bandDc)
            d.set (sr, 8.0);
        // round 190lg: the law's DC blocker at the reference's ~1.5 Hz (its DC after a loud asymmetric tube passage decays
        // with τ ≈ 0.11 s on the refcap030 level sweeps; Ember's own 8 Hz one cut the law's lows by 0.3 dB at 31 Hz)
        satDc.set (sr, 1.5);
        for (auto& d : satBandDc)
            d.set (sr, 1.5);
        splitBands = 0; // redesign the crossovers at the new rate
        lastVoice = -1;
        tapeNow = -1; // round 190fj: the tape filters at the new rate
        reset();
    }

    void reset() noexcept override
    {
        restGuard.reset(); // round 190yf
        classic.reset();
        tapeWasOn = false;
        for (int c = 0; c < 2; ++c) // round 190fj
        {
            tapeCore[(std::size_t) c].reset();
            tapePreLo[(std::size_t) c].reset();
            tapePreHi[(std::size_t) c].reset();
            tapeDeLo[(std::size_t) c].reset();
            tapeDeHi[(std::size_t) c].reset();
            tapeLoss[(std::size_t) c].reset();
            tapeDc[(std::size_t) c].reset();
            tapePost[(std::size_t) c].reset();
            tapeBump[(std::size_t) c].reset();
        }
        for (auto& o : os)
            o.reset();
        dry.reset();
        lowcut.reset();
        emphasis.reset();
        deemphasis.reset();
        tiltLo.reset();
        tiltHi.reset();
        highcut.reset();
        highcut2.reset();
        highcut1.reset();
        voicePre.reset();
        voicePost.reset();
        dc.reset();
        for (auto& b : bandOs)
            for (auto& o : b)
                o.reset();
        for (auto& d : bandDry)
            d.reset();
        for (auto& d : rawDelay)
            d.reset();
        for (auto& d : bandDc)
            d.reset();
        satDc.reset();
        for (auto& d : satBandDc)
            d.reset();
        for (auto& x : split) x.reset();
        for (auto& row : ap)
            for (auto& x : row) x.reset();
        for (auto& x : extras)
            x.reset();
        for (auto& x : chars)
            x.reset();
        // round 152
        for (auto& c : linConv)
            if (c.n > 0) c.clear();
        linDry.reset();
        linTop.reset();
        for (auto& pd : pitch)
            pd.reset();
        lfoPhase = { 0.0, 0.0 };
        envPower = 0.0;
    }

    int latencySamples() const noexcept override { return Oversampler::latency() + (linOn ? linLatency : 0); }
    float controlOutput (int k) const noexcept override { return meters.read (k); }

    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        linOn = linearPhase (p); // round 152 (its latency follows)
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0); // round 190yf: asleep in silence, bit for bit
        if (! modulated (p))
        {
            if (restPass.skip())
                return;
            processBlock (l, r, n, p);
            return;
        }
        // round 152: the modulation, at a control rate of 32 samples — the sources at the start of each block, the
        // targets moved from the slot's own values
        constexpr int step = 32;
        for (int off = 0; off < n; off += step)
        {
            const int m = std::min (step, n - off);
            modulate (l + off, r + off, m, p);
            processBlock (l + off, r + off, m, pm);
        }
    }

private:
    void modulate (const float* l, const float* r, int n, const EffectParams& p) noexcept
    {
        // the follower: a mean-square one-pole (attack while rising, release / 10 while falling) [EXEC fit: the
        // trial's default 1 ms / 50 ms within 0.025 source units rms, REA_rodada152b §4]
        const auto ta = envAttackMs (p[envAttack]) * 1e-3 * sr, tr = envReleaseMs (p[envRelease]) * 1e-4 * sr;
        const auto aa = 1.0 - std::exp (-1.0 / std::max (ta, 1e-3)), ar = 1.0 - std::exp (-1.0 / std::max (tr, 1e-3));
        const auto envNow = envSource (10.0 * std::log10 (envPower + 1e-30));
        for (int i = 0; i < n; ++i)
        {
            const double v = 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
            envPower += (v > envPower ? aa : ar) * (v - envPower);
        }
        std::array<double, 2> lfo {};
        for (int k = 0; k < 2; ++k)
        {
            lfo[(std::size_t) k] = lfoValue (lfoShapeOf (p[(std::size_t) (k == 0 ? lfo1Shape : lfo2Shape)]), lfoPhase[(std::size_t) k]);
            lfoPhase[(std::size_t) k] += lfoRateHz (p[(std::size_t) (k == 0 ? lfo1Rate : lfo2Rate)]) * (double) n / sr;
            lfoPhase[(std::size_t) k] -= std::floor (lfoPhase[(std::size_t) k]);
        }
        pm = p;
        const bool lin = linearPhase (p);
        for (int k = 0; k < modSlots; ++k)
        {
            const auto src = modSourceOf (p[(std::size_t) (mod1Source + 3 * k)]);
            const auto t = modTargetOf (p[(std::size_t) (mod1Target + 3 * k)]);
            const auto prm = modTargetParam (t);
            if (src == ModSource::off || prm < 0 || (lin && t >= 22)) continue; // linear phase: crossovers not modulated
            const auto value = src == ModSource::lfo1 ? lfo[0] : (src == ModSource::lfo2 ? lfo[1] : envNow);
            pm[(std::size_t) prm] += (float) modDelta (t, modAmount (p[(std::size_t) (mod1Amount + 3 * k)]) * value);
        }
        for (int k = 0; k < modSlots; ++k)
            if (const auto prm = modTargetParam (modTargetOf (p[(std::size_t) (mod1Target + 3 * k)])); prm >= 0)
                pm[(std::size_t) prm] = std::clamp (pm[(std::size_t) prm], 0.0f, 1.0f);
    }

    void processBlock (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        // round 147: mid / side — M = (L + R) / 2 on channel 0, S = (R − L) / 2 on channel 1 (the trial's sign: a
        // left-only tone's even harmonics land on the right), decoded L = M − S, R = M + S
        const bool ms = midSide (p);
        if (ms)
            for (int i = 0; i < n; ++i)
            {
                const auto m = 0.5f * (l[i] + r[i]), sd = 0.5f * (r[i] - l[i]);
                l[i] = m;
                r[i] = sd;
            }
        // round 150 (measured): the global input pan before everything and the output pan after the dry / wet mix,
        // the far channel × (1 − |pan|), on left / right or (in mid / side) on mid / side like the band pan
        const auto [inA, inB] = panScales (panOf (p[inputPan]));
        if (inA != 1.0f || inB != 1.0f)
            for (int i = 0; i < n; ++i) { l[i] *= inA; r[i] *= inB; }
        for (int off = 0; off < n; off += maxBlock)
            chunk (l + off, r + off, std::min (maxBlock, n - off), p);
        const auto [outA, outB] = panScales (panOf (p[outputPan]));
        if (outA != 1.0f || outB != 1.0f)
            for (int i = 0; i < n; ++i) { l[i] *= outA; r[i] *= outB; }
        if (ms)
            for (int i = 0; i < n; ++i)
            {
                const auto m = l[i], sd = r[i];
                l[i] = m - sd;
                r[i] = m + sd;
            }
    }

    void chunk (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        // round 152: linear phase — the single band and the Classic voicing are delayed like the FIR bands
        if (linearPhase (p) && (on (p[voicing]) || activeBands (p) <= 1))
            for (int i = 0; i < n; ++i)
                linDry.process (l[i], r[i]);
        if (on (p[voicing])) // round 136: the Classic voicing (core/EmberClassic.h) replaces the whole engine
        {
            chunkClassic (l, r, n, p);
            return;
        }
        classicOn = false;
        if (const auto inDb = inputDb (p[inputGain]); std::abs (inDb) > 1e-9) // round 128: the input gain
        {
            const auto g = (float) dbToGain (inDb);
            for (int i = 0; i < n; ++i) { l[i] *= g; r[i] *= g; }
        }
        if (activeBands (p) > 1)
        {
            chunkBands (l, r, n, p);
            return;
        }
        const auto inPeak = Meters::peak (l, r, n);
        const auto factor = oversampling (p[quality]);
        for (auto& o : os)
            o.setFactor (factor);
        // round 135: a voicing replaces the Style menu's curve and adds its own EQ; PUNISH adds 20 dB before the drive
        // round 150: band 1's character (when set) replaces the Style menu and the voicing
        auto& chr = chars[0];
        chr.sat = saturnLaw (p); // round 190kw
        chr.configure (characterIndex (p[characterParam (0)]), sr);
        chr.law = measuredEffects (p); // round 152
        const auto vk = chr.k > 0 ? 0 : voiceIndex (p[voice]);
        const auto s = vk > 0 ? voiceStyle (vk) : styleOf (p[style]);
        const auto drv = (float) dbToGain (driveDb (p[drive]) + (on (p[punish]) ? punishDb : 0.0));
        // round 147: the drive pan — the far channel's drive × (1 − |pan|) (in dB, the trial's 0 … 100 % scale)
        const auto [dsA, dsB] = panScales (panOf (p[bandDrivePanParam (0)]));
        const bool drivePanned = dsA != 1.0f || dsB != 1.0f;
        const auto drvA = drivePanned ? (float) dbToGain (driveDb (p[drive]) * dsA + (on (p[punish]) ? punishDb : 0.0)) : drv;
        const auto drvB = drivePanned ? (float) dbToGain (driveDb (p[drive]) * dsB + (on (p[punish]) ? punishDb : 0.0)) : drv;
        const auto [panA, panB] = panScales (panOf (p[bandPanParam (0)]));
        const bool tape = s == Style::tape && vk == 0 && chr.k == 0;
        // round 190fj: the measured tape core (core/EmberTape.h) in place of the Classic tape curve
        const bool mtape = tape && measuredTape (p);
        if (mtape)
            configureTape (tapeSpeedIndex (p[tapeSpeed]), factor);
        // switched in on a running signal (another style or the Classic law before): its filters and loop start at the
        // signal's state, not at rest (no step at the switch)
        bool tapeFresh = mtape && ! tapeWasOn;
        tapeWasOn = mtape;
        const auto [lc, hc] = configureCuts (p);
        configureVoice (vk);
        // tape: pre-emphasis before the drive and the inverse after it, so the highs saturate first (DAFX 4.3)
        emphasis.shelf (sr, 3000.0, 6.0, true, 0.7);
        deemphasis.shelf (sr, 3000.0, -6.0, true, 0.7);
        const auto tilt = toneTilt (p[tone]);
        tiltLo.shelf (sr, 1000.0, -6.0 * tilt, false, 0.5);
        tiltHi.shelf (sr, 1000.0, 6.0 * tilt, true, 0.5);
        const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
        const auto out = (float) dbToGain (lin (p[output], -18.0, 18.0));
        if (on (p[autoGain]) && (drv != lastDrive || s != lastStyle))
        {
            makeup = autoMakeup (s, drv);
            lastDrive = drv;
            lastStyle = s;
        }
        const auto comp = on (p[autoGain]) ? makeup : 1.0f;
        const auto compA = drivePanned && on (p[autoGain]) ? autoMakeup (s, drvA) : comp;
        auto compB = drivePanned && on (p[autoGain]) ? autoMakeup (s, drvB) : comp;
        auto drvA2 = drvA, drvB2 = drvB, compA2 = compA;
        // round 190fj: the measured tape's record level (its law on Ember's drive, + PUNISH, the drive pan) and the
        // make-up that holds the small-signal gain at 0 dB with Auto gain on (the reference's compensated drive), at
        // the drive's own gain without it (as every other style)
        // (the oversampler still gets the signal at the drive gain every style gets, so a style switch on a running
        // signal finds its history at the same scale; the record level's difference is applied inside)
        double tapeMkA = 1.0, tapeMkB = 1.0, tapeFieldA = 1.0, tapeFieldB = 1.0;
        if (mtape)
        {
            const auto& md = tapeModel (tapeNow);
            const auto extra = on (p[punish]) ? punishDb : 0.0;
            auto rec = [&md, extra] (double driveDbNow) { return dbToGain (md.gain0Db + md.gainPerDb * (driveDbNow + extra - tapeDriveCentreDb)); };
            const auto ga = rec (driveDb (p[drive]) * dsA), gb = rec (driveDb (p[drive]) * dsB);
            tapeFieldA = ga / (double) drvA2;
            tapeFieldB = gb / (double) drvB2;
            const bool autoOn = on (p[autoGain]);
            const auto trim = dbToGain (md.trimDb);
            tapeMkA = trim / (tapeSsg * ga) * (autoOn ? 1.0 : (double) drvA2);
            tapeMkB = trim / (tapeSsg * gb) * (autoOn ? 1.0 : (double) drvB2);
        }
        if (chr.k > 0)
        {
            const auto extra = on (p[punish]) ? punishDb : 0.0;
            const auto ga = chr.gains (driveDb (p[drive]) * dsA, extra), gb = chr.gains (driveDb (p[drive]) * dsB, extra);
            drvA2 = ga.first;
            compA2 = ga.second;
            drvB2 = gb.first;
            compB = gb.second;
        }

        for (int i = 0; i < n; ++i)
        {
            float a = l[i], b = r[i];
            if (lc > 0.0)
            {
                a = lowcut.process (a, 0);
                b = lowcut.process (b, 1);
            }
            if (vk > 0)
            {
                a = voicePre.process (a, 0);
                b = voicePre.process (b, 1);
            }
            if (chr.sat) chr.pre (a, b); // round 190kw: the style's EQ before its curve
            if (mtape)
            {
                if (tapeFresh && i == 0)
                {
                    tapePreHi[0].prime (tapePreLo[0].prime (a));
                    tapePreHi[1].prime (tapePreLo[1].prime (b));
                }
                a = (float) tapePreHi[0].process (tapePreLo[0].process (a));
                b = (float) tapePreHi[1].process (tapePreLo[1].process (b));
            }
            else if (tape)
            {
                a = emphasis.process (a, 0);
                b = emphasis.process (b, 1);
            }
            wl[(std::size_t) i] = a * drvA2;
            wr[(std::size_t) i] = b * drvB2;
        }

        // round 128: band 1's power, mute, feedback, dynamics and tone (single-band mode)
        auto& ex = extras[0];
        ex.configure (p, 0, sr, factor, chr.sat ? 1 + saturnStyles[chr.satStyle].amp : 0);
        const bool powered = on (p[bandExtra (0, 0)]);
        const bool muted = bandState (p[bandExtra (0, 1)]) == BandState::mute;
        const auto liveK = chr.k == 0 && vk == 0 && ! mtape && ! chr.sat ? liveCurveIndex (p[liveCurve]) : 0;
        if (liveK > 0)
        {
            // round 190y3: one of Live's Saturator curves (the hidden liveCurve; the Live translator's)
            auto curve = [liveK] (float x) noexcept { return liveCurveShape (liveK, x); };
            os[0].process (wl.data(), n, curve);
            os[1].process (wr.data(), n, curve);
        }
        else if (chr.sat && saturnRaw (p)) // round 190kw: the reference's High Quality off — the curve at the base rate
            shapeRaw (ex, chr, rawDelay[0], wl.data(), wr.data(), n);
        else if (chr.k > 0)
        {
            if (ex.fbGain > 0.0)
            {
                auto left = [&ex, &chr] (float x) noexcept { return ex.feedbackShape ([&chr] (float u) noexcept { return chr.curve (u); }, x, 0); };
                auto right = [&ex, &chr] (float x) noexcept { return ex.feedbackShape ([&chr] (float u) noexcept { return chr.curve (u); }, x, 1); };
                os[0].process (wl.data(), n, left);
                os[1].process (wr.data(), n, right);
            }
            else
            {
                auto curve = [&chr] (float x) noexcept { return chr.curve (x); };
                os[0].process (wl.data(), n, curve);
                os[1].process (wr.data(), n, curve);
            }
        }
        else if (mtape)
        {
            const double clip = tapeModel (tapeNow).clip;
            bool freshL = tapeFresh, freshR = tapeFresh;
            auto core = [clip] (embertape::Hysteresis& hy, double field, double mk, float x, bool& fresh) noexcept
            {
                double h = x * field;
                if (clip > 0.0) h = clip * embertape::tanhFast (h / clip);
                if (fresh)
                {
                    hy.prime (h);
                    fresh = false;
                }
                return (float) (hy.process (h) * mk);
            };
            auto left = [this, &core, &freshL, tapeFieldA, tapeMkA] (float x) noexcept { return core (tapeCore[0], tapeFieldA, tapeMkA, x, freshL); };
            auto right = [this, &core, &freshR, tapeFieldB, tapeMkB] (float x) noexcept { return core (tapeCore[1], tapeFieldB, tapeMkB, x, freshR); };
            os[0].process (wl.data(), n, left);
            os[1].process (wr.data(), n, right);
        }
        else if (ex.fbGain > 0.0)
        {
            auto left = [&ex, s] (float x) noexcept { return ex.shapeWithFeedback (s, x, 0); };
            auto right = [&ex, s] (float x) noexcept { return ex.shapeWithFeedback (s, x, 1); };
            os[0].process (wl.data(), n, left);
            os[1].process (wr.data(), n, right);
        }
        else if (engineRev >= 2 && (s == Style::tube || s == Style::tubeBiased))
        {
            // round 190ok (D3, the plugin quality gate: perf190ok/d3): the tube curves with FastMath's tanh, one lambda
            // per style so the oversampled block's curve loop vectorises
            if (s == Style::tube)
            {
                auto curve = [] (float x) noexcept { return tubeFast (x); };
                os[0].process (wl.data(), n, curve);
                os[1].process (wr.data(), n, curve);
            }
            else
            {
                auto curve = [] (float x) noexcept { return tubeBiasedFast (x); };
                os[0].process (wl.data(), n, curve);
                os[1].process (wr.data(), n, curve);
            }
        }
        else
        {
            auto curve = [s] (float x) noexcept { return shape (s, x); };
            os[0].process (wl.data(), n, curve);
            os[1].process (wr.data(), n, curve);
        }
        const bool post = ex.toneOn || ex.dyn != 0.0;
        const bool collapse = chr.k == collapseCharacter && measuredEffects (p); // round 152
        const auto cRatio = collapse ? collapseRatio (referenceDrive (driveDb (p[drive]))) : 1.0;
        // round 152 (with the measured law): the single band applies band 1's mix and level like the reference (before,
        // they only acted in the multiband mode)
        const bool bandLaw = measuredEffects (p);
        const bool satClip = chr.sat && powered && saturnClipStyle (chr.satStyle); // round 190lg
        const auto bandMix = std::clamp (p[band1Mix], 0.0f, 1.0f);
        const auto bandGain = (float) dbToGain (bandLevelDb (p[band1Level]));

        for (int i = 0; i < n; ++i)
        {
            float a, b;
            if (mtape) // round 190fj: the playback EQ (the record EQ's inverse), the playback loss and the output shelf
            {
                if (tapeFresh && i == 0)
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto k = (std::size_t) c;
                        const double w = c == 0 ? wl[0] : wr[0];
                        tapePost[k].prime (tapeBump[k].prime (tapeLoss[k].prime (tapeDeHi[k].prime (tapeDeLo[k].prime (tapeDc[k].prime (w))))));
                    }
                a = (float) tapePost[0].process (tapeBump[0].process (tapeLoss[0].process (tapeDeHi[0].process (tapeDeLo[0].process (tapeDc[0].process (wl[(std::size_t) i]))))));
                b = (float) tapePost[1].process (tapeBump[1].process (tapeLoss[1].process (tapeDeHi[1].process (tapeDeLo[1].process (tapeDc[1].process (wr[(std::size_t) i]))))));
            }
            else
            {
                auto& dcs = chr.sat ? satDc : dc; // round 190lg
                a = dcs.process (wl[(std::size_t) i], 0) * compA2;
                b = dcs.process (wr[(std::size_t) i], 1) * compB;
            }
            if (chr.k > 0) chr.post (a, b);
            if (collapse) pitch[0].run (a, b, cRatio); // round 152
            if (tape && ! mtape)
            {
                a = deemphasis.process (a, 0);
                b = deemphasis.process (b, 1);
            }
            if (post) ex.post (a, b, l[i], r[i]);
            if (vk > 0)
            {
                a = voicePost.process (a, 0);
                b = voicePost.process (b, 1);
            }
            a = tiltHi.process (tiltLo.process (a, 0), 0);
            b = tiltHi.process (tiltLo.process (b, 1), 1);
            if (hc > 0.0)
            {
                a = applyHighCut (a, 0);
                b = applyHighCut (b, 1);
            }
            float da = l[i], db = r[i];
            dry.process (da, db);
            if (bandLaw) // round 152: band 1's own mix and level, as the reference's single band
            {
                a = (da + (a - da) * bandMix) * bandGain;
                b = (db + (b - db) * bandMix) * bandGain;
            }
            if (! powered) { a = da; b = db; }  // switched off: the band passes clean
            if (muted) { a = 0.0f; b = 0.0f; }
            a *= panA; // round 147: the band's pan
            b *= panB;
            if (satClip) // round 190lg: the reference's channel soft clipper
            {
                a = saturnClip (a);
                b = saturnClip (b);
            }
            l[i] = (da + (a - da) * mx) * out;
            r[i] = (db + (b - db) * mx) * out;
        }
        meters.set (0.0f, 0.0f, inPeak, Meters::peak (l, r, n));
    }

    // Multiband mode (REA_rodada108): Linkwitz-Riley bands (the lower ones through the higher splits' all-passes, so
    // the bands sum flat), each with its own style, drive, mix and level, oversampled separately; the cuts, tone,
    // global mix and output as in the single-band mode.
    void chunkBands (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        const auto inPeak = Meters::peak (l, r, n);
        const int nb = activeBands (p);
        const auto factor = oversampling (p[quality]);
        // round 150: up to five crossovers (each at least 5 % above the one below)
        std::array<double, maxBands - 1> f {};
        for (int k = 0; k < maxBands - 1; ++k)
        {
            f[(std::size_t) k] = crossoverHz (p[(std::size_t) crossoverParam (k)]);
            if (k > 0) f[(std::size_t) k] = std::max (f[(std::size_t) k], f[(std::size_t) k - 1] * 1.05);
        }
        // round 152: each crossover its own slope (or the global one)
        std::array<int, maxBands - 1> slope {};
        for (int k = 0; k < maxBands - 1; ++k)
            slope[(std::size_t) k] = crossoverSlopeDbOct (p, k);
        const bool linear = linearPhase (p);
        if (linear && (f != linHz || slope != linSlopes || nb != linBands || ! linDesigned))
            designLinear (f, slope, nb);
        if (f != splitHz || slope != splitSlope || nb != splitBands)
        {
            for (int k = 0; k < maxBands - 1; ++k)
            {
                split[(std::size_t) k].design (sr, f[(std::size_t) k], slope[(std::size_t) k]);
                for (int j = 0; j < k; ++j) // the bands below split k pass its all-pass copy, so the sum stays flat
                    ap[(std::size_t) k][(std::size_t) j].design (sr, f[(std::size_t) k], slope[(std::size_t) k]);
            }
            if (nb != splitBands)
            {
                for (auto& x : split) x.reset();
                for (auto& row : ap)
                    for (auto& x : row) x.reset();
                for (auto& d : bandDry)
                    d.reset();
            }
            splitHz = f;
            splitSlope = slope;
            splitBands = nb;
        }
        const auto [lc, hc] = configureCuts (p);
        const auto tilt = toneTilt (p[tone]);
        tiltLo.shelf (sr, 1000.0, -6.0 * tilt, false, 0.5);
        tiltHi.shelf (sr, 1000.0, 6.0 * tilt, true, 0.5);
        const auto mx = std::clamp (p[mix], 0.0f, 1.0f);
        const auto out = (float) dbToGain (lin (p[output], -18.0, 18.0));
        const bool autoOn = on (p[autoGain]);
        const auto punishGain = (float) (on (p[punish]) ? dbToGain (punishDb) : 1.0); // round 135

        std::array<Style, maxBands> st {};
        std::array<float, maxBands> drv {}, bmix {}, lvl {}, comp {};
        std::array<float, maxBands> drvB {}, compB {}, panA {}, panB {}; // round 147: channel 1's drive, the band pan
        bool anySolo = false;
        for (int b = 0; b < nb; ++b) anySolo = anySolo || bandState (p[(std::size_t) bandExtra (b, 1)]) == BandState::solo;
        for (int b = 0; b < nb; ++b)
        {
            st[(std::size_t) b] = styleOf (p[(std::size_t) bandParam (b, 0)]);
            drv[(std::size_t) b] = (float) dbToGain (driveDb (p[(std::size_t) bandParam (b, 1)])) * punishGain;
            bmix[(std::size_t) b] = std::clamp (p[(std::size_t) bandParam (b, 2)], 0.0f, 1.0f);
            lvl[(std::size_t) b] = (float) dbToGain (bandLevelDb (p[(std::size_t) bandParam (b, 3)]));
            comp[(std::size_t) b] = autoOn ? autoMakeup (st[(std::size_t) b], drv[(std::size_t) b]) : 1.0f;
            // round 147: drive pan (channel 0's drive stays in drv) and band pan
            const auto [dsA, dsB] = panScales (panOf (p[(std::size_t) bandDrivePanParam (b)]));
            const auto dDb = driveDb (p[(std::size_t) bandParam (b, 1)]);
            drvB[(std::size_t) b] = drv[(std::size_t) b];
            compB[(std::size_t) b] = comp[(std::size_t) b];
            if (dsA != 1.0f || dsB != 1.0f)
            {
                drv[(std::size_t) b] = (float) dbToGain (dDb * dsA) * punishGain;
                drvB[(std::size_t) b] = (float) dbToGain (dDb * dsB) * punishGain;
                comp[(std::size_t) b] = autoOn ? autoMakeup (st[(std::size_t) b], drv[(std::size_t) b]) : 1.0f;
                compB[(std::size_t) b] = autoOn ? autoMakeup (st[(std::size_t) b], drvB[(std::size_t) b]) : 1.0f;
            }
            // round 150: a character replaces the style's curve, its drive law and the level (no auto gain on top)
            chars[(std::size_t) b].sat = saturnLaw (p); // round 190kw
            chars[(std::size_t) b].configure (characterIndex (p[(std::size_t) characterParam (b)]), sr);
            chars[(std::size_t) b].law = measuredEffects (p); // round 152
            if (chars[(std::size_t) b].k > 0)
            {
                const auto extra = on (p[punish]) ? punishDb : 0.0;
                const auto ga = chars[(std::size_t) b].gains (dDb * dsA, extra), gb = chars[(std::size_t) b].gains (dDb * dsB, extra);
                drv[(std::size_t) b] = ga.first;
                comp[(std::size_t) b] = ga.second;
                drvB[(std::size_t) b] = gb.first;
                compB[(std::size_t) b] = gb.second;
            }
            const auto [pa, pb] = panScales (panOf (p[(std::size_t) bandPanParam (b)]));
            panA[(std::size_t) b] = pa;
            panB[(std::size_t) b] = pb;
            bandOs[(std::size_t) b][0].setFactor (factor);
            bandOs[(std::size_t) b][1].setFactor (factor);
        }

        for (int i = 0; i < n && linear; ++i)
        {
            // round 152: linear phase — band k < top = the zero-phase FIR of its share, the top band = the delayed
            // input minus the others (so the bands sum to the delayed input exactly); the dry input is delayed alike
            float a = l[i], b = r[i];
            if (lc > 0.0)
            {
                a = lowcut.process (a, 0);
                b = lowcut.process (b, 1);
            }
            float ta = a, tb = b;
            linTop.process (ta, tb);
            for (int k = 0; k < nb - 1; ++k)
            {
                float ca = a, cb = b;
                linConv[(std::size_t) k].step (ca, cb);
                band (k, 0, i) = ca;
                band (k, 1, i) = cb;
                ta -= ca;
                tb -= cb;
            }
            band (nb - 1, 0, i) = ta;
            band (nb - 1, 1, i) = tb;
            linDry.process (l[i], r[i]);
        }
        for (int i = 0; i < n && ! linear; ++i)
        {
            float x[2] { l[i], r[i] };
            for (int c = 0; c < 2; ++c)
            {
                auto v = x[c];
                if (lc > 0.0)
                    v = lowcut.process (v, c);
                // the bands from the bottom up: split k cuts the rest in two, the bands already cut pass its all-pass
                // (the same filters in the same order as the four-band version before round 150)
                auto rest = v;
                for (int k = 0; k < nb - 1; ++k)
                {
                    float lo, hi;
                    split[(std::size_t) k].run (rest, c, lo, hi);
                    for (int j = 0; j < k; ++j)
                        band (j, c, i) = ap[(std::size_t) k][(std::size_t) j].allpass (band (j, c, i), c);
                    band (k, c, i) = lo;
                    rest = hi;
                }
                band (nb - 1, c, i) = rest;
            }
        }

        // each band: keep its dry copy (delayed like the oversampled path), drive and shape it
        for (int b = 0; b < nb; ++b)
        {
            auto* bl = bandBuf[(std::size_t) b][0].data();
            auto* br = bandBuf[(std::size_t) b][1].data();
            auto& chr = chars[(std::size_t) b];
            for (int i = 0; i < n; ++i)
            {
                float da = bl[i], db = br[i];
                bandDry[(std::size_t) b].process (da, db);
                dryBand[0][(std::size_t) i] = da;
                dryBand[1][(std::size_t) i] = db;
                if (chr.sat) chr.pre (bl[i], br[i]); // round 190kw: the style's EQ before its curve
                bl[i] *= drv[(std::size_t) b];
                br[i] *= drvB[(std::size_t) b];
            }
            const auto s = st[(std::size_t) b];
            // round 128: the band's feedback, dynamics, tone, power and solo / mute
            auto& ex = extras[(std::size_t) b];
            ex.configure (p, b, sr, factor, chr.sat ? 1 + saturnStyles[chr.satStyle].amp : 0);
            const bool collapse = chr.k == collapseCharacter && measuredEffects (p);
            const auto ratio = collapse ? collapseRatio (referenceDrive (driveDb (p[(std::size_t) bandParam (b, 1)]))) : 1.0;
            if (chr.sat && saturnRaw (p)) // round 190kw: the reference's High Quality off — the curve at the base rate
                shapeRaw (ex, chr, rawDelay[(std::size_t) b], bl, br, n);
            else if (chr.k > 0)
            {
                if (ex.fbGain > 0.0)
                {
                    auto left = [&ex, &chr] (float v) noexcept { return ex.feedbackShape ([&chr] (float u) noexcept { return chr.curve (u); }, v, 0); };
                    auto right = [&ex, &chr] (float v) noexcept { return ex.feedbackShape ([&chr] (float u) noexcept { return chr.curve (u); }, v, 1); };
                    bandOs[(std::size_t) b][0].process (bl, n, left);
                    bandOs[(std::size_t) b][1].process (br, n, right);
                }
                else
                {
                    auto curve = [&chr] (float v) noexcept { return chr.curve (v); };
                    bandOs[(std::size_t) b][0].process (bl, n, curve);
                    bandOs[(std::size_t) b][1].process (br, n, curve);
                }
            }
            else if (ex.fbGain > 0.0)
            {
                auto left = [&ex, s] (float v) noexcept { return ex.shapeWithFeedback (s, v, 0); };
                auto right = [&ex, s] (float v) noexcept { return ex.shapeWithFeedback (s, v, 1); };
                bandOs[(std::size_t) b][0].process (bl, n, left);
                bandOs[(std::size_t) b][1].process (br, n, right);
            }
            else
            {
                auto curve = [s] (float v) noexcept { return shape (s, v); };
                bandOs[(std::size_t) b][0].process (bl, n, curve);
                bandOs[(std::size_t) b][1].process (br, n, curve);
            }
            const auto m = bmix[(std::size_t) b], g = lvl[(std::size_t) b], k = comp[(std::size_t) b], kB = compB[(std::size_t) b];
            const auto gA = g * panA[(std::size_t) b], gB = g * panB[(std::size_t) b];
            const bool post = ex.toneOn || ex.dyn != 0.0;
            const bool powered = on (p[(std::size_t) bandExtra (b, 0)]);
            const auto state = bandState (p[(std::size_t) bandExtra (b, 1)]);
            const bool silent = state == BandState::mute || (anySolo && state != BandState::solo);
            for (int i = 0; i < n; ++i)
            {
                auto& dcb = chr.sat ? satBandDc[(std::size_t) b] : bandDc[(std::size_t) b]; // round 190lg
                auto wa = dcb.process (bl[i], 0) * k, wb = dcb.process (br[i], 1) * kB;
                if (chr.k > 0) chr.post (wa, wb);
                if (collapse) pitch[(std::size_t) b].run (wa, wb, ratio); // round 152
                if (post) ex.post (wa, wb, dryBand[0][(std::size_t) i], dryBand[1][(std::size_t) i]);
                auto ya = (dryBand[0][(std::size_t) i] + (wa - dryBand[0][(std::size_t) i]) * m) * gA;
                auto yb = (dryBand[1][(std::size_t) i] + (wb - dryBand[1][(std::size_t) i]) * m) * gB;
                if (! powered) { ya = dryBand[0][(std::size_t) i]; yb = dryBand[1][(std::size_t) i]; }
                if (silent) { ya = 0.0f; yb = 0.0f; }
                if (b == 0)
                {
                    wl[(std::size_t) i] = ya;
                    wr[(std::size_t) i] = yb;
                }
                else
                {
                    wl[(std::size_t) i] += ya;
                    wr[(std::size_t) i] += yb;
                }
            }
        }

        const bool satClip = chars[0].sat && on (p[bandExtra (0, 0)]) && saturnClipStyle (chars[0].satStyle); // round 190lg
        for (int i = 0; i < n; ++i)
        {
            auto a = tiltHi.process (tiltLo.process (wl[(std::size_t) i], 0), 0);
            auto b = tiltHi.process (tiltLo.process (wr[(std::size_t) i], 1), 1);
            if (hc > 0.0)
            {
                a = applyHighCut (a, 0);
                b = applyHighCut (b, 1);
            }
            float da = l[i], db = r[i];
            dry.process (da, db);
            if (satClip) // round 190lg: the reference's channel soft clipper on the bands' sum (band 1's style decides)
            {
                a = saturnClip (a);
                b = saturnClip (b);
            }
            l[i] = (da + (a - da) * mx) * out;
            r[i] = (db + (b - db) * mx) * out;
        }
        meters.set (0.0f, 0.0f, inPeak, Meters::peak (l, r, n));
    }

    float& band (int b, int c, int i) noexcept { return bandBuf[(std::size_t) b][(std::size_t) c][(std::size_t) i]; }

    // round 135: the low / high cut of either range. Old range: 12 dB/oct both; THUMP gives the low cut a resonance,
    // STEEP makes the high cut 30 dB/oct (5th-order Butterworth), the wide range's gentle high cut is 6 dB/oct
    // [EXEC trial: gentle ≈ 6 dB/oct, steep ≈ 30 dB/oct, low cut 12 dB/oct, Thump +3.5 dB at the cutoff]
    std::pair<double, double> configureCuts (const EffectParams& p) noexcept
    {
        const bool wide = on (p[wideCuts]);
        const auto lc = wide ? lowCutWideHz (p[lowCutWide]) : lowCutHz (p[lowCut]);
        const auto hc = wide ? highCutWideHz (p[highCutWide]) : highCutHz (p[highCut]);
        if (lc > 0.0)
            lowcut.filter (sr, 1, lc, on (p[thump]) ? thumpQ : 0.70710678);
        hcMode = on (p[steep]) ? 2 : (wide ? 1 : 0);
        if (hc > 0.0)
        {
            const auto f = std::min (hc, sr * 0.45);
            if (hcMode == 2)
            {
                highcut.filter (sr, 0, f, 1.0 / (2.0 * std::cos (3.14159265358979323846 / 5.0)));        // Q 0.618
                highcut2.filter (sr, 0, f, 1.0 / (2.0 * std::cos (2.0 * 3.14159265358979323846 / 5.0))); // Q 1.618
            }
            else if (hcMode == 0)
                highcut.filter (sr, 0, f, 0.70710678);
            const auto k = std::tan (3.14159265358979323846 * f / sr); // first-order section (bilinear)
            highcut1.set (k, k, 0.0, 1.0 + k, k - 1.0, 0.0);
        }
        return { lc, hc };
    }

    float applyHighCut (float x, int c) noexcept
    {
        if (hcMode == 1) return highcut1.process (x, c);
        x = highcut.process (x, c);
        if (hcMode == 2) x = highcut1.process (highcut2.process (x, c), c);
        return x;
    }

    // a voicing's EQ before and after its curve (small, broad shelves: the five references differ mostly there)
    void configureVoice (int k) noexcept
    {
        if (k <= 0 || k == lastVoice) return;
        lastVoice = k;
        switch (k)
        {
            case 1: voicePre.shelf (sr, 8000.0, 1.0, true, 0.7); voicePost.shelf (sr, 60.0, 0.0, false, 0.7); break;  // tape pre: open top
            case 2: voicePre.shelf (sr, 7000.0, 2.5, true, 0.7); voicePost.shelf (sr, 50.0, 1.0, false, 0.7); break;  // console: airy, firm bass
            case 3: voicePre.shelf (sr, 6000.0, -2.5, true, 0.7); voicePost.shelf (sr, 80.0, 0.0, false, 0.7); break; // grit: darker top
            case 4: voicePre.shelf (sr, 60.0, -3.0, false, 0.7); voicePost.shelf (sr, 10000.0, 0.5, true, 0.7); break; // triode: thinner bass
            default: voicePre.peaking (sr, 100.0, 0.8, 2.5); voicePost.shelf (sr, 1000.0, 0.0, true, 0.7); break;     // pentode: bass bump
        }
    }

    // round 190kw: a law band's curve at the base rate (the reference's High Quality off), delayed like the oversampled
    // path so the dry / wet alignment and the latency stay the same
    void shapeRaw (BandExtras& ex, const CharacterStage& chr, Delay2<256>& d, float* a, float* b, int n) noexcept
    {
        if (ex.fbGain > 0.0)
            for (int i = 0; i < n; ++i)
            {
                a[i] = ex.feedbackShape ([&chr] (float u) noexcept { return chr.curve (u); }, a[i], 0);
                b[i] = ex.feedbackShape ([&chr] (float u) noexcept { return chr.curve (u); }, b[i], 1);
                d.process (a[i], b[i]);
            }
        else
            for (int i = 0; i < n; ++i)
            {
                a[i] = chr.curve (a[i]);
                b[i] = chr.curve (b[i]);
                d.process (a[i], b[i]);
            }
    }

    static constexpr int maxBlock = 2048;
    // level compensation: the RMS gain of the curve on a −12 dBFS sine at this drive, inverted
    static float autoMakeup (Style s, float drv) noexcept
    {
        double in = 0.0, out = 0.0, mean = 0.0;
        constexpr int points = 64;
        std::array<double, points> ys {};
        for (int k = 0; k < points; ++k)
        {
            const auto x = 0.25 * std::sin (2.0 * pi * (k + 0.5) / points);
            ys[(std::size_t) k] = shape (s, (float) (x * drv));
            mean += ys[(std::size_t) k];
            in += x * x;
        }
        mean /= points;
        for (auto y : ys)
            out += (y - mean) * (y - mean);
        return out > 1e-12 ? (float) std::sqrt (in / out) : 1.0f;
    }

    double sr = 44100.0;
    std::array<Oversampler, 2> os;
    Delay2<256> dry;
    Biquad lowcut, emphasis, deemphasis, tiltLo, tiltHi, highcut;
    Biquad highcut2, highcut1, voicePre, voicePost; // round 135
    int hcMode = 0, lastVoice = -1;
    OnePoleHp dc;
    std::array<float, maxBlock> wl {}, wr {};
    float makeup = 1.0f, lastDrive = -1.0f;
    Style lastStyle = Style::tube;
    // round 136: the Classic voicing
    emberclassic::Engine classic;
    emberclassic::Settings classicSet;
    bool classicOn = false;
    // round 190fj: the measured tape core, per channel, and its filters for the speed in use
    std::array<embertape::Hysteresis, 2> tapeCore;
    std::array<embertape::First, 2> tapePreLo, tapePreHi, tapeDeLo, tapeDeHi, tapeLoss, tapeDc, tapePost;
    std::array<embertape::Peak, 2> tapeBump;
    int tapeNow = -1, tapeFactor = 0;
    bool tapeWasOn = false;
    double tapeSsg = 1.0;

    void configureTape (int speed, int factor) noexcept
    {
        if (speed == tapeNow && factor == tapeFactor)
            return;
        const auto& md = tapeModel (speed);
        for (int c = 0; c < 2; ++c)
        {
            const auto k = (std::size_t) c;
            tapePreLo[k].shelf (sr, md.preLowHz, md.preLowDb, false);
            tapePreHi[k].shelf (sr, md.preHighHz, md.preHighDb, true);
            tapeDeLo[k].shelf (sr, md.preLowHz, -md.preLowDb, false);
            tapeDeHi[k].shelf (sr, md.preHighHz, -md.preHighDb, true);
            if (md.lossHz > 0.0) tapeLoss[k].lowPass (sr, md.lossHz); else tapeLoss[k].flat();
            if (md.dcHz > 0.0) tapeDc[k].highPass (sr, md.dcHz); else tapeDc[k].flat();
            tapePost[k].shelf (sr, md.postHighHz, md.postHighDb, true);
            tapeBump[k].set (sr, md.bumpHz, md.bumpDb, md.bumpQ);
            tapeCore[k].set (md.a, md.k, md.c, md.alpha);
            tapeCore[k].setRelax (md.relaxMs, sr * factor);
        }
        // the loop's small-signal gain at the oversampled rate (a few hundred steps of a −60 dBFS sine)
        tapeSsg = embertape::smallSignalGain (md, dbToGain (md.gain0Db), sr * factor);
        tapeNow = speed;
        tapeFactor = factor;
    }

    void chunkClassic (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        emberclassic::Settings c;
        c.style = emberclassic::styleOf (p[classicStyle]);
        c.drive = emberclassic::driveUnits (p[classicDrive]);
        c.punish = on (p[classicPunish]);
        c.lowCutHz = emberclassic::lowCutHz (p[classicLowCut]);
        c.thump = on (p[classicThump]);
        c.toneDb = emberclassic::toneDb (p[classicTone]);
        c.highCutHz = emberclassic::highCutHz (p[classicHighCut]);
        c.steep = on (p[classicSteep]);
        c.mix = std::clamp ((double) p[classicMix], 0.0, 1.0);
        c.outputDb = emberclassic::outputDb (p[classicOutput]);
        c.measuredPunish = on (p[classicLaw]);
        c.hotCoupling = on (p[classicHot]);
        c.fastCurve = engineRev >= 10; // round 190ym (190yf's D4)
        if (! classicOn || ! (c == classicSet))
        {
            if (! classicOn)
                classic.reset();
            classic.set (c);
            classicSet = c;
            classicOn = true;
        }
        const auto inPeak = Meters::peak (l, r, n);
        classic.process (l, r, n);
        meters.set (0.0f, 0.0f, inPeak, Meters::peak (l, r, n));
    }
    // multiband mode
    std::array<LrSplit, maxBands - 1> split;
    std::array<std::array<LrSplit, maxBands - 2>, maxBands - 1> ap; // ap[k][j]: split k's all-pass for band j < k
    std::array<double, maxBands - 1> splitHz {};
    std::array<int, maxBands - 1> splitSlope {};
    int splitBands = 0;
    std::array<std::array<Oversampler, 2>, maxBands> bandOs;
    std::array<Delay2<256>, maxBands> bandDry;
    std::array<OnePoleHp, maxBands> bandDc;
    OnePoleHp satDc;                                // round 190lg: the law bands' DC blocker (1.5 Hz)
    std::array<OnePoleHp, maxBands> satBandDc;
    std::array<std::array<std::array<float, maxBlock>, 2>, maxBands> bandBuf {};
    std::array<std::array<float, maxBlock>, 2> dryBand {};
    std::array<BandExtras, maxBands> extras;
    std::array<CharacterStage, maxBands> chars; // round 150
    std::array<Delay2<256>, maxBands> rawDelay;  // round 190kw: the law's base-rate path (lawRate)
    // round 152: linear phase, the modulation, the pitch drop
    std::array<lynx::peqfl::FftConvolver, maxBands - 1> linConv;
    std::vector<float> linTable;
    LongDelay linDry, linTop;
    int linSize = 0, linLatency = 0, linBands = 0;
    std::array<double, maxBands - 1> linHz {};
    std::array<int, maxBands - 1> linSlopes {};
    bool linDesigned = false;
    std::atomic<bool> linOn { false };
    std::array<PitchDown, maxBands> pitch;
    std::array<double, 2> lfoPhase {};
    double envPower = 0.0;
    EffectParams pm {};

    // the FIR of band k < top: lo_k · Π_{j<k} (1 − lo_j), lo = 1 / (1 + (f / fc)^(slope / 6)) on the analog axis
    // [EXEC: the trial's linear-phase bands, every slope, 0.00 dB]
    void designLinear (const std::array<double, maxBands - 1>& f, const std::array<int, maxBands - 1>& slope, int nb) noexcept
    {
        linHz = f;
        linSlopes = slope;
        linBands = nb;
        linDesigned = true;
        if (linSize <= 0) return;
        const auto bins = linSize / 2 + 1;
        for (int k = 0; k < nb - 1; ++k)
        {
            for (int i = 0; i < bins; ++i)
            {
                const auto hz = (double) i * sr / (double) linSize;
                double m = linearLow (hz, f[(std::size_t) k], slope[(std::size_t) k]);
                for (int j = 0; j < k; ++j)
                    m *= 1.0 - linearLow (hz, f[(std::size_t) j], slope[(std::size_t) j]);
                linTable[(std::size_t) i] = (float) m;
            }
            linConv[(std::size_t) k].setKernel (linTable);
        }
    }
    Meters meters;
};
} // namespace
} // namespace ember

// ================================================================== registry

const EffectInfo& ridgeInfo()
{
    static const EffectInfo info { "Ridge Strip",
                                   { { "Input", 0.5f }, { "HPF", 0.0f }, { "LPF", 0.0f },
                                     { "LF gain", 0.5f }, { "LF freq.", 0.40f }, { "LF bell", 0.0f },
                                     { "LMF gain", 0.5f }, { "LMF freq.", 0.43f }, { "LMF Q", 0.43f },
                                     { "HMF gain", 0.5f }, { "HMF freq.", 0.49f }, { "HMF Q", 0.43f },
                                     { "HF gain", 0.5f }, { "HF freq.", 0.70f }, { "HF bell", 0.0f },
                                     { "EQ curve", 0.0f }, { "EQ on", 1.0f },
                                     { "Ratio", 0.0f }, { "Comp. threshold", 1.0f }, { "Comp. release", 0.29f }, { "Fast attack", 0.0f },
                                     { "Gate range", 0.0f }, { "Gate threshold", 0.25f }, { "Gate release", 0.29f }, { "Gate fast", 0.0f },
                                     { "Expander", 0.0f }, { "Dynamics on", 1.0f },
                                     { "Order", 1.0f }, { "Filters to SC", 0.0f }, { "Output", 0.5f }, { "Phase", 0.0f }, { "Comp. mix", 1.0f },
                                     { "Voicing", 0.0f }, { "Filter split", 0.0f },
                                     // round 145: the Vocal strip voicing (core/VoxStrip.h); defaults = the reference's
                                     { "Vocal strip", 0.0f }, { "Vocal input", 0.75f }, { "Vocal output", 0.75f }, { "Process order", 0.0f },
                                     { "De-esser", 0.0f }, { "De-ess freq.", 0.672591f }, { "De-ess threshold", 0.5f },
                                     { "De-ess split", 1.0f }, { "De-ess lookahead", 0.0f }, { "De-ess listen", 0.0f },
                                     { "De-ploser", 0.0f }, { "De-plos freq.", 0.709403f }, { "De-plos threshold", 0.5f },
                                     { "De-plos split", 1.0f }, { "De-plos lookahead", 0.0f }, { "De-plos listen", 0.0f },
                                     { "Vocal EQ", 0.0f }, { "Vocal HPF", 1.0f }, { "Vocal HPF freq.", 0.0f },
                                     { "Notch", 1.0f }, { "Notch freq.", 0.0f }, { "Notch gain", 0.75f },
                                     { "High band", 1.0f }, { "High freq.", 0.0f }, { "High gain", 0.5f },
                                     { "Compander", 0.0f }, { "Expander threshold", 0.0f }, { "Compander threshold", 1.0f },
                                     { "Compander ratio", 0.504899f }, { "Compander attack", 0.0f }, { "Compander release", 0.049762f },
                                     { "Make-up", 0.0f }, { "Soft knee", 0.0f }, { "Drive", 0.0f },
                                     // round 147b
                                     { "Auto make-up", 0.0f }, { "Analog", 0.0f },
                                     // round 148: the 4K voicing
                                     { "4K voicing", 0.0f }, { "EQ colour", 0.0f }, { "Mic pre", 0.0f }, { "Mic gain", 0.0f },
                                     { "Make-up offset", 0.5f },
                                     // round 165
                                     { "EQ to SC", 0.0f },
                                     // round tp172c: the Modern voicing (core/VoiceMatch.h, strip2)
                                     { "Modern voicing", 0.0f }, { "Peak detect", 0.0f }, { "Gate hold", 0.0625f },
                                     // round tp172c6: the DRIVE section (off = the old sound)
                                     { "Drive in", 0.0f }, { "Drive model", 0.0f }, { "Drive amount", 0.5f }, { "Drive input", 0.5f },
                                     { "Drive trim", 0.5f }, { "Drive mix", 1.0f } } };
    return info;
}

const EffectInfo& glowInfo()
{
    static const EffectInfo info { "Glow Leveler",
                                   // round 152: a new instance starts as the reference does (the measured Opto classic
                                   // voicing, Gain 40, Peak reduction 46, Hi Freq 50)
                                   { { "Peak reduction", 0.46f }, { "Gain", 0.40f }, { "Limit", 0.0f }, { "Emphasis", 0.5f }, { "Mix", 1.0f },
                                     { "Trim", 0.5f }, { "Auto makeup", 0.0f }, { "Voicing", 1.0f },
                                     { "Opto law", 1.0f }, { "Analog", 0.0f },
                                     // round 165w: the measured release (a project saved before keeps round 123's)
                                     { "Opto release", 1.0f },
                                     // round 165x: the dial where Auto makeup was switched on (0.46 = round 152's)
                                     { "Makeup ref", 0.46f },
                                     // round 165x: what the VU shows (0 gain reduction, 0.5 input, 1 output), saved
                                     { "VU display", 0.0f },
                                     // round 190dm: the cell's memory (off = the releases before, for every project)
                                     { "Opto memory", 0.0f },
                                     // round 190fx: the side chain's weighting (off = the voicing's emphasis, every project before)
                                     { "SC weighting", 0.0f } } };
    return info;
}

const EffectInfo& hushInfo()
{
    static const EffectInfo info { "Hush De-esser",
                                   // round 165x: 6.02 kHz on the extended law's 2 … 20 kHz scale (0.53 on the old 2 … 16 kHz)
                                   { { "Frequency", 0.4786f }, { "Threshold", 0.5f }, { "Range", 0.5f }, { "Wideband", 0.0f },
                                     { "Band detector", 0.0f }, { "Listen", 0.0f }, { "Lookahead", 1.0f }, { "Release", 0.56f },
                                     { "Output", 0.5f }, { "Voicing", 0.0f }, // round 123 (vmatch123)
                                     // round 128 (parity with the reference de-esser)
                                     { "Allround", 0.0f }, { "Low-pass freq.", 1.0f }, { "Lookahead time", 2.0f / 15.0f },
                                     { "Stereo link", 1.0f }, { "Link mid", 0.0f }, { "External SC", 0.0f }, { "Input", 0.5f },
                                     { "Display", 1.0f },
                                     { "Oversampling", 0.0f }, // round 135
                                     { "Vocal voicing", 0.0f }, // round 148
                                     { "Input pan", 0.5f }, { "Output pan", 0.5f }, // round 165w
                                     // round 165x: the reference's ranges and link (a project saved before: the old law)
                                     { "Range law", 1.0f }, { "Link only", 0.0f }, { "Link only side", 0.0f },
                                     // round 190dm: the air shelf (off) and the mix (100 %): what every project had
                                     { "Air", 0.0f }, { "Mix", 1.0f } } };
    return info;
}

const EffectInfo& aetherInfo()
{
    static const EffectInfo info { "Aether",
                                   { { "Air", 0.0f }, { "Air freq.", 0.62f }, { "Harmonics", 0.0f }, { "Exciter freq.", 0.56f },
                                     { "Character", 0.5f }, { "Mix", 1.0f }, { "Output", 0.5f },
                                     // issue #77 (round tp172c): the measured dynamic air model is the default (a new
                                     // Aether's Mid / High air were the round-114 shelf + exciter, nearly inaudible)
                                     { "Dynamic", 1.0f }, { "Mid air", 0.0f }, { "High air", 0.0f } } };
    return info;
}

const EffectInfo& kilnInfo()
{
    // round tp172c7: the reference channel's defaults (0 dB trims, the first console, 6 dB drive, noise reduction on)
    static const EffectInfo info { "Kiln Channel",
                                   { { "Input", 0.5f }, { "Output", 0.5f }, { "Console", 0.0f }, { "Drive", 1.0f / 3.0f },
                                     { "Noise reduction", 1.0f }, { "Group", 0.0f }, { "Group bypass", 0.0f },
                                     { "Main in", 0.5f }, { "Main out", 0.5f }, { "Link I/O", 1.0f }, { "Group I/O", 1.0f } } };
    return info;
}

const EffectInfo& emberInfo()
{
    static const EffectInfo info { "Ember Saturator",
                                   { { "Drive", 0.0f }, { "Style", 0.0f }, { "Tone", 0.5f }, { "Low cut", 0.0f }, { "High cut", 1.0f },
                                     { "Mix", 1.0f }, { "Output", 0.5f }, { "Auto gain", 1.0f }, { "Oversampling", 0.5f },
                                     { "Bands", 0.0f }, { "Crossover 1", 0.3266f }, { "Crossover 2", 0.6574f }, { "Crossover 3", 0.9375f },
                                     { "Crossover slope", 0.5f }, { "B1 mix", 1.0f }, { "B1 level", 0.5f },
                                     { "B2 style", 0.0f }, { "B2 drive", 0.0f }, { "B2 mix", 1.0f }, { "B2 level", 0.5f },
                                     { "B3 style", 0.0f }, { "B3 drive", 0.0f }, { "B3 mix", 1.0f }, { "B3 level", 0.5f },
                                     { "B4 style", 0.0f }, { "B4 drive", 0.0f }, { "B4 mix", 1.0f }, { "B4 level", 0.5f },
                                     // round 128 (Saturn parity)
                                     { "Input", 0.5f },
                                     { "B1 on", 1.0f }, { "B1 state", 0.0f }, { "B1 bass", 0.5f }, { "B1 mid", 0.5f }, { "B1 treble", 0.5f }, { "B1 presence", 0.5f },
                                     { "B1 feedback", 0.0f }, { "B1 fb freq.", 0.6990f }, { "B1 dynamics", 0.5f },
                                     { "B2 on", 1.0f }, { "B2 state", 0.0f }, { "B2 bass", 0.5f }, { "B2 mid", 0.5f }, { "B2 treble", 0.5f }, { "B2 presence", 0.5f },
                                     { "B2 feedback", 0.0f }, { "B2 fb freq.", 0.6990f }, { "B2 dynamics", 0.5f },
                                     { "B3 on", 1.0f }, { "B3 state", 0.0f }, { "B3 bass", 0.5f }, { "B3 mid", 0.5f }, { "B3 treble", 0.5f }, { "B3 presence", 0.5f },
                                     { "B3 feedback", 0.0f }, { "B3 fb freq.", 0.6990f }, { "B3 dynamics", 0.5f },
                                     { "B4 on", 1.0f }, { "B4 state", 0.0f }, { "B4 bass", 0.5f }, { "B4 mid", 0.5f }, { "B4 treble", 0.5f }, { "B4 presence", 0.5f },
                                     { "B4 feedback", 0.0f }, { "B4 fb freq.", 0.6990f }, { "B4 dynamics", 0.5f },
                                     // round 135 (the Decapitator role)
                                     { "Punish", 0.0f }, { "Thump", 0.0f }, { "Steep", 0.0f }, { "Voice", 0.0f }, { "Wide cuts", 0.0f },
                                     { "Low cut (wide)", 0.0f }, { "High cut (wide)", 1.0f },
                                     // round 136: the Classic voicing (EmberClassic.h)
                                     { "Voicing", 0.0f }, { "Classic style", 0.0f }, { "Classic drive", 0.0f }, { "Classic punish", 0.0f },
                                     { "Classic low cut", 0.0f }, { "Classic thump", 0.0f }, { "Classic tone", 0.5f }, { "Classic high cut", 1.0f },
                                     { "Classic steep", 0.0f }, { "Classic mix", 1.0f }, { "Classic output", 1.0f },
                                     // round 147 (Saturn 2's channel mode, drive pan and band pan)
                                     { "Channel mode", 0.0f },
                                     { "B1 drive pan", 0.5f }, { "B2 drive pan", 0.5f }, { "B3 drive pan", 0.5f }, { "B4 drive pan", 0.5f },
                                     { "B1 pan", 0.5f }, { "B2 pan", 0.5f }, { "B3 pan", 0.5f }, { "B4 pan", 0.5f },
                                     // round 150 (Saturn 2: bands 5 / 6, input / output pan, the measured characters)
                                     { "More bands", 0.0f }, { "Crossover 4", 0.97f }, { "Crossover 5", 0.99f },
                                     { "B5 style", 0.0f }, { "B5 drive", 0.0f }, { "B5 mix", 1.0f }, { "B5 level", 0.5f },
                                     { "B6 style", 0.0f }, { "B6 drive", 0.0f }, { "B6 mix", 1.0f }, { "B6 level", 0.5f },
                                     { "B5 on", 1.0f }, { "B5 state", 0.0f }, { "B5 bass", 0.5f }, { "B5 mid", 0.5f }, { "B5 treble", 0.5f }, { "B5 presence", 0.5f },
                                     { "B5 feedback", 0.0f }, { "B5 fb freq.", 0.6990f }, { "B5 dynamics", 0.5f },
                                     { "B6 on", 1.0f }, { "B6 state", 0.0f }, { "B6 bass", 0.5f }, { "B6 mid", 0.5f }, { "B6 treble", 0.5f }, { "B6 presence", 0.5f },
                                     { "B6 feedback", 0.0f }, { "B6 fb freq.", 0.6990f }, { "B6 dynamics", 0.5f },
                                     { "B5 drive pan", 0.5f }, { "B6 drive pan", 0.5f }, { "B5 pan", 0.5f }, { "B6 pan", 0.5f },
                                     { "Input pan", 0.5f }, { "Output pan", 0.5f },
                                     { "B1 character", 0.0f }, { "B2 character", 0.0f }, { "B3 character", 0.0f },
                                     { "B4 character", 0.0f }, { "B5 character", 0.0f }, { "B6 character", 0.0f },
                                     // round 152 (Saturn 2: own crossover slopes, processing, modulation, effect law)
                                     { "Slope 1", 0.0f }, { "Slope 2", 0.0f }, { "Slope 3", 0.0f }, { "Slope 4", 0.0f }, { "Slope 5", 0.0f },
                                     { "Processing", 0.0f },
                                     { "LFO 1 rate", 0.248f }, { "LFO 1 shape", 0.0f }, { "LFO 2 rate", 0.248f }, { "LFO 2 shape", 0.0f },
                                     { "Env attack", 0.0f }, { "Env release", 0.0f },
                                     { "Mod 1 source", 0.0f }, { "Mod 1 target", 0.0f }, { "Mod 1 amount", 0.5f },
                                     { "Mod 2 source", 0.0f }, { "Mod 2 target", 0.0f }, { "Mod 2 amount", 0.5f },
                                     { "Mod 3 source", 0.0f }, { "Mod 3 target", 0.0f }, { "Mod 3 amount", 0.5f },
                                     { "Mod 4 source", 0.0f }, { "Mod 4 target", 0.0f }, { "Mod 4 amount", 0.5f },
                                     { "Effect law", 1.0f },
                                     // round 165 (Decapitator: Auto, the Classic law)
                                     { "Classic auto", 1.0f }, { "Classic law", 1.0f },
                                     // round 190ar (the Classic voicing's high-drive coupling; old projects load it off)
                                     { "Classic hot law", 1.0f },
                                     // round 190fj (the measured tape core; old projects load the Classic law)
                                     { "Law", 1.0f }, { "Tape speed", 0.25f } } };
    return info;
}

std::unique_ptr<Effect> makeHush (const EffectParams* params) { return std::make_unique<hush::DeEsser> (params); }

std::unique_ptr<Effect> makeFret();  // round tp172c8 (core/StripSuite.inc)
std::unique_ptr<Effect> makeShell();
std::unique_ptr<Effect> makeStrike(); // round trans189d (core/StrikeSuite.inc)
std::unique_ptr<Effect> makeAnvil(); // round 190fk (core/AnvilSuite.inc)
std::unique_ptr<Effect> makeCorrode(); // round 190kk (core/LiveFxSuite.inc)
std::unique_ptr<Effect> makeSoundboard();
std::unique_ptr<Effect> makePlatter();
std::unique_ptr<Effect> makeTimeprism(); // round 190ko (core/LiveFxSuite.inc)
std::unique_ptr<Effect> makeHarmonia();
std::unique_ptr<Effect> makeDiptych(); // round 190vk (core/DiptychSuite.inc)
bool isSuiteKind (EffectKind kind) noexcept
{
    return kind == EffectKind::ridgeStrip || kind == EffectKind::glowLeveler || kind == EffectKind::hushDeEsser
           || kind == EffectKind::aether || kind == EffectKind::ember || kind == EffectKind::kilnChannel
           || kind == EffectKind::fretChannel || kind == EffectKind::shellChannel || kind == EffectKind::strikeShaper
           || kind == EffectKind::anvilBus || kind == EffectKind::corrode || kind == EffectKind::soundboard
           || kind == EffectKind::platter || kind == EffectKind::timeprism || kind == EffectKind::harmonia
           || kind == EffectKind::diptych;
}

std::unique_ptr<Effect> make (EffectKind kind)
{
    switch (kind)
    {
        case EffectKind::ridgeStrip: return std::make_unique<ridge::Strip>();
        case EffectKind::glowLeveler: return std::make_unique<glow::Leveler>();
        case EffectKind::hushDeEsser: return std::make_unique<hush::DeEsser>();
        case EffectKind::aether: return std::make_unique<aether::Air>();
        case EffectKind::ember: return std::make_unique<ember::Saturator>();
        case EffectKind::kilnChannel: return ridge::makeKiln();
        case EffectKind::fretChannel: return makeFret();
        case EffectKind::shellChannel: return makeShell();
        case EffectKind::strikeShaper: return makeStrike();
        case EffectKind::anvilBus: return makeAnvil();
        case EffectKind::corrode: return makeCorrode();
        case EffectKind::soundboard: return makeSoundboard();
        case EffectKind::platter: return makePlatter();
        case EffectKind::timeprism: return makeTimeprism();
        case EffectKind::harmonia: return makeHarmonia();
        case EffectKind::diptych: return makeDiptych();
        default: return nullptr;
    }
}

std::unique_ptr<Effect> makeEmber (const EffectParams* params) { return std::make_unique<ember::Saturator> (params); }
std::unique_ptr<Effect> makeRidge (const EffectParams* params) { return std::make_unique<ridge::Strip> (params); }
std::unique_ptr<Effect> makeAether (const EffectParams* params) { return std::make_unique<aether::Air> (params); }

namespace
{
std::string hzText (double f)
{
    char t[32];
    if (f >= 1000.0)
        std::snprintf (t, sizeof (t), "%.2f kHz", f / 1000.0);
    else
        std::snprintf (t, sizeof (t), "%.0f Hz", f);
    return t;
}

std::string fmt (const char* f, double v)
{
    char t[32];
    std::snprintf (t, sizeof (t), f, v);
    return t;
}

std::string onOff (float v) { return on (v) ? "on" : "off"; }
} // namespace

#include "core/StripSuite.inc" // round tp172c8: Fret Channel, Shell Channel
#include "core/StrikeSuite.inc" // round trans189d: Strike Shaper
#include "core/AnvilSuite.inc" // round 190fk: Anvil Bus
#include "core/LiveFxSuite.inc" // round 190kk: Corrode, Soundboard, Platter
#include "core/DiptychSuite.inc" // round 190vk: Diptych

namespace glow
{

int vuModeOf (float v) noexcept { return v < 0.25f ? 0 : v < 0.75f ? 1 : 2; }

std::string classicParamText (int param, float v)
{
    switch (param)
    {
        case peakReduction: case gain: case emphasis: return fmt ("%.1f", v * 100.0);
        default: return paramText (EffectKind::glowLeveler, param, v);
    }
}
} // namespace glow

namespace hush
{
int oversamplingOf (float v) noexcept { return 1 << std::clamp ((int) std::lround (std::clamp (v, 0.0f, 1.0f) * 3.0f), 0, 3); }

std::string oldLawText (int param, float v)
{
    switch (param)
    {
        case frequency: return hzText (hz (v));
        case input: case output: return fmt ("%+.1f dB", lin (v, -12.0, 12.0));
        default: return paramText (EffectKind::hushDeEsser, param, v);
    }
}

std::string classicParamText (int param, float v)
{
    switch (param)
    {
        case threshold: return fmt ("%.1f dB", classicThresholdDb (v));
        case range: case lookahead: case release: return "-";
        default: return oldLawText (param, v); // (the classic voicing keeps its ranges)
    }
}
} // namespace hush

namespace ridge
{
std::string eParamText (int param, float v)
{
    switch (param)
    {
        case lmfQ: case hmfQ: return fmt ("Q %.2f", eQ (v));
        case lfGain: case lmfGain: case hmfGain: case hfGain: return fmt ("%+.1f dB", bandGainDb (v, false));
        case compThreshold: return fmt ("%+.1f dB", eCompThresholdDb (v));
        case gateRange: return v <= 0.0f ? "off" : fmt ("%.1f dB", eGateRangeDb (v));
        case gateThreshold: return fmt ("%+.1f dB", eGateThresholdDb (v));
        case curve: return "-";
        default: return paramText (EffectKind::ridgeStrip, param, v);
    }
}

std::string k4ParamText (int param, float v)
{
    switch (param)
    {
        case lmfQ: case hmfQ: return fmt ("Q %.2f", k4Q (v));
        case lpf: return v <= 0.0f || lpfHz (v) >= 15900.0 ? "off" : hzText (lpfHz (v));
        case k4Colour: { static const char* names[3] { "brown", "black", "orange" }; return names[k4ColourIndex (v)]; }
        case k4Mic: return fmt ("%.1f dB", k4MicDb (v));
        case k4MakeupOffset: return fmt ("%+.1f dB", k4OffsetDb (v));
        case analog: return on (v) ? "VCA on" : "VCA off";
        default: return eParamText (param, v);
    }
}

// round tp172c
std::string modernParamText (int param, float v)
{
    switch (param)
    {
        case hpf: return v <= 0.0f ? "off" : hzText (mHpfHz (v));
        case lpf: return v <= 0.0f ? "off" : hzText (mLpfKHz (v) * 1000.0);
        case curve: return on (v) ? "G type" : "E type";
        case lfGain: return fmt ("%+.1f dB", mLfGainDb (v));
        case lmfGain: case hmfGain: case hfGain: return fmt ("%+.1f dB", mGainDb (v));
        case lfFreq: return hzText (mLfHz (v));
        case lmfFreq: return hzText (mLmfKHz (v) * 1000.0);
        case hmfFreq: return hzText (mHmfKHz (v) * 1000.0);
        case hfFreq: return hzText (mHfKHz (v) * 1000.0);
        case lmfQ: case hmfQ: return fmt ("Q %.2f", mQ (v));
        case compRatio: { const auto r = mRatio (v); return r > 1e6 ? "inf : 1" : fmt (r < 10.0 ? "%.1f : 1" : "%.0f : 1", r); }
        case gateHold: return fmt ("%.2f s", mHoldSeconds (v));
        case compPeak: return on (v) ? "peak" : "RMS";
        case modern: return on (v) ? "modern console" : "off";
        default: return k4ParamText (param, v);
    }
}

// round 190le: the 32C voicing's read-outs (the original's own dials; the end bands read the shelf's centre and plateau,
// or in Bell mode the bell's frequency and peak, as its panel does)
std::string h32ParamText (int param, float v, const EffectParams& p)
{
    switch (param)
    {
        case hpf: return v <= 0.0f ? "off" : hzText (h32HpfHz (v));
        case lpf: return v <= 0.0f ? "off" : hzText (h32LpfHz (v));
        case lfGain: return fmt ("%+.1f dB", on (p[lfBell]) ? h32BellDb (v) : h32ShelfDb (v));
        case hfGain: return fmt ("%+.1f dB", on (p[hfBell]) ? h32BellDb (v) : h32ShelfDb (v));
        case lmfGain: case hmfGain: return fmt ("%+.1f dB", h32BellDb (v));
        case lfFreq: return hzText (h32LfHz (v, on (p[lfBell])));
        case hfFreq: return hzText (h32HfHz (v, on (p[hfBell])));
        case lmfFreq: return hzText (h32LmfHz (v));
        case hmfFreq: return hzText (h32HmfHz (v));
        case lmfQ: case hmfQ: case curve: return "-";
        case h32: return on (v) ? "32C console" : "off";
        default: return paramText (EffectKind::ridgeStrip, param, v);
    }
}

std::string vocalParamText (int param, float v)
{
    namespace vs = voxstrip;
    switch (param)
    {
        case vocal: return on (v) ? "vocal strip" : "off";
        case vInput: case vOutput: return fmt ("%+.1f dB", vs::gainDb (v));
        case vOrder: return vs::orderName (vs::orderOf (v));
        case vDsFreq: return hzText (vs::dsFreqHz (v));
        case vDpFreq: return hzText (vs::dpFreqHz (v));
        case vDsThreshold: case vDpThreshold: case vCompThreshold: return fmt ("%.1f dB", vs::thresholdDb (v));
        case vDsSplit: case vDpSplit: return on (v) ? "split" : "broadband";
        case vHpfFreq: return hzText (vs::hpfHz (v));
        case vNotchFreq: return hzText (vs::notchHz (v));
        case vNotchGain: return fmt ("%+.1f dB", vs::notchGainDb (v));
        case vHighFreq: return hzText (vs::highHz (v));
        case vHighGain: return fmt ("%+.1f dB", vs::highGainDb (v));
        case vExpThreshold: return v <= 0.0f ? "off" : fmt ("%.1f dB", vs::expThresholdDb (v));
        case vRatio: return fmt ("%.1f : 1", vs::ratio (v));
        case vAttack: return fmt ("%.1f ms", vs::attackMs (v));
        case vRelease: return fmt ("%.0f ms", vs::releaseMs (v));
        case vMakeup: return fmt ("%+.1f dB", vs::makeupDb (v));
        case vKnee: return on (v) ? "soft" : "hard";
        default: return onOff (v);
    }
}
} // namespace ridge

std::string paramText (EffectKind kind, int param, float v)
{
    if (kind == EffectKind::fretChannel)
        return fretParamText (param, v);
    if (kind == EffectKind::shellChannel)
        return shellParamText (param, v);
    if (kind == EffectKind::strikeShaper)
        return strikeParamText (param, v);
    if (kind == EffectKind::anvilBus)
        return anvilParamText (param, v);
    if (kind == EffectKind::corrode)
        return corrodeParamText (param, v);
    if (kind == EffectKind::soundboard)
        return soundboardParamText (param, v);
    if (kind == EffectKind::platter)
        return platterParamText (param, v);
    if (kind == EffectKind::timeprism)
        return timeprismParamText (param, v);
    if (kind == EffectKind::harmonia)
        return harmoniaParamText (param, v);
    if (kind == EffectKind::diptych)
        return diptychParamText (param, v);
    if (kind == EffectKind::kilnChannel)
    {
        namespace k = kiln;
        switch (param)
        {
            case k::input: case k::output: return fmt ("%+.1f dB", k::trimDb (v));
            case k::mainIn: case k::mainOut: return fmt ("%+.1f dB", k::mainDb (v));
            case k::console: return k::consoleName (k::consoleStep (v));
            case k::drive: return fmt ("%.1f dB", k::driveDb (v));
            case k::group: return k::groupOf (v) == 0 ? std::string ("None") : std::to_string (k::groupOf (v));
            default: return v >= 0.5f ? "On" : "Off";
        }
    }
    if (kind == EffectKind::ridgeStrip)
    {
        using namespace ridge;
        switch (param)
        {
            case input: case output: return fmt ("%+.1f dB", trimDb (v));
            case hpf: return v <= 0.0f ? "off" : hzText (hpfHz (v));
            case lpf: return v <= 0.0f ? "off" : hzText (lpfHz (v));
            case lfGain: case lmfGain: case hmfGain: case hfGain: return fmt ("%+.1f dB", bandGainDb (v, false)) + " / " + fmt ("%+.1f", bandGainDb (v, true));
            case lfFreq: return hzText (lfHz (v));
            case lmfFreq: return hzText (lmfHz (v));
            case hmfFreq: return hzText (hmfHz (v));
            case hfFreq: return hzText (hfHz (v));
            case lmfQ: case hmfQ: return fmt ("Q %.2f", bandQ (v));
            case lfBell: case hfBell: return on (v) ? "bell" : "shelf";
            case curve: return on (v) ? "black" : "brown";
            case compRatio: return v >= 0.999f ? "inf : 1" : fmt ("%.1f : 1", ratio (v));
            case compThreshold: return fmt ("%.1f dB", compThresholdDb (v));
            case compRelease: case gateRelease: return fmt ("%.2f s", releaseSeconds (v));
            case gateRange: return v <= 0.0f ? "off" : fmt ("%.0f dB", gateRangeDb (v));
            case gateThreshold: return fmt ("%.1f dB", gateThresholdDb (v));
            case expander: return on (v) ? "expander" : "gate";
            case order: return on (v) ? "dyn > EQ" : "EQ > dyn";
            case voicing: return on (v) ? "E console" : "classic";
            case console4k: return on (v) ? "4K console" : "off";
            case h32: return on (v) ? "32C console" : "off"; // round 190le
            case modern: case compPeak: case gateHold: return modernParamText (param, v); // round tp172c
            case k4Colour: case k4Mic: case k4MakeupOffset: return k4ParamText (param, v);
            case filterSplit: return on (v) ? "split" : "with EQ";
            case vocal: case vInput: case vOutput: case vOrder: case vDsFreq: case vDsThreshold: case vDsSplit:
            case vDpFreq: case vDpThreshold: case vDpSplit: case vHpfFreq: case vNotchFreq: case vNotchGain: case vHighFreq:
            case vHighGain: case vExpThreshold: case vCompThreshold: case vRatio: case vAttack: case vRelease: case vMakeup:
            case vKnee:
                return vocalParamText (param, v);
            case phase: return on (v) ? "inverted" : "normal";
            case compMix: return fmt ("%.0f%%", v * 100.0);
            // round tp172c6: the DRIVE section (the amount reads in the selected model's units; see driveParamText)
            case driveModel: return driveModelName (driveModelIndex (v));
            case driveAmount: return fmt ("%.1f", v * 10.0);
            // (whole dB from ±10 on: the read-out fits under the small dial)
            case driveInput: case driveTrim:
            {
                const auto db = param == driveInput ? driveInputDb (v) : driveTrimDb (v);
                return std::abs (db) >= 9.95 ? fmt ("%+.0f dB", db) : fmt ("%+.1f dB", db);
            }
            case driveMix: return fmt ("%.0f%%", v * 100.0);
            default: return onOff (v);
        }
    }
    if (kind == EffectKind::glowLeveler)
    {
        using namespace glow;
        switch (param)
        {
            case peakReduction: return fmt ("%.0f", v * 100.0);
            case gain: return fmt ("%+.1f dB", gainDb (v));
            case mode: return on (v) ? "limit" : "compress";
            case emphasis: case mix: return fmt ("%.0f%%", v * 100.0);
            case trim: return fmt ("%+.1f dB", trimDb (v));
            case autoMakeup: return on (v) ? "on" : "off";
            case optoLaw: return on (v) ? "measured" : "round 123";
            case releaseLaw: return on (v) ? "measured" : "round 123";
            case makeupRef: return fmt ("%.0f", v * 100.0);
            case vuDisplay: return vuModeOf (v) == 1 ? "input" : vuModeOf (v) == 2 ? "output" : "gain reduction";
            case optoMemory: return on (v) ? "on" : "off";
            case scWeighting: return on (v) ? "even" : "emphasis";
            case analog: return analogHz (v) == 0 ? "off" : analogHz (v) == 50 ? "50 Hz" : "60 Hz";
            default: return fmt ("%.2f", v);
        }
    }
    if (kind == EffectKind::hushDeEsser)
    {
        using namespace hush;
        switch (param)
        {
            // round 165x: new instances use the reference's ranges (the old law's texts: oldLawText)
            case frequency: return hzText (hpHz (v, true));
            case threshold: return fmt ("%.1f dB", thresholdDb (v));
            case range: return fmt ("%.1f dB", rangeDb (v));
            case mode: return on (v) ? "wideband" : "split";
            case detector: return on (v) ? "band" : "high-pass";
            case allround: return on (v) ? "allround" : "single vocal";
            case lowPass: return v >= 0.999f ? "off" : hzText (lowPassHz (v));
            case lookaheadTime: return fmt ("%.1f ms", lookaheadTimeMs (v));
            case stereoLink: return fmt ("%.0f%%", v * 100.0);
            case linkMid: return on (v) ? "mid" : "stereo";
            case external: return on (v) ? "external" : "internal";
            case input: case output: return v <= 0.0f ? std::string ("-inf dB") : fmt ("%+.1f dB", levelDb (v, true));
            case display: return on (v) ? "shown" : "hidden";
            case release: return fmt ("%.0f ms", releaseMs (v));
            case rangeLaw: return on (v) ? "extended" : "round 165w";
            case linkOnly: return fmt ("%.0f%%", v * 100.0);
            case linkSide: return on (v) ? "side" : "mid";
            case air: return v <= 0.0f ? "off" : fmt ("+%.1f dB", airDb (v));
            case mix: return fmt ("%.0f%%", v * 100.0);
            case inputPan: case outputPan:
            {
                const auto pan = panValue (v);
                return std::abs (pan) < 0.0005 ? std::string ("centre") : fmt (pan < 0.0 ? "%.0f%% L" : "%.0f%% R", std::abs (pan) * 100.0);
            }
            case voicing: return on (v) ? "classic split" : "modern";
            case oversampling: return oversamplingOf (v) == 1 ? "off" : std::to_string (oversamplingOf (v)) + "x";
            default: return onOff (v);
        }
    }
    if (kind == EffectKind::aether)
    {
        using namespace aether;
        switch (param)
        {
            case air: return fmt ("%+.1f dB", airDb (v));
            case airFreq: return hzText (airHz (v));
            case exciterFreq: return hzText (exciterHz (v));
            case character: return v < 0.05f ? "even" : (v > 0.95f ? "odd" : fmt ("%.0f%% odd", v * 100.0));
            case output: return fmt ("%+.1f dB", lin (v, -12.0, 12.0));
            case dynamic: return onOff (v);
            default: return fmt ("%.0f%%", v * 100.0);
        }
    }
    if (kind == EffectKind::ember)
    {
        using namespace ember;
        switch (param)
        {
            case drive: return fmt ("%+.1f dB", driveDb (v)) + fmt (" (%.1f)", driveSteps (v)); // round 135: + the 0 … 10 scale
            case punish: case thump: case wideCuts: return onOff (v);
            case steep: return on (v) ? "30 dB/oct" : "gentle";
            case voice: return voiceName (voiceIndex (v));
            case lowCutWide: return v <= 0.0f ? "off" : hzText (lowCutWideHz (v));
            case highCutWide: return v >= 1.0f ? "off" : hzText (highCutWideHz (v));
            case style:
            {
                static const char* names[] = { "tube", "tape", "transistor", "fuzz" };
                return names[(int) styleOf (v)];
            }
            case tone: return fmt ("%+.0f%%", toneTilt (v) * 100.0);
            case lowCut: return v <= 0.0f ? "off" : hzText (lowCutHz (v));
            case highCut: return v >= 1.0f ? "off" : hzText (highCutHz (v));
            case mix: return fmt ("%.0f%%", v * 100.0);
            case output: return fmt ("%+.1f dB", lin (v, -18.0, 18.0));
            case autoGain: return onOff (v);
            case quality: return std::to_string (oversampling (v)) + "x";
            case bands: return bandCount (v) == 1 ? "1 band" : std::to_string (bandCount (v)) + " bands";
            case xover1: case xover2: case xover3: case xover4: case xover5: return hzText (crossoverHz (v));
            case bandsMore: { const auto m = (int) std::lround (std::clamp (v, 0.0f, 1.0f) * 2.0f); return m == 0 ? std::string ("off") : std::to_string (firstBands + m) + " bands"; }
            case band1Character: case band2Character: case band3Character: case band4Character: case band5Character: case band6Character:
                return characterName (characterIndex (v));
            case xoverSlope: return std::to_string (slopeDbOct (v)) + " dB/oct";
            // round 152
            case crossSlope1: case crossSlope2: case crossSlope3: case crossSlope4: case crossSlope5:
                return ownSlopeDbOct (v) == 0 ? std::string ("global") : std::to_string (ownSlopeDbOct (v)) + " dB/oct";
            case processing: return on (v) ? "Linear phase" : "Minimum phase";
            case lfo1Rate: case lfo2Rate: return fmt (lfoRateHz (v) < 10.0 ? "%.2f Hz" : "%.1f Hz", lfoRateHz (v));
            case lfo1Shape: case lfo2Shape:
            {
                static const char* names[lfoShapes] { "Sine", "Triangle", "Square", "Ease in", "Ease out" };
                return names[(int) lfoShapeOf (v)];
            }
            case envAttack: return fmt ("%.1f ms", envAttackMs (v));
            case envRelease: return envReleaseMs (v) < 1000.0 ? fmt ("%.0f ms", envReleaseMs (v)) : fmt ("%.2f s", envReleaseMs (v) / 1000.0);
            case mod1Source: case mod2Source: case mod3Source: case mod4Source:
            {
                static const char* names[modSources] { "Off", "LFO 1", "LFO 2", "Envelope" };
                return names[(int) modSourceOf (v)];
            }
            case mod1Target: case mod2Target: case mod3Target: case mod4Target: return modTargetName (modTargetOf (v));
            case mod1Amount: case mod2Amount: case mod3Amount: case mod4Amount: return fmt ("%+.3f", modAmount (v));
            case effectLaw: return on (v) ? "measured" : "static";
            case classicAuto: return onOff (v);
            case classicLaw: return on (v) ? "measured" : "round 136";
            case classicHot: return on (v) ? "measured" : "round 187";
            case law: return on (v) ? "Measured" : "Classic";
            case tapeSpeed: return tapeSpeedName (tapeSpeedIndex (v));
            case band2Style: case band3Style: case band4Style: case band5Style: case band6Style:
            {
                static const char* names[] = { "tube", "tape", "transistor", "fuzz" };
                return names[(int) styleOf (v)];
            }
            case band2Drive: case band3Drive: case band4Drive: case band5Drive: case band6Drive: return fmt ("%+.1f dB", driveDb (v));
            case band1Mix: case band2Mix: case band3Mix: case band4Mix: case band5Mix: case band6Mix: return fmt ("%.0f%%", v * 100.0);
            case band1Level: case band2Level: case band3Level: case band4Level: case band5Level: case band6Level: return fmt ("%+.1f dB", bandLevelDb (v));
            case inputGain: return fmt ("%+.1f dB", inputDb (v));
            // round 136: the Classic voicing, in the reference's own units
            case voicing: return on (v) ? "Classic" : "Ember";
            case classicStyle: { static const char* names[] = { "A", "E", "N", "T", "P" }; return names[emberclassic::styleOf (v)]; }
            case classicDrive: return fmt ("%.1f", emberclassic::driveUnits (v));
            case classicPunish: case classicThump: return onOff (v);
            case classicSteep: return on (v) ? "steep" : "gentle";
            case classicLowCut: return hzText (emberclassic::lowCutHz (v));
            case classicTone: return fmt ("%+.1f dB", emberclassic::toneDb (v));
            case classicHighCut: return hzText (emberclassic::highCutHz (v));
            case classicMix: return fmt ("%.0f%%", v * 100.0);
            case classicOutput: return fmt ("%+.1f dB", emberclassic::outputDb (v));
            // round 147
            case channelMode: return on (v) ? "Mid/Side" : "Left/Right";
            case band1DrivePan: case band2DrivePan: case band3DrivePan: case band4DrivePan: case band5DrivePan: case band6DrivePan:
            {
                const auto pan = panOf (v);
                return std::abs (pan) < 0.005 ? std::string ("centre") : fmt ("%.0f%% ", std::abs (pan) * 100.0) + (pan < 0.0 ? "L/M" : "R/S");
            }
            case band1Pan: case band2Pan: case band3Pan: case band4Pan: case band5Pan: case band6Pan: case inputPan: case outputPan:
            {
                const auto [a, b] = panScales (panOf (v));
                const auto db = [] (float g) { return g <= 0.0f ? std::string ("-inf") : fmt ("%.1f", gainToDb (g)); };
                return std::abs (panOf (v)) < 0.005 ? std::string ("centre") : db (a) + " / " + db (b) + " dB";
            }
            default:
                if ((param >= band1On && param < band1On + firstBands * extraFields) || (param >= band5On && param < band5On + (maxBands - firstBands) * extraFields))
                    switch ((param - (param >= band5On ? (int) band5On : (int) band1On)) % extraFields)
                    {
                        case 0: return onOff (v);
                        case 1: { static const char* names[] = { "normal", "solo", "mute" }; return names[(int) bandState (v)]; }
                        case 2: case 3: case 4: case 5: return fmt ("%+.1f dB", toneDb (v));
                        case 6: return fmt ("%.0f%%", feedbackAmount (v) * 100.0);
                        case 7: return hzText (feedbackHz (v));
                        default: return fmt ("%+.2f", dynamicsAmount (v));
                    }
                return fmt ("%.2f", v);
        }
    }
    return fmt ("%.2f", v);
}
} // namespace lynx::mixsuite
