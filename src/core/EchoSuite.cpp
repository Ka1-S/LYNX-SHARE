#include "core/EchoSuite.h"
#include "core/FastMath.h"
#include "core/LazyFloats.h"

#include <atomic>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/Biquad.h"
#include "core/BlockConvolver.h"
#include "core/FxSleep.h" // round 190zk: Spiral Echo / Orbit / Lattice Mod asleep in silence

namespace lynx::ppkernels
{
#include "core/EchoBoyKernels.inc" // round 148: EchoBoy ping-pong kernels
}
#include "core/Effects.h"

namespace lynx::echosuite
{
namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr double twoPi = 2.0 * pi;

float clamp01 (float v) noexcept { return std::clamp (std::isfinite (v) ? v : 0.0f, 0.0f, 1.0f); }
double bipolar (float v) noexcept { return 2.0 * (double) clamp01 (v) - 1.0; }
double signedPow (double x, double k) noexcept { return x < 0.0 ? -std::pow (-x, k) : std::pow (x, k); }
bool on (float v) noexcept { return v >= 0.5f; }

// ---- building blocks -----------------------------------------------------------------------------------------------

// Circular delay line (power-of-two size). at (d) is x[n − d] for the sample about to be written (d ≥ 2), read with
// 4-point cubic (Catmull-Rom / Hermite) interpolation.
//
// Round 190px (perf 7, RAM of Live sets): a long line (Echoform's 20.6 s, the tape / hybrid / spiral lines) keeps
// its full size as its LOGICAL size (maxDelay(), the clamps and every decision made from them are unchanged), but its
// ring runs over a power-of-two CAPACITY that starts at `lazyStart` samples (about 3 s at 44.1 kHz) and doubles, in
// place, the first time a read reaches past it (LazyFloats: the pages past the capacity are reserved, never touched).
// Bit-identical to the full ring whenever no sample a read needs was overwritten before the line grew: always with a
// delay that stays put (a project's settings), that changes no faster than the audio runs (a turned or automated time
// knob gliding, tempo changes), and in every line's first `capacity` samples (the start of a song). Only a jump of the
// delay to more than the capacity, after the ring has wrapped, reads silence there where the full ring still held
// audio from before the jump (as a line that was just made). Short lines (Line: diffusion, shifters) are a plain vector
// with no check at all, as before; the long ones are LongLine.
template <bool Grows>
struct DelayLine
{
    static constexpr int lazyStart = 1 << 17;

    void allocate (double samples)
    {
        int size = 16;
        while ((double) size < samples + 8.0)
            size <<= 1;
        logicalMask = size - 1;
        w = 0;
        // (LYNX_LONGLINES_FULL=1: every line its whole ring, as before round 190px — the null test of the gate)
        static const bool full = std::getenv ("LYNX_LONGLINES_FULL") != nullptr;
        if (Grows && ! full && size > lazyStart && lazy.reserve ((std::size_t) size) && lazy.commit ((std::size_t) lazyStart))
        {
            plain.clear();
            plain.shrink_to_fit();
            buf = lazy.data();
            mask = lazyStart - 1;
            growAt = (unsigned) (lazyStart - growMargin);
            readHi = (double) (lazyStart - growMargin - 2);
            std::fill (buf, buf + lazyStart, 0.0f); // (touched here, off the audio thread: no page faults while it plays)
            return;
        }
        lazy = {};
        plain.assign ((std::size_t) size, 0.0f);
        buf = plain.data();
        mask = size - 1;
        growAt = ~0u;
        readHi = maxDelay();
    }
    bool empty() const noexcept { return buf == nullptr; }
    void clear() noexcept
    {
        if (buf != nullptr)
            std::fill (buf, buf + mask + 1, 0.0f);
        w = 0;
    }
    double maxDelay() const noexcept { return (double) logicalMask - 4.0; }
    void push (float x) noexcept
    {
        buf[(std::size_t) w] = x;
        w = (w + 1) & mask;
    }
    // round 190zk (exact sleep): n pushes of +0.0f into a line that holds only +0.0f (nothing heard since it was cleared):
    // only the write position moves
    void skip (int n) noexcept { w = (w + n) & mask; }
    // round 190zk: every sample the ring holds is +0.0f (every bit; the pages past a lazy ring's capacity were never written)
    bool allZero() const noexcept
    {
        if (buf == nullptr)
            return true;
        const auto half = (mask + 1) / 2;
        return fxsleep::zeros (buf, buf + half, half);
    }
    // x[n − d], d ≥ 1 (d ≤ 0 or past the logical size: as the full ring, which wraps)
    float tap (int d) const noexcept
    {
        if constexpr (Grows)
            if ((unsigned) (d - 1) >= growAt) [[unlikely]]
                grow (d);
        return buf[(std::size_t) ((w - d) & mask)];
    }
    float at (double d) const noexcept
    {
        if (buf == nullptr)
            return 0.0f;
        if constexpr (Grows)
        {
            // (the clamp's upper compare doubles as the check: `readHi` is maxDelay() once the ring is whole, else
            // what the capacity can read now; std::clamp's arithmetic otherwise, NaN included)
            d = std::max (d, 2.0);
            if (d > readHi) [[unlikely]]
            {
                d = std::min (d, maxDelay());
                grow ((int) d + 2);
            }
        }
        else
            d = std::clamp (d, 2.0, maxDelay());
        const auto i = (int) d;
        const auto t = (float) (d - (double) i);
        const auto xm1 = raw (i - 1), x0 = raw (i), x1 = raw (i + 1), x2 = raw (i + 2);
        const auto c1 = 0.5f * (x1 - xm1);
        const auto c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const auto c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
    // at() out of line, for reads that only happen while a time glides (round 190xs: the extra call sites otherwise made
    // the compiler stop inlining at() in the hot echo path, +3.5 % instructions at rest)
    [[gnu::noinline]] float atGliding (double d) const noexcept { return at (d); }
    // the samples the ring holds in RAM now (tests, the memory figures)
    std::size_t capacity() const noexcept { return buf == nullptr ? 0 : (std::size_t) mask + 1; }
    // round 190zq (exact sleep): whether a read at() of `d` could grow the ring (a lazy ring not whole yet, d past what
    // its capacity reads; NaN counts as yes). A skipped block whose reads all stay within leaves the ring as running it would.
    bool readGrows (double d) const noexcept { return buf != nullptr && mask != logicalMask && ! (d <= readHi); }

private:
    static constexpr int growMargin = 8; // (grows a little before a read reaches the ring's oldest sample)
    float raw (int d) const noexcept { return buf[(std::size_t) ((w - d) & mask)]; }
    // The ring's capacity made the next power of two that holds `d` back (d ≤ 0: the whole logical size), in place: the
    // older part of the ring, [w, capacity), moves to the end of the new one, so every delay up to the old capacity
    // reads what it read before; the part in between was never touched (zeros). Audio thread (no allocation).
    void grow (int d) const noexcept
    {
        const auto oldCap = mask + 1, full = logicalMask + 1;
        auto cap = oldCap;
        if (d <= 0 || d >= full - growMargin)
            cap = full;
        else
            while (cap < full && cap - growMargin <= d)
                cap <<= 1;
        if (cap <= oldCap || ! lazy.commit ((std::size_t) cap))
        {
            growAt = ~0u; // (already whole, or the system refused the memory: the ring stays as it is)
            readHi = maxDelay();
            return;
        }
        const auto tail = oldCap - w;
        std::memmove (buf + w + (cap - oldCap), buf + w, (std::size_t) tail * sizeof (float));
        std::fill (buf + w, buf + oldCap, 0.0f);
        mask = cap - 1;
        growAt = cap >= full ? ~0u : (unsigned) (cap - growMargin);
        readHi = cap >= full ? maxDelay() : (double) (cap - growMargin - 2);
    }

    // (mutable: a read may grow the ring; one instance is only ever used by one thread)
    mutable float* buf = nullptr;
    mutable int mask = 0;
    mutable unsigned growAt = ~0u; // a read of d with d − 1 ≥ this grows the ring first
    mutable double readHi = 0.0;   // at (d) with d above this grows the ring first (or clamps at maxDelay())
    int logicalMask = 0;
    int w = 0;
    mutable LazyFloats lazy;
    std::vector<float> plain; // (short lines, or when the system refuses the reservation)
};
using Line = DelayLine<false>;
using LongLine = DelayLine<true>;

// one-pole low-pass (impulse invariant); hp() = input − low-pass
struct OnePole
{
    float a = 1.0f, z = 0.0f;
    void set (double hz, double sr) noexcept { a = (float) (1.0 - std::exp (-twoPi * std::clamp (hz, 1.0, sr * 0.49) / sr)); }
    void open() noexcept { a = 1.0f; } // passes everything (the low-pass output is the input)
    float lp (float x) noexcept { return z += a * (x - z); }
    float hp (float x) noexcept { return x - lp (x); }
    void reset() noexcept { z = 0.0f; }
};

// 8th-order Butterworth low-pass (4 cookbook sections)
struct Butter8
{
    std::array<Biquad, 4> s;
    double hz = -1.0;
    void set (double f, double sr) noexcept
    {
        f = std::clamp (f, 20.0, sr * 0.45);
        if (std::abs (f - hz) < 0.5)
            return;
        hz = f;
        static constexpr double q[4] = { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
        const auto w0 = twoPi * f / sr, cw = std::cos (w0), sw = std::sin (w0);
        for (int k = 0; k < 4; ++k)
        {
            const auto alpha = sw / (2.0 * q[k]);
            const auto a0 = 1.0 + alpha;
            auto& b = s[(std::size_t) k];
            b.b0 = (1.0 - cw) * 0.5 / a0;
            b.b1 = (1.0 - cw) / a0;
            b.b2 = b.b0;
            b.a1 = -2.0 * cw / a0;
            b.a2 = (1.0 - alpha) / a0;
        }
    }
    float process (float x, int ch) noexcept
    {
        for (auto& b : s)
            x = b.process (x, ch);
        return x;
    }
    void reset() noexcept
    {
        for (auto& b : s)
            b.reset();
    }
};

// Saturation with unity small-signal gain: (tanh (k (x + b)) − tanh (k b)) / (k sech² (k b)). The bias b gives even
// harmonics (fitted to the measured 2nd / 3rd harmonic levels of each character, REA_rodada101 §3.3).
// round 190dl: log2 / exp2 to about 1e-5 (the measured tape stage's level law runs every sample): the exponent from the
// bits, a polynomial for the rest
// (x > 0, normal; no library call: the exponent and the mantissa straight from the bits)
inline double fastLog2 (double x) noexcept
{
    std::uint64_t b;
    std::memcpy (&b, &x, 8);
    const auto e = (int) ((b >> 52) & 0x7ff) - 1023;
    b = (b & 0x000fffffffffffffull) | 0x3ff0000000000000ull;
    double m;
    std::memcpy (&m, &b, 8); // x = m · 2^e, m in [1, 2)
    const auto t = (m - 1.4142135623730951) / (m + 1.4142135623730951); // atanh series around √2
    const auto t2 = t * t;
    return (double) e + 0.5 + 2.8853900817779268 * t * (1.0 + t2 * (1.0 / 3.0 + t2 * (1.0 / 5.0 + t2 * (1.0 / 7.0))));
}
inline double fastExp2 (double x) noexcept
{
    x = std::clamp (x, -1000.0, 1000.0);
    auto n = (int) x;
    n -= x < (double) n ? 1 : 0; // floor
    const auto f = (x - (double) n) * 0.69314718055994531; // e^f, f in [0, ln 2)
    const auto p = 1.0 + f * (1.0 + f * (0.5 + f * (1.0 / 6.0 + f * (1.0 / 24.0 + f * (1.0 / 120.0 + f * (1.0 / 720.0))))));
    const auto b = (std::uint64_t) (n + 1023) << 52;
    double s;
    std::memcpy (&s, &b, 8);
    return p * s;
}

// round 190dl: cookbook sections (core/Biquad.h's maths) run on both sides at once — a 2-double register per section
template <int N>
struct StereoSections
{
    double c[N][5] {}; // b0 b1 b2 a1 a2
    double z1[N][2] {}, z2[N][2] {};
    void set (int k, const Biquad& q) noexcept
    {
        c[k][0] = q.b0; c[k][1] = q.b1; c[k][2] = q.b2; c[k][3] = q.a1; c[k][4] = q.a2;
    }
    void reset() noexcept
    {
        for (int k = 0; k < N; ++k)
            z1[k][0] = z1[k][1] = z2[k][0] = z2[k][1] = 0.0;
    }
    void process (float& l, float& r) noexcept
    {
       #if LYNX_BIQUAD_SSE2
        auto x = _mm_set_pd ((double) r, (double) l);
        for (int k = 0; k < N; ++k)
        {
            const auto s1 = _mm_loadu_pd (z1[k]), s2 = _mm_loadu_pd (z2[k]);
            const auto y = _mm_add_pd (_mm_mul_pd (_mm_set1_pd (c[k][0]), x), s1);
            _mm_storeu_pd (z1[k], _mm_add_pd (_mm_sub_pd (_mm_mul_pd (_mm_set1_pd (c[k][1]), x), _mm_mul_pd (_mm_set1_pd (c[k][3]), y)), s2));
            _mm_storeu_pd (z2[k], _mm_sub_pd (_mm_mul_pd (_mm_set1_pd (c[k][2]), x), _mm_mul_pd (_mm_set1_pd (c[k][4]), y)));
            x = y;
        }
        double out[2];
        _mm_storeu_pd (out, x);
        l = (float) out[0];
        r = (float) out[1];
       #else
        double xl = l, xr = r;
        for (int k = 0; k < N; ++k)
        {
            const auto yl = c[k][0] * xl + z1[k][0], yr = c[k][0] * xr + z1[k][1];
            z1[k][0] = c[k][1] * xl - c[k][3] * yl + z2[k][0];
            z1[k][1] = c[k][1] * xr - c[k][3] * yr + z2[k][1];
            z2[k][0] = c[k][2] * xl - c[k][4] * yl;
            z2[k][1] = c[k][2] * xr - c[k][4] * yr;
            xl = yl;
            xr = yr;
        }
        l = (float) xl;
        r = (float) xr;
       #endif
    }
};

struct Shaper
{
    float k = 0.5f, b = 0.0f, t0 = 0.0f, g = 1.0f;
    void set (float kk, float bb) noexcept
    {
        k = kk;
        b = bb;
        t0 = std::tanh (k * b);
        g = 1.0f / (k * (1.0f - t0 * t0));
    }
    float operator() (float x) const noexcept { return (std::tanh (k * (x + b)) - t0) * g; }
};

// xorshift noise, uniform in [−1, 1)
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

struct Noise
{
    std::uint32_t s = 0x9e3779b9u;
    float next() noexcept
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float) ((double) s / 2147483648.0 - 1.0);
    }
};

// smooth random LFO (cosine interpolation between random points `rate` times per second), about unit rms
struct RandomLfo
{
    Noise noise;
    double phase = 1.0;
    float from = 0.0f, to = 0.0f;
    void seed (std::uint32_t s) noexcept
    {
        noise.s = s == 0 ? 1u : s;
        from = noise.next();
        to = noise.next();
        phase = 0.0;
    }
    float next (double rate, double sr) noexcept
    {
        phase += rate / sr;
        if (phase >= 1.0)
        {
            phase = wrapPhase (phase); // (round 191g-A: − floor, exact)
            from = to;
            to = noise.next();
        }
        const auto u = (float) (0.5 - 0.5 * std::cos (pi * phase));
        return 2.1f * (from + (to - from) * u);
    }
    // round 190zk (exact sleep): next()'s state step without its value (the same operations on phase, from, to and noise)
    void advance (double rate, double sr) noexcept
    {
        phase += rate / sr;
        if (phase >= 1.0)
        {
            phase = wrapPhase (phase); // (round 191g-A: − floor, exact)
            from = to;
            to = noise.next();
        }
    }
};

// 90° phase-difference allpass pair (the published 8th-order IIR design, Niemitalo): re / im of the analytic signal
struct Hilbert
{
    static constexpr float a[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
    static constexpr float b[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
    std::array<float, 4> ax1 {}, ax2 {}, ay1 {}, ay2 {}, bx1 {}, bx2 {}, by1 {}, by2 {};
    float delayed = 0.0f;

    static float stage (float k, float x, float& x1, float& x2, float& y1, float& y2) noexcept
    {
        const auto y = k * k * (x + y2) - x2;
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        return y;
    }
    void analytic (float x, float& re, float& im) noexcept
    {
        auto u = x, v = x;
        for (std::size_t k = 0; k < 4; ++k)
        {
            u = stage (a[k], u, ax1[k], ax2[k], ay1[k], ay2[k]);
            v = stage (b[k], v, bx1[k], bx2[k], by1[k], by2[k]);
        }
        re = delayed;
        im = v;
        delayed = u;
    }
    void reset() noexcept { *this = Hilbert {}; }
};

// single-sideband frequency shifter (shift in Hz, either sign)
struct Shifter
{
    Hilbert h;
    double phase = 0.0;
    float process (float x, double hz, double sr) noexcept
    {
        float up = 0.0f, down = 0.0f;
        both (x, hz, sr, up, down);
        return up;
    }
    // the input shifted by +hz and by −hz (the two sidebands of the same analytic signal)
    void both (float x, double hz, double sr, float& up, float& down) noexcept
    {
        float re = 0.0f, im = 0.0f;
        h.analytic (x, re, im);
        const auto c = (float) std::cos (twoPi * phase), s = (float) std::sin (twoPi * phase);
        phase += hz / sr;
        phase = wrapPhase (phase); // (round 191g-A: − floor, exact)
        up = re * c + im * s;
        down = re * c - im * s;
    }
    void reset() noexcept
    {
        h.reset();
        phase = 0.0;
    }
};

// delay-line pitch shifter: two taps sweeping a window, crossfaded with sin² / cos² (the classic rotating-tape idea)
struct PitchShifter
{
    Line line;
    double phase = 0.0;
    double window = 2400.0;
    void prepare (double sr)
    {
        window = 0.05 * sr;
        line.allocate (window * 2.0 + 16.0);
    }
    void reset() noexcept
    {
        line.clear();
        phase = 0.0;
    }
    // round 190zq (exact sleep): process (+0.0f, ratio)'s state step on a line of zeros (its value is +0.0f): the phase
    void restPhase (double ratio) noexcept
    {
        phase += (1.0 - ratio) / window;
        phase = wrapPhase (phase); // (round 191g-A: − floor, exact)
    }
    float process (float x, double ratio) noexcept
    {
        line.push (x);
        phase += (1.0 - ratio) / window;
        phase = wrapPhase (phase); // (round 191g-A: − floor, exact)
        float y = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            auto p = phase + 0.5 * k;
            p = wrapPhase (p); // (round 191g-A: − floor, exact)
            const auto g = (float) std::sin (pi * p);
            y += g * g * line.at (3.0 + p * window);
        }
        return y;
    }
};

// Schroeder allpass with a fractional delay
struct Allpass
{
    Line line;
    float process (float x, double d, float g) noexcept
    {
        const auto v = line.at (d);
        const auto u = x + g * v;
        line.push (u);
        return v - g * u;
    }
};

// first-order allpass (phaser stage)
struct Ap1
{
    float z = 0.0f;
    float process (float x, float a) noexcept
    {
        const auto y = a * x + z;
        z = x - a * y;
        return y;
    }
};

// smoothing of a control value toward a target (one pole, time constant in seconds)
struct Glide
{
    double value = -1.0;
    double next (double target, double seconds, double sr) noexcept
    {
        if (value < 0.0)
            value = target;
        if (value == target) // (round 190xo: at rest the step is 0: the same value, without the work)
            return value;
        // (round 190ok: the coefficient kept while the time and the rate stay: it was an exp per sample; the same value)
        if (seconds != lastSeconds || sr != lastSr)
        {
            lastSeconds = seconds;
            lastSr = sr;
            lastA = 1.0 - std::exp (-1.0 / std::max (1.0, seconds * sr));
        }
        value += (target - value) * lastA;
        return value;
    }
    // the same glide with its change limited to ±maxStep per call (round 190xo: a delay time read per sample then moves
    // the read head at 1 ± maxStep times the tape speed at most, as a tape's capstan would)
    double nextBounded (double target, double seconds, double sr, double maxStep) noexcept
    {
        if (value < 0.0)
            value = target;
        if (value == target)
            return value;
        if (seconds != lastSeconds || sr != lastSr)
        {
            lastSeconds = seconds;
            lastSr = sr;
            lastA = 1.0 - std::exp (-1.0 / std::max (1.0, seconds * sr));
        }
        value += std::clamp ((target - value) * lastA, -maxStep, maxStep);
        return value;
    }
    // round 190xs: nextBounded that lands on the target once within 1/1000 sample (a one-pole never reaches it exactly), so
    // a delay read at rest goes back to the whole-sample tap and plays exactly as an unmoved time
    double nextLanding (double target, double seconds, double sr, double maxStep) noexcept
    {
        nextBounded (target, seconds, sr, maxStep);
        if (std::abs (value - target) < 1.0e-3)
            value = target;
        return value;
    }
    double lastSeconds = -1.0, lastSr = -1.0, lastA = 0.0;
};

float softLimit (float x) noexcept { return 2.0f * std::tanh (0.5f * x); } // unity small-signal, bounded at ±2

std::string fmt (const char* f, double v)
{
    char b[64];
    std::snprintf (b, sizeof (b), f, v);
    return b;
}

std::string hzText (double f) { return f >= 1000.0 ? fmt ("%.2f kHz", f / 1000.0) : fmt ("%.0f Hz", f); }
std::string msText (double ms) { return ms >= 1000.0 ? fmt ("%.2f s", ms / 1000.0) : fmt (ms < 10.0 ? "%.2f ms" : "%.1f ms", ms); }
std::string pct (double v) { return fmt ("%.0f%%", v); }

const char* const noteNames[10] = { "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1/1", "2/1", "4/1", "8/1" };
} // namespace

void equalPowerMix (float m, float& dry, float& wet) noexcept
{
    const auto a = 0.5 * pi * (double) clamp01 (m);
    dry = (float) std::cos (a);
    wet = (float) std::sin (a);
    if (m <= 0.0f)
        wet = 0.0f;
    if (m >= 1.0f)
        dry = 0.0f;
}

// =====================================================================================================================
// Echoform
// =====================================================================================================================
namespace echoform
{
namespace
{
constexpr std::array<std::pair<double, double>, 7> timeLaw { { { 0.0, 0.0 }, { 0.5, 500.0 }, { 0.76, 1000.0 }, { 0.82, 1500.0 },
                                                               { 0.88, 3000.0 }, { 0.94, 6000.0 }, { 1.0, 20000.0 } } };
} // namespace

double timeMs (float v) noexcept
{
    const auto x = (double) clamp01 (v);
    for (std::size_t i = 1; i < timeLaw.size(); ++i)
        if (x <= timeLaw[i].first)
        {
            const auto [x0, y0] = timeLaw[i - 1];
            const auto [x1, y1] = timeLaw[i];
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
        }
    return 20000.0;
}

float timeValue (double ms) noexcept
{
    ms = std::clamp (ms, 0.0, 20000.0);
    for (std::size_t i = 1; i < timeLaw.size(); ++i)
        if (ms <= timeLaw[i].second)
        {
            const auto [x0, y0] = timeLaw[i - 1];
            const auto [x1, y1] = timeLaw[i];
            return (float) (x0 + (x1 - x0) * (ms - y0) / (y1 - y0));
        }
    return 1.0f;
}

int syncKind (float v) noexcept { return std::clamp ((int) std::floor (clamp01 (v) * 4.0f + 1e-4f) - 1, 0, 3); }
int noteIndex (float v) noexcept { return std::clamp ((int) std::floor (clamp01 (v) * 10.0f + 1e-4f), 0, 9); }

double noteBeats (int index, int kind) noexcept
{
    const auto beats = std::pow (2.0, (double) std::clamp (index, 0, 9) - 4.0); // 1/64 = 1/16 of a quarter … 8/1 = 32
    return kind == 2 ? beats * 1.5 : kind == 3 ? beats * 2.0 / 3.0 : beats;
}

double sideMs (const EffectParams& p, bool right, double bpm) noexcept
{
    const auto kind = syncKind (p[right ? syncR : syncL]);
    if (kind == 0)
        return timeMs (p[right ? timeR : timeL]);
    bpm = tempoFor (p, bpm);
    return std::min (20000.0, noteBeats (noteIndex (p[right ? noteR : noteL]), kind) * 60000.0 / bpm);
}

double bpmOf (float v) noexcept { return 30.0 + 270.0 * (double) clamp01 (v); }
float bpmValue (double bpm) noexcept { return (float) std::clamp ((bpm - 30.0) / 270.0, 0.0, 1.0); }

// round 137: Rhythm mode. Measured black-box on EchoBoy (REA_rodada137 §2, impulses at 60 and 120 BPM): `repeats`
// evenly spaced slots (slot 0 = the input itself, not heard on the first pass), levels falling by `decay` dB from the
// first slot to the last one that fits, equal-power normalised over those slots (1 / √slots with no decay); the
// pattern spans 2 beats whatever the spacing (taps past it are dropped) and the feedback replays it every 2 beats.
int eraOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * 2.0f), 0, 2); }

// round 137 [EXEC] ValhallaDelay demo, first repeat of an impulse (300 ms, no feedback / modulation), Past → Present
// → Future: Tape 8 kHz −10.1 / −7.1 / −6.5 dB, Digital 12 kHz −44.9 / −6.6 / −6.3, LoFi 8 kHz −10.0 / −5.3 / −1.8,
// BBD 4 kHz −27 / −17 / −8, Analog 8 kHz rises by 13 / 24 dB; HiFi and Clarity unchanged. Fitted as cut-off factors
// on the mode's loop low-pass (the 2-pole tape roll-off, the steep BBD / analog / digital filters).
double eraBandwidth (Mode m, int e) noexcept
{
    e = std::clamp (e, 0, 2);
    if (e == 0)
        return 1.0;
    switch (m)
    {
        case Mode::tape: return e == 1 ? 1.13 : 1.27;
        case Mode::lofi: return e == 1 ? 1.45 : 2.2;
        case Mode::bucket: return e == 1 ? 1.25 : 1.6;
        case Mode::analog: return e == 1 ? 1.45 : 2.0;
        case Mode::digital: return e == 1 ? 1.65 : 1.8;
        default: return 1.0;
    }
}

int rhythmRepeatsOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * 15.0f), 0, 15) + 1; }
double rhythmDecayDb (float v) noexcept { return 40.0 * (double) clamp01 (v); }
int rhythmBeatsOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * 7.0f), 0, 7) + 1; }

double rhythmSpacingMs (const EffectParams& p, double bpm) noexcept
{
    const auto kind = syncKind (p[rhythmSync]);
    if (kind == 0)
        return std::max (1.0, timeMs (p[rhythmTime]));
    return std::max (1.0, noteBeats (noteIndex (p[rhythmNote]), kind) * 60000.0 / tempoFor (p, bpm));
}

double rhythmLengthMs (const EffectParams& p, double bpm) noexcept
{
    return std::min (19000.0, (double) rhythmBeatsOf (p[rhythmLength]) * 60000.0 / tempoFor (p, bpm));
}

double inputLevelDb (float v) noexcept { return 48.0 * ((double) clamp01 (v) - 0.5); }
double loopEqDb (float v) noexcept { return 36.0 * ((double) clamp01 (v) - 0.5); }
int modShapeOf (float v) noexcept { return std::clamp ((int) (clamp01 (v) * 5.0f), 0, 4); }
int modSyncOf (float v) noexcept { return std::clamp ((int) (clamp01 (v) * 7.0f), 0, 6); }
double modSyncBeats (int index) noexcept
{
    static constexpr double beats[7] = { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
    return beats[std::clamp (index, 0, 6)];
}

// round 144: the rhythm editor's laws (LYNX's own [model]; Even keeps the measured round-137 law)
RhythmEdit rhythmEditOf (float v) noexcept
{
    v = clamp01 (v);
    return v < 1.0f / 3.0f ? RhythmEdit::even : (v < 2.0f / 3.0f ? RhythmEdit::free : RhythmEdit::grid);
}
int rhythmGridOf (float v) noexcept { return std::clamp ((int) (clamp01 (v) * 6.0f), 0, 5); }
double rhythmGridBeats (int index) noexcept { return 2.0 / (double) (1 << std::clamp (index, 0, 5)); }
RhythmShape rhythmShapeOf (float v) noexcept { return (RhythmShape) std::clamp ((int) (clamp01 (v) * 5.0f), 0, 4); }

double rhythmShapeDb (RhythmShape shape, double decayDb, double u) noexcept
{
    u = std::clamp (u, 0.0, 1.0);
    switch (shape)
    {
        case RhythmShape::reverse: return -decayDb * (1.0 - u);                 // the last slot loudest
        case RhythmShape::swell: return -decayDb * std::abs (1.0 - 2.0 * u);    // quiet ends, the middle loudest
        case RhythmShape::fade: // a straight fade in level (not in dB) down to −decay at the last slot
        {
            const auto end = std::pow (10.0, -decayDb / 20.0);
            return 20.0 * std::log10 (std::max (1.0e-6, 1.0 - (1.0 - end) * u));
        }
        case RhythmShape::nonlin: return -decayDb * u * u * u;                  // holds, then falls steeply
        case RhythmShape::decay: default: return -decayDb * u;                  // the measured law
    }
}

double rhythmTapMs (const EffectParams& p, int k, double bpm) noexcept
{
    const auto length = rhythmLengthMs (p, bpm);
    const auto beatMs = 60000.0 / tempoFor (p, bpm);
    auto ms = (double) clamp01 (p[rhythmTime1 + std::clamp (k, 0, 14)]) * length;
    if (rhythmEditOf (p[rhythmEdit]) == RhythmEdit::grid)
    {
        const auto step = rhythmGridBeats (rhythmGridOf (p[rhythmGrid])) * beatMs;
        ms = std::round (ms / step) * step;
        if (ms >= length - 0.5) // the pattern end is where it starts again: the last grid line before it
            ms = std::floor ((length - 0.5) / step) * step;
        if (ms < 0.5)
            ms = std::min (step, std::floor ((length - 0.5) / step) * step);
    }
    return std::clamp (ms, 1.0, std::max (1.0, length - 1.0));
}

float rhythmTimeValue (const EffectParams& p, double ms, double bpm) noexcept
{
    const auto length = rhythmLengthMs (p, bpm);
    if (rhythmEditOf (p[rhythmEdit]) == RhythmEdit::grid)
    {
        const auto step = rhythmGridBeats (rhythmGridOf (p[rhythmGrid])) * 60000.0 / tempoFor (p, bpm);
        ms = std::max (step, std::round (ms / step) * step);
    }
    return clamp01 ((float) (ms / std::max (1.0, length)));
}

// the pattern without allocating (the audio thread): up to 15 heard taps, returns their count
int rhythmPattern (const EffectParams& p, double bpm, std::array<RhythmTap, 16>& taps, double& slot0) noexcept
{
    const auto spacing = rhythmSpacingMs (p, bpm), length = rhythmLengthMs (p, bpm);
    const auto edit = rhythmEditOf (p[rhythmEdit]);
    // Even: the slots that fit in the length (measured); Free / Grid: every tap sits inside the length by construction
    const auto slots = edit == RhythmEdit::even
                           ? std::clamp (std::min (rhythmRepeatsOf (p[rhythmRepeats]), (int) std::floor (length / spacing + 1e-6) + 1), 1, 16)
                           : rhythmRepeatsOf (p[rhythmRepeats]);
    const auto decay = rhythmDecayDb (p[rhythmDecay]);
    const auto shape = rhythmShapeOf (p[rhythmShape]);
    std::array<double, 16> g {};
    double power = 0.0;
    for (int k = 0; k < slots; ++k)
    {
        g[(std::size_t) k] = slots > 1 ? std::pow (10.0, rhythmShapeDb (shape, decay, (double) k / (double) (slots - 1)) / 20.0) : 1.0;
        power += g[(std::size_t) k] * g[(std::size_t) k];
    }
    const auto norm = 1.0 / std::sqrt (power);
    slot0 = g[0] * norm;
    for (int k = 1; k < slots; ++k)
        taps[(std::size_t) (k - 1)] = { edit == RhythmEdit::even ? spacing * (double) k : rhythmTapMs (p, k - 1, bpm),
                                        g[(std::size_t) k] * norm * (double) clamp01 (p[rhythmTap1 + k - 1]) };
    return slots - 1;
}

namespace
{
#ifndef TR_NOOP
 #define TR_NOOP(text) text // marks a literal for translation (tools/i18n_keys.py scans core too)
#endif
// LYNX's own tap patterns (positions in grid steps, levels 0 … 1); written for Echoform, not taken from any product
struct RhythmPreset
{
    const char* name;
    int beats;   // pattern length
    int grid;    // 0 … 5 = 1/2 … 1/64; −1 = Free times given in beats
    std::array<double, 15> at;
    std::array<float, 15> level;
    int count;
};
constexpr float F = 1.0f;
const RhythmPreset rhythmPresets[] {
    { TR_NOOP ("Gallop"), 2, 3, { 2, 3, 6, 7 }, { 0.8f, F, 0.8f, F }, 4 },
    { TR_NOOP ("Offbeat eighths"), 2, 2, { 1, 3 }, { F, F }, 2 },
    { TR_NOOP ("Dotted bounce"), 2, 3, { 3, 6 }, { F, 0.75f }, 2 },
    { TR_NOOP ("Tresillo"), 4, 2, { 3, 6 }, { F, F }, 2 },
    { TR_NOOP ("Son clave 3-2"), 8, 2, { 3, 6, 10, 12 }, { F, F, 0.85f, 0.85f }, 4 },
    { TR_NOOP ("Rumba clave"), 8, 2, { 3, 7, 10, 12 }, { F, F, 0.85f, 0.85f }, 4 },
    { TR_NOOP ("Ghost sixteenths"), 2, 3, { 1, 2, 3, 5, 6, 7 }, { 0.35f, F, 0.35f, 0.35f, F, 0.35f }, 6 },
    { TR_NOOP ("Stutter"), 1, 4, { 1, 2, 3, 4, 5, 6 }, { F, 0.9f, 0.8f, 0.7f, 0.6f, 0.5f }, 6 },
    { TR_NOOP ("Build-up"), 2, 3, { 4, 6, 7 }, { 0.45f, 0.7f, F }, 3 },
    { TR_NOOP ("Triplet roll"), 2, -1, { 1.0 / 3.0, 2.0 / 3.0, 1.0, 4.0 / 3.0, 5.0 / 3.0 }, { F, 0.85f, 0.7f, 0.85f, F }, 5 },
    { TR_NOOP ("Swing eighths"), 2, -1, { 2.0 / 3.0, 1.0, 5.0 / 3.0 }, { 0.7f, F, 0.7f }, 3 },
    { TR_NOOP ("Long and short"), 8, 2, { 3, 4, 11, 12 }, { F, 0.5f, F, 0.5f }, 4 },
};
} // namespace

int rhythmPresetCount() noexcept { return (int) std::size (rhythmPresets); }
const char* rhythmPresetName (int index) noexcept
{
    return index >= 0 && index < rhythmPresetCount() ? rhythmPresets[index].name : "";
}

std::vector<std::pair<int, float>> rhythmPresetEdits (int index)
{
    std::vector<std::pair<int, float>> e;
    if (index < 0 || index >= rhythmPresetCount())
        return e;
    const auto& r = rhythmPresets[index];
    const auto grid = r.grid < 0 ? 3 : r.grid;
    e.push_back ({ rhythm, 1.0f });
    e.push_back ({ rhythmEdit, r.grid < 0 ? 0.5f : 1.0f });
    e.push_back ({ rhythmGrid, ((float) grid + 0.5f) / 6.0f });
    e.push_back ({ rhythmLength, (float) (r.beats - 1) / 7.0f });
    e.push_back ({ rhythmRepeats, (float) r.count / 15.0f }); // count taps = count + 1 slots
    for (int k = 0; k < 15; ++k)
    {
        const auto beatsAt = k < r.count ? (r.grid < 0 ? r.at[(std::size_t) k] : r.at[(std::size_t) k] * rhythmGridBeats (r.grid))
                                         : (double) r.beats * (double) (k + 1) / 16.0;
        e.push_back ({ rhythmTime1 + k, clamp01 ((float) (beatsAt / (double) r.beats)) });
        e.push_back ({ rhythmTap1 + k, k < r.count ? r.level[(std::size_t) k] : 1.0f });
    }
    return e;
}

std::vector<std::pair<int, float>> rhythmFreeFromEven (const EffectParams& p, double bpm)
{
    std::vector<std::pair<int, float>> e;
    const auto length = rhythmLengthMs (p, bpm);
    const auto spacing = rhythmSpacingMs (p, bpm);
    const auto heard = (int) rhythmTaps (p, bpm).size();
    e.push_back ({ rhythmEdit, 0.5f });
    e.push_back ({ rhythmRepeats, (float) heard / 15.0f });
    for (int k = 0; k < heard; ++k)
        e.push_back ({ rhythmTime1 + k, clamp01 ((float) (spacing * (double) (k + 1) / std::max (1.0, length))) });
    return e;
}

std::vector<RhythmTap> rhythmTaps (const EffectParams& p, double bpm, double* slot0)
{
    std::array<RhythmTap, 16> taps {};
    double first = 0.0;
    const auto n = rhythmPattern (p, bpm, taps, first);
    if (slot0 != nullptr)
        *slot0 = first;
    return { taps.begin(), taps.begin() + n };
}
double tempoFor (const EffectParams& p, double projectBpm) noexcept
{
    if (p[tempoSource] >= 0.5f)
        return bpmOf (p[ownBpm]);
    return projectBpm > 1.0 ? projectBpm : 120.0;
}

std::vector<std::pair<int, float>> linkedEdit (const EffectParams& p, int param, float value)
{
    std::vector<std::pair<int, float>> out { { param, value } };
    if (p[filterLink] < 0.5f || (param != lowCut && param != highCut))
        return out;
    const auto hzOf = [] (int which, float v) { return which == lowCut ? lowCutHz (v) : highCutHz (v); };
    const auto ratio = hzOf (param, value) / std::max (1.0, hzOf (param, p[(std::size_t) param]));
    const auto other = param == lowCut ? highCut : lowCut;
    const auto hz = hzOf (other, p[(std::size_t) other]) * ratio;
    const auto v = other == lowCut ? (hz - 10.0) / 1990.0 : (hz - 200.0) / 19800.0;
    out.push_back ({ other, (float) std::clamp (v, 0.0, 1.0) });
    return out;
}

int nearestPrime (int samples) noexcept
{
    const auto isPrime = [] (int n) {
        if (n < 2) return false;
        if (n % 2 == 0) return n == 2;
        for (int k = 3; k * k <= n; k += 2)
            if (n % k == 0) return false;
        return true;
    };
    samples = std::max (2, samples);
    for (int d = 0;; ++d)
    {
        if (isPrime (samples - d)) return samples - d;
        if (isPrime (samples + d)) return samples + d;
    }
}

double feedbackGain (float v) noexcept { return 2.0 * clamp01 (v); }

// round 190ly [EXEC]: the ValhallaDelay role's loop laws (echoform::valhallaLaw), fitted by the lab on refcap030's
// ValhallaDelay captures (black-box; /mnt/e/lynx-work/valhalla2_190ly, docs/analise/REA_rodada190ly.md §2).
// fbDb: the loop gain correction (dB) at the knob values vdKnots (linear between); diffLen: the loop
// diffusers' lengths × this; diffGain: their all-pass gain at Diffusion 100 %; diffComp: the share of their delay read
// back out of the echo time (the reference keeps the time: its diffused echo spreads around it)
constexpr int vdKnotCount = 9;
constexpr double vdKnots[vdKnotCount] = { 0.0, 0.2, 0.35, 0.40, 0.5, 0.6, 0.7, 0.8, 1.0 }; // Feedback knob (× 2 = %)
struct VdLaw
{
    double fbDb[vdKnotCount];
    double diffLen, diffGain, diffComp;
};
static const VdLaw& vdLaw() noexcept
{
    static const VdLaw law = [] {
        // Feedback 100 %: −1.1 dB a pass (the reference fades 1.5 dB a pass in energy where the tape loop grew; −1.0 … −1.2 score
        // alike, −0.8 / −1.5 / −2 lower); 70 % (round 190dl's fit) and 160 % (the same growth as the reference) need none.
        // The diffusers 3.5 × as long at 0.8 × Diffusion, read inside the echo time: the first echo's energy spreads from
        // −88 to +203 ms around it at Diffusion 80 % (the reference −88 … +253 ms; without the law +12 … +62 ms: always late)
        // Round 190mb: the probe renders at 80 / 90 / 95 / 100 / 105 / 110 / 120 / 140 % (round 190ly's script, refcap030's
        // host; base S1, Diffusion 20 %) showed Echoform fading 0.4 … 0.9 dB a pass slower than the reference at every one
        // of them; at 105 … 120 % it held or grew where the reference faded 0.7 … 1.1 dB a pass (impulses +4 … +15 dB
        // loud). Up to 100 % the law stays (a deeper cut there, −1.3 / −1.5 dB at 80 / 100 %, took refcap182 / tp172d's S2
        // at 80 % and a pairs file down: their other settings fade faster); over it the cut holds −1.1 dB to 120 % and
        // eases to 0 by 160 % (knot 80 % = the old line's value there)
        VdLaw r { { 0.0, 0.0, 0.0, -1.1 / 3.0, -1.1, -1.1, -0.5, 0.0, 0.0 }, 3.5, 0.8, 1.0 };
       #ifdef LYNX_VD_FIT
        if (const char* v = std::getenv ("VD_FB"))
            std::sscanf (v, "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &r.fbDb[0], &r.fbDb[1], &r.fbDb[2], &r.fbDb[3], &r.fbDb[4], &r.fbDb[5],
                         &r.fbDb[6], &r.fbDb[7], &r.fbDb[8]);
        if (const char* v = std::getenv ("VD_DIFF"))
            std::sscanf (v, "%lf,%lf,%lf", &r.diffLen, &r.diffGain, &r.diffComp);
       #endif
        r.diffLen = std::clamp (r.diffLen, 0.25, 3.6); // (the diffusers' lines hold 50 ms)
        return r;
    }();
    return law;
}
double valhallaLoopDb (float v) noexcept
{
    const auto x = (double) clamp01 (v);
    int i = 0;
    while (i < vdKnotCount - 2 && x > vdKnots[i + 1])
        ++i;
    const auto& k = vdLaw().fbDb;
    return k[i] + (k[i + 1] - k[i]) * (x - vdKnots[i]) / (vdKnots[i + 1] - vdKnots[i]);
}
double modRateHz (float v) noexcept { return 0.01 + 9.99 * std::pow ((double) clamp01 (v), 2.3277); }
double shiftHz (float v) noexcept { return 1000.0 * signedPow (bipolar (v), 5.0); }
double shiftDetuneHz (float v) noexcept { return 10.0 * signedPow (bipolar (v), 2.5); }
double pitchSemis (float v) noexcept { return 24.0 * bipolar (v); }
double lowCutHz (float v) noexcept { return 10.0 + 1990.0 * clamp01 (v); }
double highCutHz (float v) noexcept { return 200.0 + 19800.0 * clamp01 (v); }
double outputDb (float v) noexcept { return -18.0 + 36.0 * clamp01 (v); }

// round 190kw: the line law's read filter. A Kaiser-windowed sinc per rate, its half length, cutoff (of Nyquist) and
// window fitted [EXEC] on the first echo of refcap030 / refcap182's Timeless 3 impulse renders (D, 350 ms, feedback 0),
// with the line's 15.5 Hz low cut in the model; the residual is 44 … 49 dB under the echo. Other rates take the nearest.
int lineLawKernel (double rate, std::array<float, 33>& taps) noexcept
{
    struct Fit { double sr; int half; double cutoff, beta; };
    static constexpr Fit fits[] { { 44100.0, 12, 0.94, 11.0 }, { 48000.0, 8, 0.9175, 9.5 }, { 96000.0, 4, 0.8625, 6.5 } };
    const Fit* f = &fits[0];
    for (const auto& c : fits)
        if (std::abs (std::log (rate / c.sr)) < std::abs (std::log (rate / f->sr)))
            f = &c;
    const auto bessel0 = [] (double x) {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 32; ++k)
        {
            term *= (x * 0.5 / k) * (x * 0.5 / k);
            sum += term;
        }
        return sum;
    };
    taps.fill (0.0f);
    double total = 0.0;
    std::array<double, 33> h {};
    for (int k = -f->half; k <= f->half; ++k)
    {
        const double x = f->cutoff * k;
        const double sinc = k == 0 ? 1.0 : std::sin (pi * x) / (pi * x);
        const double r = (double) k / f->half;
        const double w = bessel0 (f->beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (f->beta);
        h[(std::size_t) (k + f->half)] = sinc * w;
        total += sinc * w;
    }
    for (int k = 0; k <= 2 * f->half; ++k)
        taps[(std::size_t) k] = (float) (h[(std::size_t) k] / total);
    return f->half;
}
int hybridOf (float v) noexcept { return v < 0.25f ? 0 : (v < 0.75f ? 1 : 2); }
int tapeVoicingOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * tapeVoicingCount), 0, tapeVoicingCount); }
float tapeVoicingValue (int k) noexcept { return (float) std::clamp (k, 0, tapeVoicingCount) / (float) tapeVoicingCount; }
const char* tapeVoicingName (int k) noexcept
{
    static const char* names[tapeVoicingCount + 1] { "off", "ping-pong tape", "studio tape", "studio tape (hot)" };
    return names[std::clamp (k, 0, tapeVoicingCount)];
}
float hybridValue (int h) noexcept { return h <= 0 ? 0.0f : (h == 1 ? 0.5f : 1.0f); }
double hybridFilterHz (float v) noexcept { return 10.0 * std::pow (2400.0, std::clamp ((double) v, 0.0, 1.0)); }
float hybridFilterValue (double hz) noexcept { return (float) std::clamp (std::log (std::max (hz, 10.0) / 10.0) / std::log (2400.0), 0.0, 1.0); }

// ---- round 147: the echo voicings, the saturation curves and Multiply (REA_rodada147a) ---------------------------
// [EXEC] each voicing is one of EchoBoy's 31 factory styles measured black-box on the official trial (Single, 250 ms,
// mix 100 %, its Saturation at 0 / 6 / 12 / 18 / 24): the first echo's tone and the tone of every further pass (white
// noise bursts, 1/3-octave power ratios: rep 1 = output tone × loop tone, rep 2 / rep 1 = feedback × loop tone),
// the steady-sine gain / 2nd / 3rd harmonic over −40 … 0 dBFS, the pitch wobble of a steady 1 kHz echo and the
// impulse's spread. LYNX's model (our own code): write path = saturation → loop tone, read path = output tone; the
// tones are RBJ biquads fitted to the measured curves (≤ 0.3 dB rms), the saturation either a knee shaper
// x / (1 + |x|^p)^(1/p) with a bias b (even harmonics) between a drive and a gain, or a compressor (the dynamic
// styles: ratio, threshold, make-up per Saturation step; attack 4 ms, release 120 ms from level steps), linear
// in dB between the measured Saturation steps; the wobble a sine (or smooth random) delay modulation of the measured
// depth (cents rms) and rate.
namespace
{
struct VoicingData
{
    const char* name;
    float outGain;                 // dB
    int outHp, outLp;              // cascaded 2nd-order high / low passes (0 … 2 / 0 … 4)
    float hpHz, hpQ, lpHz, lpQ;
    float pkHz[3], pkDb[3], pkQ[3];
    float lsHz, lsDb, lpkHz, lpkDb, lpkQ; // the loop tone: a low shelf, a bell
    int loopLp;                    // and 0 … 2 low passes
    float loopLpHz, loopLpQ;
    int comp;                      // 0 = the shaper, 1 = the compressor
    float p, b, driveDb[5], gainDb[5];
    float ratio, thresholdDb[5], makeupDb[5];
    float wobbleCents, wobbleHz;
    int wobbleRandom;              // 0 = sine, 1 = smooth random, 2 = triangle (round 150)
    float wobblePhase;             // the right side's LFO phase offset (turns)
    float diffusion;               // 0 … 1, Echoform's diffusion amount
};
const VoicingData voicingTable[voicingCount] {
#include "core/EchoVoicings.inc"
};
// the saturation types: the measured curve of a representative style (clean digital, studio tape, valve tape,
// broadcast FM's compressor, fuzzed, squashed) — LYNX names
constexpr int satTypeSource[satTypeCount] { 15, 1, 4, 12, 25, 24 };

const VoicingData& voicingData (int k) noexcept { return voicingTable[std::clamp (k - 1, 0, voicingCount - 1)]; }
const VoicingData& satTypeData (int type) noexcept { return voicingTable[satTypeSource[std::clamp (type - 1, 0, satTypeCount - 1)]]; }

// a value of the five-step table (Saturation 0, 6, 12, 18, 24 dB), linear in between
double satStep (const float* table, double driveDb) noexcept
{
    const auto t = std::clamp (driveDb, 0.0, 24.0) / 6.0;
    const auto i = std::min (3, (int) t);
    return (double) table[i] + ((double) table[i + 1] - (double) table[i]) * (t - (double) i);
}

double kneeShape (double u, double p) noexcept { return u / std::pow (1.0 + std::pow (std::abs (u), p), 1.0 / p); }
// the shaper with unity slope at 0: (f (u + b) − f (b)) / f′(b), f′(u) = (1 + |u|^p)^(−1/p − 1)
double biasedShape (double u, double p, double b) noexcept
{
    const auto slope = std::pow (1.0 + std::pow (std::abs (b), p), -1.0 / p - 1.0);
    return (kneeShape (u + b, p) - kneeShape (b, p)) / slope;
}

// the compressor's static curve (dB of gain reduction for `x` dB above the threshold; 6 dB soft knee)
double compressCurve (double x, double ratio) noexcept
{
    const auto s = 1.0 - 1.0 / std::max (1.0, ratio);
    if (x < -3.0) return 0.0;
    if (x > 3.0) return s * x;
    return s * (x + 3.0) * (x + 3.0) / 12.0;
}

// the RBJ magnitude (dB) of one biquad at w
double biquadDb (const Biquad& q, double w) noexcept
{
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    const auto num = q.b0 + q.b1 * z1 + q.b2 * z2, den = 1.0 + q.a1 * z1 + q.a2 * z2;
    return 20.0 * std::log10 (std::max (1e-12, std::abs (num / den)));
}

// the voicing's tones as biquads (out: up to 2 HP + 4 LP + 3 bells; loop: shelf, bell, up to 2 LP)
int designOutTone (const VoicingData& v, double sr, Biquad* q) noexcept
{
    int n = 0;
    const auto lim = [sr] (double hz) { return std::clamp (hz, 10.0, 0.45 * sr); };
    for (int i = 0; i < v.outHp; ++i)
        q[n++].filter (sr, 1, lim (v.hpHz), v.hpQ);
    if (v.lpHz < 0.45 * sr)
        for (int i = 0; i < v.outLp; ++i)
            q[n++].filter (sr, 0, lim (v.lpHz), v.lpQ);
    for (int i = 0; i < 3; ++i)
        if (std::abs (v.pkDb[i]) > 0.01f && v.pkHz[i] < 0.45 * sr)
            q[n++].peaking (sr, lim (v.pkHz[i]), v.pkQ[i], v.pkDb[i]);
    return n;
}
int designLoopTone (const VoicingData& v, double sr, Biquad* q) noexcept
{
    int n = 0;
    const auto lim = [sr] (double hz) { return std::clamp (hz, 10.0, 0.45 * sr); };
    if (std::abs (v.lsDb) > 0.01f)
        q[n++].shelf (sr, lim (v.lsHz), v.lsDb, false);
    if (std::abs (v.lpkDb) > 0.01f && v.lpkHz < 0.45 * sr)
        q[n++].peaking (sr, lim (v.lpkHz), v.lpkQ, v.lpkDb);
    if (v.loopLpHz < 0.45 * sr)
        for (int i = 0; i < v.loopLp; ++i)
            q[n++].filter (sr, 0, lim (v.loopLpHz), v.loopLpQ);
    return n;
}
} // namespace

int voicingOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * voicingCount), 0, voicingCount); }
float voicingValue (int k) noexcept { return (float) std::clamp (k, 0, voicingCount) / (float) voicingCount; }
const char* voicingName (int k) noexcept { return k <= 0 ? "off" : voicingData (k).name; }
int voicingForEchoBoyStyle (int style) noexcept { return style >= 0 && style < voicingCount ? style + 1 : 0; }
int satTypeOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * satTypeCount), 0, satTypeCount); }
float satTypeValue (int k) noexcept { return (float) std::clamp (k, 0, satTypeCount) / (float) satTypeCount; }
const char* satTypeName (int k) noexcept
{
    static const char* const names[satTypeCount + 1] { "auto", "clean", "tape", "tube", "squash", "grit", "ceiling" };
    return names[std::clamp (k, 0, satTypeCount)];
}
int multiplyOf (float v) noexcept { return 1 << std::clamp ((int) std::lround (clamp01 (v) * 3.0f), 0, 3); }
float multiplyValue (int factor) noexcept
{
    int k = 0;
    while (k < 3 && (1 << k) < factor)
        ++k;
    return (float) k / 3.0f;
}
// [EXEC] PrimalTap 5.5.5: Multiply 2x / 4x / 8x doubles / quadruples / octuples the delay and leaves a brick-wall
// band of ≈ 6.2 / 3.1 / 1.55 kHz (−1 … −2 dB just below, −43 … −49 dB a third of an octave above)
double multiplyCutoffHz (int factor) noexcept { return factor <= 1 ? 0.0 : 12400.0 / (double) factor; }

// round 150 [EXEC]: EchoBoy's L/R offset in Single and Dual, measured at its default 8 ms with every style and with
// 100 / 250 / 500 ms: the left side's odd repeats at n · T − 4 ms, its even ones at n · T + 6 ms; the right side +4 /
// −6 ms (a left-only input leaves the right side silent: no cross-feed). Other offsets: the same law scaled [model].
double lrOffsetMs (float v) noexcept { return 25.0 * (double) clamp01 (v); }
float lrOffsetValue (double ms) noexcept { return (float) std::clamp (ms / 25.0, 0.0, 1.0); }
double lrOddMs (double offsetMs, bool right) noexcept { return (right ? 0.5 : -0.5) * offsetMs; }
double lrEvenMs (double offsetMs, bool right) noexcept { return (right ? -0.75 : 0.75) * offsetMs; }

namespace
{
// round 150: the ping-pong pair tone per voicing (EchoBoy's Ping-Pong, measured black-box: a left-right pair's tone
// beyond the loop tone of Single, white-noise bursts at −30 dBFS, feedback 0.5; fitted, tmp/parity150/pya/fitpp.py)
struct PairToneData
{
    float gainDb;
    int hp;            // 0 … 2 second-order high passes
    float hpHz, hpQ;
    int lp;            // 0 … 2 second-order low passes
    float lpHz, lpQ;
    float pkHz[2], pkDb[2], pkQ[2];
};
const PairToneData pairToneTable[voicingCount] {
#include "core/EchoPairTones.inc"
};
int designPairTone (int k, double sr, Biquad* q) noexcept
{
    const auto& v = pairToneTable[std::clamp (k - 1, 0, voicingCount - 1)];
    int n = 0;
    const auto lim = [sr] (double hz) { return std::clamp (hz, 10.0, 0.45 * sr); };
    for (int i = 0; i < v.hp; ++i)
        q[n++].filter (sr, 1, lim (v.hpHz), v.hpQ);
    if (v.lpHz < 0.45 * sr)
        for (int i = 0; i < v.lp; ++i)
            q[n++].filter (sr, 0, lim (v.lpHz), v.lpQ);
    for (int i = 0; i < 2; ++i)
        if (std::abs (v.pkDb[i]) > 0.01f && v.pkHz[i] < 0.45 * sr)
            q[n++].peaking (sr, lim (v.pkHz[i]), v.pkQ[i], v.pkDb[i]);
    return n;
}
float pairToneGain (int k) noexcept { return (float) std::pow (10.0, pairToneTable[std::clamp (k - 1, 0, voicingCount - 1)].gainDb / 20.0); }
void copyCoefficients (Biquad& to, const Biquad& from) noexcept
{
    to.b0 = from.b0; to.b1 = from.b1; to.b2 = from.b2; to.a1 = from.a1; to.a2 = from.a2;
}
} // namespace

double voicingPairToneDb (int k, double hz, double sampleRate)
{
    if (k <= 0)
        return 0.0;
    std::array<Biquad, 6> q {};
    const int n = designPairTone (k, sampleRate, q.data());
    auto db = 20.0 * std::log10 ((double) pairToneGain (k));
    for (int i = 0; i < n; ++i)
        db += biquadDb (q[(std::size_t) i], twoPi * hz / sampleRate);
    return db;
}

double voicingToneDb (int k, bool loop, double hz, double sampleRate)
{
    if (k <= 0)
        return 0.0;
    const auto& v = voicingData (k);
    std::array<Biquad, 9> q {};
    const int n = loop ? designLoopTone (v, sampleRate, q.data()) : designOutTone (v, sampleRate, q.data());
    const auto w = twoPi * hz / sampleRate;
    double db = loop ? 0.0 : (double) v.outGain;
    for (int i = 0; i < n; ++i)
        db += biquadDb (q[(std::size_t) i], w);
    return db;
}

double satGainDb (int k, int type, double driveDb, double levelDb)
{
    const auto& v = type > 0 ? satTypeData (type) : voicingData (k);
    if (v.comp != 0)
        return satStep (v.makeupDb, driveDb) - compressCurve (levelDb - satStep (v.thresholdDb, driveDb), v.ratio);
    // the fundamental of the shaped sine (64 points)
    const auto d = std::pow (10.0, satStep (v.driveDb, driveDb) / 20.0), a = std::pow (10.0, levelDb / 20.0);
    double re = 0.0, im = 0.0;
    for (int i = 0; i < 64; ++i)
    {
        const auto ph = twoPi * i / 64.0;
        const auto y = biasedShape (a * d * std::sin (ph), (double) v.p, (double) v.b);
        re += y * std::sin (ph);
        im += y * std::cos (ph);
    }
    const auto fund = 2.0 * std::sqrt (re * re + im * im) / 64.0;
    return satStep (v.gainDb, driveDb) + 20.0 * std::log10 (std::max (1e-12, fund / (a * d)));
}
Mode modeOf (float v) noexcept { return (Mode) std::clamp ((int) std::floor (clamp01 (v) * (float) modeCount), 0, modeCount - 1); }
float modeValue (Mode m) noexcept { return ((float) m + 0.5f) / (float) modeCount; }
Style styleOf (float v) noexcept { return (Style) std::clamp ((int) std::floor (clamp01 (v) * (float) styleCount), 0, styleCount - 1); }
float styleValue (Style s) noexcept { return ((float) s + 0.5f) / (float) styleCount; }

const char* modeName (Mode m) noexcept
{
    static const char* const names[modeCount] = { "Tape", "Lo-Fi", "Hi-Fi tape", "Bucket brigade", "Analog", "Digital", "Clean",
                                                  "Phaser", "Shifter", "Pitch", "Reverse", "Detune" };
    return names[std::clamp ((int) m, 0, modeCount - 1)];
}

// round 190dl: the measured tape stage's constants (Law = Measured, Tape character), see designMeasuredTape (). The lab's
// fitting harness builds this file with LYNX_ECHO_FIT and writes them; the product reads them as constants. Two of the
// fitted sections are not run (recLp2Hz, a low pass at 20.9 kHz, and fbHigh*, +0.65 dB above 4.4 kHz): without them the
// stage costs about what the classic tape does and the bank scores the same or higher
struct TapeLaw
{
    double recShelfHz, recShelfDb, recPeakHz, recPeakQ, recPeakDb, recLpHz, recLpQ, recLp2Hz, recGainDb;
    double fbHpHz, fbHpQ, fbHighHz, fbHighDb, fbLowHz, fbLowDb, fbGainDb;
    double extraMs, hissDb;
    double compThresholdDb, compRatio, compAttackMs, compReleaseMs, compKneeDb;
    double satK, satBias; // the head's curve (the classic Tape's: 0.95, 0.11)
};
#ifdef LYNX_ECHO_FIT
TapeLaw tapeLaw
#else
constexpr TapeLaw tapeLaw
#endif
    { 433.19, -4.202, 391.2, 0.2, 2.279, 13908.6, 0.3, 20942.0, -0.700,
      29.65, 0.3, 4383.7, 0.654, 819.5, -2.042, 0.673,
      0.102, -75.5,
      -47.54, 1.06364, 0.051, 43.89, 5.871,
      1.8565, -0.08793 };

namespace
{
const char* const styleNames[styleCount] = { "Single", "Ratio", "Quad", "Dual", "Ping-pong" };

class Echoform final : public Effect
{
public:
    // round 190ok (D3): 2 = the per-sample LFO sines through core/FastMath.h (0 / 1: std::sin, as projects saved before)
    void setEngineRev (int rev) noexcept override { engineRev = rev; }
    int engineRev = 0;
    double lfoSin (double phase) const noexcept { return engineRev >= 2 ? fastmath::sin2pi (phase) : std::sin (twoPi * phase); }

    void prepare (double rate) noexcept override
    {
        sr = rate;
        const auto lineSamples = sr * 20.6 + 4096.0; // 20 s + modulation
        for (auto& c : ch)
        {
            c.line.allocate (lineSamples);
            c.pitch.prepare (sr);
            for (auto& a : c.diff)
                a.line.allocate (sr * 0.05);
            for (auto& a : c.diffOut) // round 144: the diffusion after the loop
                a.line.allocate (sr * 0.05);
        }
        for (auto& t : hissTab) // round 190dl: the measured tape stage's hiss
            t.assign ((std::size_t) hissLength, 0.0f);
        makeHiss();
        for (auto& b : bpath) // round 150: the second loop of the L/R offset
        {
            b.line.allocate (lineSamples);
            for (auto& a : b.diff)
                a.line.allocate (sr * 0.05);
        }
        // round 190is [EXEC] refcap030 EchoBoy (S1 impulse, every style alike): the reference's echoes arrive 8 / 7.7 / 5
        // samples after n · T (+ the L/R offset) at 44.1 / 48 / 96 kHz, against the dry; revision 1 plays them that late
        wetLag = sr < 64000.0 ? 8 : (int) std::lround (5.0 * sr / 96000.0);
        hyb.lfoPhase = hyb.lfoSmooth = 0.0; // round 190lf: the hybrid law's LFO starts with the instance
        restGuard.prepare (sr); // round 190zq
        reset();
    }

    void reset() noexcept override
    {
        for (auto& w : wetBuf) // round 190is
            w.fill (0.0f);
        wetPos = 0;
        for (auto& h : lawHist) // round 190kw
            h.fill (0.0f);
        lawPos[0] = lawPos[1] = 0;
        std::uint32_t seed = 0x1234567u;
        for (auto& c : ch)
        {
            c.line.clear();
            c.pitch.reset();
            c.shifter.reset();
            for (auto& a : c.diff)
                a.line.clear();
            for (auto& a : c.diffOut)
                a.line.clear();
            for (auto& a : c.phaser)
                a = {};
            c.shelf.reset();
            c.tapeLp1.reset();
            c.tapeLp2.reset();
            c.hifiLp.reset();
            c.hifiHp.reset();
            c.lowCut.reset();
            c.highCut.reset();
            c.held = 0.0f;
            c.holdPhase = 0.0;
            c.time = {};
            c.wow.seed (seed += 0x9e3779b9u);
            c.flutter1.seed (seed += 0x9e3779b9u);
            c.flutter2.seed (seed += 0x9e3779b9u);
            c.drift.seed (seed += 0x9e3779b9u);
            c.noise.s = seed += 0x9e3779b9u;
        }
        steep.reset();
        lofiLp.reset();
        liveHp.reset();
        liveLp.reset();
        recChain.reset(); // round 190dl
        fbChain.reset();
        tapeEnv = tapeEnvAt = 0.0;
        tapeGainNow = 1.0f;
        tapeCount = 0;

        hissOn = 0.0f;
        hissHold = 0;
        hissPos = 0u;
        eqBass.reset();
        eqMid.reset();
        eqTreble.reset();
        for (auto& q : outQ) q.reset();
        for (auto& q : loopQ) q.reset();
        multLp1.reset();
        multLp2.reset();
        compEnv[0] = compEnv[1] = 0.0;
        for (auto& b : bpath)
        {
            b.line.clear();
            for (auto& a : b.diff)
                a.line.clear();
            b.lowCut.reset();
            b.highCut.reset();
        }
        for (auto& q : loopQB) q.reset();
        for (auto& q : pairQ) q.reset();
        eqBassB.reset();
        eqMidB.reset();
        eqTrebleB.reset();
        lofiLpB.reset();
        multLpB1.reset();
        multLpB2.reset();
        compEnvB[0] = compEnvB[1] = 0.0;
        voicePhase = 0.0;
        lfoPhase = 0.0;
        envelope = 0.0f;
        duckGr = 0.0;
        hyb.dirty = true;
        tape.dirty = true;
        restGuard.reset(); // round 190zq
        quietRun = 0;
    }

    // round 135w: 2 = input peak, 3 = output peak of the last block (linear, the editor's output meter and clip lamp)
    float controlOutput (int output) const noexcept override
    {
        return output == 2 ? meterIn.load (std::memory_order_relaxed) : output == 3 ? meterOut.load (std::memory_order_relaxed) : 0.0f;
    }

    // Round 190zq (exact sleep, core/FxSleep.h): the echo path (no tape voicing, no hybrid) from a reset, or after a tail
    // that atRest() found back at zero, with zeros in leaves every line, all-pass, filter and follower where it is and
    // writes +0.0f, so once the guard has seen zeros in and out for its hold with the same settings and tempo a block of
    // zeros is skipped. What moves with time alone is carried on with the loop's own operations (echoProcess<…, true>):
    // the LFO / wobble / phaser phases and the random LFOs (wow, flutter, drift: their state steps), the time glides, the
    // shifter / pitch / reverse / crush phases, the noise draws of the bucket / analog characters, the write positions of
    // every line, the tape stage's level memory and gain count, the saturation followers, the ducking's follower and the
    // hiss's fade and position. Not asleep: the tape voicings and the hybrid echo (their own engines), and the bucket /
    // analog characters with Age above 0 (their noise goes into the line: the output can stay +0.0f while the state is not).
    void process (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept override
    {
        if (ch[0].line.empty())
            prepare (sr);
        const bool restable = restableSettings (p);
        fxsleep::Pass restPass (restGuard, l, r, n, p, bpm);
        if (restPass.skip() && restable)
        {
            meterIn.store (0.0f, std::memory_order_relaxed);
            tape.dirty = true;
            hyb.dirty = true;
            if (p[liveFilter] >= 0.5f)
                echoProcess<true, true> (l, r, n, p, bpm);
            else
                echoProcess<false, true> (l, r, n, p, bpm);
            if (! restFitted) // (a read of the block could grow a lazy line: the loop runs it, zeros in and out)
            {
                if (p[liveFilter] >= 0.5f)
                    echoProcess<true> (l, r, n, p, bpm);
                else
                    echoProcess<false> (l, r, n, p, bpm);
            }
            meterOut.store (0.0f, std::memory_order_relaxed);
            return;
        }
        const auto inPeak = runBlock (l, r, n, p, bpm);
        if (! restable)
        {
            restGuard.dirty();
            quietRun = 0;
        }
        else if (inPeak != 0.0f)
            quietRun = 0;
        else if ((quietRun += n) >= (std::int64_t) (0.25 * sr) && ! restGuard.isClean()) // (a tail: checked 4 times a second)
        {
            quietRun = 0;
            if (atRest())
                restGuard.rested();
        }
    }

private:
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f };

    // the block as before round 190zq (returns the input's peak)
    float runBlock (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        float inPeak = 0.0f;
        for (int i = 0; i < n; ++i)
            inPeak = std::max (inPeak, std::max (std::abs (l[i]), std::abs (r[i])));
        meterIn.store (inPeak, std::memory_order_relaxed);
        if (tapeVoicingOf (p[tapeVoicing]) != 0)
        {
            tapeProcess (l, r, n, p, bpm);
            return inPeak;
        }
        tape.dirty = true;
        if (hybridOf (p[hybrid]) != 0)
            hybridProcess (l, r, n, p, bpm);
        else
        {
            hyb.dirty = true;
            // round 190xx: Live's Delay filter (hidden liveFilter) in its own copy of the loop: the usual one is the
            // code it was (a test per sample cost +0.3 % instructions)
            if (p[liveFilter] >= 0.5f)
                echoProcess<true> (l, r, n, p, bpm);
            else
                echoProcess<false> (l, r, n, p, bpm);
        }
        float outPeak = 0.0f;
        for (int i = 0; i < n; ++i)
            outPeak = std::max (outPeak, std::max (std::abs (l[i]), std::abs (r[i])));
        meterOut.store (outPeak, std::memory_order_relaxed);
        return inPeak;
    }

    // round 190zq: the settings whose silence the guard may sleep through (see process())
    static bool restableSettings (const EffectParams& p) noexcept
    {
        if (tapeVoicingOf (p[tapeVoicing]) != 0 || hybridOf (p[hybrid]) != 0)
            return false;
        if (voicingOf (p[voicing]) == 0)
            if (const auto m = modeOf (p[mode]); (m == Mode::bucket || m == Mode::analog) && clamp01 (p[age]) > 0.0f)
                return false;
        return true;
    }

    // round 190zq: after a tail, checked 4 times a second of zeros in: every filter, follower-free state, history and
    // line of the echo path holds zeros (the moving parts are the ones the skipped block carries on)
    bool atRest() const noexcept
    {
        const auto biquad = [] (const Biquad& q) { return q.z1[0] == 0.0 && q.z1[1] == 0.0 && q.z2[0] == 0.0 && q.z2[1] == 0.0; };
        const auto butter = [&] (const Butter8& f) {
            for (const auto& q : f.s)
                if (! biquad (q))
                    return false;
            return true;
        };
        const auto sections = [] (const auto& f) {
            for (const auto& z : f.z1)
                if (z[0] != 0.0 || z[1] != 0.0)
                    return false;
            for (const auto& z : f.z2)
                if (z[0] != 0.0 || z[1] != 0.0)
                    return false;
            return true;
        };
        const auto floats = [] (const auto& a) {
            for (const auto v : a)
                if (v != 0.0f)
                    return false;
            return true;
        };
        for (const auto& c : ch)
        {
            for (const auto* f : { &c.shelf, &c.tapeLp1, &c.tapeLp2, &c.hifiLp, &c.hifiHp, &c.lowCut, &c.highCut })
                if (f->z != 0.0f)
                    return false;
            for (const auto& a : c.phaser)
                if (a.z != 0.0f)
                    return false;
            const auto& h = c.shifter.h;
            if (c.held != 0.0f || h.delayed != 0.0f || ! floats (h.ax1) || ! floats (h.ax2) || ! floats (h.ay1) || ! floats (h.ay2)
                || ! floats (h.bx1) || ! floats (h.bx2) || ! floats (h.by1) || ! floats (h.by2))
                return false;
        }
        for (const auto& b : bpath)
            if (b.lowCut.z != 0.0f || b.highCut.z != 0.0f)
                return false;
        for (const auto* f : { &steep, &lofiLp, &lofiLpB, &multLp1, &multLp2, &multLpB1, &multLpB2 })
            if (! butter (*f))
                return false;
        for (const auto* q : { &liveHp, &liveLp, &eqBass, &eqMid, &eqTreble, &eqBassB, &eqMidB, &eqTrebleB })
            if (! biquad (*q))
                return false;
        for (const auto& q : outQ)
            if (! biquad (q))
                return false;
        for (const auto& q : loopQ)
            if (! biquad (q))
                return false;
        for (const auto& q : loopQB)
            if (! biquad (q))
                return false;
        for (const auto& q : pairQ)
            if (! biquad (q))
                return false;
        if (! sections (recChain) || ! sections (fbChain))
            return false;
        for (const auto& w : wetBuf)
            if (! floats (w))
                return false;
        for (const auto& h : lawHist)
            if (! floats (h))
                return false;
        for (const auto& c : ch)
        {
            if (! c.line.allZero() || ! c.pitch.line.allZero())
                return false;
            for (const auto& a : c.diff)
                if (! a.line.allZero())
                    return false;
            for (const auto& a : c.diffOut)
                if (! a.line.allZero())
                    return false;
        }
        for (const auto& b : bpath)
        {
            if (! b.line.allZero())
                return false;
            for (const auto& a : b.diff)
                if (! a.line.allZero())
                    return false;
        }
        return true;
    }

    // round 190zq (a skipped block): saturate (+0.0f, e)'s follower step (a compressing curve's)
    void restSat (double& e) const noexcept
    {
        const auto a = 0.0; // (std::abs (+0.0f))
        e += (a - e) * (a > e ? compAttack : compRelease);
    }
    // recordTape ({ +0.0f, +0.0f }, …)'s state steps: the level memory, the gain's count, the saturation followers
    void restRecord (bool satEnv) noexcept
    {
        if (tapeLaw.compRatio > 1.0)
        {
            const auto e = 0.0; // (+0.0f squared)
            tapeEnv += (e > tapeEnv ? tapeAtt : tapeRel) * (e - tapeEnv);
            if (tapeEnv > tapeEnvAt * 1.1220184543 || --tapeCount <= 0)
            {
                tapeCount = 16;
                tapeEnvAt = tapeEnv;
                const auto over = 3.0102999566 * fastLog2 (tapeEnv + 1e-20) - tapeLaw.compThresholdDb, k = tapeLaw.compKneeDb;
                const auto x = over <= -0.5 * k ? 0.0 : over >= 0.5 * k ? over : (over + 0.5 * k) * (over + 0.5 * k) / (2.0 * k);
                tapeGainNow = x > 0.0 ? (float) fastExp2 (-x * (1.0 - 1.0 / tapeLaw.compRatio) / 6.0205999133) : 1.0f;
            }
        }
        if (satEnv)
            for (int c = 0; c < 2; ++c)
                restSat (compEnv[c]);
    }

    fxsleep::Guard restGuard; // round 190zq: core/FxSleep.h
    std::int64_t quietRun = 0; // round 190zq: samples of zeros in since the last sound (or the last rest check)
    bool restFitted = false;   // round 190zq: the last skipped block's copy ran (no read of it could grow a lazy line)

    template <bool liveCut, bool Rest = false>
    void echoProcess (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        // round 147: a measured echo voicing replaces the mode's character (its read path is the clean one), and the
        // saturation curve can be chosen apart from it
        const int vk = voicingOf (p[voicing]);
        const VoicingData* vd = vk > 0 ? &voicingData (vk) : nullptr;
        const int stk = satTypeOf (p[satType]);
        prepareSaturation (stk > 0 ? &satTypeData (stk) : vd, 24.0 * (double) clamp01 (p[drive]));
        // round 190is (revision 1, hidden): refcap030's EchoBoy captures — at Saturation 4.8 / 12 / 19.2 dB the reference's
        // repeats fall by the same dB per pass (−40 dBFS impulses, every style), while its first echo rises by the curve's
        // small-signal gain: the make-up is heard once. Revision 0 put it on every pass (at 19.2 dB most voicings ran away)
        const bool rev1 = vd != nullptr && p[revision] >= 0.5f;
        satLoopUnity = rev1;
        if (vd != nullptr && (vk != toneVoicing || sr != toneSr))
        {
            toneVoicing = vk;
            toneSr = sr;
            for (auto& q : outQ) q = {};
            for (auto& q : loopQ) q = {};
            outN = designOutTone (*vd, sr, outQ.data());
            loopN = designLoopTone (*vd, sr, loopQ.data());
            outLin = (float) std::pow (10.0, vd->outGain / 20.0);
        }
        const auto md = vd != nullptr ? Mode::clean : modeOf (p[mode]);
        const bool rhythmOn = p[rhythm] >= 0.5f; // round 137: Rhythm mode overrides the style
        const auto st = rhythmOn ? Style::single : styleOf (p[style]);
        float dryGain = 1.0f, wetGain = 0.0f;
        equalPowerMix (p[mix], dryGain, wetGain);
        // round 190kw: the line law (hidden; a translated Timeless 3 state): the reference's dry / wet law, its read filter
        const bool lineLawOn = vd == nullptr && p[lineLaw] >= 0.5f;
        if (lineLawOn)
        {
            const auto m = clamp01 (p[mix]);
            dryGain = std::min (1.0f, 2.0f * (1.0f - m));
            wetGain = std::min (1.0f, 2.0f * m);
            if (sr != lawSr)
            {
                lawHalf = lineLawKernel (sr, lawTaps);
                lawSr = sr;
            }
        }

        // times: sync / ms, spread (±¼ of the spread on each side), style
        auto tL = sideMs (p, false, bpm);
        auto tR = sideMs (p, true, bpm);
        if (st == Style::single || st == Style::quad)
            tR = tL;
        else if (st == Style::ratio)
            tR = tL * (0.01 + 0.99 * (double) clamp01 (p[ratio]));
        const auto spreadMs = 20.0 * bipolar (p[spread]);
        tL = std::max (0.0, tL + spreadMs * 0.25);
        tR = std::max (0.0, tR - spreadMs * 0.25);
        // round 147: PrimalTap's Multiply — the times × 1 / 2 / 4 / 8 (up to the line's 20 s), the band ÷ the same
        const int mult = multiplyOf (p[multiply]);
        if (mult > 1)
        {
            tL = std::min (tL * mult, 20000.0);
            tR = std::min (tR * mult, 20000.0);
            multLp1.set (multiplyCutoffHz (mult), sr);
            multLp2.set (multiplyCutoffHz (mult), sr);
        }
        std::array<RhythmTap, 16> rTaps {};
        double rSlot0 = 0.0;
        int rCount = 0;
        if (rhythmOn) // the loop is the pattern length; the taps are read inside it
        {
            tL = tR = rhythmLengthMs (p, bpm);
            rCount = rhythmPattern (p, bpm, rTaps, rSlot0);
        }

        // round 190ly: the ValhallaDelay role's loop laws (hidden, without a voicing)
        const bool vdOn = vd == nullptr && p[valhallaLaw] >= 0.5f;
        const auto g = vdOn ? feedbackGain (p[feedback]) * std::pow (10.0, valhallaLoopDb (p[feedback]) / 20.0) : feedbackGain (p[feedback]);
        const bool pairsOn = p[pairs] >= 0.5f;
        const auto polarityL = p[phaseL] >= 0.5f ? -1.0f : 1.0f, polarityR = p[phaseR] >= 0.5f ? -1.0f : 1.0f;
        const auto outGain = (float) std::pow (10.0, outputDb (p[output]) / 20.0);
        wetGain *= outGain;
        const auto ageV = clamp01 (p[age]);
        const auto driveGain = (float) std::pow (10.0, 24.0 * (double) clamp01 (p[drive]) / 20.0);
        const auto widthV = (float) bipolar (p[width]);
        const auto diffAmount = std::max (clamp01 (p[diffusion]), vd != nullptr ? vd->diffusion : 0.0f); // round 147: the voicing's own
        const auto diffScale = vdOn ? (0.25 + 0.75 * (double) clamp01 (p[diffSize])) * vdLaw().diffLen : 0.25 + 0.75 * (double) clamp01 (p[diffSize]);
        const auto diffG = vdOn ? (float) (vdLaw().diffGain * diffAmount) : 0.65f * diffAmount;
        const auto duck = clamp01 (p[ducking]);
        // round 144: the LFO locked to a note value of the tempo (Mod sync), else its free rate
        const auto syncBeats = modSyncBeats (modSyncOf (p[modSync]));
        const auto rate = syncBeats > 0.0 ? tempoFor (p, bpm) / 60.0 / syncBeats : modRateHz (p[modRate]);
        const auto lfoShape = modShapeOf (p[modShape]);
        const auto inG = (float) std::pow (10.0, inputLevelDb (p[inputLevel]) / 20.0);
        const auto fbBal = (float) bipolar (p[fbBalance]);
        const auto fbL = 1.0f - std::max (0.0f, fbBal), fbR = 1.0f + std::min (0.0f, fbBal);
        const bool postDiff = p[diffPost] >= 0.5f;
        const auto bassDb = loopEqDb (p[loopBass]), midDb = loopEqDb (p[loopMid]), trebleDb = loopEqDb (p[loopTreble]);
        const bool loopEq = std::abs (bassDb) > 1e-3 || std::abs (midDb) > 1e-3 || std::abs (trebleDb) > 1e-3;
        if (loopEq)
        {
            eqBass.shelf (sr, 120.0, bassDb, false);
            eqMid.peaking (sr, 1200.0, 0.7, midDb);
            eqTreble.shelf (sr, std::min (5000.0, 0.4 * sr), trebleDb, true);
        }
        const auto depth = (double) clamp01 (p[modDepth]);
        const bool clockMod = p[modClock] >= 0.5f; // round 190dl
        const auto wowV = (double) clamp01 (p[wow]), flutterV = (double) clamp01 (p[flutter]);
        const auto fShift = shiftHz (p[shift]), fDetune = shiftDetuneHz (p[shiftDetune]);
        const auto semis = pitchSemis (p[pitch]);
        const auto cents = 100.0 * bipolar (p[pitchDetune]);

        // character: the write-path filter / shaper and the modulation source
        // round 190dl: the measured tape stage (Law = Measured, the Tape character without a voicing)
        measuredTape = md == Mode::tape && p[engineLaw] >= 0.5f;
        configure (md, tL, ageV, eraOf (p[era]));
        if constexpr (liveCut) // round 190xx: Live's Delay filter
        {
            liveHp.filter (sr, 1, lowCutHz (p[lowCut]), 0.70710678118654752);
            liveLp.filter (sr, 0, highCutHz (p[highCut]), 0.70710678118654752);
        }
        for (auto& c : ch)
        {
            c.lowCut.set (lowCutHz (p[lowCut]), sr);
            // the measured high cut acts like a one-pole at about half its label (§3.3); it opens up fully at the top
            const auto hc = clamp01 (p[highCut]);
            const auto open = std::max (0.0f, (hc - 0.8f) / 0.2f);
            if (hc >= 0.999f)
                c.highCut.open();
            else
                c.highCut.set (highCutHz (hc) * (0.5 + 1.5 * (double) (open * open)), sr);
        }

        const auto quadEl = std::pow (2.0, -0.4 * bipolar (p[spacing]));
        const auto quadEr = std::pow (2.0, 0.4 * bipolar (p[spacing]));
        const auto envAttack = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));
        const bool lofiOn = p[lofi] >= 0.5f;
        if (lofiOn)
            lofiLp.set (5800.0, sr);
        const auto duckThresholdDb = -51.0 * std::pow ((double) std::max (1e-6f, duck), 1.28);
        const auto duckReleaseStep = 85.0 / sr;
        static constexpr double diffMs[4] = { 4.3, 6.7, 9.1, 12.7 };
        static constexpr double diffDelay = diffMs[0] + diffMs[1] + diffMs[2] + diffMs[3];
        const auto vdComp = vdOn ? vdLaw().diffComp * diffDelay * diffScale * 0.001 * sr : 0.0; // (samples, the left side)

        // round 135w: quad taps / swell, groove / feel / accent, prime numbers, cross feedback, balance, freeze, start side
        const bool tapOn[4] = { p[tapA] >= 0.5f, p[tapB] >= 0.5f, p[tapC] >= 0.5f, p[tapD] >= 0.5f };
        const bool swellOn = p[swell] >= 0.5f;
        const auto grooveV = 0.25 * bipolar (p[groove]), feelV = 0.25 * bipolar (p[feel]);
        const auto accentV = (float) bipolar (p[accent]);
        const bool primesOn = p[primes] >= 0.5f, freezeOn = p[freeze] >= 0.5f;
        const auto crossV = clamp01 (p[crossFeedback]);
        const auto balanceV = (float) bipolar (p[balance]);
        const int first = (st == Style::pingPong && p[startSide] >= 0.5f) ? 1 : 0, second = 1 - first;
        // the plain read path (no shifter / pitch / reverse / phaser on the echoes) can read the echoes from their own
        // taps: Feel moves the heard taps, Groove / Accent use a loop of two echo times (odd and even repeats apart)
        const bool plainRead = (int) md < (int) Mode::phaser && st != Style::quad && ! rhythmOn;
        const auto longest = std::max (tL, tR) * 0.001 * sr * (1.0 + std::abs (feelV) + std::abs (grooveV)) + 0.02 * sr;
        const bool twoTap = plainRead && st != Style::pingPong && (std::abs (grooveV) > 1e-6 || std::abs (accentV) > 1e-6)
                            && 2.0 * longest < ch[0].line.maxDelay();
        const bool feelTap = plainRead && std::abs (feelV) > 1e-6;
        const auto maxRead = ch[0].line.maxDelay() - 2.0;
        const auto loopG = freezeOn ? 1.0 : (twoTap ? g * g : g);

        // round 150 [EXEC]: the voicing's measured stereo behaviour (EchoBoy's L/R offset in Single / Dual, its Ping-Pong)
        const bool vStereo = vd != nullptr && p[voicingStereo] >= 0.5f && ! rhythmOn && ! freezeOn;
        const auto lrO = lrOffsetMs (p[lrOffset]);
        const bool lrOn = vStereo && lrO > 1e-3 && (st == Style::single || st == Style::dual) && plainRead && ! twoTap && ! feelTap
                          && std::max (tL, tR) * 0.001 * sr + 0.05 * sr < maxRead;
        const bool ppV = vStereo && st == Style::pingPong;
        double offA[2] {}, offB[2] {};
        if (lrOn)
        {
            for (int c = 0; c < 2; ++c)
            {
                offA[c] = lrOddMs (lrO, c == 1) * 0.001 * sr;
                offB[c] = lrEvenMs (lrO, c == 1) * 0.001 * sr;
                bpath[(std::size_t) c].lowCut.a = ch[(std::size_t) c].lowCut.a;
                bpath[(std::size_t) c].highCut.a = ch[(std::size_t) c].highCut.a;
            }
            for (int k = 0; k < loopN; ++k)
                copyCoefficients (loopQB[(std::size_t) k], loopQ[(std::size_t) k]);
            copyCoefficients (eqBassB, eqBass);
            copyCoefficients (eqMidB, eqMid);
            copyCoefficients (eqTrebleB, eqTreble);
            if (lofiOn)
                lofiLpB.set (5800.0, sr);
            if (mult > 1)
            {
                multLpB1.set (multiplyCutoffHz (mult), sr);
                multLpB2.set (multiplyCutoffHz (mult), sr);
            }
        }
        if (ppV && (vk != pairVoicing || sr != pairSr))
        {
            pairVoicing = vk;
            pairSr = sr;
            for (auto& q : pairQ) q = {};
            pairN = designPairTone (vk, sr, pairQ.data());
            pairLin = pairToneGain (vk);
        }

        // round 147: the voicing's wobble as a delay swing (ms): a sine of depth c cents rms at f Hz swings the delay by
        // √2 · c / (1731.2 · 2π f) s (the smooth random LFO about its rms, so without the √2)
        // (round 150: a triangle of constant pitch ±c cents swings it by c / (1731.2 · 4 f) s)
        wobbleMs = vd == nullptr || vd->wobbleCents <= 0.0f ? 0.0
                   : vd->wobbleRandom == 2 ? 1000.0 * vd->wobbleCents / (1731.234 * 4.0 * std::max (0.05f, vd->wobbleHz))
                                           : 1000.0 * (vd->wobbleRandom != 0 ? 1.0 : std::sqrt (2.0)) * vd->wobbleCents / (1731.234 * twoPi * std::max (0.05f, vd->wobbleHz));
        if constexpr (Rest)
        {
            // Round 190zq: a skipped block (see process()): the loop below on zeros in, from a state of zeros, writes +0.0f
            // and leaves every line, all-pass, filter and history as it is; what it moves with time alone is carried on
            // here with the loop's own operations, in its order. Only when no read of the block could grow a lazy line
            // (a ring's capacity is state too): else the loop runs the block, as without the sleep.
            double target[2] = { tL * 0.001 * sr, tR * 0.001 * sr };
            if (measuredTape)
                for (auto& t : target)
                    t += tapeLaw.extraMs * 0.001 * sr;
            if (primesOn)
                for (auto& t : target)
                    t = (double) nearestPrime ((int) std::lround (t));
            if (lineLawOn)
                for (auto& t : target)
                    t = std::round (t);
            // the largest swing of the modulation (ms), with room: the random LFOs stay within ±2.1, the waves within ±1
            double swingMs = 0.0;
            if (vd != nullptr)
                swingMs = vd->wobbleCents > 0.0f ? 2.2 * std::abs (wobbleMs) : 0.0;
            else if (modulation == ModSource::tape)
                swingMs = 2.2 * wowAmountMs * wowV + 4.4 * 0.7 * flutterAmountMs * flutterV;
            else if (modulation == ModSource::sine)
                swingMs = 1.1 * (clockMod ? 0.5 * depth * std::max (tL, tR) : modAmountMs * depth * depth);
            else if (modulation == ModSource::random)
                swingMs = 1.1 * 0.5 * modAmountMs * depth * depth;
            // (the reverse read needs the read position: it has no swing, as configure() leaves it)
            bool fits = ! (md == Mode::reverse && vd == nullptr && modulation != ModSource::none);
            double tapMax = 0.0;
            for (int k = 0; k < rCount; ++k)
                tapMax = std::max (tapMax, rTaps[(std::size_t) k].ms * 0.001 * sr);
            for (int c = 0; c < 2 && fits; ++c)
            {
                const auto& s = ch[(std::size_t) c];
                const auto now = s.time.value < 0.0 ? target[c] : s.time.value; // (a glide stays between where it is and its target)
                const auto dMax = std::max (2.0, std::max (now, target[c]) + swingMs * 0.001 * sr) + 4.0;
                auto reach = dMax, reachB = 0.0;
                if (rhythmOn)
                    reach = std::max (dMax, tapMax * std::max (1.0, target[c] > 1.0 ? dMax / target[c] : 1.0) + 4.0);
                else if (st == Style::quad)
                    reach = dMax;
                else if (md == Mode::reverse)
                    reach = 4.0 + (1.0 + std::pow (2.0, semis / 12.0)) * dMax;
                else if (lrOn)
                {
                    reach = dMax + std::abs (offA[c]) + 4.0;
                    reachB = dMax + std::abs (offB[c]) + std::abs (offA[c]) + 4.0;
                }
                else if (twoTap)
                    reach = dMax * (2.0 + std::abs (feelV) + std::abs (grooveV)) + 4.0;
                else if (feelTap)
                    reach = dMax * (1.0 + std::abs (feelV)) + 4.0;
                fits = ! s.line.readGrows (reach) && ! (lrOn && bpath[(std::size_t) c].line.readGrows (reachB));
            }
            if (fits)
            {
                const bool wobbles = vd != nullptr && vd->wobbleCents > 0.0f;
                double pitchRatio[2] = { 1.0, 1.0 };
                if (md == Mode::pitch)
                    for (int c = 0; c < 2; ++c)
                    {
                        const auto sign = c == 0 ? 1.0 : -1.0;
                        pitchRatio[c] = std::pow (2.0, (semis + sign * cents / 100.0) / 12.0);
                    }
                // which branch of the read path each sample takes (the loop's order)
                const bool revRead = ! rhythmOn && st != Style::quad && md == Mode::reverse;
                const bool lawReads = lineLawOn && ! rhythmOn && st != Style::quad && md != Mode::reverse && ! lrOn && ! twoTap && ! feelTap;
                const bool stereoRecord = measuredTape && ! freezeOn;
                const bool preDiff = diffAmount > 0.0f && ! postDiff;
                const bool shapes = ! stereoRecord && vd == nullptr && ! (lineLawOn && md == Mode::clean && ageV <= 0.0f && driveGain <= 1.0f);
                const bool satEnv = satCurve != nullptr && satCurve->comp != 0;
                for (int i = 0; i < n; ++i)
                {
                    lfoPhase += rate / sr;
                    lfoPhase -= std::floor (lfoPhase);
                    if (wobbles)
                    {
                        voicePhase += vd->wobbleHz / sr;
                        voicePhase -= std::floor (voicePhase);
                        if (vd->wobbleRandom == 1)
                            for (int c = 0; c < 2; ++c)
                                if (! (c == 1 && vd->wobblePhase == 0.0f))
                                    ch[(std::size_t) c].drift.advance (2.0 * vd->wobbleHz, sr);
                    }
                    for (int c = 0; c < 2 && vd == nullptr; ++c)
                    {
                        auto& s = ch[(std::size_t) c];
                        if (modulation == ModSource::tape)
                        {
                            s.wow.advance (4.0, sr);
                            s.flutter1.advance (18.0, sr);
                            s.flutter2.advance (26.0, sr);
                        }
                        else if ((modulation == ModSource::sine && lfoShape == 4) || modulation == ModSource::random)
                            s.drift.advance (rate * 2.0, sr);
                    }
                    for (int c = 0; c < 2; ++c)
                    {
                        auto& s = ch[(std::size_t) c];
                        const auto glided = engineRev >= 8 ? s.time.nextBounded (target[c], 0.12, sr, 0.9) : s.time.next (target[c], 0.12, sr);
                        if (revRead) // (no swing here: d = max (2, glided + 0))
                        {
                            auto d = std::max (2.0, glided);
                            if (vdOn && diffAmount > 0.0f && ! postDiff)
                                d = std::max (2.0, d - vdComp * (c == 1 ? 1.07 : 1.0));
                            if (clockMod)
                                d = std::min (d, maxRead);
                            s.revPhase += 1.0 / std::max (64.0, d);
                            s.revPhase -= std::floor (s.revPhase);
                        }
                        const auto sign = c == 0 ? 1.0 : -1.0;
                        if (md == Mode::shifter)
                        {
                            s.shifter.phase += (fShift + sign * fDetune) / sr;
                            s.shifter.phase -= std::floor (s.shifter.phase);
                        }
                        else if (md == Mode::pitch)
                            s.pitch.restPhase (pitchRatio[c]);
                        else if (md == Mode::detune)
                        {
                            const auto wobble = 0.2 * s.drift.next (1.0, sr);
                            s.pitch.restPhase (std::pow (2.0, (sign * cents * (1.0 + wobble)) / 1200.0));
                        }
                    }
                    if (stereoRecord)
                        restRecord (satEnv);
                    for (int c = 0; c < 2 && ! stereoRecord; ++c)
                    {
                        if (freezeOn || (ppV && c == second))
                            continue;
                        if (vd != nullptr)
                        {
                            if (satEnv)
                                restSat (compEnv[c]);
                        }
                        else if (shapes)
                            restCharacter (ch[(std::size_t) c], c, md, ageV, satEnv);
                    }
                    if (lrOn && satEnv)
                        for (int c = 0; c < 2; ++c)
                            restSat (compEnvB[c]);
                    if (duck > 0.0f)
                    {
                        const auto e = 0.0f; // (+0.0f squared)
                        envelope += (e - envelope) * envAttack;
                        // (the key's level: at the floor, a constant, while the follower is at zero)
                        const auto keyDb = envelope == 0.0f ? -120.0 : 10.0 * std::log10 (std::max (1e-12, (double) envelope));
                        const auto x = keyDb - duckThresholdDb;
                        const auto tgt = x <= -3.0 ? 0.0 : x >= 3.0 ? x : (x + 3.0) * (x + 3.0) / 12.0;
                        duckGr = tgt > duckGr ? duckGr + (tgt - duckGr) * (double) envAttack : std::max (tgt, duckGr - duckReleaseStep);
                    }
                    else
                        duckGr = 0.0;
                    if (measuredTape)
                    {
                        hissOn = hissHold > 0 ? 1.0f : hissOn * hissFade;
                        hissHold = std::max (0L, hissHold - 1);
                    }
                }
                // the write positions (the loop's pushes of +0.0f, its history indices)
                wetPos = (wetPos + n) & 31;
                if (lawReads)
                    for (auto& pos : lawPos)
                        pos = (pos + n) & 63;
                if (measuredTape)
                    hissPos += (std::uint32_t) n;
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = ch[(std::size_t) c];
                    auto& b = bpath[(std::size_t) c];
                    s.line.skip (n);
                    b.line.skip (n);
                    if (md == Mode::pitch || md == Mode::detune)
                        s.pitch.line.skip (n);
                    if (preDiff && (stereoRecord || ! (freezeOn || (ppV && c == second))))
                        for (auto& a : s.diff)
                            a.line.skip (n);
                    if (preDiff && lrOn)
                        for (auto& a : b.diff)
                            a.line.skip (n);
                    if (postDiff && diffAmount > 0.0f)
                        for (auto& a : s.diffOut)
                            a.line.skip (n);
                }
                restFitted = true;
                return;
            }
            restFitted = false; // (process() runs the block, its set-up again: the same coefficients, no state touched)
        }
        else // (round 190zq: the loop is not compiled into the skipped block's copy)
        {
            for (int i = 0; i < n; ++i)
            {
                const float in[2] = { l[i], r[i] };
                wetPos = (wetPos + 1) & 31;

                // modulation (ms): wow / flutter in the tape characters, an LFO in the others
                lfoPhase += rate / sr;
                lfoPhase -= std::floor (lfoPhase);
                double modMs[2] = { 0.0, 0.0 };
                if (vd != nullptr && vd->wobbleCents > 0.0f) // round 147: the voicing's measured wobble
                {
                    voicePhase += vd->wobbleHz / sr;
                    voicePhase -= std::floor (voicePhase);
                    for (int c = 0; c < 2; ++c)
                    {
                        if (vd->wobbleRandom == 1) // both sides on one random swing when the reference's are in step
                            modMs[c] = c == 1 && vd->wobblePhase == 0.0f ? modMs[0]
                                                                         : wobbleMs * (double) ch[(std::size_t) c].drift.next (2.0 * vd->wobbleHz, sr); // ≈ unit rms
                        else
                        {
                            auto ph = voicePhase + (c == 1 ? (double) vd->wobblePhase : 0.0);
                            ph -= std::floor (ph);
                            // round 150: a triangle where the reference's delay track is one (wobbleRandom 2), in the sine's phase
                            const auto u = ph + 0.25 - std::floor (ph + 0.25);
                            modMs[c] = vd->wobbleRandom == 2 ? wobbleMs * (1.0 - 4.0 * std::abs (u - 0.5)) : wobbleMs * lfoSin (ph);
                        }
                    }
                    if (ppV) // round 150: the ping-pong's second side repeats the first one's echo as it is
                        modMs[second] = 0.0;
                }
                for (int c = 0; c < 2 && vd == nullptr; ++c)
                {
                    auto& s = ch[(std::size_t) c];
                    switch (modulation)
                    {
                        case ModSource::tape:
                            // measured: wow 100 % ≈ 14 c rms around 1.5–2.5 Hz, flutter 100 % ≈ 14 c rms at 7–15 Hz
                            modMs[c] = wowAmountMs * wowV * s.wow.next (4.0, sr)
                                       + flutterAmountMs * flutterV * 0.7 * (s.flutter1.next (18.0, sr) + s.flutter2.next (26.0, sr));
                            break;
                        case ModSource::sine:
                        {
                            auto ph = lfoPhase + (c == 1 && ! clockMod ? 0.25 : 0.0); // round 190dl: Clock = both sides in step
                            ph -= std::floor (ph);
                            double w = 0.0;
                            switch (lfoShape) // round 144: the LFO's wave (0 = the sine as before)
                            {
                                case 1: w = 1.0 - 4.0 * std::abs (ph - 0.5); break;                            // triangle
                                case 2: w = std::tanh (6.0 * lfoSin (ph)) / std::tanh (6.0); break; // square (soft edges)
                                case 3: w = 2.0 * ph - 1.0; break;                                             // saw
                                case 4: w = 0.5 * s.drift.next (rate * 2.0, sr); break;                        // random
                                default: w = lfoSin (ph); break;
                            }
                            // round 190dl: Clock — the swing is a fraction of the echo time (½ · depth), as a clocked line's
                            modMs[c] = clockMod ? 0.5 * depth * (c == 0 ? tL : tR) * w : modAmountMs * depth * depth * w;
                            break;
                        }
                        case ModSource::random:
                            modMs[c] = 0.5 * modAmountMs * depth * depth * 0.5 * s.drift.next (rate * 2.0, sr);
                            break;
                        case ModSource::none: break;
                    }
                }
                // round 183b: one tape transport in the Single style. The ValhallaDelay role's tail is mono there (L/R
                // correlation 0.998 with its default wow and flutter, as without them); two independent swings
                // decorrelated the sides (0.18) and, summed, combed the repeats (spectral fluctuation 3.4 x the reference's)
                if (vd == nullptr && modulation == ModSource::tape && st == Style::single)
                    modMs[1] = modMs[0];

                // targets in samples (tape glide when the time changes)
                double target[2] = { tL * 0.001 * sr, tR * 0.001 * sr };
                if (measuredTape) // round 190dl: 0.102 ms more per pass (measured, minimum-phase tones + this delay)
                    for (auto& t : target)
                        t += tapeLaw.extraMs * 0.001 * sr;
                if (primesOn)
                    for (auto& t : target)
                        t = (double) nearestPrime ((int) std::lround (t));
                if (lineLawOn) // round 190kw: the reference reads whole samples (its echoes land on them at 44.1 / 48 / 96 kHz)
                    for (auto& t : target)
                        t = std::round (t);
                double d[2];
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = ch[(std::size_t) c];
                    // (EffectSlot::engineRev 8 on, round 190xo: the glide moves at most 0.9 sample per sample, so the read
                    // head runs between 0.1x and 1.9x the tape speed; before, a 1/4 -> 8/1 jump swept 1.4 s of the line
                    // backwards in 12 ms: fxaudit's click on Note L / Note R, 10.8 / 10.1 dB)
                    const auto glided = engineRev >= 8 ? s.time.nextBounded (target[c], 0.12, sr, 0.9) : s.time.next (target[c], 0.12, sr);
                    d[c] = std::max (2.0, glided + modMs[c] * 0.001 * sr);
                    // round 190is (revision 1): a Schroeder allpass of small gain passes its input mostly delayed by its
                    // length, so the voicing's loop diffusion made every pass 33 ms (× size) longer than the echo time —
                    // the reference's diffused styles keep the time (refcap030 EchoBoy, irlv): read that much earlier
                    if (rev1 && diffAmount > 0.0f && ! postDiff)
                        d[c] = std::max (2.0, d[c] - diffDelay * diffScale * 0.001 * sr * (c == 1 ? 1.07 : 1.0));
                    else if (vdOn && diffAmount > 0.0f && ! postDiff) // round 190ly: the ValhallaDelay role likewise (its share)
                        d[c] = std::max (2.0, d[c] - vdComp * (c == 1 ? 1.07 : 1.0));
                    if (clockMod) // round 190dl: a swing of up to 1.5 x the time stays inside the line
                        d[c] = std::min (d[c], maxRead);
                }

                // read the echoes (read path: shifter / pitch / reverse / phaser / detune)
                float echo[2], fbSig[2], oddEcho[2] { 0.0f, 0.0f };
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = ch[(std::size_t) c];
                    float y = 0.0f;
                    if (rhythmOn)
                    {
                        // slot 0 comes back through the loop (the input of the last pass), the taps scale with the glide
                        const auto scale = target[c] > 1.0 ? d[c] / target[c] : 1.0;
                        fbSig[c] = s.line.at (std::min (maxRead, d[c]));
                        y = (float) (rSlot0 * loopG) * fbSig[c];
                        for (int k = 0; k < rCount; ++k)
                            y += (float) rTaps[(std::size_t) k].level * s.line.at (std::clamp (rTaps[(std::size_t) k].ms * 0.001 * sr * scale, 2.0, maxRead));
                    }
                    else if (st == Style::quad)
                    {
                        const auto e = c == 0 ? quadEl : quadEr;
                        float last = 0.0f, heard = 0.0f;
                        int count = 0;
                        for (int k = 1; k <= 4; ++k)
                        {
                            const auto v = s.line.at (std::max (2.0, d[c] * std::pow ((double) k / 4.0, e)));
                            if (tapOn[k - 1])
                            {
                                y += 0.5f * v;
                                heard += v;
                                ++count;
                            }
                            last = v;
                        }
                        // Repeat: the last tap feeds back (heard or not); Swell: the mean of the taps heard
                        fbSig[c] = swellOn ? (count > 0 ? heard / (float) count : 0.0f) : last;
                    }
                    else if (md == Mode::reverse)
                    {
                        y = reverseRead (s, d[c], std::pow (2.0, semis / 12.0));
                        fbSig[c] = y;
                    }
                    else if (lrOn)
                    {
                        // round 150: the L/R offset — the odd repeats from the first loop (T + odd offset, which feeds the
                        // second loop), the even ones from the second (T + even − odd offset), which feeds the first again
                        auto& b = bpath[(std::size_t) c];
                        oddEcho[c] = s.line.at (std::clamp (d[c] + offA[c], 2.0, maxRead));
                        y = oddEcho[c] + b.line.at (std::clamp (d[c] + offB[c] - offA[c], 2.0, maxRead));
                        fbSig[c] = b.line.at (std::clamp (d[c] - offA[c], 2.0, maxRead));
                    }
                    else if (twoTap)
                    {
                        // a loop of two echo times: odd repeats at T (1 + feel + groove), even ones at T (2 + feel)
                        fbSig[c] = s.line.at (std::min (maxRead, 2.0 * d[c]));
                        y = (1.0f + accentV) * s.line.at (std::clamp (d[c] * (1.0 + feelV + grooveV), 2.0, maxRead))
                            + (1.0f - accentV) * (float) g * s.line.at (std::clamp (d[c] * (2.0 + feelV), 2.0, maxRead));
                    }
                    else if (feelTap)
                    {
                        fbSig[c] = s.line.at (d[c]);
                        y = s.line.at (std::clamp (d[c] * (1.0 + feelV), 2.0, maxRead));
                    }
                    else
                    {
                        // the pitch shifter's window delays the echo by half a window: read that much earlier
                        const auto early = (md == Mode::pitch || md == Mode::detune) ? s.pitch.window * 0.5 : 0.0;
                        if (lineLawOn) // round 190kw: read the filter's half length early, through the linear-phase low-pass
                            y = lawRead (c, s.line.at (std::max (2.0, d[c] - early - (double) lawHalf)));
                        else
                            y = s.line.at (std::max (2.0, d[c] - early));
                        fbSig[c] = y;
                    }
                    const auto sign = c == 0 ? 1.0 : -1.0;
                    switch (md)
                    {
                        case Mode::shifter:
                            y = s.shifter.process (y, fShift + sign * fDetune, sr);
                            break;
                        case Mode::pitch:
                            y = s.pitch.process (y, std::pow (2.0, (semis + sign * cents / 100.0) / 12.0));
                            break;
                        case Mode::detune:
                        {
                            const auto wobble = 0.2 * s.drift.next (1.0, sr);
                            y = s.pitch.process (y, std::pow (2.0, (sign * cents * (1.0 + wobble)) / 1200.0));
                            break;
                        }
                        case Mode::phaser:
                        {
                            const auto lfo = lfoSin (lfoPhase + (c == 1 ? 0.25 : 0.0));
                            const auto fc = std::clamp (200.0 * std::pow (8.0, (double) ageV) * std::pow (2.0, 2.0 * depth * lfo), 40.0, 0.4 * sr);
                            const auto t = std::tan (pi * fc / sr);
                            const auto a = (float) ((t - 1.0) / (t + 1.0));
                            auto u = y;
                            for (auto& ap : s.phaser)
                                u = ap.process (u, a);
                            y = 0.5f * (y + u);
                            break;
                        }
                        default: break;
                    }
                    if (st != Style::quad && ! twoTap && ! feelTap && ! rhythmOn && ! lrOn) // the quad style feeds back its last tap as read
                        fbSig[c] = y;
                    if (vd != nullptr) // round 147: the voicing's output tone (once, on the way out)
                    {
                        y *= rev1 ? outLin * satSmall : outLin; // round 190is: the saturation's make-up, once
                        for (int k = 0; k < outN; ++k)
                            y = outQ[(std::size_t) k].process (y, c);
                    }
                    if (rev1) // round 190is: the echoes a few samples behind (wetLag)
                    {
                        wetBuf[(std::size_t) c][(std::size_t) wetPos] = y;
                        y = wetBuf[(std::size_t) c][(std::size_t) ((wetPos - wetLag) & 31)];
                    }
                    echo[c] = y;
                }

                // round 190dl: the measured tape stage's feedback tone (the repeats only; the first echo is not touched)
                if (measuredTape)
                {
                    fbChain.process (fbSig[0], fbSig[1]);
                    fbSig[0] *= fbGain;
                    fbSig[1] *= fbGain;
                }

                // loop inputs per style
                const auto mono = 0.5f * (in[0] + in[1]);
                const auto feed = freezeOn ? 0.0f : inG; // frozen: the input stays out of the loop; round 144: Input level
                float loopIn[2];
                if (ppV)
                {
                    // round 150 [EXEC] EchoBoy's Ping-Pong: (L + R) / √2 into the first side; the second side's echo is the
                    // first one's at full level (same tone), the pair comes back through the pair tone and the loop gain
                    auto back = fbSig[second] * pairLin;
                    for (int k = 0; k < pairN; ++k)
                        back = pairQ[(std::size_t) k].process (back, 0);
                    loopIn[first] = feed * (in[0] + in[1]) * 0.70710678f + (float) loopG * back;
                    loopIn[second] = fbSig[first];
                }
                else if (st == Style::pingPong && pairsOn)
                {
                    // in pairs: the start side → the other one at full level, the loop gain once per pair
                    loopIn[first] = feed * mono + (float) loopG * fbSig[second];
                    loopIn[second] = fbSig[first];
                }
                else if (st == Style::pingPong)
                {
                    // round 190kw: the line law feeds the start side its own input only (the reference's ping pong, measured on
                    // refcap030's programme: the left echo is the left input's, the right input is not heard)
                    const auto half = (float) std::sqrt (loopG);
                    loopIn[first] = feed * (lineLawOn ? in[first] : mono) + half * fbSig[second];
                    loopIn[second] = half * fbSig[first];
                }
                else
                {
                    const auto mine = 1.0f - crossV;
                    loopIn[0] = feed * in[0] + fbL * (float) loopG * (mine * fbSig[0] + crossV * fbSig[1]);
                    loopIn[1] = feed * in[1] + fbR * (float) loopG * (mine * fbSig[1] + crossV * fbSig[0]);
                }

                // round 190dl: the measured tape stage records both sides at once (diffusion first, as below)
                float rec[2] = { loopIn[0], loopIn[1] };
                const bool stereoRecord = measuredTape && ! freezeOn;
                if (stereoRecord)
                {
                    for (int c = 0; c < 2; ++c)
                        if (diffAmount > 0.0f && ! postDiff)
                            for (std::size_t k = 0; k < 4; ++k)
                                rec[c] = ch[(std::size_t) c].diff[k].process (rec[c], diffMs[k] * diffScale * 0.001 * sr * (c == 1 ? 1.07 : 1.0), diffG);
                    recordTape (rec, driveGain);
                }

                // write path: diffusion, character, cuts, a soft limit (feedback above 100 % stays bounded)
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = ch[(std::size_t) c];
                    auto u = loopIn[c];
                    if (freezeOn || (ppV && c == second)) // the loop as it is (round 150: the ping-pong copy too)
                    {
                        s.line.push (u);
                        continue;
                    }
                    if (stereoRecord)
                        u = rec[c];
                    else if (diffAmount > 0.0f && ! postDiff)
                        for (std::size_t k = 0; k < 4; ++k)
                            u = s.diff[k].process (u, diffMs[k] * diffScale * 0.001 * sr * (c == 1 ? 1.07 : 1.0), diffG);
                    if (stereoRecord)
                        ; // recorded above
                    else if (vd != nullptr) // round 147: the voicing's saturation and loop tone (every pass)
                    {
                        u = saturate (u, c);
                        for (int k = 0; k < loopN; ++k)
                            u = loopQ[(std::size_t) k].process (u, c);
                    }
                    else if (! (lineLawOn && md == Mode::clean && ageV <= 0.0f && driveGain <= 1.0f)) // round 190kw: a clean line
                        u = character (s, c, u, md, ageV, driveGain);
                    if constexpr (liveCut) // round 190xx: Live's Delay filter
                        u = liveLp.process (liveHp.process (u, c), c);
                    else
                        u = s.highCut.lp (s.lowCut.hp (u));
                    if (loopEq) // round 144: the loop EQ shapes every repeat again
                        u = eqTreble.process (eqMid.process (eqBass.process (u, c), c), c);
                    if (lofiOn)
                        u = lofiLp.process (u, c);
                    if (mult > 1) // round 147: Multiply's band
                        u = multLp2.process (multLp1.process (u, c), c);
                    s.line.push (lineLawOn ? (float) (lineLawLimit * std::tanh ((double) u / lineLawLimit)) : softLimit (u));
                }
                // round 150: the L/R offset's second loop gets the odd repeats (one more pass: gain, diffusion, colour, cuts)
                for (int c = 0; c < 2; ++c)
                {
                    auto& b = bpath[(std::size_t) c];
                    if (! lrOn)
                    {
                        b.line.push (0.0f);
                        continue;
                    }
                    auto u = (c == 0 ? fbL : fbR) * (float) loopG * oddEcho[c];
                    if (diffAmount > 0.0f && ! postDiff)
                        for (std::size_t k = 0; k < 4; ++k)
                            u = b.diff[k].process (u, diffMs[k] * diffScale * 0.001 * sr * (c == 1 ? 1.07 : 1.0), diffG);
                    u = saturate (u, compEnvB[c]);
                    for (int k = 0; k < loopN; ++k)
                        u = loopQB[(std::size_t) k].process (u, c);
                    u = b.highCut.lp (b.lowCut.hp (u));
                    if (loopEq)
                        u = eqTrebleB.process (eqMidB.process (eqBassB.process (u, c), c), c);
                    if (lofiOn)
                        u = lofiLpB.process (u, c);
                    if (mult > 1)
                        u = multLpB2.process (multLpB1.process (u, c), c);
                    b.line.push (softLimit (u));
                }

                // ducking, round 137 [EXEC] measured on the ValhallaDelay demo (REA_rodada137 §5): a gain reduction on the
                // echoes keyed by the input's level: GR = input rms − T, T = −51 dB × ducking^1.28 (a 6 dB soft knee),
                // fast attack (10 ms), released at ≈ 85 dB / s
                auto duckGain = 1.0f;
                if (duck > 0.0f)
                {
                    const auto e = mono * mono;
                    envelope += (e - envelope) * envAttack;
                    const auto keyDb = 10.0 * std::log10 (std::max (1e-12, (double) envelope));
                    const auto x = keyDb - duckThresholdDb;
                    const auto target = x <= -3.0 ? 0.0 : x >= 3.0 ? x : (x + 3.0) * (x + 3.0) / 12.0;
                    duckGr = target > duckGr ? duckGr + (target - duckGr) * (double) envAttack : std::max (target, duckGr - duckReleaseStep);
                    duckGain = (float) std::pow (10.0, -duckGr / 20.0);
                }
                else
                    duckGr = 0.0;

                // round 144: Diffusion post: the echoes diffused on their way out (the loop stays clean)
                if (postDiff && diffAmount > 0.0f)
                    for (int c = 0; c < 2; ++c)
                        for (std::size_t k = 0; k < 4; ++k)
                            echo[c] = ch[(std::size_t) c].diffOut[k].process (echo[c], diffMs[k] * diffScale * 0.001 * sr * (c == 1 ? 1.07 : 1.0), diffG);

                if (measuredTape) // round 190dl: the tape's hiss on the echoes while the tape holds anything (an idle insert
                {                 // stays silent: the hiss fades once the input and the echoes have been under −110 dBFS for one
                                  // echo time + 50 ms)
                    const auto level = std::max (std::max (std::abs (in[0]), std::abs (in[1])), std::max (std::abs (echo[0]), std::abs (echo[1])));
                    if (level > 3.2e-6f)
                        hissHold = (long) ((std::max (tL, tR) * 0.001 + 0.05) * sr);
                    hissOn = hissHold > 0 ? 1.0f : hissOn * hissFade;
                    hissHold = std::max (0L, hissHold - 1);
                    if (hissOn > 1e-4f)
                        for (int c = 0; c < 2; ++c)
                            echo[c] += hissOn * hiss (c);
                    ++hissPos;
                }

                // balance of the echoes, width (M / S of the echoes) and the equal-power mix
                echo[0] *= 1.0f - std::max (0.0f, balanceV);
                echo[1] *= 1.0f + std::min (0.0f, balanceV);
                const auto m = 0.5f * (echo[0] + echo[1]), sd = 0.5f * (echo[0] - echo[1]) * widthV;
                l[i] = dryGain * in[0] + wetGain * duckGain * (m + sd) * polarityL;
                r[i] = dryGain * in[1] + wetGain * duckGain * (m - sd) * polarityR;
            }
        }
    }

    enum class ModSource { none, tape, sine, random };

    struct Channel
    {
        LongLine line;
        PitchShifter pitch;
        Shifter shifter;
        std::array<Allpass, 4> diff;
        std::array<Allpass, 4> diffOut; // round 144: Diffusion post
        std::array<Ap1, 6> phaser;
        OnePole shelf, tapeLp1, tapeLp2, hifiLp, hifiHp, lowCut, highCut;
        RandomLfo wow, flutter1, flutter2, drift;
        Noise noise;
        Glide time;
        float held = 0.0f;
        double holdPhase = 0.0, revPhase = 0.0;
    };

    // round 190zq (a skipped block): crush (s, +0.0f, bits, hold)'s state step (its held value is +0.0f)
    static void restCrush (Channel& s, double hold) noexcept
    {
        s.holdPhase += 1.0;
        if (s.holdPhase >= hold)
        {
            s.holdPhase -= hold;
            s.held = 0.0f;
        }
    }
    // character (s, c, +0.0f, m, ageV, driveGain)'s state steps
    void restCharacter (Channel& s, int c, Mode m, float ageV, bool satEnv) noexcept
    {
        if (satEnv) // (its drive: every character runs it once)
            restSat (compEnv[c]);
        switch (m)
        {
            case Mode::lofi:
                restCrush (s, 1.0 + 5.0 * ageV);
                break;
            case Mode::bucket:
            case Mode::analog:
                s.noise.next();
                break;
            case Mode::digital:
            case Mode::pitch:
            case Mode::reverse:
            case Mode::detune:
                if (ageV > 0.0f)
                    restCrush (s, 1.0 + 1.5 * ageV * ageV);
                break;
            default: break;
        }
    }
    // reversed grains: two readers sweeping backwards through the last (1 + r)·D samples, Hann crossfade
    float reverseRead (Channel& s, double d, double r) noexcept
    {
        s.revPhase += 1.0 / std::max (64.0, d);
        s.revPhase -= std::floor (s.revPhase);
        float y = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            auto p = s.revPhase + 0.5 * k;
            p -= std::floor (p);
            const auto w = (float) std::sin (pi * p);
            y += w * w * s.line.at (2.0 + p * (1.0 + r) * d);
        }
        return y;
    }

    void configure (Mode m, double timeMsL, float ageV, int eraIndex = 0) noexcept
    {
        modAmountMs = 6.1;
        const auto bw = eraBandwidth (m, eraIndex); // round 137: Era (1 = Past)
        switch (m)
        {
            case Mode::tape:
            case Mode::lofi:
            case Mode::phaser:
            {
                // tape: the head bump / low-end loss (low shelf −5 dB), and a two-pole roll-off that falls with the
                // delay time (tape speed): ≈ 9 kHz at 100 ms, 5 kHz at 300 ms, 2.7 kHz at 1 s
                const auto fc = std::min (0.45 * sr, bw * (m == Mode::tape ? std::clamp (9000.0 * std::pow (std::max (1.0, timeMsL) / 100.0, -0.5), 1500.0, 10000.0) : 9000.0));
                for (auto& c : ch) // (round 190dl: the measured tape stage does not use these)
                {
                    if (m == Mode::tape && measuredTape)
                        break;
                    c.shelf.set (350.0, sr);
                    c.tapeLp1.set (fc, sr);
                    c.tapeLp2.set (fc, sr);
                }
                shaper.set (m == Mode::lofi ? 0.9f : 0.95f, m == Mode::lofi ? 0.0f : 0.11f);
                modulation = m == Mode::tape ? ModSource::tape : (m == Mode::lofi ? ModSource::sine : ModSource::none);
                if (m == Mode::tape && measuredTape)
                    designMeasuredTape (fc / (9000.0 / std::sqrt (3.0))); // the corners follow the classic law's tape speed and Era
                break;
            }
            case Mode::hifi:
            case Mode::shifter:
                for (auto& c : ch)
                {
                    c.hifiLp.set (13000.0, sr);
                    c.hifiHp.set (15.0, sr);
                }
                shaper.set (0.55f, m == Mode::hifi ? 0.17f : 0.0f);
                modulation = m == Mode::hifi ? ModSource::random : ModSource::none;
                break;
            case Mode::bucket:
                steep.set (1650.0 * bw, sr);
                shaper.set (0.6f, 0.05f);
                modulation = ModSource::sine;
                break;
            case Mode::analog:
                steep.set (3450.0 * bw, sr);
                shaper.set (1.525f, 0.0f);
                modulation = ModSource::sine;
                break;
            case Mode::digital:
            case Mode::pitch:
            case Mode::reverse:
            case Mode::detune:
                steep.set (std::min (0.45 * sr, 8000.0 * bw), sr);
                shaper.set (0.375f, 0.0f);
                modulation = m == Mode::digital ? ModSource::sine : ModSource::none;
                break;
            case Mode::clean:
            {
                // age = a steep low-pass: off at 0, 5.3 kHz at 50 %, 3.3 kHz at 100 %
                const auto a = (double) ageV;
                const auto fc = a < 0.5 ? 5300.0 * std::pow (24000.0 / 5300.0, (0.5 - a) / 0.5) : 3300.0 * std::pow (5300.0 / 3300.0, 2.0 * (1.0 - a));
                steep.set (fc, sr);
                shaper.set (0.3f, 0.0f);
                modulation = ModSource::sine;
                modAmountMs = 10.4;
                break;
            }
        }
    }

    // round 190dl [EXEC] (tp172d bank, ValhallaDelay's Tape mode at 300 ms, Wow / Flutter 0, Feedback 35 %, Era Past). Echo
    // train of an impulse: the first echo is the record tone R, every further pass feedback × Fb × R, where Fb (the feedback
    // path only) loses the lows each pass (−9 dB at 63 Hz, −4 dB at 200 Hz against 1.3 kHz); both minimum phase within
    // 0.02 rad plus 0.102 ms more delay per pass. Programme (drums, music, vocal at the same setting) comes out 2 … 4 dB
    // under that impulse gain, more so in the lows: a record level law with memory (a gentle mean-square compressor) and
    // a harder head curve. Cookbook sections first fitted on the impulse's third-octave magnitudes (R 0.51 dB rms, Fb
    // 0.43 dB rms), then all of it by Nelder-Mead on the four renders of that setting (mean waveform error + level +
    // third-octave spectrum): mean ESR −3.1 → −11.2 dB (the lab's fit_tape.cpp). The low passes of R move with the classic
    // law's tape-speed corner (`speed` = 1 at 300 ms, Past)
    void designMeasuredTape (double speed) noexcept
    {
        const auto& t = tapeLaw;
        shaper.set ((float) t.satK, (float) t.satBias);
        if (speed == tapeSpeed && sr == tapeSr) // (the coefficients only change with the time / Era / rate)
            return;
        tapeSpeed = speed;
        tapeSr = sr;
        Biquad q;
        q.shelf (sr, t.recShelfHz, t.recShelfDb, false, 0.7);
        recChain.set (0, q);
        q.peaking (sr, t.recPeakHz, t.recPeakQ, t.recPeakDb);
        recChain.set (1, q);
        q.filter (sr, 0, std::min (t.recLpHz * speed, 0.45 * sr), t.recLpQ);
        recChain.set (2, q);

        recGain = (float) std::pow (10.0, t.recGainDb / 20.0);
        q.filter (sr, 1, t.fbHpHz, t.fbHpQ);
        fbChain.set (0, q);
        q.shelf (sr, t.fbLowHz, t.fbLowDb, false, 0.7);
        fbChain.set (1, q);
        fbGain = (float) std::pow (10.0, t.fbGainDb / 20.0);
        hissGain = (float) std::pow (10.0, t.hissDb / 20.0);
        hissFade = (float) std::exp (-1.0 / (0.1 * sr)); // −43 dB in 0.5 s
        tapeAtt = 1.0 - std::exp (-1.0 / (std::max (0.01, t.compAttackMs) * 0.001 * sr));
        tapeRel = 1.0 - std::exp (-1.0 / (std::max (0.01, t.compReleaseMs) * 0.001 * sr));
    }

    // round 190dl: the record stage on both sides — the level law with memory (one mean-square follower for the pair), the
    // head's curve (or the chosen saturation type), the record tone
    void recordTape (float* u, float driveGain) noexcept
    {
        if (tapeLaw.compRatio > 1.0)
        {
            const auto e = std::max ((double) u[0] * u[0], (double) u[1] * u[1]);
            tapeEnv += (e > tapeEnv ? tapeAtt : tapeRel) * (e - tapeEnv);
            // the gain is worked out again when the level has risen by 0.5 dB (an attack: at once) or every 16 samples
            // (at ratio 1.06 that holds it within 0.03 dB); log2 / exp2 from the bits and a polynomial
            if (tapeEnv > tapeEnvAt * 1.1220184543 || --tapeCount <= 0)
            {
                tapeCount = 16;
                tapeEnvAt = tapeEnv;
                const auto over = 3.0102999566 * fastLog2 (tapeEnv + 1e-20) - tapeLaw.compThresholdDb, k = tapeLaw.compKneeDb;
                const auto x = over <= -0.5 * k ? 0.0 : over >= 0.5 * k ? over : (over + 0.5 * k) * (over + 0.5 * k) / (2.0 * k);
                tapeGainNow = x > 0.0 ? (float) fastExp2 (-x * (1.0 - 1.0 / tapeLaw.compRatio) / 6.0205999133) : 1.0f;
            }
            u[0] *= tapeGainNow;
            u[1] *= tapeGainNow;
        }
        for (int c = 0; c < 2; ++c)
            u[c] = satCurve != nullptr ? saturate (u[c], c) : shaper (u[c] * driveGain) / driveGain;
        recChain.process (u[0], u[1]);
        u[0] *= recGain;
        u[1] *= recGain;
    }

    // round 190dl [EXEC]: the Tape mode's hiss, −91.5 dBFS rms at Mix 100 % in the same bank (no input, before the first
    // echo; uncorrelated sides): pink noise (P. Kellet's economy filter) through a low pass at 4.5 kHz, 2.6 dB rms from the
    // reference's third-octave levels 40 Hz … 16 kHz. Made once in prepare () (2.7 s a side, read in a loop)
    void makeHiss() noexcept
    {
        Biquad lp;
        lp.filter (sr, 0, 4534.0, 0.3);
        for (int c = 0; c < 2; ++c)
        {
            Noise n { 0x2545f491u + 0x9e3779b9u * (std::uint32_t) c };
            float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
            for (int i = 0; i < hissLength + 4096; ++i) // (the first 4096 settle the filters)
            {
                const auto w = n.next();
                b0 = 0.99765f * b0 + w * 0.0990460f;
                b1 = 0.96300f * b1 + w * 0.2965164f;
                b2 = 0.57000f * b2 + w * 1.0526913f;
                const auto v = lp.process ((b0 + b1 + b2 + w * 0.1848f) * 0.11f, c);
                if (i >= 4096)
                    hissTab[(std::size_t) c][(std::size_t) (i - 4096)] = v;
            }
        }
    }
    float hiss (int c) noexcept { return hissTab[(std::size_t) c][(std::size_t) (hissPos & (hissLength - 1))] * hissGain; }

    float character (Channel& s, int c, float u, Mode m, float ageV, float driveGain) noexcept
    {
        // round 147: a chosen saturation type replaces the mode's own shaper
        const auto drive = [this, driveGain, c] (float x) { return satCurve != nullptr ? saturate (x, c) : shaper (x * driveGain) / driveGain; };
        switch (m)
        {
            case Mode::tape:
            case Mode::phaser:
                u = drive (u); // saturation at the record head, then the tape's response
                // round 183b: no −1.9 dB through the tape path (the ValhallaDelay demo, Mix 100 %, 300 ms, Feedback 70 %:
                // its first repeat sat 2.6 dB above ours and each further one lost 4.3 … 5.6 dB against our 6.5 … 7.9)
                u = u - 0.44f * s.shelf.lp (u); // −5 dB low shelf
                return s.tapeLp2.lp (s.tapeLp1.lp (u));
            case Mode::lofi:
            {
                u = u - 0.44f * s.shelf.lp (u);
                u = s.tapeLp2.lp (s.tapeLp1.lp (u));
                u = crush (s, u, 16.0 - 10.0 * ageV, 1.0 + 5.0 * ageV);
                return drive (u);
            }
            case Mode::hifi:
            case Mode::shifter:
                return drive (s.hifiLp.lp (s.hifiHp.hp (u)));
            case Mode::bucket:
            case Mode::analog:
            {
                u = drive (steep.process (u, c));
                const auto level = m == Mode::bucket ? 1e-3f : 2.5e-4f; // −60 / −72 dBFS at full age (∝ age²)
                return u + level * ageV * ageV * 1.73f * s.noise.next();
            }
            case Mode::digital:
            case Mode::pitch:
            case Mode::reverse:
            case Mode::detune:
            {
                u = drive (steep.process (u, c));
                if (ageV > 0.0f)
                    u = crush (s, u, 24.0 - 14.0 * ageV, 1.0 + 1.5 * ageV * ageV);
                return u;
            }
            case Mode::clean:
                return ageV > 0.0f ? drive (steep.process (u, c)) : drive (u);
        }
        return u;
    }

    // sample-and-hold rate reduction and bit-depth reduction (lo-fi / digital age)
    static float crush (Channel& s, float u, double bits, double hold) noexcept
    {
        s.holdPhase += 1.0;
        if (s.holdPhase >= hold)
        {
            s.holdPhase -= hold;
            const auto q = std::pow (2.0, std::clamp (bits, 4.0, 24.0) - 1.0);
            s.held = (float) (std::round ((double) u * q) / q);
        }
        return s.held;
    }

    // ---- the hybrid echo (round 124) -----------------------------------------------------------------------------
    // [EXEC] black-box measurement of the official H-Delay trial (docs/analise/REA_rodada124.md §5), our own code:
    // - ping-pong: the left line takes (L + R)/√2 plus fb² × the right echo; the right line takes the left echo; the left
    //   echo comes T after the input, every later pass T + 1 (single-sample impulses land exactly there);
    // - each write into a line goes through y = v·g, g = min (1 / (1 + |v|), released toward 1 with a 10 ms time
    //   constant): a lone impulse of 1/√2 comes back as 0.41421 = x / (1 + x), the next pass 0.29289 = f (0.41421);
    // - stereo: each side its own line, fb × its echo, the same gain on every write;
    // - analog: the same loop between an input gain and an output gain (fitted on impulses at -66 … +6 dBFS and her takes)
    //   and a gentle low tilt on the echoes; its hiss (≈ -85 dBFS) is not reproduced.
    static constexpr int hybridFirMax = 96; // round 190lf: LoFi's FIR, up to 192 kHz
    struct HybridState
    {
        LongLine a, b;
        double ga = 1.0, gb = 1.0, aPrev = 0.0, bPrev = 0.0;
        Biquad tilt;
        bool dirty = true;
        // round 190lf, law 1: the loop's filters per line (a = channel 0, b = channel 1), LoFi's FIR per line, the LFO
        Biquad hp, lp;
        std::array<std::array<double, hybridFirMax>, 2> fir {};
        int firPos = 0;
        // the LFO runs from the instance's start, not from a reset (measured: H-Delay's modulation keeps its phase across
        // the host's reset); prepare() restarts it
        double lfoPhase = 0.0, lfoSmooth = 0.0;
        Glide time; // round 190xs (EffectSlot::engineRev 9): the echo time in samples, glided (both laws)
    } hyb;
    // round 190lf: LoFi's low pass, LYNX's own design (a Kaiser-windowed sinc, linear phase) fitted to the measured
    // magnitude of H-Delay's LoFi echo (REA_rodada190lf_verb §3.2: 33 taps at 48 kHz, 6.34 kHz, β 4.8)
    std::array<double, hybridFirMax> hybFirK {};
    int hybFirN = 0;
    double hybFirRate = 0.0;
    void designHybridFir() noexcept
    {
        if (hybFirRate == sr)
            return;
        hybFirRate = sr;
        auto nTaps = (int) std::lround (33.0 * sr / 48000.0);
        nTaps = std::clamp (nTaps | 1, 3, hybridFirMax - 1);
        hybFirN = nTaps;
        const auto i0 = [] (double x) { // the modified Bessel function I0 (its series)
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        constexpr double beta = 4.8, fc = 6340.0;
        const auto wc = 2.0 * std::min (fc, 0.45 * sr) / sr, mid = 0.5 * (nTaps - 1), norm = i0 (beta);
        double total = 0.0;
        for (int k = 0; k < nTaps; ++k)
        {
            const auto n = (double) k - mid, r = n / mid;
            const auto sinc = n == 0.0 ? 1.0 : std::sin (pi * wc * n) / (pi * wc * n);
            hybFirK[(std::size_t) k] = wc * sinc * i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / norm;
            total += hybFirK[(std::size_t) k];
        }
        for (int k = 0; k < nTaps; ++k)
            hybFirK[(std::size_t) k] /= total;
    }
    double hybridFir (int line, double x) noexcept
    {
        auto& z = hyb.fir[(std::size_t) line];
        z[(std::size_t) hyb.firPos] = x;
        double y = 0.0;
        for (int k = 0, j = hyb.firPos; k < hybFirN; ++k, j = (j == 0 ? hybFirN - 1 : j - 1))
            y += hybFirK[(std::size_t) k] * z[(std::size_t) j];
        return y;
    }
    static constexpr double analogIn = 0.8866, analogOut = 0.9776;

    static inline double linkedGain (double level, double& g, double rel) noexcept
    {
        const auto inst = 1.0 / (1.0 + level);
        g = std::min (inst, 1.0 - (1.0 - g) * rel);
        return g;
    }

    void hybridProcess (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        if (p[hybridLaw] >= 0.5f) // round 190lf: the measured H-Delay loop (filters, LoFi, modulation)
        {
            hybridLaw1 (l, r, n, p, bpm);
            return;
        }
        if (hyb.a.empty() || hyb.dirty)
        {
            if (hyb.a.empty())
            {
                hyb.a.allocate (sr * 3.6 + 8.0);
                hyb.b.allocate (sr * 3.6 + 8.0);
            }
            hyb.a.clear();
            hyb.b.clear();
            hyb.ga = hyb.gb = 1.0;
            hyb.aPrev = hyb.bPrev = 0.0;
            hyb.tilt.reset();
            hyb.time = Glide();
            hyb.dirty = false;
        }
        const bool analog = hybridOf (p[hybrid]) == 2;
        const bool pp = styleOf (p[style]) == Style::pingPong;
        const bool startRight = p[startSide] >= 0.5f;
        const auto t = std::clamp ((int) std::lround (sideMs (p, false, bpm) * sr / 1000.0), 1, (int) hyb.a.maxDelay());
        // (EffectSlot::engineRev 9 on, round 190xs: a new time glides as the Echo engine's does, 0.12 s and at most 0.9 sample
        // per sample, read between samples while it moves; before, the read jumped to the new whole-sample time: a step)
        const bool glides = engineRev >= 9;
        const auto fb = feedbackGain (p[feedback]); // H-Delay's feedback / 100 (0 … 2)
        const auto fbPair = fb * fb;
        float dryGain = 1.0f, wetGain = 0.0f;
        equalPowerMix (p[mix], dryGain, wetGain); // [EXEC] cos / sin of mix × 90° (Analog off, 0 … 100 % in 10 % steps)
        // [EXEC] the output level applies to the whole output, dry included (her mix-54 / +4.6 dB state)
        const auto outLevel = (float) std::pow (10.0, outputDb (p[output]) / 20.0);
        wetGain *= outLevel;
        dryGain *= outLevel;
        if (hybridOf (p[hybrid]) == 2)
            dryGain *= 0.928f; // [EXEC] analog: the dry path goes through the analog stage too (her mix-41 state on her take)
        const auto rel = std::exp (-1.0 / (0.010 * sr));
        const auto inGain = analog ? analogIn : 1.0, outGain = analog ? analogOut : 1.0;
        if (analog)
            hyb.tilt.shelf (sr, 942.0, 0.63, false, 0.5);
        constexpr double invSqrt2 = 0.70710678118654752;
        for (int i = 0; i < n; ++i)
        {
            const double xl = l[i], xr = r[i];
            double aOut, bOut;
            if (const auto tv = glides ? hyb.time.nextLanding ((double) t, 0.12, sr, 0.9) : (double) t; tv == (double) t)
                aOut = hyb.a.tap (t), bOut = hyb.b.tap (t);
            else
                aOut = hyb.a.atGliding (tv), bOut = hyb.b.atGliding (tv);
            // the two lines share one gain (a loud left pass also turns the right one down)
            const auto va = pp ? inGain * (xl + xr) * invSqrt2 + fbPair * hyb.bPrev : inGain * xl + fb * hyb.aPrev;
            const auto vb = pp ? hyb.aPrev : inGain * xr + fb * hyb.bPrev;
            const auto g = linkedGain (std::max (std::fabs (va), std::fabs (vb)), hyb.ga, rel);
            hyb.a.push ((float) (va * g));
            hyb.b.push ((float) (vb * g));
            hyb.aPrev = aOut;
            hyb.bPrev = bOut;
            float el = (float) (aOut * outGain), er = (float) (bOut * outGain);
            if (pp && startRight) // round 135w: the first echo on the right
                std::swap (el, er);
            if (analog)
            {
                el = hyb.tilt.process (el, 0);
                er = hyb.tilt.process (er, 1);
            }
            l[i] = dryGain * (float) xl + wetGain * el * (p[phaseL] >= 0.5f ? -1.0f : 1.0f);
            r[i] = dryGain * (float) xr + wetGain * er * (p[phaseR] >= 0.5f ? -1.0f : 1.0f);
        }
    }

    // ---- round 190lf: the hybrid echo's law 1 -----------------------------------------------------------------------
    // [EXEC] black-box probes of H-Delay in Waves demo mode on refcap030's host (REA_rodada190lf_verb.md §3), our own code:
    // - HiPass / LoPass: 2nd-order sections inside the loop (every pass filters again: the second echo carries the
    //   response twice), Q 0.80 (high pass) / 0.95 (low pass), the knob's frequency through a bilinear map without
    //   pre-warping (5 kHz → 4.83 kHz, 7.86 kHz → 7.26 kHz at 48 kHz); fitted to the impulse responses within 0.03 dB;
    // - LoFi: a steep linear-phase low pass inside the loop whose delay is taken off the echo time (each pass lands on
    //   T): flat to 4.5 kHz, −4.4 dB at 6 kHz, −27 dB at 8 kHz (here LYNX's own Kaiser-windowed sinc, ±0.6 dB to −40 dB);
    // - modulation: a triangle LFO through a one-pole of 0.37 s (measured from its harmonics: H3 / H1 0.072 at a 5 s
    //   period, 0.094 at 10 s, 0.04 at 1 s) swings the read delay by ± depth · T / 2 (depth 0 … 1), both lines in step;
    //   the LFO starts at the centre, rising, when the instance starts, and runs on across resets.
    void hybridLaw1 (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        const auto need = sr * 3.6 * 1.6 + 8.0; // the longest time and its swing
        if (hyb.a.empty() || hyb.dirty || hyb.a.maxDelay() < need - 16.0)
        {
            if (hyb.a.empty() || hyb.a.maxDelay() < need - 16.0)
            {
                hyb.a.allocate (need);
                hyb.b.allocate (need);
            }
            hyb.a.clear();
            hyb.b.clear();
            hyb.ga = hyb.gb = 1.0;
            hyb.aPrev = hyb.bPrev = 0.0;
            hyb.tilt.reset();
            hyb.hp.reset();
            hyb.lp.reset();
            for (auto& z : hyb.fir)
                z.fill (0.0);
            hyb.firPos = 0;
            hyb.time = Glide();
            hyb.dirty = false;
        }
        const bool analog = hybridOf (p[hybrid]) == 2;
        const bool pp = styleOf (p[style]) == Style::pingPong;
        const bool startRight = p[startSide] >= 0.5f;
        const bool lofiOn = p[lofi] >= 0.5f;
        if (lofiOn)
            designHybridFir();
        const int firDelay = lofiOn ? (hybFirN - 1) / 2 : 0;
        const auto maxT = (int) (hyb.a.maxDelay() / 1.6);
        const auto t = std::clamp ((int) std::lround (sideMs (p, false, bpm) * sr / 1000.0), firDelay + 1, maxT);
        const auto fb = feedbackGain (p[feedback]);
        const auto fbPair = fb * fb;
        float dryGain = 1.0f, wetGain = 0.0f;
        equalPowerMix (p[mix], dryGain, wetGain);
        const auto outLevel = (float) std::pow (10.0, outputDb (p[output]) / 20.0);
        wetGain *= outLevel;
        dryGain *= outLevel;
        if (analog)
            dryGain *= 0.928f;
        const auto rel = std::exp (-1.0 / (0.010 * sr));
        const auto inGain = analog ? analogIn : 1.0, outGain = analog ? analogOut : 1.0;
        if (analog)
            hyb.tilt.shelf (sr, 942.0, 0.63, false, 0.5);
        // the knobs' corners as the reference maps them (a bilinear transform without pre-warping)
        const auto warped = [&] (double hz) { return sr / pi * std::atan (pi * std::min (hz, 0.49 * sr) / sr); };
        const bool hpOn = p[hybridHp] > 0.0f, lpOn = p[hybridLp] > 0.0f;
        if (hpOn)
            hyb.hp.filter (sr, 1, warped (hybridFilterHz (p[hybridHp])), 0.80);
        if (lpOn)
            hyb.lp.filter (sr, 0, warped (hybridFilterHz (p[hybridLp])), 0.95);
        const auto depth = (double) clamp01 (p[hybridDepth]);
        const bool modOn = depth > 0.0;
        const auto lfoInc = std::max (0.0, (double) p[hybridRate] * 20.0) / sr;
        const auto lfoA = std::exp (-1.0 / (0.37 * sr));
        const bool glides = engineRev >= 9; // (round 190xs: the time glides, as in law 0)
        constexpr double invSqrt2 = 0.70710678118654752;
        const auto phl = p[phaseL] >= 0.5f ? -1.0f : 1.0f, phr = p[phaseR] >= 0.5f ? -1.0f : 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const double xl = l[i], xr = r[i];
            // the LFO: a triangle from 0 rising (phase 0 … 1), smoothed (runs whether or not the depth is up)
            const auto u = hyb.lfoPhase;
            const auto tri = u < 0.25 ? 4.0 * u : (u < 0.75 ? 2.0 - 4.0 * u : 4.0 * u - 4.0);
            hyb.lfoSmooth = tri + lfoA * (hyb.lfoSmooth - tri);
            hyb.lfoPhase += lfoInc;
            if (hyb.lfoPhase >= 1.0)
                hyb.lfoPhase -= 1.0;
            double aOut, bOut;
            const auto tv = glides ? hyb.time.nextLanding ((double) t, 0.12, sr, 0.9) : (double) t;
            if (modOn)
            {
                const auto d = (tv - firDelay) + 0.5 * depth * tv * hyb.lfoSmooth;
                aOut = hyb.a.at (d);
                bOut = hyb.b.at (d);
            }
            else if (tv != (double) t)
            {
                aOut = hyb.a.atGliding (tv - firDelay);
                bOut = hyb.b.atGliding (tv - firDelay);
            }
            else
            {
                aOut = hyb.a.tap (t - firDelay);
                bOut = hyb.b.tap (t - firDelay);
            }
            const auto va = pp ? inGain * (xl + xr) * invSqrt2 + fbPair * hyb.bPrev : inGain * xl + fb * hyb.aPrev;
            const auto vb = pp ? hyb.aPrev : inGain * xr + fb * hyb.bPrev;
            const auto g = linkedGain (std::max (std::fabs (va), std::fabs (vb)), hyb.ga, rel);
            double wa = va * g, wb = vb * g;
            if (hpOn)
            {
                wa = hyb.hp.process ((float) wa, 0);
                wb = hyb.hp.process ((float) wb, 1);
            }
            if (lpOn)
            {
                wa = hyb.lp.process ((float) wa, 0);
                wb = hyb.lp.process ((float) wb, 1);
            }
            if (lofiOn)
            {
                wa = hybridFir (0, wa);
                wb = hybridFir (1, wb);
                hyb.firPos = hyb.firPos + 1 >= hybFirN ? 0 : hyb.firPos + 1;
            }
            hyb.a.push ((float) wa);
            hyb.b.push ((float) wb);
            hyb.aPrev = aOut;
            hyb.bPrev = bOut;
            float el = (float) (aOut * outGain), er = (float) (bOut * outGain);
            if (pp && startRight)
                std::swap (el, er);
            if (analog)
            {
                el = hyb.tilt.process (el, 0);
                er = hyb.tilt.process (er, 1);
            }
            l[i] = dryGain * (float) xl + wetGain * el * phl;
            r[i] = dryGain * (float) xr + wetGain * er * phr;
        }
    }

    // ---- the tape voicing (round 136) ------------------------------------------------------------------------------
    // [EXEC] black-box impulse responses of the official EchoBoy trial at her saved states (REA_rodada136 §4), our own
    // code: each output side is z[n] = Σ_k g_k·F(v)[n − d_k] + G·F(z)[n − P], v = the input (both sides summed for the
    // ping-pong, each its own otherwise) through a soft saturation, F = a pass's colour (the tap and a one-pole tail
    // b·ρ^(m−1)), d_k = m_k·T + offset samples (T = the note at the tempo; the offsets measured with the trial's 32-sample
    // latency removed), G = the loop gain per period P; the edited ping-pong style adds eight diffusion taps around each
    // first tap; the pass colour is a 3rd-order IIR fitted to the deconvolved pass kernel (−21 dB ping-pong, −57 dB
    // studio tape). No delay modulation was found (constant integer delays); her hiss-level noise is not reproduced.
    struct TapeSide
    {
        int taps;
        double mult[2];
        int off[2];
        double gain[2]; // gain[1] is relative to gain[0] at the reference loop gain, scaled by √(G / g0)
    };
    struct TapeVoicingData
    {
        bool sum;
        double satC, satP;
        double b[4], a[4];         // the pass colour: a 3rd-order IIR, unity tap (a[0] = 1)
        bool ghosts;
        double g0;                 // the loop gain the second-tap ratios were measured at
        TapeSide side[2];
        double periodMult;
    };
    static const TapeVoicingData& tapeData (int k) noexcept
    {
        static const TapeVoicingData v[tapeVoicingCount] {
            // ping-pong, edited style (her 9 + 6 + 3 main states): L one beat + 38, R two beats + 43, loop two beats;
            // the saturation constant is the per-channel one doubled (both inputs are summed before it)
            { true, 2.64, 1.585, { 1.02697244, -2.98057822, 2.88052472, -0.926918896 }, { 1, -2.92001423, 2.84046497, -0.920450366 }, true, 0.356, { { 1, { 1.0, 0.0 }, { 38, 0 }, { 0.3887, 0.0 } }, { 1, { 2.0, 0.0 }, { 43, 0 }, { 0.3887, 0.0 } } }, 2.0 },
            // studio tape, single: L at T − 184 and 2T + 296, R at T + 200 and 2T − 280, loop 2T
            { false, 1.8895, 3.7594, { 1.00009827, -2.77614305, 2.55245962, -0.776414786 }, { 1, -2.81491464, 2.63055012, -0.815634356 }, false, 0.0574, { { 2, { 1.0, 2.0 }, { -184, 296 }, { 0.5748, 0.2592 } }, { 2, { 1.0, 2.0 }, { 200, -280 }, { 0.5748, 0.2592 } } }, 2.0 },
            // studio tape with its saturation up (her 1/8-note states)
            { false, 3.5838, 1.4594, { 1.00009827, -2.77614305, 2.55245962, -0.776414786 }, { 1, -2.81491464, 2.63055012, -0.815634356 }, false, 0.0466, { { 2, { 1.0, 2.0 }, { -184, 296 }, { 0.6100, 0.2350 } }, { 2, { 1.0, 2.0 }, { 200, -280 }, { 0.6100, 0.2350 } } }, 2.0 },
        };
        return v[std::clamp (k - 1, 0, tapeVoicingCount - 1)];
    }
    struct TapeState
    {
        LongLine in[2], z[2];
        double passX[2][2][3] {}, passY[2][2][3] {}, loopX[2][3] {}, loopY[2][3] {};
        bool dirty = true;
        // round 148: the ping-pong's measured kernels (first pass and loop per side) and the lines their output is read from
        BlockConvolver first[2], loop[2];
        LongLine firstOut[2], loopOut[2];
        double kernelRate = 0.0;
        Glide time; // round 190xs (EffectSlot::engineRev 9): the base time T in samples, glided
    } tape;

    // round 148: [EXEC] EchoBoy's ping-pong (her edited style) on the official trial: an impulse's first pass and each
    // recirculation are linear (round 136); its 3rd-order colour + eight diffusion taps left the first pass at −18 dB.
    // The measured kernels themselves (4500 samples around each side's tap, 1280 around the loop period) are used now,
    // resampled for other rates (linear interpolation of the 48 kHz kernel, scaled by 48000 / rate) [model]
    void tapeKernels() noexcept
    {
        if (tape.kernelRate == sr && tape.first[0].ready())
            return;
        tape.kernelRate = sr;
        auto resampled = [this] (const float* k, int n) {
            const double ratio = 48000.0 / sr;
            const int m = std::max (1, (int) std::lround (n / ratio));
            std::vector<float> out ((std::size_t) m);
            for (int i = 0; i < m; ++i)
            {
                const double t = i * ratio;
                const int j = (int) t;
                const double f = t - j;
                const double a = j < n ? k[j] : 0.0, b = j + 1 < n ? k[j + 1] : 0.0;
                out[(std::size_t) i] = (float) ((a + (b - a) * f) * ratio);
            }
            return out;
        };
        tape.first[0].setKernel (resampled (ppkernels::ppFirstL, (int) std::size (ppkernels::ppFirstL)));
        tape.first[1].setKernel (resampled (ppkernels::ppFirstR, (int) std::size (ppkernels::ppFirstR)));
        tape.loop[0].setKernel (resampled (ppkernels::ppLoopL, (int) std::size (ppkernels::ppLoopL)), 128);
        tape.loop[1].setKernel (resampled (ppkernels::ppLoopR, (int) std::size (ppkernels::ppLoopR)), 128);
        for (int c = 0; c < 2; ++c)
        {
            tape.firstOut[c].allocate (sr * 4.6 + 1300.0);
            tape.loopOut[c].allocate (sr * 4.6 + 1300.0);
        }
    }

    // the pass colour (direct form I, 3rd order)
    static double colour (const TapeVoicingData& v, double x, double* xh, double* yh) noexcept
    {
        const double y = v.b[0] * x + v.b[1] * xh[0] + v.b[2] * xh[1] + v.b[3] * xh[2] - v.a[1] * yh[0] - v.a[2] * yh[1] - v.a[3] * yh[2];
        xh[2] = xh[1]; xh[1] = xh[0]; xh[0] = x;
        yh[2] = yh[1]; yh[1] = yh[0]; yh[0] = y;
        return y;
    }

    static double loopBound (double x) noexcept
    {
        if (! std::isfinite (x)) return 0.0;
        const auto a = std::abs (x);
        return a <= 4.0 ? x : std::copysign (4.0 + std::tanh (a - 4.0), x);
    }

    static double tapeSide (double x, double c, double p) noexcept
    {
        return x / std::pow (1.0 + std::pow (std::abs (x / c), p), 1.0 / p);
    }

    void tapeProcess (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        const auto& v = tapeData (tapeVoicingOf (p[tapeVoicing]));
        if (tape.in[0].empty() || tape.dirty)
        {
            for (int c = 0; c < 2; ++c)
            {
                if (tape.in[c].empty())
                {
                    tape.in[c].allocate (sr * 4.6 + 1300.0);
                    tape.z[c].allocate (sr * 4.6 + 1300.0);
                }
                tape.in[c].clear();
                tape.z[c].clear();
                if (tape.first[c].ready())
                {
                    tape.first[c].reset();
                    tape.loop[c].reset();
                    tape.firstOut[c].clear();
                    tape.loopOut[c].clear();
                }
                for (int k = 0; k < 2; ++k)
                    for (int j = 0; j < 3; ++j)
                        tape.passX[c][k][j] = tape.passY[c][k][j] = 0.0;
                for (int j = 0; j < 3; ++j)
                    tape.loopX[c][j] = tape.loopY[c][j] = 0.0;
            }
            tape.time = Glide();
            tape.dirty = false;
        }
        const double T = sideMs (p, false, bpm) * sr / 1000.0;
        const double maxD = tape.in[0].maxDelay() - 700.0;
        const double G = std::clamp (feedbackGain (p[feedback]), 0.0, 1.2);
        const double r2 = v.g0 > 0.0 ? std::sqrt (G / v.g0) : 0.0;
        const int P = (int) std::clamp (std::lround (v.periodMult * T), 2L, (long) maxD);
        float dryGain = 1.0f, wetGain = 0.0f;
        equalPowerMix (p[mix], dryGain, wetGain); // [EXEC] her mix 50 / 53 % states: dry cos, wet sin
        wetGain *= (float) std::pow (10.0, outputDb (p[output]) / 20.0);
        static constexpr int ghostOff[2][8] { { -595, -493, -366, -300, 300, 366, 493, 595 },
                                              { -641, -519, -465, -331, 331, 465, 519, 641 } }; // [EXEC] per side
        static constexpr double ghostGain[8] { -0.1532, -0.1532, -0.1532, -0.1532, 0.1481, 0.1481, 0.1481, 0.1481 };
        int d[2][2];
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 2; ++k)
                d[c][k] = (int) std::clamp (std::lround (v.side[c].mult[k] * T) + v.side[c].off[k], 1L, (long) maxD);
        // (EffectSlot::engineRev 9 on, round 190xs: a new time glides as the Echo engine's does, 0.12 s and at most 0.9
        // sample per sample, every read between samples while it moves; before, the reads jumped to the new times: a step.
        // At rest the whole-sample reads below, unchanged)
        const bool glides = engineRev >= 9;
        const auto glideT = [&]() noexcept { return glides ? tape.time.nextLanding (T, 0.12, sr, 0.9) : T; };
        const auto frac = [&] (double x) noexcept { return std::clamp (x, 2.0, maxD); };
        if (v.ghosts) // the ping-pong: the measured kernels (when the delays leave room for their lead-in)
        {
            tapeKernels();
            const double rs = sr / 48000.0;
            const int pre = (int) std::lround (ppkernels::ppPre * rs), loopPre = (int) std::lround (ppkernels::ppLoopPre * rs);
            const int bFirst = tape.first[0].latency(), bLoop = tape.loop[0].latency();
            int df[2];
            for (int c = 0; c < 2; ++c)
                df[c] = d[c][0] - pre - bFirst;
            const int dl = P - loopPre - bLoop;
            if (df[0] >= 1 && df[1] >= 1 && dl >= 1)
            {
                for (int i = 0; i < n; ++i)
                {
                    const double xl = l[i], xr = r[i];
                    // the input curve and a gentle one in the loop, refitted with the kernels on her state-0 takes
                    // (tmp/vox148/eb/ebsatfit.py: go / kwe / lu −25.8 / −33.3 / −28.7 → −27.2 / −33.4 / −29.4 dB)
                    const double sat = tapeSide (xl + xr, 2.4933, 1.6387);
                    const double Tv = glideT();
                    double out[2];
                    for (int c = 0; c < 2; ++c)
                    {
                        const double first = Tv == T ? tape.firstOut[c].tap (df[c])
                                                     : tape.firstOut[c].atGliding (frac (v.side[c].mult[0] * Tv + v.side[c].off[0]) - pre - bFirst);
                        const double loopIn = Tv == T ? tape.loopOut[c].tap (dl)
                                                      : tape.loopOut[c].atGliding (frac (v.periodMult * Tv) - loopPre - bLoop);
                        const double z = first + G * tapeSide (loopIn, 4.1677, 1.2692);
                        tape.firstOut[c].push (tape.first[c].push ((float) sat));
                        tape.loopOut[c].push (tape.loop[c].push ((float) z));
                        out[c] = z;
                    }
                    l[i] = dryGain * (float) xl + wetGain * (float) out[0];
                    r[i] = dryGain * (float) xr + wetGain * (float) out[1];
                }
                return;
            }
        }
        for (int i = 0; i < n; ++i)
        {
            const double xl = l[i], xr = r[i];
            const double Tv = glideT();
            const bool still = Tv == T;
            double out[2];
            for (int c = 0; c < 2; ++c)
            {
                const double raw = v.sum ? xl + xr : (c == 0 ? xl : xr);
                const double sat = tapeSide (raw, v.satC, v.satP);
                const auto& sd = v.side[c];
                double acc = 0.0;
                for (int k = 0; k < sd.taps; ++k)
                {
                    const double g = k == 0 ? sd.gain[0] : sd.gain[0] * sd.gain[1] * r2;
                    const double dk = still ? 0.0 : frac (sd.mult[k] * Tv + sd.off[k]);
                    double x = still ? tape.in[c].tap (d[c][k]) : tape.in[c].atGliding (dk);
                    if (v.ghosts)
                        for (int j = 0; j < 8; ++j)
                            x += ghostGain[j] * (still ? tape.in[c].tap (d[c][k] + ghostOff[c][j]) : tape.in[c].atGliding (dk + ghostOff[c][j]));
                    acc += g * colour (v, x, tape.passX[c][k], tape.passY[c][k]);
                }
                // the loop: G·F(z)[n − P]
                const double y = colour (v, still ? tape.z[c].tap (P) : tape.z[c].atGliding (frac (v.periodMult * Tv)), tape.loopX[c], tape.loopY[c]);
                // round 166f: a loop gain at or above 1 (feedback at the top with a short time) grew the loop without
                // bound until it overflowed (inf − inf = NaN, the selftest's effect fuzz); bounded at ±5 like a loop
                // that clips, unchanged below ±4 (+12 dBFS), so every normal level sounds exactly as before
                const double z = loopBound (acc + G * y);
                tape.in[c].push ((float) sat); // (after the reads: tap (d) = x[n − d])
                tape.z[c].push ((float) z);
                out[c] = z;
            }
            l[i] = dryGain * (float) xl + wetGain * (float) out[0];
            r[i] = dryGain * (float) xr + wetGain * (float) out[1];
        }
    }

    // ---- round 147: the saturation curve of the block (a voicing's own or a chosen type) -------------------------------
    void prepareSaturation (const VoicingData* v, double driveDb) noexcept
    {
        satCurve = v;
        if (v == nullptr)
            return;
        if (v->comp != 0)
        {
            satThreshold = satStep (v->thresholdDb, driveDb);
            satMakeup = satStep (v->makeupDb, driveDb);
            satSmall = std::pow (10.0, satMakeup / 20.0);
            compAttack = 1.0 - std::exp (-1.0 / (0.004 * sr));
            compRelease = 1.0 - std::exp (-1.0 / (0.120 * sr));
        }
        else
        {
            satDrive = std::pow (10.0, satStep (v->driveDb, driveDb) / 20.0);
            satGain = std::pow (10.0, satStep (v->gainDb, driveDb) / 20.0);
            satSmall = satGain;
            satSlope = std::pow (1.0 + std::pow (std::abs ((double) v->b), (double) v->p), -1.0 / v->p - 1.0);
            satKb = kneeShape ((double) v->b, (double) v->p);
        }
    }

    float saturate (float x, int c) noexcept { return saturate (x, compEnv[c]); }
    float saturate (float x, double& e) noexcept
    {
        const auto& v = *satCurve;
        if (v.comp != 0)
        {
            const auto a = (double) std::abs (x);
            e += (a - e) * (a > e ? compAttack : compRelease);
            const auto lvl = 20.0 * std::log10 (std::max (1e-9, e));
            const auto gdb = (satLoopUnity ? 0.0 : satMakeup) - compressCurve (lvl - satThreshold, v.ratio);
            return (float) (x * std::exp (gdb * 0.11512925464970228)); // 10^(dB / 20)
        }
        const auto u = satDrive * (double) x + (double) v.b;
        const auto y = (kneeShape (u, (double) v.p) - satKb) / satSlope;
        return (float) ((satLoopUnity ? 1.0 : satGain) * y / satDrive);
    }

    // round 190kw: the line law's read filter (taps, half length, the rate they were made for) and its history per side
    std::array<float, 33> lawTaps {};
    int lawHalf = 0;
    double lawSr = 0.0;
    std::array<std::array<float, 64>, 2> lawHist {};
    int lawPos[2] {};
    float lawRead (int c, float x) noexcept
    {
        auto& hst = lawHist[(std::size_t) c];
        auto& pos = lawPos[c];
        pos = (pos + 1) & 63;
        hst[(std::size_t) pos] = x;
        float y = 0.0f;
        for (int k = 0; k <= 2 * lawHalf; ++k)
            y += lawTaps[(std::size_t) k] * hst[(std::size_t) ((pos - k) & 63)];
        return y;
    }

    const VoicingData* satCurve = nullptr;
    std::array<std::array<float, 32>, 2> wetBuf {};
    int wetPos = 0, wetLag = 8;
    bool satLoopUnity = false; // round 190is: the voicing's loop saturates at unity small-signal gain (revision 1)
    double satSmall = 1.0;     // the curve's small-signal gain (its make-up), heard once on the echoes in revision 1
    double satDrive = 1.0, satGain = 1.0, satSlope = 1.0, satKb = 0.0, satThreshold = 0.0, satMakeup = 0.0;
    double compAttack = 0.0, compRelease = 0.0, compEnv[2] {};
    std::array<Biquad, 9> outQ {};
    std::array<Biquad, 4> loopQ {};
    int outN = 0, loopN = 0, toneVoicing = -1;
    double toneSr = 0.0, voicePhase = 0.0, wobbleMs = 0.0;
    float outLin = 1.0f;
    Butter8 multLp1, multLp2;
    // round 150: the L/R offset's second loop per side (the even repeats; its own write path state) and the ping-pong
    // pair tone
    struct SecondLoop
    {
        LongLine line;
        std::array<Allpass, 4> diff;
        OnePole lowCut, highCut;
    };
    std::array<SecondLoop, 2> bpath;
    std::array<Biquad, 4> loopQB {};
    Biquad eqBassB, eqMidB, eqTrebleB;
    Biquad liveHp, liveLp; // round 190xx (liveFilter)
    Butter8 lofiLpB, multLpB1, multLpB2;
    double compEnvB[2] {};
    std::array<Biquad, 6> pairQ {};
    int pairN = 0, pairVoicing = -1;
    float pairLin = 1.0f;
    double pairSr = 0.0;

    double sr = 48000.0;
    std::array<Channel, 2> ch;
    Butter8 steep;
    Butter8 lofiLp; // round 137: the LoFi switch
    // round 190dl: the measured tape stage (Law = Measured): the record tone, the feedback path's own tone, the hiss
    bool measuredTape = false;
    StereoSections<3> recChain; // (the fit's fourth section, a low pass at 20.9 kHz, is left out: −0.4 dB at 10 kHz)
    StereoSections<2> fbChain; // (the fit's +0.65 dB high shelf at 4.4 kHz is left out)
    static constexpr int hissLength = 1 << 17;
    std::array<std::vector<float>, 2> hissTab;
    std::uint32_t hissPos = 0;
    float recGain = 1.0f, fbGain = 1.0f, hissGain = 0.0f, hissOn = 0.0f, hissFade = 0.0f;
    long hissHold = 0;
    double tapeSpeed = -1.0, tapeSr = 0.0;
    double tapeAtt = 1.0, tapeRel = 1.0, tapeEnv = 0.0, tapeEnvAt = 0.0; // the record stage's level memory (mean square, both sides)
    float tapeGainNow = 1.0f;
    int tapeCount = 0;


    Biquad eqBass, eqMid, eqTreble; // round 144: the loop EQ (both channels)
    Shaper shaper;
    ModSource modulation = ModSource::tape;
    double modAmountMs = 6.1;
    double wowAmountMs = 1.15, flutterAmountMs = 0.2;
    double lfoPhase = 0.0;
    float envelope = 0.0f;
    double duckGr = 0.0; // round 137: the ducking's gain reduction (dB)
};
} // namespace
} // namespace echoform

// =====================================================================================================================
// Spiral Echo
// =====================================================================================================================
namespace spiral
{
double shiftHz (float v) noexcept { return 1000.0 * signedPow (bipolar (v), 5.0); }
double delayMs (float v) noexcept { return 0.01 + 999.99 * std::pow ((double) clamp01 (v), 3.322); }
float delayValue (double ms) noexcept { return (float) std::pow (std::clamp ((ms - 0.01) / 999.99, 0.0, 1.0), 1.0 / 3.322); }
int syncIndex (float v) noexcept { return std::clamp ((int) std::floor (clamp01 (v) * 23.0f), 0, 23); } // as measured: floor (23 v) in float

double syncBeats (int index) noexcept
{
    if (index <= 0 || index > 23)
        return 0.0;
    if (index <= 8)
        return std::pow (2.0, (double) index - 5.0); // 1/64 = 1/16 beat … 2/1 = 8 beats
    if (index <= 15)
        return 1.5 * std::pow (2.0, (double) (index - 8) - 5.0); // dotted 1/64 … 1/1
    return 2.0 / 3.0 * std::pow (2.0, (double) (index - 15) - 5.0); // triplet 1/64 … 2/1
}

double loopGain (float v) noexcept { return 1.5 * clamp01 (v); }
double lowCutHz (float v) noexcept { return 20.0 + 2980.0 * clamp01 (v); }
double highCutHz (float v) noexcept { return 50.0 + 14950.0 * clamp01 (v); }

namespace
{
// bilinear sections (round 190do): first order (b2 = a2 = 0) and second order, corners pre-warped
inline void bilinearFirst (Biquad& b, double hz, double sr, bool high) noexcept
{
    const auto k = std::tan (pi * std::clamp (hz, 1.0, 0.49 * sr) / sr);
    const auto n = 1.0 / (1.0 + k);
    b.b0 = high ? n : k * n;
    b.b1 = high ? -n : k * n;
    b.b2 = 0.0;
    b.a1 = (k - 1.0) * n;
    b.a2 = 0.0;
}
inline void bilinearSecond (Biquad& b, double hz, double q, double sr, int type) noexcept // 0 low-pass, 1 high-pass, 2 all-pass
{
    const auto w = twoPi * std::clamp (hz, 1.0, 0.49 * sr) / sr, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    if (type == 0)
        b.set ((1.0 - cw) * 0.5, 1.0 - cw, (1.0 - cw) * 0.5, a0, -2.0 * cw, 1.0 - alpha);
    else if (type == 1)
        b.set ((1.0 + cw) * 0.5, -(1.0 + cw), (1.0 + cw) * 0.5, a0, -2.0 * cw, 1.0 - alpha);
    else
        b.set (1.0 - alpha, -2.0 * cw, 1.0 + alpha, a0, -2.0 * cw, 1.0 - alpha);
}

} // namespace

// round 190ly: the analytic filter (Hilbert, coefficients fixed per sample) gives its real branch another phase at every
// rate — at 96 kHz about 70° away from 48 kHz's across the band — and a steady tone's level through the shifted loop is that
// phase (the comb of the loop). Fit phase(48 kHz) − phase(rate) ≈ θ + 2π f τ over 48 log-spaced points, 60 Hz … 12 kHz
void rateTurn (double sampleRate, double& theta, double& advanceSamples) noexcept
{
    theta = 0.0;
    advanceSamples = 0.0;
    if (! (sampleRate > 0.0) || sampleRate == 48000.0)
        return;
    const auto realBranch = [] (double f, double fs) {
        const auto w = twoPi * f / fs;
        std::complex<double> h = std::polar (1.0, -w); // the real branch's one-sample delay
        const auto z2 = std::polar (1.0, -2.0 * w);
        for (const auto k : Hilbert::a)
        {
            const auto c = (double) k * (double) k;
            h *= (c - z2) / (1.0 - c * z2);
        }
        return h;
    };
    constexpr int n = 48;
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0, last = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const auto f = 60.0 * std::pow (200.0, (double) i / (double) (n - 1));
        auto d = std::arg (realBranch (f, 48000.0) / realBranch (f, sampleRate));
        if (i > 0) // unwrapped along the frequencies
            d += twoPi * std::round ((last - d) / twoPi);
        last = d;
        const auto x = twoPi * f;
        sx += x, sy += d, sxx += x * x, sxy += x * d;
    }
    const auto tau = (n * sxy - sx * sy) / (n * sxx - sx * sx);
    theta = std::remainder ((sy - tau * sx) / n, twoPi);
    advanceSamples = tau * sampleRate;
}

namespace
{

class SpiralEcho final : public Effect
{
public:
    void prepare (double rate) noexcept override
    {
        sr = rate;
        rateTurn (sr, turnTheta, turnAdvance); // round 190ly
        // (the analytic signal re + j·im runs at −f: im leads re by 90°, so a phase lead of θ is a turn by −θ)
        turnC = std::cos (turnTheta), turnS = -std::sin (turnTheta);
        for (auto& c : ch)
            c.line.allocate (sr * 12.0);
        restGuard.prepare (sr); // round 190zk
        reset();
    }

    void reset() noexcept override
    {
        for (auto& c : ch)
        {
            c.line.clear();
            c.shifter.reset();
            c.lo.reset();
            c.hi.reset();
            c.band.reset();
            c.ap.reset();
        }
        time = {};
        rotC = 1.0, rotS = 0.0;
        restGuard.reset(); // round 190zk
        quietRun = 0;
    }

    // Round 190zk (exact sleep, core/FxSleep.h): from a reset, zeros in leave every line, filter and all-pass at +0.0f and
    // write +0.0f (each output and each loop input is +0 plus a ±0 product), so once the guard has seen zeros in and out
    // for its hold with the same settings and tempo a block of zeros is skipped. What still moves with time alone is
    // carried on with process()'s own operations (the Rest copies below): the delay time's glide, the shifter's phase
    // (classic loop) or phasor with its per-block renormalisation (measured loop), and the lines' write positions.
    void process (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept override
    {
        if (ch[0].line.empty())
            prepare (sr);
        fxsleep::Pass restPass (restGuard, l, r, n, p, bpm);
        if (restPass.skip())
        {
            run<true> (l, r, n, p, bpm);
            return;
        }
        const bool quietIn = fxsleep::zeros (l, r, n);
        run<false> (l, r, n, p, bpm);
        if (! quietIn)
            quietRun = 0;
        else if ((quietRun += n) >= (std::int64_t) ch[0].line.capacity())
        {
            quietRun = 0;
            if (atRest())
                restGuard.rested();
        }
    }

private:
    // round 190zk: after a tail, checked once per ring length of zeros in: the lines hold only +0.0f and every filter state
    // is zero, so zeros in leave the state as it is again (only the glide and the oscillator move: the guard may sleep)
    bool atRest() const noexcept
    {
        for (const auto& c : ch)
        {
            const auto& h = c.shifter.h;
            for (std::size_t k = 0; k < 4; ++k)
                if (h.ax1[k] != 0.0f || h.ax2[k] != 0.0f || h.ay1[k] != 0.0f || h.ay2[k] != 0.0f || h.bx1[k] != 0.0f || h.bx2[k] != 0.0f
                    || h.by1[k] != 0.0f || h.by2[k] != 0.0f)
                    return false;
            if (h.delayed != 0.0f || c.lo.z != 0.0f || c.hi.z != 0.0f)
                return false;
            for (const auto* b : { &c.band, &c.ap })
                if (b->z1[0] != 0.0 || b->z1[1] != 0.0 || b->z2[0] != 0.0 || b->z2[1] != 0.0)
                    return false;
        }
        return ch[0].line.allZero() && ch[1].line.allZero();
    }

    template <bool Rest>
    void run (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        const auto wet = clamp01 (p[mix]), dry = 1.0f - wet; // linear crossfade (REA_rodada101 §4)
        const auto beats = syncBeats (syncIndex (p[sync]));
        const auto ms = beats > 0.0 ? beats * 60000.0 / (bpm > 1.0 ? bpm : 120.0) : delayMs (p[delay]);
        const auto target = std::clamp (ms * 0.001 * sr, 2.0, ch[0].line.maxDelay() - 4.0);
        const auto g = (float) loopGain (p[feedback]);
        const auto hz = shiftHz (p[shift]);
        const auto stereoMode = on (p[stereo]);
        if (p[law] >= 0.5f)
        {
            processMeasured<Rest> (l, r, n, p, ms, g, hz, stereoMode, wet, dry);
            return;
        }
        for (auto& c : ch)
        {
            c.lo.set (lowCutHz (p[lowCut]), sr);
            c.hi.set (highCutHz (p[highCut]), sr);
        }
        if constexpr (Rest)
        {
            for (int i = 0; i < n; ++i)
            {
                time.next (target, 0.05, sr);
                for (auto& s : ch) // (Shifter::both's phase step; its all-passes hold +0)
                {
                    s.shifter.phase += hz / sr;
                    s.shifter.phase = wrapPhase (s.shifter.phase); // (round 191g-A: − floor, exact)
                }
            }
            for (auto& s : ch)
                s.line.skip (n);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const auto d = time.next (target, 0.05, sr);
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(std::size_t) c];
                const auto x = *io[c];
                // every pass around the loop shifts by +hz; in stereo the right output is the same repeat taken
                // with the opposite shift (measured: L 1100 1200 1300 …, R 900 1000 1100 … for +100 Hz)
                const auto y = s.line.at (d);
                float up = 0.0f, down = 0.0f;
                s.shifter.both (s.hi.lp (s.lo.hp (y)), hz, sr, up, down);
                s.line.push (x + g * std::tanh (up)); // the loop is bounded by a soft limiter
                *io[c] = dry * x + wet * (c == 1 && stereoMode ? down : up);
            }
        }
    }

    // round 190do: the measured loop [EXEC] (tp172d renders of the reference, black-box; /mnt/e/lynx-work/mod190do):
    // the low / high cuts as first-order bilinear sections (the reference's per-pass magnitude, echo by echo; its low
    // cut sits at 0.8 of the knob's frequency), a second-order all-pass at 2875 Hz (Q 0.34) for the extra low-mid
    // group delay of its loop (S1: +31 samples at 100 Hz, +9.5 at 400 Hz over the high band), a loop limiter of
    // 0.256 · tanh (x / 0.256) (on loud material the reference is 3 … 4 dB under the classic tanh (x)), and delay changes
    // gliding with a 0.175 s time constant (the reference's, refcap0124 delay sweeps; the classic loop: 0.05 s)
    template <bool Rest>
    void processMeasured (float* l, float* r, int n, const EffectParams& p, double ms, float g, double hz, bool stereoMode,
                          float wet, float dry) noexcept
    {
        static constexpr double lowCutScale = 0.8;
        static constexpr float limitAt = 0.25625f;
        // round 190fy (revision 1): the loop's timing as measured pass by pass (see Rev1 below)
        const bool rev1 = p[revision] >= 0.5f;
        const auto& k = rev1 ? rev1Law() : Rev1 { 1.0, -0.125, 2875.0, 0.3375 };
        const auto allpassHz = k.allpassHz, allpassQ = k.allpassQ;
        // round 190ly (rateLaw): the analytic filter's phase as at 48 kHz (identity at 48 kHz: the old path there)
        const bool turn = p[rateLaw] >= 0.5f && (turnTheta != 0.0 || turnAdvance != 0.0);
        const auto target = std::clamp (k.scale * ms * 0.001 * sr + k.offset * sr / 48000.0 - (turn ? turnAdvance : 0.0), rev1 ? 1.0 : 2.0,
                                         ch[0].line.maxDelay() - 4.0);
        const auto tc = (float) turnC, ts = (float) turnS;
        const auto hpHz = lowCutHz (p[lowCut]) * lowCutScale, lpHz = highCutHz (p[highCut]);
        if (hpHz != designedHp || lpHz != designedLp || sr != designedSr || allpassHz != designedAp || allpassQ != designedApQ)
        {
            designedHp = hpHz, designedLp = lpHz, designedSr = sr, designedAp = allpassHz, designedApQ = allpassQ;
            // the two first-order cuts as one second-order section: c (1 − z⁻²) / ((1 + a z⁻¹)(1 + b z⁻¹))
            Biquad hpS, lpS;
            bilinearFirst (hpS, hpHz, sr, true);
            bilinearFirst (lpS, lpHz, sr, false);
            for (auto& c : ch)
            {
                c.band.b0 = hpS.b0 * lpS.b0;
                c.band.b1 = 0.0;
                c.band.b2 = -hpS.b0 * lpS.b0;
                c.band.a1 = hpS.a1 + lpS.a1;
                c.band.a2 = hpS.a1 * lpS.a1;
                bilinearSecond (c.ap, allpassHz, allpassQ, sr, 2);
            }
        }
        // the shifter's oscillator as a rotating phasor (one for both channels; the classic loop calls cos / sin per
        // sample and channel), renormalised every block
        const auto step = twoPi * hz / sr;
        const auto wc = std::cos (step), ws = std::sin (step);
        if constexpr (Rest) // round 190zk: a skipped block (the glide, the phasor and its renormalisation, the write positions)
        {
            for (int i = 0; i < n; ++i)
            {
                time.next (target, 0.175, sr);
                const auto nc = rotC * wc - rotS * ws;
                rotS = rotS * wc + rotC * ws;
                rotC = nc;
            }
            const auto mag = std::sqrt (rotC * rotC + rotS * rotS);
            rotC /= mag, rotS /= mag;
            for (auto& s : ch)
                s.line.skip (n);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const auto d = time.next (target, 0.175, sr);
            const auto oc = (float) rotC, os = (float) rotS;
            float* io[2] = { l + i, r + i };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(std::size_t) c];
                const auto x = *io[c];
                float re = 0.0f, im = 0.0f;
                // (revision 1 reads under two samples: a linear read between the last two written samples)
                const auto tapped = d >= 2.0 ? s.line.at (d) : s.line.tap (1) + (float) (d - 1.0) * (s.line.tap (2) - s.line.tap (1));
                const auto banded = s.band.process (tapped, 0);
                s.shifter.h.analytic (allpassHz > 0.0 ? s.ap.process (banded, 0) : banded, re, im);
                if (turn)
                {
                    const auto r2 = re * tc - im * ts;
                    im = re * ts + im * tc;
                    re = r2;
                }
                const auto up = re * oc + im * os, down = re * oc - im * os;
                s.line.push (x + g * (limitAt * std::tanh (up / limitAt)));
                *io[c] = dry * x + wet * (c == 1 && stereoMode ? down : up);
            }
            const auto nc = rotC * wc - rotS * ws;
            rotS = rotS * wc + rotC * ws;
            rotC = nc;
        }
        const auto mag = std::sqrt (rotC * rotC + rotS * rotS);
        rotC /= mag, rotS /= mag;
    }

    struct Channel
    {
        LongLine line;
        Shifter shifter;
        OnePole lo, hi;
        Biquad band, ap; // round 190do: the measured loop's filters
    };
    double sr = 48000.0;
    std::array<Channel, 2> ch;
    Glide time;
    double designedHp = -1.0, designedLp = -1.0, designedSr = -1.0, designedAp = -1.0, designedApQ = -1.0;
    double rotC = 1.0, rotS = 0.0; // the measured loop's shifter phasor
    double turnTheta = 0.0, turnAdvance = 0.0, turnC = 1.0, turnS = 0.0; // round 190ly: rateTurn () at this rate
    fxsleep::Guard restGuard; // round 190zk: core/FxSleep.h
    std::int64_t quietRun = 0; // round 190zk: samples of zeros in since the last sound (or the last rest check)

    // round 190fy [EXEC] (black-box: the tp172d reference renders, checked on refcap0124's 36 one-parameter captures;
    // /mnt/e/lynx-work/parityfx190fy): revision 1 of the measured loop. Echo by echo, revision 0 was late against the
    // reference above 1 kHz and early under 200 Hz (its low-mid all-pass delayed the mids, not the lows). Revision 1 reads
    // the line 1.8 samples (at 48 kHz) sooner, at least one sample after the input (a linear read under two samples: the
    // dial's 0.01 ms floor answers two samples after the input, the reference one, revision 0 three), and
    // swaps the 2875 Hz (Q 0.34) all-pass for a broad one at 7080 Hz (Q 0.101): 3.7 samples more delay under 300 Hz
    // against the top, 2.4 less at 2 kHz. Fitted on the error of the 16 bank renders (mean ESR -6.8 -> -10.2 dB)
    struct Rev1
    {
        double scale, offset, allpassHz, allpassQ;
    };
    static const Rev1& rev1Law() noexcept
    {
        static const Rev1 law = [] {
            Rev1 r { 1.0, -1.8, 7080.0, 0.101 };
           #ifdef LYNX_SPIRAL_FIT
            if (const char* v = std::getenv ("SP_SCALE")) r.scale = std::atof (v);
            if (const char* v = std::getenv ("SP_OFFSET")) r.offset = std::atof (v);
            if (const char* v = std::getenv ("SP_APHZ")) r.allpassHz = std::atof (v);
            if (const char* v = std::getenv ("SP_APQ")) r.allpassQ = std::atof (v);
           #endif
            return r;
        }();
        return law;
    }
};
} // namespace
} // namespace spiral

// =====================================================================================================================
// Orbit
// =====================================================================================================================
namespace orbit
{
double rateHz (float v) noexcept { return 10.0 * signedPow (bipolar (v), 3.333); }
double depthMs (float v) noexcept { return 50.0 * std::pow ((double) clamp01 (v), 2.322); }
double manualMs (float v) noexcept { return 50.0 * signedPow (bipolar (v), 4.0); }
double feedbackGain (float v) noexcept { return 0.7 * signedPow (bipolar (v), 1.5); } // measured ≈ 0.22 at 50 %, 0.7 at 100 %
Mode modeOf (float v) noexcept { return (Mode) std::clamp ((int) std::floor (clamp01 (v) * (float) modeCount + 1e-3f) - 1, 0, modeCount - 1); }
float modeValue (Mode m) noexcept { return ((float) m + 1.0f) / (float) modeCount; }

// round 190mb [EXEC] (orbit::smLaw): ValhallaSpaceModulator's wet level per mode against Orbit's voices (refcap030's Mode
// sweep, steady tone + test signal at the sweep's base: Mix 100 %, Feedback 75 %). The reference's own mode names, read back
// through its host after each value had been processed (round 190ly's texts were stale), run Up, Up/Down, TZFlange+,
// TZFlange−, TriFlange, Ocho, Doubler, VariUp, VariUpDown, Ensemble360, Symphonic with the value law floor (11 v) − 1 (Up
// below 2/11, Symphonic at 1 only): Orbit's own order and law, so the map stands; what differs is each voice's level.
// Fitted on the sweep (three variants scored, the best kept): Up/Down −3.5, Through-zero + / − +4.8 / +4.0, Octo −6.5, Drift
// rise +0.8 dB; the others 0 (Tri's steady tone and test signal sit ±2.5 dB either side: no level fits both). Those levels
// are the feedback's: at Feedback 0 (verb183b's mode captures, refcap182 S2) the voices already sat on the reference and the
// full trim took 4 files down, so it scales with |feedback| up to the sweep's ±50 % (held beyond; negative feedback assumed
// alike, not captured)
double smModeDb (Mode m) noexcept
{
    static double db[modeCount] = { 0.0, -3.5, 4.8, 4.0, 0.0, -6.5, 0.0, 0.8, 0.0, 0.0, 0.0 };
   #ifdef LYNX_VERB_FIT
    static const bool loaded = [] {
        if (const char* v = std::getenv ("LYNX_ORBIT_DB"))
            std::sscanf (v, "%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf,%lf", &db[0], &db[1], &db[2], &db[3], &db[4], &db[5], &db[6], &db[7], &db[8], &db[9], &db[10]);
        return true;
    }();
    (void) loaded;
   #endif
    return db[std::clamp ((int) m, 0, modeCount - 1)];
}

const char* modeName (Mode m) noexcept
{
    static const char* const names[modeCount] = { "Rise", "Rise / fall", "Through-zero +", "Through-zero −", "Tri chorus", "Octo chorus",
                                                  "Doubler", "Drift rise", "Drift rise / fall", "Ensemble", "Symphonic" };
    return names[std::clamp ((int) m, 0, modeCount - 1)];
}

namespace
{
class Orbit final : public Effect
{
public:
    void prepare (double rate) noexcept override
    {
        sr = rate;
        for (auto& c : ch)
            c.line.allocate (sr * 0.25);
        vPhase = 0.0; // round 190mj: the voice law's sweep runs on from here; reset() leaves it (the reference's does too)
        restGuard.prepare (sr); // round 190zk
        reset();
    }

    void reset() noexcept override
    {
        std::uint32_t seed = 0xabcdef1u;
        for (auto& c : ch)
        {
            c.line.clear();
            for (auto& rl : c.random)
                rl.seed (seed += 0x9e3779b9u);
            c.fb = 0.0f;
        }
        phase = fast = 0.0;
        speedRandom.seed (0x51ed27u);
        std::uint32_t vseed = 0x2545f491u;
        vRate = 0.0; // the voice law's filters are set again at the next block
        for (auto& v : vs)
        {
            v = VoiceState {};
            for (auto& w : v.wander)
                w.seed (vseed += 0x9e3779b9u);
            v.wander[0].from = v.wander[1].from = voiceFit().tzStart; // the through-zero pair starts together (17.5 ms at 10 ms)
        }
        restGuard.reset(); // round 190zk
        quietRun = 0;
    }

    // Round 190zk (exact sleep, core/FxSleep.h): from a reset, zeros in leave both lines, the feedback, the voice law's
    // interpolators and filters at zero and write +0.0f, so once the guard has seen zeros in and out for its hold with the
    // same settings a block of zeros is skipped. What moves with time alone is carried on with process()'s own operations
    // (the Rest copies): the sweep phases (phase / fast, or the voice law's vPhase, which a reset leaves running), the
    // random LFOs and wanders that the mode reads (their state steps; their values only placed reads of silence), the
    // Doubler's turning triangle and the lines' write positions.
    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        if (ch[0].line.empty())
            prepare (sr);
        fxsleep::Pass restPass (restGuard, l, r, n, p, 0.0); // (Orbit does not follow the tempo)
        if (restPass.skip())
        {
            run<true> (l, r, n, p);
            return;
        }
        const bool quietIn = fxsleep::zeros (l, r, n);
        run<false> (l, r, n, p);
        if (! quietIn)
            quietRun = 0;
        else if ((quietRun += n) >= (std::int64_t) ch[0].line.capacity())
        {
            quietRun = 0;
            if (atRest())
                restGuard.rested();
        }
    }

private:
    // round 190zk: after a tail, checked once per ring length of zeros in: both lines hold only +0.0f and the feedback,
    // the voice law's interpolators, filters and all-passes are zero (only the sweeps and random LFOs move: the guard may
    // sleep)
    bool atRest() const noexcept
    {
        for (const auto& c : ch)
            if (c.fb != 0.0f)
                return false;
        for (const auto& v : vs)
        {
            for (const auto a : v.ap)
                if (a != 0.0)
                    return false;
            for (const auto* b : { &v.post, &v.loop })
                if (b->x1 != 0.0 || b->x2 != 0.0 || b->y1 != 0.0 || b->y2 != 0.0)
                    return false;
            if (v.fb != 0.0 || v.xa != 0.0 || v.ya != 0.0 || v.xb != 0.0 || v.yb != 0.0)
                return false;
        }
        return ch[0].line.allZero() && ch[1].line.allZero();
    }

    template <bool Rest>
    void run (float* l, float* r, int n, const EffectParams& p) noexcept
    {
        float dryGain = 1.0f, wetGain = 0.0f;
        equalPowerMix (p[mix], dryGain, wetGain);
        // round 190mj: under the voice law the reference's own value law, floor (11 v) − 1 (Orbit's adds 0.001 so its own
        // stored values land safely; the reference's saved values just under k / 11, e.g. 0.2727, belong to the mode below)
        const auto m = p[voiceLaw] >= 0.5f ? (Mode) std::clamp ((int) std::floor ((double) clamp01 (p[mode]) * modeCount + 1e-5) - 1, 0, modeCount - 1)
                                           : modeOf (p[mode]);
        if (p[voiceLaw] >= 0.5f && voiceLawMode (m)) // round 190mj: ValhallaSpaceModulator's own voices
        {
            processVoices<Rest> (l, r, n, p, m, dryGain, wetGain);
            return;
        }
        if (p[smLaw] >= 0.5f) // round 190mb: the SpaceModulator role's wet level per mode, with the feedback's resonance
            wetGain *= (float) std::pow (10.0, smModeDb (m) * std::min (1.0, std::abs (bipolar (p[feedback])) / 0.5) / 20.0);
        const auto hz = rateHz (p[rate]);
        const auto dm = depthMs (p[depth]) * 0.001 * sr;
        // round 190do [EXEC] (tp172d renders, black-box): the measured sweep reads from the manual delay alone (the
        // classic law added 0.25 ms; fitted: −0.034 ms, i.e. the shortest read sits at the line's 2-sample floor) and its
        // feedback grows as 0.7 · |x|^0.891 (0.377 at +50 %, the reference's S1 setting; the classic 0.7 · |x|^1.5 gave
        // 0.247; the same 0.7 at the top, so the loop stays below unity)
        measured = p[law] >= 0.5f;
        const auto base = ((measured ? -0.034375 : 0.25) + std::abs (manualMs (p[manual]))) * 0.001 * sr;
        const auto g = (float) (measured ? 0.7 * signedPow (bipolar (p[feedback]), 0.891) : feedbackGain (p[feedback]));
        rateNow = hz;

        if constexpr (Rest) // round 190zk: a skipped block (see process())
        {
            for (int i = 0; i < n; ++i)
            {
                auto step = hz / sr;
                if (m == Mode::driftRise || m == Mode::driftRiseFall)
                    step *= 1.0 + 0.5 * speedRandom.next (std::max (0.05, std::abs (hz)), sr) / 2.1;
                phase += step;
                phase -= std::floor (phase);
                fast += 7.3 * step;
                fast -= std::floor (fast);
                for (auto& s : ch) // (voices()' random LFOs, channel by channel as it reads them)
                {
                    if (m == Mode::doubler)
                        s.random[0].advance (0.3 + std::abs (rateNow), sr);
                    else if (m == Mode::symphonic)
                        for (std::size_t k = 0; k < 2; ++k)
                            s.random[k + 1].advance (0.7, sr);
                }
            }
            for (auto& s : ch)
                s.line.skip (n);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            auto step = hz / sr;
            if (m == Mode::driftRise || m == Mode::driftRiseFall)
                step *= 1.0 + 0.5 * speedRandom.next (std::max (0.05, std::abs (hz)), sr) / 2.1;
            phase += step;
            phase -= std::floor (phase);
            fast += 7.3 * step;
            fast -= std::floor (fast);

            const float in[2] = { l[i], r[i] };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(std::size_t) c];
                const auto wet = voices (s, c, m, base, dm);
                s.line.push (in[c] + g * s.fb);
                s.fb = wet;
                const auto out = dryGain * in[c] + wetGain * wet;
                (c == 0 ? l : r)[i] = out;
            }
        }
    }

private:
    struct Channel
    {
        Line line;
        std::array<RandomLfo, 4> random;
        float fb = 0.0f;
    };

    static double frac (double x) noexcept { return x - std::floor (x); }
    static double sine (double p) noexcept { return std::sin (twoPi * p); }

    float voices (Channel& s, int c, Mode m, double base, double dm) noexcept
    {
        const auto at = [&s] (double d) { return s.line.at (std::max (2.0, d)); };
        const auto off = c == 0 ? 0.0 : 0.25;
        switch (m)
        {
            case Mode::rise:
            case Mode::driftRise:
            {
                // barber pole: two taps ramping across the range, each faded in / out at the ends (sin window)
                // round 190do [EXEC] (tp172d D / S3, the taps tracked over 8 s of music): the reference's two taps sweep
                // the whole depth (0 … depth), at rate × depth samples per second; the classic law swept 0.25 … 0.75
                auto lo = m == Mode::rise ? 0.25 : 0.02, span = m == Mode::rise ? 0.5 : 0.96;
                if (measured && m == Mode::rise)
                    lo = 0.0, span = 1.0;
                float y = 0.0f;
                for (int k = 0; k < 2; ++k)
                {
                    const auto q = frac (phase + off + 0.5 * k);
                    const auto w = (float) std::sin (pi * q);
                    y += w * w * at (base + dm * (lo + span * (1.0 - q)));
                }
                return y;
            }
            case Mode::riseFall:
                if (measured)
                {
                    // round 190do [EXEC] (tp172d S2, taps tracked over 8 s of music): the left channel is the Rise
                    // barber pole, the right channel the same two taps sweeping the other way (falling pitch), in phase
                    float y = 0.0f;
                    for (int k = 0; k < 2; ++k)
                    {
                        const auto q = frac (phase + 0.5 * k);
                        const auto w = (float) std::sin (pi * q);
                        y += w * w * at (base + dm * (c == 0 ? 1.0 - q : q));
                    }
                    return y;
                }
                [[fallthrough]];
            case Mode::driftRiseFall:
            {
                const auto q = frac (phase + off);
                const auto tri = 1.0 - std::abs (2.0 * q - 1.0);
                const auto lo = m == Mode::riseFall ? 0.25 : 0.02, span = m == Mode::riseFall ? 0.5 : 0.96;
                return at (base + dm * (lo + span * tri));
            }
            case Mode::throughZeroPlus:
            case Mode::throughZeroMinus:
            {
                // a fixed tap at the top of the sweep and one sweeping up to (and just past) it: through-zero
                const auto fixed = base + 2.36 * dm;
                const auto moving = base + dm * (0.65 + 1.75 * (0.5 + 0.5 * sine (phase + (c == 0 ? 0.0 : 0.02))));
                const auto sign = m == Mode::throughZeroMinus ? -1.0f : 1.0f;
                return 0.5f * at (fixed) + sign * 0.5f * at (moving);
            }
            case Mode::tri:
            {
                float y = 0.0f;
                for (int k = 0; k < 3; ++k)
                    y += at (base + dm * (0.5 + 0.5 * sine (phase + k / 3.0 + (c == 0 ? 0.0 : 1.0 / 6.0))));
                return y * 0.57735f;
            }
            case Mode::octo:
            {
                float y = 0.0f;
                for (int k = 0; k < 4; ++k)
                    y += at (base + dm * (0.15 + 0.7 * (0.5 + 0.5 * sine (phase + (2 * k + c) / 8.0))));
                return 0.5f * y;
            }
            case Mode::doubler:
                return at (base + dm * (0.5 + 0.4 / 2.1 * std::clamp ((double) s.random[0].next (0.3 + std::abs (rateNow), sr), -2.1, 2.1)));
            case Mode::ensemble:
            {
                float y = 0.0f;
                for (int k = 0; k < 2; ++k)
                {
                    const auto q = phase + (2 * k + c) / 6.0;
                    y += at (base + dm * (0.5 + 0.35 * sine (q) + 0.15 * sine (fast + q)));
                }
                return 0.70711f * y;
            }
            case Mode::symphonic:
            {
                float y = 0.0f;
                for (int k = 0; k < 2; ++k)
                {
                    const auto q = phase + (2 * k + c) / 4.0;
                    const auto rnd = std::clamp ((double) s.random[(std::size_t) k + 1].next (0.7, sr) / 2.1, -1.0, 1.0);
                    y += at (base + dm * (0.5 + 0.3 * sine (q) + 0.18 * rnd));
                }
                return 0.70711f * y;
            }
        }
        return 0.0f;
    }

    // ---- round 190mj [EXEC] (orbit::voiceLaw): ValhallaSpaceModulator's own voices -------------------------------------
    // Measured black-box on the reference (refcap030's host, round 190mj's probes: click trains every 60 ms at Rate 0.1 /
    // 1 Hz, Depth 2 / 10 / 30 ms, Manual 0 / 1.28 ms, Feedback 0 / +50 %, each mode, a click on L then on R; and still
    // probes at Rate 0, Feedback 0 / ±50 / 100 %). LYNX's own code and fits; nothing of the reference is copied.
    // - The sweep is one phase that runs on from load (a reset does not restart it), at 10 |2 v − 1|^(10/3) Hz.
    // - Every tap is read through a first-order all-pass fractional delay (Thiran: η = (1 − d) / (1 + d), d the fraction
    //   of the delay in samples) — flat in level at any position, where linear interpolation dulls the top.
    // - Delays: 0.42 samples + |Manual| + Depth × the voice's shape (Depth × 0.99954, within 0.002 samples on the probes).
    struct Wander // a smooth random value in [−1, 1]: a new random target every `1 / rate` seconds, cosine-eased
    {
        Noise noise;
        double from = 0.0, to = 0.0, t = 0.0;
        void seed (std::uint32_t s) noexcept { noise.s = s == 0 ? 1u : s; from = 0.0; to = noise.next(); t = 0.0; }
        double next (double step) noexcept
        {
            t += step;
            if (t >= 1.0)
            {
                t -= std::floor (t);
                from = to;
                to = noise.next();
            }
            return from + (to - from) * (0.5 - 0.5 * std::cos (pi * t));
        }
        // round 190zk (exact sleep): next()'s state step without its value
        void advance (double step) noexcept
        {
            t += step;
            if (t >= 1.0)
            {
                t -= std::floor (t);
                from = to;
                to = noise.next();
            }
        }
    };
    struct Biquad // y = b0 x + b1 x1 + b2 x2 − a1 y1 − a2 y2; the measured 48 kHz sections, carried to the running rate by
    {             // matching each real pole / zero (r → r^(48000 / rate), the DC gain kept)
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        void set (const double (&c)[5], double scale, double rate) noexcept
        {
            b0 = c[0] * scale; b1 = c[1] * scale; b2 = c[2] * scale; a1 = c[3]; a2 = c[4];
            if (std::abs (rate - 48000.0) < 1.0)
                return;
            const double k = 48000.0 / rate;
            const auto roots = [] (double p, double q, double& r0, double& r1) { // z² + p z + q (real roots only)
                const double d = p * p - 4.0 * q;
                if (d < 0.0) return false;
                r0 = 0.5 * (-p + std::sqrt (d)); r1 = 0.5 * (-p - std::sqrt (d)); return true;
            };
            const auto mapRoot = [k] (double r) { return r > 0.0 ? std::pow (r, k) : r; };
            const double dc = (b0 + b1 + b2) / (1.0 + a1 + a2);
            double p0, p1, z0, z1;
            if (roots (a1, a2, p0, p1)) { p0 = mapRoot (p0); p1 = mapRoot (p1); a1 = -(p0 + p1); a2 = p0 * p1; }
            if (b0 != 0.0 && roots (b1 / b0, b2 / b0, z0, z1)) { z0 = mapRoot (z0); z1 = mapRoot (z1); b1 = -b0 * (z0 + z1); b2 = b0 * z0 * z1; }
            const double dcNow = (b0 + b1 + b2) / (1.0 + a1 + a2);
            if (std::abs (dcNow) > 1e-9) { const double g = dc / dcNow; b0 *= g; b1 *= g; b2 *= g; }
        }
        double run (double x) noexcept
        {
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return y;
        }
    };
    struct VoiceState
    {
        std::array<double, 4> ap {}; // all-pass interpolators, one per tap
        std::array<Wander, 4> wander;
        std::array<double, 2> tri {}; // random-turn triangle (Doubler): position, direction
        Biquad post, loop;
        double fb = 0.0;
        double xa = 0.0, ya = 0.0, xb = 0.0, yb = 0.0; // Tri's decorrelating all-passes
    };

    static double thiran (const Line& line, double D, double& y1) noexcept
    {
        D = std::clamp (D, 0.0, line.maxDelay() - 2.0);
        const int I = (int) D;
        const double d = D - (double) I, eta = (1.0 - d) / (1.0 + d);
        const double y = eta * (double) line.tap (I + 1) + (double) line.tap (I + 2) - eta * y1; // after the push: tap (1) = x[n]
        y1 = y;
        return y;
    }

    // the measured per-mode constants (LYNX's own fits, output-error least squares on the still probes' impulse responses);
    // LYNX_VERB_FIT builds read overrides from LYNX_ORBIT_V2 (k=v,...)
    struct VoiceFit
    {
        // the feedback path at +50 % (loop gain 0.378 included): −0.41 at the lows, +0.20 at the top, crossing near 1 kHz
        double loopUp[5] = { 0.37786, 0.0, 0.0, 0.0, 0.0 };
        double loopVari[5] = { 0.37786, 0.0, 0.0, 0.0, 0.0 };
        // Up / Down's output: +3.4 dB at the lows, −9.6 dB at the top (inverted); Vari's: −2.4 dB at the lows
        double postUd[5] = { -0.01573, 0.29665, -0.37254, -1.01432, 0.07605 };
        double postVari[5] = { 1.0, 0.0, 0.0, 0.0, 0.0 };
        double triMid = 0.655, triAmp = 0.515;              // Tri's triangle (× Depth)
        double tzMid = 1.5, tzAmp = 1.0, tzStart = 0.25;    // through-zero taps (× Depth): 5 … 25 ms at 10 ms, start 17.5 ms
        double dbMid = 0.66, dbAmp = 0.31, dbSpeed = 1.33;  // Doubler: centre, half range (× Depth), speed (Depth × rate)
        double rdOff = 0.0;                                 // Rise / fall: the right channel's phase offset (both centred at load)
        double triAp = 0.6;                                 // Tri: the two decorrelating all-passes (±)
        // bit k: mode k runs these voices. Gated per file (refcap030 / tp172d / verb183b / refcap182): Through-zero ±, Octo,
        // Drift rise / fall, Ensemble, Symphonic. Rise, Rise / fall, Tri, Doubler and Drift rise keep round 190mb's voices:
        // their new voices sounded no closer on the gate banks (the sweep's start phase, which the banks cannot share,
        // decides those files; Tri's two-sided voice took verb183b's impulse capture spM6 3 → 2)
        double modes = 1836;
        double tzLoop = 0.70711;                            // the through-zero pair feeds back its sum / √2
    };
    static VoiceFit& voiceFit() noexcept
    {
        static VoiceFit f;
       #ifdef LYNX_VERB_FIT
        static const bool loaded = [] {
            if (const char* v = std::getenv ("LYNX_ORBIT_V2"))
            {
                std::string str (v);
                std::size_t at = 0;
                while (at < str.size())
                {
                    auto end = str.find (',', at);
                    if (end == std::string::npos) end = str.size();
                    const auto item = str.substr (at, end - at);
                    const auto eq = item.find ('=');
                    if (eq != std::string::npos)
                    {
                        const auto k = item.substr (0, eq);
                        const double x = std::atof (item.c_str() + eq + 1);
                        double* t = k == "triMid" ? &f.triMid : k == "triAmp" ? &f.triAmp : k == "tzMid" ? &f.tzMid
                                  : k == "tzAmp" ? &f.tzAmp : k == "tzStart" ? &f.tzStart : k == "dbMid" ? &f.dbMid
                                  : k == "dbAmp" ? &f.dbAmp : k == "dbSpeed" ? &f.dbSpeed : k == "rdOff" ? &f.rdOff
                                  : k == "tzLoop" ? &f.tzLoop : k == "triAp" ? &f.triAp : k == "modes" ? &f.modes : nullptr;
                        if (t != nullptr) *t = x;
                        double* arr = k == "loopUp" ? f.loopUp : k == "loopVari" ? f.loopVari : k == "postUd" ? f.postUd : k == "postVari" ? f.postVari : nullptr;
                        if (arr != nullptr) // k=c0:c1:c2:c3:c4
                            std::sscanf (item.c_str() + eq + 1, "%lf:%lf:%lf:%lf:%lf", &arr[0], &arr[1], &arr[2], &arr[3], &arr[4]);
                    }
                    at = end + 1;
                }
            }
            return true;
        }();
        (void) loaded;
       #endif
        return f;
    }

    static bool voiceLawMode (Mode m) noexcept { return (((int) voiceFit().modes >> (int) m) & 1) != 0; }

    template <bool Rest>
    void processVoices (float* l, float* r, int n, const EffectParams& p, Mode m, float dryGain, float wetGain) noexcept
    {
        const auto& F = voiceFit();
        const double hz = 10.0 * signedPow (bipolar (p[rate]), 10.0 / 3.0);
        const double dep = depthMs (p[depth]) * 0.99954 * 0.001 * sr;
        const double base = 0.42 * sr / 48000.0 + std::abs (manualMs (p[manual])) * 0.001 * sr;
        const double g = 0.7 * signedPow (bipolar (p[feedback]), 0.891);
        const bool vari = m == Mode::driftRise || m == Mode::driftRiseFall;
        const double loopScale = g / 0.37786 * (m == Mode::throughZeroPlus || m == Mode::throughZeroMinus ? F.tzLoop : 1.0);
        if (m != vMode || sr != vRate)
        {
            vMode = m;
            vRate = sr;
            for (auto& v : vs)
            {
                v.post = Biquad {};
                if (m == Mode::riseFall)
                    v.post.set (F.postUd, 1.0, sr);
                else if (vari)
                    v.post.set (F.postVari, 1.0, sr);
            }
        }
        for (auto& v : vs)
        {
            const double x1 = v.loop.x1, x2 = v.loop.x2, y1 = v.loop.y1, y2 = v.loop.y2;
            v.loop.set (vari ? F.loopVari : F.loopUp, loopScale, sr);
            v.loop.x1 = x1; v.loop.x2 = x2; v.loop.y1 = y1; v.loop.y2 = y2;
        }
        const double step = hz / sr, aStep = std::abs (hz) / sr;
        if constexpr (Rest) // round 190zk: a skipped block (see process())
        {
            for (int i = 0; i < n; ++i)
            {
                for (int c = 0; c < 2; ++c)
                    restVoice (vs[(std::size_t) c], m, aStep, F);
                vPhase += step;
                vPhase -= std::floor (vPhase);
            }
            for (auto& s : ch)
                s.line.skip (n);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            const float in[2] = { l[i], r[i] };
            double y[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(std::size_t) c];
                auto& v = vs[(std::size_t) c];
                s.line.push ((float) (in[c] + v.fb));
                y[c] = v.post.run (voice (s.line, v, c, m, base, dep, aStep, F));
                v.fb = v.loop.run (y[c]); // the loop sections carry the feedback gain
            }
            if (m == Mode::tri) // Tri's voice reaches both sides through two different all-passes, half the power each
            {
                const auto ap = [] (double x, double a, double& x1, double& y1) { const double o = a * x + x1 - a * y1; x1 = x; y1 = o; return o; };
                auto& L = vs[0];
                auto& R = vs[1];
                const double ll = ap (y[0], -F.triAp, L.xa, L.ya), lr = ap (y[0], F.triAp, L.xb, L.yb);
                const double rr = ap (y[1], -F.triAp, R.xa, R.ya), rl = ap (y[1], F.triAp, R.xb, R.yb);
                y[0] = 0.70711 * (ll + rl);
                y[1] = 0.70711 * (rr + lr);
            }
            l[i] = dryGain * in[0] + wetGain * (float) y[0];
            r[i] = dryGain * in[1] + wetGain * (float) y[1];
            vPhase += step;
            vPhase -= std::floor (vPhase);
        }
    }

    // round 190zk (exact sleep): what voice () moves in one sample besides its reads (which read silence): the wanders the
    // mode reads, in its order, and the Doubler's triangle with its random turns
    static void restVoice (VoiceState& v, Mode m, double aStep, const VoiceFit& F) noexcept
    {
        switch (m)
        {
            case Mode::throughZeroPlus:
            case Mode::throughZeroMinus:
            case Mode::ensemble:
            case Mode::symphonic:
                v.wander[0].advance (aStep);
                v.wander[1].advance (aStep);
                break;
            case Mode::doubler:
            {
                auto& pos = v.tri[0];
                auto& dir = v.tri[1];
                if (dir == 0.0) dir = 1.0;
                pos += dir * F.dbSpeed * aStep / std::max (F.dbAmp, 1e-3);
                if (pos >= 1.0 || pos <= -1.0 || (double) v.wander[3].noise.next() > 1.0 - 2.0 * aStep)
                    dir = pos >= 1.0 ? -1.0 : pos <= -1.0 ? 1.0 : -dir;
                pos = std::clamp (pos, -1.0, 1.0);
                break;
            }
            default: break;
        }
    }

    double voice (const Line& line, VoiceState& v, int c, Mode m, double base, double dep, double aStep, const VoiceFit& F) noexcept
    {
        const auto barber = [&] (int taps, double off, bool down, double gain) {
            double y = 0.0;
            for (int k = 0; k < taps; ++k)
            {
                double q = vPhase + off + (double) k / taps;
                q -= std::floor (q);
                const double w = std::sin (pi * q);
                y += gain * w * w * thiran (line, base + dep * (down ? q : 1.0 - q), v.ap[(std::size_t) k]);
            }
            return y;
        };
        switch (m)
        {
            case Mode::rise: return barber (2, c == 0 ? 0.0 : 0.25, false, 1.0);
            case Mode::riseFall: return barber (2, c == 0 ? 0.0 : F.rdOff, c == 1, 1.0);
            case Mode::octo: return barber (4, c == 0 ? 0.0 : 0.125, false, 0.70711);
            case Mode::driftRise:
            case Mode::driftRiseFall:
            {
                double q = vPhase + (c == 0 ? 0.0 : 0.25);
                q -= std::floor (q);
                const bool down = m == Mode::driftRiseFall && c == 1;
                return thiran (line, base + dep * (down ? q : 1.0 - q), v.ap[0]);
            }
            case Mode::throughZeroPlus:
            case Mode::throughZeroMinus:
            {
                const double a = v.wander[0].next (aStep), b = v.wander[1].next (aStep);
                const double ya = thiran (line, base + dep * (F.tzMid + F.tzAmp * a), v.ap[0]);
                const double yb = thiran (line, base + dep * (F.tzMid + F.tzAmp * b), v.ap[1]);
                return 0.70711 * (ya + (m == Mode::throughZeroMinus ? -yb : yb));
            }
            case Mode::tri:
            {
                double q = vPhase + 0.175; // at load the tap sits 5 ms in at 10 ms, rising
                q -= std::floor (q);
                const double tri = 1.0 - 4.0 * std::abs (q - 0.5); // −1 … 1
                return thiran (line, base + dep * (F.triMid + F.triAmp * tri), v.ap[0]);
            }
            case Mode::doubler:
            {
                auto& pos = v.tri[0];
                auto& dir = v.tri[1];
                if (dir == 0.0) dir = 1.0;
                pos += dir * F.dbSpeed * aStep / std::max (F.dbAmp, 1e-3);
                if (pos >= 1.0 || pos <= -1.0 || (double) v.wander[3].noise.next() > 1.0 - 2.0 * aStep)
                    dir = pos >= 1.0 ? -1.0 : pos <= -1.0 ? 1.0 : -dir;
                pos = std::clamp (pos, -1.0, 1.0);
                return thiran (line, base + dep * (F.dbMid + F.dbAmp * pos), v.ap[0]);
            }
            case Mode::ensemble:
            case Mode::symphonic:
            {
                const double a = v.wander[0].next (aStep), b = v.wander[1].next (aStep);
                return 0.70711 * (thiran (line, base + dep * (0.5 + 0.5 * a), v.ap[0]) + thiran (line, base + dep * (0.5 + 0.5 * b), v.ap[1]));
            }
        }
        return 0.0;
    }

    std::array<VoiceState, 2> vs;
    double vPhase = 0.0, vRate = 0.0; // round 190mj: the voice law's sweep (runs on across resets); the rate its filters are set for
    Mode vMode = Mode::rise;

    double sr = 48000.0;
    std::array<Channel, 2> ch;
    RandomLfo speedRandom;
    double phase = 0.0, fast = 0.0, rateNow = 0.5;
    bool measured = false; // round 190do: the measured sweep (law 1)
    fxsleep::Guard restGuard; // round 190zk: core/FxSleep.h
    std::int64_t quietRun = 0; // round 190zk: samples of zeros in since the last sound (or the last rest check)
};
} // namespace
} // namespace orbit

// =====================================================================================================================
// Lattice Mod
// =====================================================================================================================
namespace lattice
{
int inputPanOf (float v) noexcept { return std::clamp ((int) std::lround (clamp01 (v) * 8.0f), 0, 8); }

namespace
{
// the older Sync law (by length; kept for projects saved before round 144)
double syncBeats (int index) noexcept
{
    static constexpr double beats[18] = { 0.0, 1.0 / 16, 1.0 / 12, 3.0 / 32, 1.0 / 8, 1.0 / 6, 3.0 / 16, 1.0 / 4, 1.0 / 3,
                                          3.0 / 8, 1.0 / 2, 2.0 / 3, 3.0 / 4, 1.0, 4.0 / 3, 3.0 / 2, 2.0, 4.0 };
    return beats[std::clamp (index, 0, 17)];
}
} // namespace

int delaySyncIndex (float v) noexcept { return std::clamp ((int) std::floor (clamp01 (v) * 17.0f + 1e-5f), 0, 17); }

double delaySyncBeats (int index) noexcept
{
    // straight 1/16 … 2/1, dotted 1/16. … 1/1., triplet 1/16T … 1/1T (quarter notes)
    static constexpr double beats[18] = { 0.0, 0.0, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 0.375, 0.75, 1.5, 3.0, 6.0,
                                          1.0 / 6.0, 1.0 / 3.0, 2.0 / 3.0, 4.0 / 3.0, 8.0 / 3.0 };
    return beats[std::clamp (index, 0, 17)];
}

double syncedDelayMs (const EffectParams& p, double bpm) noexcept
{
    const auto tempo = bpm > 1.0 ? bpm : 120.0;
    if (const auto b = delaySyncBeats (delaySyncIndex (p[delaySync])); b > 0.0)
        return std::min (delaySyncCapMs, b * 60000.0 / tempo);
    const auto old = syncBeats ((int) std::lround (clamp01 (p[sync]) * 17.0f));
    return old > 0.0 ? old * 60000.0 / tempo : 0.0;
}

int tapCount (float v) noexcept
{
    static constexpr int counts[10] = { 1, 1, 2, 3, 3, 3, 4, 8, 8, 16 };
    return counts[std::clamp ((int) std::floor (clamp01 (v) * 24.0f + 1e-4f), 0, 9)];
}

double delayMs (float v) noexcept { return 1000.0 * clamp01 (v); }

double tapMs (const EffectParams& p, int tap, int taps, bool right) noexcept
{
    const auto d = delayMs (p[delay]) * (on (p[halfSpeed]) ? 2.0 : 1.0);
    auto t = d * (1.0 - (double) clamp01 (p[spread]) * (double) tap / (double) std::max (1, taps));
    const auto skewV = bipolar (p[skew]);
    if (! right && skewV < 0.0)
        t *= 1.0 + 0.5 * skewV;
    if (right && skewV > 0.0)
        t *= 1.0 - 0.5 * skewV;
    // random: a fixed scatter of each tap by up to half the tap spacing
    if (p[random] > 0.0f && taps > 1)
    {
        const auto h = std::sin ((double) (tap * 7919 + (right ? 104729 : 0)) * 12.9898) * 43758.5453;
        const auto u = (h - std::floor (h)) * 2.0 - 1.0;
        t += u * 0.5 * (double) clamp01 (p[random]) * d * (double) clamp01 (p[spread]) / (double) taps;
    }
    return std::max (0.0, t);
}

double tapLevel (const EffectParams& p, int tap, int taps) noexcept
{
    auto gain = std::pow (10.0, 12.0 * bipolar (p[tapGain]) / 20.0) / std::sqrt ((double) std::max (1, taps));
    if (taps > 1)
    {
        const auto pos = 1.0 - 2.0 * (double) tap / (double) (taps - 1); // +1 at the longest tap, −1 at the shortest
        gain *= std::pow (10.0, 6.0 * bipolar (p[slope]) * pos / 20.0);
    }
    // round 172d: in phase with the dry (Valhalla UberMod, the main reference: music / sweep / vocal at Mix 50 … 100 %,
    // the dry + wet comb sits where an in-phase wet puts it; the older inverted wet, REA_rodada101 §6, scored 3.1 → 3.9)
    return gain;
}

namespace
{
// round 190it: what feeds the loop in revision 1 (0 = the longest tap; the lab build can try 1 = the sum / √taps)
int latticeFeedMode() noexcept
{
   #ifdef LYNX_VERB_FIT
    static const int m = [] { const char* e = std::getenv ("LYNX_LAT"); return e != nullptr ? std::atoi (e) : 0; }();
    return m;
   #else
    return 0;
   #endif
}

class LatticeMod final : public Effect
{
public:
    void setEngineRev (int rev) noexcept override { engineRev = rev; } // (round 190yz: 19, the bounded tap glide)
    void prepare (double rate) noexcept override
    {
        sr = rate;
        for (auto& c : ch)
        {
            c.line.allocate (sr * 6.0);
            for (auto& a : c.diff)
                a.line.allocate (sr * 1.1);
        }
        restGuard.prepare (sr); // round 190zk
        reset();
    }

    void reset() noexcept override
    {
        std::uint32_t seed = 0x7a11ce5u;
        for (auto& c : ch)
        {
            c.line.clear();
            for (auto& a : c.diff)
                a.line.clear();
            for (auto& rl : c.detune)
                rl.seed (seed += 0x9e3779b9u);
            c.diffLfo.seed (seed += 0x9e3779b9u);
            c.noise.s = seed += 0x9e3779b9u;
            c.lo.reset();
            c.hi.reset();
            c.dark.reset();
            c.xover.reset();
            c.fbLo.reset();
            c.fbHi.reset();
            c.fbDark.reset();
            c.fb = c.longest = c.fbSrc = 0.0f;
        }
        vibPhase = 0.0;
        tapsLive = false;
        restGuard.reset(); // round 190zk
        quietRun = 0;
    }

    // Round 190zk (exact sleep, core/FxSleep.h): from a reset, zeros in leave every line, all-pass and filter at zero and
    // write +0.0f, so once the guard has seen zeros in and out for its hold with the same settings and tempo a block of
    // zeros is skipped. What moves with time alone is carried on with process()'s own operations (the Rest copy): the
    // taps' glide, the vibrato phase, the detune and diffusion random LFOs (their state steps) and the write positions of
    // the lines.
    // Round 190zq: the drive's noise. 190zk assumed it kept the output off zero, so the guard would never sleep; but the
    // pre-drive pushes it into the line, and the output stays +0.0f until the longest read reaches it (up to 2 s and more
    // with a long or synced delay), or for ever while the wet is muted (Mix 0, or revision 1's tap counts past the table):
    // the guard then slept on a state that held noise (sleepcheck --settings 24: 6 of 24 DIFF at 1.1 - 2.5 s, the noise
    // arriving at the taps). A block with the drive on now makes the state dirty: no sleep until the tail is checked
    // back at rest (atRest(), with the drive off) or a reset.
    void process (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept override
    {
        if (ch[0].line.empty())
            prepare (sr);
        fxsleep::Pass restPass (restGuard, l, r, n, p, bpm);
        if (restPass.skip())
        {
            run<true> (l, r, n, p, bpm);
            return;
        }
        const bool quietIn = fxsleep::zeros (l, r, n);
        run<false> (l, r, n, p, bpm);
        if (on (p[driveOn]))
        {
            restGuard.dirty(); // round 190zq (see above)
            quietRun = 0;
        }
        else if (! quietIn)
            quietRun = 0;
        else if ((quietRun += n) >= (std::int64_t) ch[0].line.capacity())
        {
            quietRun = 0;
            if (atRest())
                restGuard.rested();
        }
    }

private:
    // round 190zk: after a tail, checked once per ring length of zeros in: the lines and the diffusers hold only +0.0f and
    // every filter and loop state is zero (only the glides, the vibrato and the random LFOs move: the guard may sleep)
    bool atRest() const noexcept
    {
        for (const auto& c : ch)
        {
            for (const auto* f : { &c.lo, &c.hi, &c.dark, &c.xover, &c.fbLo, &c.fbHi, &c.fbDark })
                if (f->z != 0.0f)
                    return false;
            if (c.fb != 0.0f || c.longest != 0.0f || c.fbSrc != 0.0f)
                return false;
        }
        for (const auto& c : ch)
        {
            if (! c.line.allZero())
                return false;
            for (const auto& a : c.diff)
                if (! a.line.allZero())
                    return false;
        }
        return true;
    }

    template <bool Rest>
    void run (float* l, float* r, int n, const EffectParams& p, double bpm) noexcept
    {
        float dryGain = 1.0f, wetGain = 0.0f;
        equalPowerMix (p[mix], dryGain, wetGain);
        const auto nTaps = tapCount (p[lattice::taps]);
        // round 190it: revision 1 (see lattice::revision)
        const auto rev1 = p[lattice::revision] >= 0.5f;
        const auto longestFeeds = rev1 && latticeFeedMode() == 0;
        if (rev1 && (int) std::floor (clamp01 (p[lattice::taps]) * 24.0f + 1e-4f) >= 10)
            dryGain = 1.0f, wetGain = 0.0f;
        const auto half = on (p[halfSpeed]);
        const auto syncMs = syncedDelayMs (p, bpm); // round 144: the reference's DelaySync law, else the older one
        const auto delayScale = syncMs > 0.0 && delayMs (p[delay]) > 0.0 ? syncMs / delayMs (p[delay]) : 1.0;
        std::array<std::array<double, 16>, 2> tap {};
        std::array<double, 16> gains {};
        for (int k = 0; k < nTaps; ++k)
        {
            tap[0][(std::size_t) k] = tapMs (p, k, nTaps, false) * delayScale * 0.001 * sr;
            tap[1][(std::size_t) k] = tapMs (p, k, nTaps, true) * delayScale * 0.001 * sr;
            gains[(std::size_t) k] = tapLevel (p, k, nTaps);
        }
        const auto master = (double) clamp01 (p[depth]) * (1.0 + 99.0 * (double) clamp01 (p[overMod]));
        const auto detuneHz = (0.01 + 9.99 * (double) clamp01 (p[detuneRate])) * (half ? 0.5 : 1.0);
        const auto vibHz = (0.05 + 19.95 * (double) clamp01 (p[vibratoRate])) * (half ? 0.5 : 1.0);
        // depth in delay samples: the pitch swing stays the same at any rate (detune ±25 c, vibrato ±174 c at 100 %)
        const auto detuneAmp = std::min (0.05 * sr, master * clamp01 (p[detuneDepth]) * (std::pow (2.0, 25.0 / 1200.0) - 1.0) / (twoPi * detuneHz) * sr);
        const auto vibAmp = std::min (0.02 * sr, master * clamp01 (p[vibratoDepth]) * (std::pow (2.0, 174.0 / 1200.0) - 1.0) / (twoPi * vibHz) * sr);
        const auto g = (float) clamp01 (p[feedback]);
        const auto theta = pi * (double) clamp01 (p[rotate]);
        const auto cr = (float) std::cos (theta), sn = (float) std::sin (theta);
        const auto widthV = 2.0f * clamp01 (p[width]);
        const auto useDiff = on (p[diffOn]);
        const auto diffG = 0.7f * clamp01 (p[diffusion]);
        const auto diffSizeMs = 10.0 + 490.0 * (double) clamp01 (p[diffSize]);
        const auto diffRate = 0.01 + 9.99 * (double) clamp01 (p[diffModRate]);
        const auto diffDepth = (double) clamp01 (p[diffModDepth]);
        const auto useDrive = on (p[driveOn]), post = on (p[drivePost]);
        const auto inGain = (float) std::pow (10.0, 24.0 * clamp01 (p[driveIn]) / 20.0);
        const auto outGain = (float) std::pow (10.0, (-24.0 + 24.0 * clamp01 (p[driveOut])) / 20.0);
        const auto noiseLevel = (float) std::pow (10.0, (-120.0 + 90.0 * clamp01 (p[noise])) / 20.0);
        const auto smoothS = (1.0 + 999.0 * (double) clamp01 (p[smoothing])) * 0.001;
        const auto isDark = on (p[colour]);
        const auto panMode = inputPanOf (p[inputPan]);
        // round 190do [EXEC] (refcap0124 one-parameter captures of the reference, impulse at 0.1 s): at the default
        // depth (50 % of a 50 % detune) its taps sit anywhere from 340 to 739 samples for a 10 ms delay, about ±200
        // samples around their mean (≈ ±22 cents at 0.5 Hz); the classic law multiplies both 50 % settings into a quarter
        // of the ±25-cent swing (±56 samples). The measured law keeps the shape and scales the excursion by 3.5
        const auto detK = p[law] >= 0.5f ? 3.5 : 1.0;
        static constexpr double diffRatios[4] = { 0.131, 0.217, 0.293, 0.359 };
        for (auto& c : ch)
        {
            c.lo.set (10.0 + 1990.0 * (double) clamp01 (p[lowCut]), sr);
            if (p[highCut] >= 0.999f)
                c.hi.open();
            else
                c.hi.set (100.0 + 19900.0 * (double) clamp01 (p[highCut]), sr);
            if (isDark) // measured "dark": about a one-pole at 13 kHz; "bright" is flat
                c.dark.set (13000.0, sr);
            else
                c.dark.open();
            c.xover.set (10.0 + 1990.0 * (double) clamp01 (p[xover]), sr);
            c.fbLo.a = c.lo.a; // (coefficients only: each keeps its own state)
            c.fbHi.a = c.hi.a;
            c.fbDark.a = c.dark.a;
        }
        const auto driveFn = [inGain, outGain] (float x) { return outGain * std::tanh (inGain * x); };

        // round 173d (issue #77): the taps glide to new times over the smoothing time (it glided a constant 1, so
        // Smoothing did nothing and a new delay time or sync value jumped the read heads: a click)
        const auto glideA = 1.0 - std::exp (-1.0 / std::max (1.0, smoothS * sr));
        // round 190yz (EffectSlot::engineRev 19 on; fxaudit's click on Delay sync = 1/2, 1/1, 2/1, 9.7 … 13.2 dB): a tap's
        // glide moves at most 0.9 sample per sample, so its read head runs between 0.1x and 1.9x the line's speed, as
        // Echoform's (round 190xo); before, a 10 ms → 1 s jump swept the line backwards at ~10x in the first milliseconds
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < nTaps; ++k)
                if (! tapsLive || k >= liveTaps)
                    tapNow[(std::size_t) c][(std::size_t) k] = tap[(std::size_t) c][(std::size_t) k];
        tapsLive = true;
        liveTaps = nTaps;
        // (the targets hold for the block and each step only shrinks the distance: a block whose first steps are all
        // within the bound never reaches it, and runs the unbounded glide, the same numbers without the clamp)
        auto bounded = false;
        if (engineRev >= 19)
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < nTaps; ++k)
                    bounded = bounded || std::abs ((tap[(std::size_t) c][(std::size_t) k] - tapNow[(std::size_t) c][(std::size_t) k]) * glideA) > 0.9;
        if constexpr (Rest) // round 190zk: a skipped block (see process())
        {
            // round 191g-A (CPU, the same bits): each moving state on its own over the block (none reads another), with
            // the same statements per sample; a tap whose step left it as it was (every bit) is at its fixed point and
            // stays there for the rest of the block
            const bool diffRuns = useDiff && diffG > 0.0f;
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < nTaps; ++k)
                {
                    auto& t = tapNow[(std::size_t) c][(std::size_t) k];
                    const auto to = tap[(std::size_t) c][(std::size_t) k];
                    for (int i = 0; i < n; ++i)
                    {
                        const auto before = t;
                        if (bounded)
                            t += std::clamp ((to - t) * glideA, -0.9, 0.9);
                        else
                            t += (to - t) * glideA;
                        if (std::memcmp (&before, &t, sizeof (t)) == 0)
                            break;
                    }
                }
            const auto vibStep = vibHz / sr;
            for (int i = 0; i < n; ++i)
                vibPhase = wrapPhase (vibPhase + vibStep);
            for (auto& s : ch)
            {
                if (detuneAmp > 0.0)
                    for (int k = 0; k < nTaps; ++k)
                    {
                        auto& lfo = s.detune[(std::size_t) k];
                        for (int i = 0; i < n; ++i)
                            lfo.advance (detuneHz, sr);
                    }
                if (useDrive) // (post: on the wet; pre: on the loop's input; one draw a sample either way)
                    for (int i = 0; i < n; ++i)
                        s.noise.next();
                if (diffRuns)
                    for (int i = 0; i < n; ++i)
                        s.diffLfo.advance (diffRate, sr);
            }
            for (auto& s : ch)
            {
                s.line.skip (n);
                if (diffRuns)
                    for (auto& a : s.diff)
                        a.line.skip (n);
            }
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < nTaps; ++k)
                {
                    auto& t = tapNow[(std::size_t) c][(std::size_t) k];
                    if (bounded)
                        t += std::clamp ((tap[(std::size_t) c][(std::size_t) k] - t) * glideA, -0.9, 0.9);
                    else
                        t += (tap[(std::size_t) c][(std::size_t) k] - t) * glideA;
                }
            vibPhase = wrapPhase (vibPhase + vibHz / sr); // (round 191g-A: vibPhase − floor (vibPhase), exact)
            float wet[2];
            const float in[2] = { l[i], r[i] };
            // round 137: Input pan (the reference's InputPan, measured [EXEC]): what enters the taps
            const auto monoIn = 0.5f * (in[0] + in[1]);
            const float src[2] = { panMode == 2 ? in[1] : panMode == 3 || panMode == 4 ? monoIn : panMode == 5 ? 0.0f : in[0],
                                   panMode == 2 ? in[0] : panMode == 3 || panMode == 5 ? monoIn : panMode == 4 ? 0.0f : in[1] };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(std::size_t) c];
                const auto sign = c == 0 ? 1.0 : -1.0;
                double y = 0.0;
                for (int k = 0; k < nTaps; ++k)
                {
                    const auto det = detuneAmp > 0.0 ? detK * detuneAmp * (double) s.detune[(std::size_t) k].next (detuneHz, sr) / 2.1 : 0.0;
                    const auto vib = vibAmp > 0.0 ? vibAmp * std::sin (twoPi * (vibPhase + (double) k / (double) nTaps)) : 0.0;
                    const auto d = tapNow[(std::size_t) c][(std::size_t) k] + std::abs (det) + vibAmp + sign * (det + vib) * 0.5;
                    const auto at = (double) s.line.at (std::max (2.0, d));
                    y += gains[(std::size_t) k] * at;
                    if (k == 0)
                        s.longest = (float) at;
                }
                auto v = (float) y;
                v = s.dark.lp (s.hi.lp (s.lo.hp (v)));
                if (longestFeeds) // round 190it: the loop hears the longest tap, through the same filters
                    s.fbSrc = s.fbDark.lp (s.fbHi.lp (s.fbLo.hp (s.longest)));
                else if (rev1)
                    s.fbSrc = v * (float) (1.0 / std::sqrt ((double) std::max (1, nTaps)));
                if (useDrive && post)
                {
                    v = driveFn (v) + noiseLevel * s.noise.next();
                    if (longestFeeds)
                        s.fbSrc = driveFn (s.fbSrc); // (the drive after the taps is in the loop as before)
                }
                wet[c] = v;
            }
            // feedback, rotated between the channels
            const float fw[2] = { rev1 ? ch[0].fbSrc : wet[0], rev1 ? ch[1].fbSrc : wet[1] };
            const auto fl = cr * fw[0] - sn * fw[1];
            const auto fr = sn * fw[0] + cr * fw[1];
            const float fbv[2] = { fl, fr };
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[(std::size_t) c];
                auto x = src[c];
                if (useDrive && ! post)
                    x = driveFn (x) + noiseLevel * s.noise.next();
                if (useDiff && diffG > 0.0f)
                {
                    const auto mod = 1.0 + 0.02 * diffDepth * (double) s.diffLfo.next (diffRate, sr) / 2.1;
                    for (std::size_t k = 0; k < 4; ++k)
                        x = s.diff[k].process (x, diffSizeMs * diffRatios[k] * mod * (c == 1 ? 1.05 : 1.0) * 0.001 * sr, diffG);
                }
                s.line.push (x + g * softLimit (fbv[c]));
            }
            // spatial crossover (the side below it is removed) and width
            const auto m = 0.5f * (wet[0] + wet[1]);
            auto sd = 0.5f * (wet[0] - wet[1]);
            sd = ch[0].xover.hp (sd) * widthV;
            l[i] = dryGain * in[0] + wetGain * (m + sd);
            r[i] = dryGain * in[1] + wetGain * (m - sd);
        }
    }

private:
    struct Channel
    {
        LongLine line;
        std::array<Allpass, 4> diff;
        std::array<RandomLfo, 16> detune;
        RandomLfo diffLfo;
        Noise noise;
        OnePole lo, hi, dark, xover;
        OnePole fbLo, fbHi, fbDark; // round 190it: the longest tap's own filters (the loop's source in revision 1)
        float fb = 0.0f, longest = 0.0f, fbSrc = 0.0f;
    };
    double sr = 48000.0;
    std::array<Channel, 2> ch;
    double vibPhase = 0.0;
    std::array<std::array<double, 16>, 2> tapNow {}; // the taps' gliding read positions (samples)
    bool tapsLive = false;
    int liveTaps = 0;
    int engineRev = 0;
    fxsleep::Guard restGuard; // round 190zk: core/FxSleep.h
    std::int64_t quietRun = 0; // round 190zk: samples of zeros in since the last sound (or the last rest check)
};
} // namespace
} // namespace lattice

// =====================================================================================================================
// registry
// =====================================================================================================================
const EffectInfo& echoformInfo()
{
    static const EffectInfo info { "Echoform",
                                   { { "Mix", 0.5f }, { "Style", 0.1f }, { "Sync L", 0.25f }, { "Note L", 0.45f }, { "Time L", 0.3f },
                                     { "Sync R", 0.25f }, { "Note R", 0.45f }, { "Time R", 0.3f }, { "Spread", 0.5f }, { "Spacing", 0.5f },
                                     { "Ratio", 0.6141414f }, { "Feedback", 0.35f }, { "Width", 1.0f }, { "Drive", 0.0f }, { "Age", 0.5f },
                                     { "Diffusion", 0.0f }, { "Diffusion size", 1.0f }, { "Low cut", 0.0f }, { "High cut", 1.0f },
                                     { "Mod rate", 0.2738341f }, { "Mod depth", 0.5f }, { "Wow", 0.5f }, { "Flutter", 0.5f },
                                     { "Shift", 0.5f }, { "Shift detune", 0.58f }, { "Pitch", 0.5f }, { "Pitch detune", 0.5f },
                                     { "Mode", 0.5f / 12.0f }, { "Ducking", 0.0f }, { "Output", 0.5f }, { "Pairs", 0.0f },
                                     { "Phase L", 0.0f }, { "Phase R", 0.0f },
                                     { "Hybrid", 0.0f },
                                     // round 135w (appended; the defaults keep the old sound)
                                     { "Tempo source", 0.0f }, { "BPM", 1.0f / 3.0f }, { "Start side", 0.0f }, { "Filter link", 0.0f },
                                     { "Tap A", 1.0f }, { "Tap B", 1.0f }, { "Tap C", 1.0f }, { "Tap D", 1.0f }, { "Swell", 0.0f },
                                     { "Groove", 0.5f }, { "Feel", 0.5f }, { "Accent", 0.5f }, { "Prime numbers", 0.0f },
                                     { "Cross feedback", 0.0f }, { "Balance", 0.5f }, { "Freeze", 0.0f },
                                     // round 137: Rhythm mode (appended; off = the old sound); 1/8 note, 8 repeats, 2 beats
                                     { "Rhythm", 0.0f }, { "Rhythm sync", 0.5f }, { "Rhythm note", 0.35f }, { "Rhythm time", 0.3f },
                                     { "Repeats", 7.0f / 15.0f }, { "Decay", 0.0f }, { "Length", 1.0f / 7.0f },
                                     { "Era", 0.0f },
                                     { "Tap 1", 1.0f }, { "Tap 2", 1.0f }, { "Tap 3", 1.0f }, { "Tap 4", 1.0f }, { "Tap 5", 1.0f },
                                     { "Tap 6", 1.0f }, { "Tap 7", 1.0f }, { "Tap 8", 1.0f }, { "Tap 9", 1.0f }, { "Tap 10", 1.0f },
                                     { "Tap 11", 1.0f }, { "Tap 12", 1.0f }, { "Tap 13", 1.0f }, { "Tap 14", 1.0f }, { "Tap 15", 1.0f },
                                     { "LoFi", 0.0f },
                                     { "Tape voicing", 0.0f }, // round 136 (after round 137's)
                                     // round 144: the rhythm editor (appended; Even = the round-137 pattern)
                                     { "Rhythm edit", 0.0f }, { "Rhythm grid", 3.5f / 6.0f }, { "Rhythm shape", 0.0f },
                                     { "Tap 1 time", 1.0f / 16.0f }, { "Tap 2 time", 2.0f / 16.0f }, { "Tap 3 time", 3.0f / 16.0f },
                                     { "Tap 4 time", 4.0f / 16.0f }, { "Tap 5 time", 5.0f / 16.0f }, { "Tap 6 time", 6.0f / 16.0f },
                                     { "Tap 7 time", 7.0f / 16.0f }, { "Tap 8 time", 8.0f / 16.0f }, { "Tap 9 time", 9.0f / 16.0f },
                                     { "Tap 10 time", 10.0f / 16.0f }, { "Tap 11 time", 11.0f / 16.0f }, { "Tap 12 time", 12.0f / 16.0f },
                                     { "Tap 13 time", 13.0f / 16.0f }, { "Tap 14 time", 14.0f / 16.0f }, { "Tap 15 time", 15.0f / 16.0f },
                                     // round 144: the Style-Edit-role controls (appended; the defaults = the old sound)
                                     { "Input level", 0.5f }, { "FB balance", 0.5f }, { "Diffusion post", 0.0f },
                                     { "Mod shape", 0.0f }, { "Mod sync", 0.0f },
                                     { "Loop bass", 0.5f }, { "Loop mid", 0.5f }, { "Loop treble", 0.5f },
                                     // round 147: the echo voicings, the saturation type, Multiply (appended; off = the old sound)
                                     { "Echo voicing", 0.0f }, { "Saturation type", 0.0f }, { "Multiply", 0.0f },
                                     // round 150: the voicings' measured stereo behaviour, EchoBoy's L/R offset (appended;
                                     // projects saved before load with it off)
                                     { "Voicing stereo", 1.0f }, { "L/R offset", 8.0f / 25.0f },
                                     // round 190dl: the measured tape stage (Law, Measured for new instances; projects saved
                                     // before load Classic) and the clocked LFO law (off = the ms law)
                                     { "Law", 1.0f }, { "Mod clock", 0.0f } } };
    return info;
}

const EffectInfo& spiralInfo()
{
    static const EffectInfo info { "Spiral Echo",
                                   { { "Mix", 0.5f }, { "Shift", 0.5f }, { "Delay", 0.5f }, { "Sync", 0.0f }, { "Feedback", 0.5f },
                                     { "Low cut", 0.0604027f }, { "High cut", 0.3311037f }, { "Stereo", 1.0f },
                                     { "Law", 1.0f } /* round 190do: the measured loop; projects saved before keep the classic one */ } };
    return info;
}

const EffectInfo& orbitInfo()
{
    static const EffectInfo info { "Orbit", { { "Mix", 0.5f }, { "Rate", 0.626f }, { "Depth", 0.5f }, { "Feedback", 0.5f },
                                              { "Manual", 0.5f }, { "Mode", 1.0f / 11.0f },
                                              { "Law", 1.0f } /* round 190do: the measured sweep; projects saved before keep the classic one */ } };
    return info;
}

const EffectInfo& latticeInfo()
{
    static const EffectInfo info { "Lattice Mod",
                                   { { "Mix", 0.5f }, { "Depth", 0.5f }, { "Width", 0.5f }, { "Delay", 0.01f }, { "Feedback", 0.0f },
                                     { "Spread", 0.5f }, { "Slope", 0.5f }, { "Skew", 0.5f }, { "Random", 0.0f }, { "Tap gain", 0.5f },
                                     { "Diffusion", 0.5f }, { "Diffusion size", 0.0204082f }, { "Diffusion rate", 0.049049f },
                                     { "Diffusion depth", 0.5f }, { "Low cut", 0.0f }, { "High cut", 1.0f }, { "Crossover", 0.1457286f },
                                     { "Detune rate", 0.049049f }, { "Detune depth", 0.5f }, { "Vibrato rate", 0.2982456f },
                                     { "Vibrato depth", 0.0f }, { "Over-mod", 0.0f }, { "Drive in", 0.375f }, { "Drive out", 0.75f },
                                     { "Noise", 0.3333333f }, { "Rotate", 0.5f }, { "Smoothing", 0.0990991f }, { "Colour", 0.0f },
                                     { "Sync", 0.0f }, { "Taps", 1.5f / 24.0f } /* round 129: two taps (one a side), the reference default */, { "Diffusion on", 0.0f }, { "Drive on", 0.0f },
                                     { "Drive post", 1.0f }, { "Half speed", 0.0f },
                                     { "Input pan", 0.125f } /* round 137: index 1 = stereo, the reference default */,
                                     { "Delay sync", 0.0f } /* round 144: the reference's DelaySync law, free */,
                                     { "Law", 1.0f } /* round 190do: the measured detune depth; projects saved before keep the classic one */ } };
    return info;
}

bool isSuiteKind (EffectKind kind) noexcept
{
    return kind == EffectKind::echoform || kind == EffectKind::spiralEcho || kind == EffectKind::orbit || kind == EffectKind::latticeMod;
}

std::unique_ptr<Effect> make (EffectKind kind)
{
    switch (kind)
    {
        case EffectKind::echoform: return std::make_unique<echoform::Echoform>();
        case EffectKind::spiralEcho: return std::make_unique<spiral::SpiralEcho>();
        case EffectKind::orbit: return std::make_unique<orbit::Orbit>();
        case EffectKind::latticeMod: return std::make_unique<lattice::LatticeMod>();
        default: return nullptr;
    }
}

std::string paramText (EffectKind kind, int param, float v)
{
    v = clamp01 (v);
    if (kind == EffectKind::echoform)
    {
        using namespace echoform;
        switch (param)
        {
            case mix: case age: case diffSize: case modDepth: case wow: case flutter: case ducking: return pct (v * 100.0);
            case style: return styleNames[(int) styleOf (v)];
            case syncL: case syncR:
            {
                static const char* const kinds[4] = { "ms", "note", "dotted", "triplet" };
                return kinds[syncKind (v)];
            }
            case noteL: case noteR: return noteNames[noteIndex (v)];
            case timeL: case timeR: return msText (timeMs (v));
            case spread: return fmt ("%+.1f ms", 20.0 * bipolar (v));
            case spacing: case width: return fmt ("%+.0f%%", 100.0 * bipolar (v));
            case ratio: return fmt ("%.1f%%", 1.0 + 99.0 * v);
            case feedback: return pct (200.0 * v);
            case drive: return fmt ("%.1f dB", 24.0 * v);
            case diffusion: return v <= 0.0f ? "off" : pct (v * 100.0);
            case lowCut: return hzText (lowCutHz (v));
            case highCut: return hzText (highCutHz (v));
            case modRate: return fmt ("%.2f Hz", modRateHz (v));
            case shift: return fmt ("%+.1f Hz", shiftHz (v));
            case shiftDetune: return fmt ("%+.2f Hz", shiftDetuneHz (v));
            case pitch: return fmt ("%+.2f st", pitchSemis (v));
            case pitchDetune: return fmt ("%+.0f c", 100.0 * bipolar (v));
            case mode: return modeName (modeOf (v));
            case output: return fmt ("%+.1f dB", outputDb (v));
            case pairs: return v >= 0.5f ? "pairs" : "alternate";
            case phaseL: case phaseR: return v >= 0.5f ? "inverted" : "normal";
            case hybrid: return hybridOf (v) == 0 ? "off" : (hybridOf (v) == 1 ? "clean" : "analog");
            case tapeVoicing: return tapeVoicingName (tapeVoicingOf (v));
            case tempoSource: return v >= 0.5f ? "own BPM" : "project";
            case ownBpm: return fmt ("%.1f BPM", bpmOf (v));
            case startSide: return v >= 0.5f ? "right" : "left";
            case filterLink: case tapA: case tapB: case tapC: case tapD: case primes: case freeze: return v >= 0.5f ? "on" : "off";
            case swell: return v >= 0.5f ? "swell" : "repeat";
            case groove: case feel: return fmt ("%+.1f%%", 25.0 * bipolar (v));
            case accent: case balance: return fmt ("%+.0f%%", 100.0 * bipolar (v));
            case crossFeedback: return pct (v * 100.0);
            case rhythm: return v >= 0.5f ? "on" : "off";
            case rhythmSync:
            {
                static const char* const kinds[4] = { "ms", "note", "dotted", "triplet" };
                return kinds[syncKind (v)];
            }
            case rhythmNote: return noteNames[noteIndex (v)];
            case rhythmTime: return msText (timeMs (v));
            case rhythmRepeats: return fmt ("%.0f", (double) rhythmRepeatsOf (v));
            case rhythmDecay: return fmt ("%.1f dB", rhythmDecayDb (v));
            case rhythmTap1: case rhythmTap1 + 1: case rhythmTap1 + 2: case rhythmTap1 + 3: case rhythmTap1 + 4: case rhythmTap1 + 5:
            case rhythmTap1 + 6: case rhythmTap1 + 7: case rhythmTap1 + 8: case rhythmTap1 + 9: case rhythmTap1 + 10: case rhythmTap1 + 11:
            case rhythmTap1 + 12: case rhythmTap1 + 13: case rhythmTapLast: return pct (v * 100.0);
            case lofi: return v >= 0.5f ? "on" : "off";
            case inputLevel: return fmt ("%+.1f dB", inputLevelDb (v));
            case fbBalance: return fmt ("%+.0f%%", 100.0 * bipolar (v));
            case diffPost: return v >= 0.5f ? "post" : "loop";
            case modShape:
            {
                static const char* const shapes[5] = { "sine", "triangle", "square", "saw", "random" };
                return shapes[modShapeOf (v)];
            }
            case modSync:
            {
                static const char* const syncs[7] = { "free", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars" };
                return syncs[modSyncOf (v)];
            }
            case loopBass: case loopMid: case loopTreble: return fmt ("%+.1f dB", loopEqDb (v));
            case voicing: return voicingName (voicingOf (v));
            case satType: return satTypeName (satTypeOf (v));
            case multiply: return std::to_string (multiplyOf (v)) + "x";
            case voicingStereo: return v >= 0.5f ? "measured" : "classic";
            case lrOffset: return fmt ("%.1f ms", lrOffsetMs (v));
            case engineLaw: return v >= 0.5f ? "Measured" : "Classic";
            case modClock: return v >= 0.5f ? "on" : "off";
            case rhythmEdit: return rhythmEditOf (v) == RhythmEdit::even ? "even" : rhythmEditOf (v) == RhythmEdit::free ? "free" : "grid";
            case rhythmGrid:
            {
                static const char* const grids[6] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
                return grids[rhythmGridOf (v)];
            }
            case rhythmShape:
            {
                static const char* const shapes[5] = { "decay", "reverse", "swell", "fade", "nonlin" };
                return shapes[(int) rhythmShapeOf (v)];
            }
            case era: return eraOf (v) == 0 ? "past" : eraOf (v) == 1 ? "present" : "future";
            case rhythmTime1: case rhythmTime1 + 1: case rhythmTime1 + 2: case rhythmTime1 + 3: case rhythmTime1 + 4: case rhythmTime1 + 5:
            case rhythmTime1 + 6: case rhythmTime1 + 7: case rhythmTime1 + 8: case rhythmTime1 + 9: case rhythmTime1 + 10: case rhythmTime1 + 11:
            case rhythmTime1 + 12: case rhythmTime1 + 13: case rhythmTimeLast: return fmt ("%.1f%% of the pattern", v * 100.0);
            case rhythmLength: return rhythmBeatsOf (v) == 1 ? std::string ("1 beat") : fmt ("%.0f beats", (double) rhythmBeatsOf (v));
            default: return fmt ("%.2f", v);
        }
    }
    if (kind == EffectKind::spiralEcho)
    {
        using namespace spiral;
        switch (param)
        {
            case mix: case feedback: return pct (v * 100.0);
            case shift: return fmt ("%+.2f Hz", shiftHz (v));
            case delay: return msText (delayMs (v));
            case sync:
            {
                const auto k = syncIndex (v);
                if (k == 0)
                    return "off";
                const auto group = k <= 8 ? 0 : k <= 15 ? 1 : 2;
                const auto idx = k <= 8 ? k - 1 : k <= 15 ? k - 9 : k - 16;
                return std::string (noteNames[idx]) + (group == 1 ? "." : group == 2 ? "T" : "");
            }
            case lowCut: return hzText (lowCutHz (v));
            case highCut: return hzText (highCutHz (v));
            case stereo: return on (v) ? "stereo" : "mono";
            case law: return v >= 0.5f ? "Measured" : "Classic";
            default: return fmt ("%.2f", v);
        }
    }
    if (kind == EffectKind::orbit)
    {
        using namespace orbit;
        switch (param)
        {
            case mix: return pct (v * 100.0);
            case rate: return fmt ("%+.2f Hz", rateHz (v));
            case depth: return msText (depthMs (v));
            case feedback: return fmt ("%+.0f%%", 100.0 * bipolar (v));
            case manual: return fmt ("%+.2f ms", manualMs (v));
            case mode: return modeName (modeOf (v));
            case law: return v >= 0.5f ? "Measured" : "Classic";
            default: return fmt ("%.2f", v);
        }
    }
    if (kind == EffectKind::latticeMod)
    {
        using namespace lattice;
        switch (param)
        {
            case mix: case depth: case feedback: case spread: case random: case diffusion: case diffModDepth: case rotate:
            case detuneDepth: case vibratoDepth: return pct (v * 100.0);
            case width: return pct (v * 200.0);
            case delay: return msText (delayMs (v));
            case slope: case skew: return fmt ("%+.0f%%", 100.0 * bipolar (v));
            case tapGain: return fmt ("%+.1f dB", 12.0 * bipolar (v));
            case diffSize: return msText (10.0 + 490.0 * v);
            case diffModRate: case detuneRate: return fmt ("%.2f Hz", 0.01 + 9.99 * v);
            case vibratoRate: return fmt ("%.2f Hz", 0.05 + 19.95 * v);
            case lowCut: case xover: return hzText (10.0 + 1990.0 * v);
            case highCut: return hzText (100.0 + 19900.0 * v);
            case overMod: return fmt ("%.1fx", 1.0 + 99.0 * v);
            case driveIn: return fmt ("%.1f dB", 24.0 * v);
            case driveOut: return fmt ("%.1f dB", -24.0 + 24.0 * v);
            case noise: return fmt ("%.1f dB", -120.0 + 90.0 * v);
            case smoothing: return msText (1.0 + 999.0 * v);
            case colour: return on (v) ? "dark" : "bright";
            case sync:
            {
                static const char* const names[18] = { "off", "1/64", "1/32T", "1/64.", "1/32", "1/16T", "1/32.", "1/16", "1/8T",
                                                       "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/1" };
                return names[std::clamp ((int) std::lround (v * 17.0f), 0, 17)];
            }
            case taps: return fmt ("%.0f", (double) tapCount (v));
            case diffOn: case driveOn: return on (v) ? "on" : "off";
            case drivePost: return on (v) ? "post" : "pre";
            case law: return v >= 0.5f ? "Measured" : "Classic";
            case halfSpeed: return on (v) ? "1/2x" : "1x";
            case delaySync:
            {
                static const char* const names[18] = { "free", "free", "1/16", "1/8", "1/4", "1/2", "1/1", "2/1", "1/16.", "1/8.",
                                                       "1/4.", "1/2.", "1/1.", "1/16T", "1/8T", "1/4T", "1/2T", "1/1T" };
                return names[delaySyncIndex (v)];
            }
            case inputPan:
            {
                static const char* const names[9] = { "stereo", "stereo", "swapped", "mono", "mono left", "mono right", "stereo", "stereo", "stereo" };
                return names[inputPanOf (v)];
            }
            default: return fmt ("%.2f", v);
        }
    }
    return fmt ("%.2f", v);
}
} // namespace lynx::echosuite
