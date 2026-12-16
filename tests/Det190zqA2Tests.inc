// Round 190zq-A2 (audit E-determinism:1.0:427611, ChannelDef::engineRev 23): core/DetMath.h — the six engines' maths
// through core/FastMath.h from revision 23 (the same bits on every OS), the C library's below it (old projects keep every
// bit).
//  - detmath::Math{false} is the C library call itself (float, double, int and mixed arguments, as std:: resolves them);
//    Math{true} is within FastMath's error of it; a Scope sets the thread's switch and gives the one before it back.
//  - Tetra, Helix, Braid, LYNX Model, Harmor (their LYNX default channels, banks190zf::nativeRun): revision 22 renders the
//    same before and after a revision-23 instance ran (no cache of the switch's maths shared between channels); 23 sounds
//    within a hair of 22 (the error-to-signal ratio printed and bounded).
//  - the FL resampler's kernel and cents law at 23 against 22.

#include "core/DetMath.h"
#include "core/FlResampler.h"

TEST (det190zqa2_math_switch)
{
    using lynx::detmath::Math;
    const Math libm { false }, own { true };
    std::uint32_t seed = 0x190a2u;
    auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (double) (seed >> 8) / 16777216.0; };
    double worstSin = 0.0, worstExp = 0.0, worstPow = 0.0, worstLog = 0.0, worstTanh = 0.0;
    bool sameLibm = true;
    for (int i = 0; i < 20000; ++i)
    {
        const auto x = (rnd() - 0.5) * 200.0, y = rnd() * 40.0 - 20.0, z = rnd() * 1000.0 + 1e-3, t = (rnd() - 0.5) * 12.0;
        const auto xf = (float) x, zf = (float) z;
        // below 23: the very call std:: makes (bits)
        sameLibm = sameLibm && libm.sin (x) == std::sin (x) && libm.sin (xf) == std::sin (xf) && libm.cos (x) == std::cos (x)
                   && libm.exp (y) == std::exp (y) && libm.exp (zf * 0.01f) == std::exp (zf * 0.01f)
                   && libm.pow (z, y * 0.1) == std::pow (z, y * 0.1) && libm.pow (zf, 3) == std::pow (zf, 3)
                   && libm.pow (2.0f, (float) t) == std::pow (2.0f, (float) t) && libm.log (z) == std::log (z)
                   && libm.log10 (zf) == std::log10 (zf) && libm.log2 (z) == std::log2 (z) && libm.tanh (t) == std::tanh (t)
                   && libm.tanh ((float) t) == std::tanh ((float) t) && libm.exp2 (y) == std::exp2 (y) && libm.tan (t * 0.1) == std::tan (t * 0.1)
                   && libm.sinh (t) == std::sinh (t) && libm.cosh (t) == std::cosh (t);
        worstSin = std::max ({ worstSin, std::abs (own.sin (x) - std::sin (x)), std::abs (own.cos (x) - std::cos (x)) });
        worstExp = std::max (worstExp, std::abs (own.exp (y) / std::exp (y) - 1.0));
        worstPow = std::max (worstPow, std::abs (own.pow (z, y * 0.1) / std::pow (z, y * 0.1) - 1.0));
        worstLog = std::max (worstLog, std::abs (own.log (z) - std::log (z)));
        worstTanh = std::max (worstTanh, std::abs (own.tanh (t) - std::tanh (t)));
    }
    CHECK (sameLibm);
    CHECK (worstSin < 1e-13);  // (|x| up to 100 rad)
    CHECK (worstExp < 1e-14);
    CHECK (worstPow < 1e-13);
    CHECK (worstLog < 1e-13);
    CHECK (worstTanh < 1e-14);
    std::printf ("  190zq-A2 DetMath vs libm: sin/cos %.2g abs, exp %.2g rel, pow %.2g rel, log %.2g abs, tanh %.2g abs\n", worstSin, worstExp,
                 worstPow, worstLog, worstTanh);
    // the thread's switch
    CHECK (! lynx::detmath::ownFlag());
    {
        const lynx::detmath::Scope a (true);
        CHECK (lynx::detmath::ownFlag());
        CHECK (lynx::dm::sin (1.0) == lynx::detmath::ownSin (1.0));
        {
            const lynx::detmath::Scope b (false);
            CHECK (! lynx::detmath::ownFlag());
            CHECK (lynx::dm::sin (1.0) == std::sin (1.0));
        }
        CHECK (lynx::detmath::ownFlag());
    }
    CHECK (! lynx::detmath::ownFlag());
}

TEST (det190zqa2_engines_revision_22_kept_23_close)
{
    using K = lynx::InstrumentKind;
    struct Case
    {
        K kind;
        const char* name;
    };
    for (const Case c : { Case { K::tetra, "Tetra" }, Case { K::helix, "Helix" }, Case { K::braid, "Braid" }, Case { K::lynxModel, "LYNX Model" },
                          Case { K::harmor, "Harmor" } })
    {
        const auto before = banks190zf::nativeRun (c.kind, 22, 0);
        const auto at23 = banks190zf::nativeRun (c.kind, 23, 0);
        const auto after = banks190zf::nativeRun (c.kind, 22, 0);
        CHECK (! before.empty());
        CHECK (before == after); // (revision 22 does not depend on what a revision-23 channel ran)
        if (before.empty() || at23.size() != before.size())
        {
            CHECK (false);
            continue;
        }
        double sig = 0.0, err = 0.0, peak = 0.0;
        for (std::size_t i = 0; i < before.size(); ++i)
        {
            const auto d = (double) at23[i] - (double) before[i];
            sig += (double) before[i] * before[i];
            err += d * d;
            peak = std::max (peak, std::abs (d));
        }
        const auto esr = sig > 0.0 ? 10.0 * std::log10 (std::max (err, 1e-300) / sig) : 0.0;
        CHECK (sig > 0.0);
        CHECK (esr < -80.0);
        std::printf ("  190zq-A2 %s: revision 23 against 22: ESR %.1f dB, largest difference %.3g (%s)\n", c.name, esr, peak,
                     err == 0.0 ? "the same bits" : "within FastMath's error");
    }
}

TEST (det190zqa2_fl_resampler)
{
    using namespace lynx;
    for (const bool own : { false, true })
    {
        const detmath::Scope s (own);
        for (const float cents : { -1200.0f, -37.0f, 5.0f, 700.0f, 1900.0f })
        {
            const auto speed = flrs::speedFor (cents, 1.0);
            const auto exact = std::exp ((double) cents * (std::log (2.0) / 1200.0));
            CHECK (std::abs (speed / exact - 1.0) < 1e-13);
            if (! own)
                CHECK (speed == std::exp ((double) cents * ((std::log (2.0) / 12.0) / 100.0)));
        }
        flrs::Kernel k;
        k.setQuality (9);
        k.setSpeed (2.37);
        CHECK (std::abs (k.twoCosCutoff - 2.0 * std::cos (k.cutoff)) < 1e-14);
        CHECK (std::abs (k.twoCosStep - 2.0 * std::cos (k.step)) < 1e-14);
    }
}
