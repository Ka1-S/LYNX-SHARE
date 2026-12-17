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
// tanh / exp / exp2: FastMath's own float ones (2.4 ulp / 2e-9, branch-free: per-sample calls stay cheap).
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

// Round 190zq (the cross-OS gate: Helix differed on macOS at -240 dB through its envelopes' cube root, std::cbrt not being
// correctly rounded everywhere): a cube root from IEEE operations only (frexp / ldexp exact, Newton in double), the same
// bits on every OS
inline double ownCbrt (double x) noexcept
{
    if (x == 0.0 || ! std::isfinite (x))
        return x;
    const auto a = std::abs (x);
    int e = 0;
    const auto m = std::frexp (a, &e); // a = m · 2^e, m in [0.5, 1)
    const auto e3 = (e >= 0 ? e : e - 2) / 3; // floor (e / 3)
    const auto mm = std::ldexp (m, e - 3 * e3); // in [0.5, 4)
    auto y = 1.0;
    for (int i = 0; i < 8; ++i)
        y = y - (y * y * y - mm) / (3.0 * y * y);
    const auto r = std::ldexp (y, e3);
    return std::signbit (x) ? -r : r;
}

struct Math
{
    bool own = false; // ChannelDef::engineRev >= 23

    template <class T> auto sin (T x) const noexcept { using R = decltype (std::sin (x)); return own ? (R) ownSin ((double) x) : std::sin (x); }
    template <class T> auto cos (T x) const noexcept { using R = decltype (std::cos (x)); return own ? (R) ownCos ((double) x) : std::cos (x); }
    template <class T> auto tan (T x) const noexcept
    {
        using R = decltype (std::tan (x));
        return own ? (R) (ownSin ((double) x) / ownCos ((double) x)) : std::tan (x);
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
    template <class T> auto cbrt (T x) const noexcept { using R = decltype (std::cbrt (x)); return own ? (R) ownCbrt ((double) x) : std::cbrt (x); }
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

// Round 190zu: a table every channel of the process shares (a function-local static made on first use) was made by whichever
// thread asked for it first, inside whatever Scope that thread held at that moment (a revision-23 channel's render, a
// revision-22 one, the rack's build). Its contents, and every render that read it, then depended on who came first: an old
// project rendered after a new one in the same process, or two channels of different revisions racing on two workers.
// perScope<Table>() keeps one table per maths: the C library's for the code outside a Scope (revision 22 and below, the
// UI, the build), FastMath's for a revision-23 engine's, each made once under its own Scope whoever asks first.
template <class Table>
const Table& perScope() noexcept
{
    if (ownFlag())
    {
        static const Table fast = [] {
            const Scope s (true);
            return Table();
        }();
        return fast;
    }
    static const Table library = [] {
        const Scope s (false);
        return Table();
    }();
    return library;
}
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
template <class T> auto cbrt (T x) noexcept { return now().cbrt (x); }
template <class T> auto sinh (T x) noexcept { return now().sinh (x); }
template <class T> auto cosh (T x) noexcept { return now().cosh (x); }
} // namespace lynx::dm
