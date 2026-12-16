#pragma once

// Round 190zq-A2 (audit E-determinism:1.0:427611, coordinator decision: ChannelDef::engineRev 23): the same audio bits
// on Linux, Windows and macOS. The C library's sin / cos / exp / pow / tanh / log differ in the last bit between glibc,
// mingw-w64 and Apple's libm (the audit's probe: 1 ulp in up to a tenth of the arguments), and an instrument that feeds
// them back (a resonator, an FM operator, a resampler's sinc) carries that bit into its sound: 7 of the 56 cross-OS CI
// renders differed (worst −103.6 dB). core/FastMath.h's functions are plain IEEE arithmetic (every build runs with
// -ffp-contract=off), so they give one answer everywhere.
//
// Math holds the switch an engine reads from its channel's revision: `own` false = exactly the C library call the code
// made before (each function is a template over the argument types and calls std::f with them, so float / int / mixed
// overloads resolve as they did: old projects keep every bit); true = FastMath's, computed in double and rounded once
// to the type std::f returns (sin / cos / tan through sin2pi of the turn, tanh from exp, pow = exp2 (y log2 x)); float
// tanh / exp / exp2: FastMath's own float ones (2.4 ulp / 2e-9, branch-free), float sin / cos / tan: a float-accuracy
// series (ownSinCosF): per-sample calls stay cheap.
// Accuracy against the C library: about 1e-15 relative for exp / pow / log, 1e-16 absolute for sin / cos of arguments up
// to a few thousand radians, 1e-14 for tanh. Header-only, no JUCE.

#include "core/FastMath.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace lynx::detmath
{
inline double ownSin (double x) noexcept { return fastmath::sin2pi (x * 0.15915494309189533577); }
inline double ownCos (double x) noexcept { return fastmath::sin2pi (x * 0.15915494309189533577 + 0.25); }
// 2^x in float: FastMath's expf with the exponent taken as it is (its degree-6 fit of 2^f, f in [-1/2, 1/2]: 1.9e-9 relative)
inline float ownExp2f (float x) noexcept
{
    x = std::min (std::max (x, -126.0f), 127.0f);
    const float k = (x + 12582912.0f) - 12582912.0f; // (x rounded to the nearest integer)
    const float f = x - k;
    float p = 0.00015345808058040214f;
    p = p * f + 0.0013399931188867002f;
    p = p * f + 0.009618488971821895f;
    p = p * f + 0.05550328777060705f;
    p = p * f + 0.24022646890497418f;
    p = p * f + 0.6931472057372039f;
    p = p * f + 1.0000000005541934f;
    return p * fastmath::detail::floatFromBits ((std::uint32_t) ((int) k + 127) << 23);
}
// sin / cos of a float argument to float accuracy: the quarter turn found in double (the float is exact there), then
// Taylor to the 11th / 10th power on |r| <= pi / 4 (under 4e-10 against a float's 6e-8)
inline void ownSinCosF (float x, double& sn, double& cs) noexcept
{
    const double q = (double) x * 0.63661977236758134308; // 2 / pi
    const double k = (q + 6755399441055744.0) - 6755399441055744.0;
    const double r = (q - k) * 1.5707963267948966192;
    const auto quadrant = (int) ((std::int64_t) k & 3);
    const double u = r * r;
    const double s = r + r * (u * (-1.0 / 6.0 + u * (1.0 / 120.0 + u * (-1.0 / 5040.0 + u * (1.0 / 362880.0 - u * (1.0 / 39916800.0))))));
    const double c = 1.0 - u * (0.5 + u * (-1.0 / 24.0 + u * (1.0 / 720.0 + u * (-1.0 / 40320.0 + u * (1.0 / 3628800.0)))));
    switch (quadrant)
    {
        case 0: sn = s, cs = c; break;
        case 1: sn = c, cs = -s; break;
        case 2: sn = -s, cs = -c; break;
        default: sn = -c, cs = s; break;
    }
}
inline double ownTanh (double x) noexcept
{
    const auto a = std::fabs (x);
    double r;
    if (a < 0.125) // (Taylor to x^13: under 1e-14 relative here)
    {
        const auto u = a * a;
        double p = 21844.0 / 6081075.0;
        p = p * u - 1382.0 / 155925.0;
        p = p * u + 62.0 / 2835.0;
        p = p * u - 17.0 / 315.0;
        p = p * u + 2.0 / 15.0;
        p = p * u - 1.0 / 3.0;
        r = a + a * (u * p);
    }
    else if (a < 20.0)
        r = 1.0 - 2.0 / (fastmath::exp (a + a) + 1.0);
    else
        r = 1.0;
    return std::signbit (x) ? -r : r;
}

struct Math
{
    bool own = false; // ChannelDef::engineRev >= 23

    template <class T> auto sin (T x) const noexcept
    {
        using R = decltype (std::sin (x));
        if (! own)
            return std::sin (x);
        if constexpr (std::is_same_v<T, float>) // (float: ownSinCosF)
        {
            double sn, cs;
            ownSinCosF (x, sn, cs);
            return (float) sn;
        }
        else
            return (R) ownSin ((double) x);
    }
    template <class T> auto cos (T x) const noexcept
    {
        using R = decltype (std::cos (x));
        if (! own)
            return std::cos (x);
        if constexpr (std::is_same_v<T, float>)
        {
            double sn, cs;
            ownSinCosF (x, sn, cs);
            return (float) cs;
        }
        else
            return (R) ownCos ((double) x);
    }
    template <class T> auto tan (T x) const noexcept
    {
        using R = decltype (std::tan (x));
        if (! own)
            return std::tan (x);
        if constexpr (std::is_same_v<T, float>)
        {
            double sn, cs;
            ownSinCosF (x, sn, cs);
            return (float) (sn / cs);
        }
        else
            return (R) (ownSin ((double) x) / ownCos ((double) x));
    }
    template <class T> auto exp (T x) const noexcept
    {
        using R = decltype (std::exp (x));
        if constexpr (std::is_same_v<T, float>) // (float: FastMath's expf, 2e-9 relative, branch-free)
            return own ? fastmath::expf (x) : std::exp (x);
        else
            return own ? (R) fastmath::exp ((double) x) : std::exp (x);
    }
    template <class T> auto exp2 (T x) const noexcept
    {
        using R = decltype (std::exp2 (x));
        if constexpr (std::is_same_v<T, float>) // (float: ownExp2f, branch-free)
            return own ? ownExp2f (x) : std::exp2 (x);
        else
            return own ? (R) fastmath::exp2 ((double) x) : std::exp2 (x);
    }
    template <class A, class B> auto pow (A x, B y) const noexcept
    {
        using R = decltype (std::pow (x, y));
        return own ? (R) fastmath::pow ((double) x, (double) y) : std::pow (x, y);
    }
    template <class T> auto log (T x) const noexcept { using R = decltype (std::log (x)); return own ? (R) fastmath::log ((double) x) : std::log (x); }
    template <class T> auto log2 (T x) const noexcept { using R = decltype (std::log2 (x)); return own ? (R) fastmath::log2 ((double) x) : std::log2 (x); }
    template <class T> auto log10 (T x) const noexcept { using R = decltype (std::log10 (x)); return own ? (R) fastmath::log10 ((double) x) : std::log10 (x); }
    template <class T> auto tanh (T x) const noexcept
    {
        using R = decltype (std::tanh (x));
        if constexpr (std::is_same_v<T, float>) // (float: FastMath's tanh, 2.4 ulp, branch-free: a saturator's per-sample call)
            return own ? fastmath::tanh (x) : std::tanh (x);
        else
            return own ? (R) ownTanh ((double) x) : std::tanh (x);
    }
    template <class T> auto sinh (T x) const noexcept
    {
        using R = decltype (std::sinh (x));
        if (! own)
            return std::sinh (x);
        const auto e = fastmath::exp ((double) x);
        return (R) (0.5 * (e - 1.0 / e));
    }
    template <class T> auto cosh (T x) const noexcept
    {
        using R = decltype (std::cosh (x));
        if (! own)
            return std::cosh (x);
        const auto e = fastmath::exp ((double) x);
        return (R) (0.5 * (e + 1.0 / e));
    }
};

// Round 190zq-A2: the switch for the code running on this thread now. An engine whose channel is at revision 23 or later
// holds a Scope (true) in each entry point the renderer calls (render, the notes, its settings); the dm:: functions below
// (the engines' std:: maths, replaced name for name) read it. Outside a Scope (the UI, tables made at start-up, another
// channel's engine) it is false: the C library, as before. A thread_local of a trivial type: one load per call.
inline bool& ownFlag() noexcept
{
    static thread_local bool on = false;
    return on;
}
class Scope
{
public:
    explicit Scope (bool on) noexcept : before (ownFlag()) { ownFlag() = on; }
    ~Scope() { ownFlag() = before; }
    Scope (const Scope&) = delete;
    Scope& operator= (const Scope&) = delete;

private:
    bool before;
};
} // namespace lynx::detmath

namespace lynx::dm
{
inline detmath::Math now() noexcept { return detmath::Math { detmath::ownFlag() }; }
template <class T> auto sin (T x) noexcept { return now().sin (x); }
template <class T> auto cos (T x) noexcept { return now().cos (x); }
template <class T> auto tan (T x) noexcept { return now().tan (x); }
template <class T> auto exp (T x) noexcept { return now().exp (x); }
template <class T> auto exp2 (T x) noexcept { return now().exp2 (x); }
template <class A, class B> auto pow (A x, B y) noexcept { return now().pow (x, y); }
template <class T> auto log (T x) noexcept { return now().log (x); }
template <class T> auto log2 (T x) noexcept { return now().log2 (x); }
template <class T> auto log10 (T x) noexcept { return now().log10 (x); }
template <class T> auto tanh (T x) noexcept { return now().tanh (x); }
template <class T> auto sinh (T x) noexcept { return now().sinh (x); }
template <class T> auto cosh (T x) noexcept { return now().cosh (x); }
} // namespace lynx::dm
