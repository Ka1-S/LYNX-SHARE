// Round 191g-A (0.1.35 leftovers, LYNX's own effects): exact CPU wins and the Glow Leveler rate refit (EffectSlot 28).
//  - the claims the skipped libm calls rest on, with this platform's libm: a level under surelyBelowDb (db) gives
//    20 log10 (max (g, 1e-12)) < db (Hush / Aether / Glow); (float) 10^(−gr / 20) is 1.0f under 1e-9 dB (Hush); a phase
//    x in (−1, 2) has x − floor (x) = x, x − 1 or x + 1 (EchoSuite's / Gemini's wrapPhase); a negative real root has
//    hypot (x, ±0) = −x and atan2 (±0, x) = ±π, and the complex test settles on max (|re|, |im|) (MinPhaseBand)
//  - Prism: a band that takes another's design (minphase::Band::takeDesign) plays as one designed from the same arguments
//  - Voice Shift's rest: Psola::idleShifted and PitchDetector::idle against process () / push () of zeros, through long
//    silences (the quiet runs and the detector's fast-forward), then sound again: the same bits
//  - Glow Leveler: revision 28 at 48 kHz is revision 24 bit for bit; at 44.1 / 96 kHz a steady 14.5 kHz tone comes out
//    closer to the 48 kHz level than before (the side chain's 48 kHz response)

#include "core/MinPhaseBand.h"
#include "core/VocalPitch.h"

namespace dsp191ga
{
inline bool sameBits (const void* a, const void* b, std::size_t n) { return std::memcmp (a, b, n) == 0; }

struct Rng
{
    std::uint64_t s;
    double next() noexcept // [0, 1)
    {
        s ^= s << 13, s ^= s >> 7, s ^= s << 17;
        return (double) (s >> 11) * (1.0 / 9007199254740992.0);
    }
};

// EchoSuite.cpp's / VoiceTools.cpp's wrapPhase, as written there
inline double wrapPhase (double x) noexcept
{
    if (x > 0.0 && x < 2.0)
        return x >= 1.0 ? x - 1.0 : x;
    if (x > -1.0 && x < 0.0)
        return x + 1.0;
    return x - std::floor (x);
}

// a voiced-ish test signal (a 196 Hz tone with a vibrato and a little noise)
inline float voice (std::int64_t i, double rate)
{
    const auto t = (double) i / rate;
    auto seed = (std::uint32_t) i * 2654435761u;
    seed ^= seed >> 15;
    return (float) (0.3 * std::sin (2.0 * 3.141592653589793 * (196.0 * t + 0.8 * std::sin (2.0 * 3.141592653589793 * 5.0 * t)))
                    + 0.02 * ((double) (seed & 0xffff) / 65535.0 - 0.5));
}

// the level (dB RMS, both channels) of an effect's steady output for a sine at `hz`, the last 0.4 s of 2 s
inline double steadyDb (lynx::EffectSlot slot, int rev, double rate, double hz)
{
    slot.engineRev = rev;
    auto fx = lynx::makeEffect (slot);
    fx->setEngineRev (rev);
    fx->prepare (rate);
    fx->reset();
    const auto total = (int) (2.0 * rate), from = (int) (1.6 * rate);
    std::vector<float> l (512), r (512);
    double e = 0.0;
    int count = 0;
    for (int pos = 0; pos < total; pos += 512)
    {
        const auto n = std::min (512, total - pos);
        for (int i = 0; i < n; ++i)
            l[(std::size_t) i] = r[(std::size_t) i] = (float) (0.25 * std::sin (2.0 * 3.141592653589793 * hz * (double) (pos + i) / rate));
        fx->process (l.data(), r.data(), n, slot.params, 120.0);
        for (int i = 0; i < n; ++i)
            if (pos + i >= from)
            {
                e += (double) l[(std::size_t) i] * l[(std::size_t) i] + (double) r[(std::size_t) i] * r[(std::size_t) i];
                count += 2;
            }
    }
    return 10.0 * std::log10 (e / count + 1e-30);
}

inline std::vector<float> render (lynx::EffectSlot slot, int rev, double rate)
{
    slot.engineRev = rev;
    auto fx = lynx::makeEffect (slot);
    fx->setEngineRev (rev);
    fx->prepare (rate);
    fx->reset();
    std::vector<float> out, l (333), r (333);
    for (std::int64_t pos = 0; pos < (std::int64_t) (1.5 * rate); pos += 333)
    {
        for (int i = 0; i < 333; ++i)
        {
            l[(std::size_t) i] = voice (pos + i, rate) + 0.2f * (float) std::sin (2.0 * 3.141592653589793 * 9000.0 * (double) (pos + i) / rate);
            r[(std::size_t) i] = 0.8f * l[(std::size_t) i];
        }
        fx->process (l.data(), r.data(), 333, slot.params, 120.0);
        out.insert (out.end(), l.begin(), l.end());
        out.insert (out.end(), r.begin(), r.end());
    }
    return out;
}
} // namespace dsp191ga

TEST (dsp191ga_libm_skip_claims)
{
    dsp191ga::Rng rng { 0x191a5eedull };
    int bad = 0, tested = 0;
    // surelyBelowDb (db) = 10^(db / 20) · (1 − 1e-9): every g under it has gainToDb (g) < db (and so max (0, ·) = 0)
    for (const double db : { -63.0, -60.0, -41.13, -38.03, -33.0, -30.13, -27.0, -12.5, -3.0, 0.0 })
    {
        const auto below = std::pow (10.0, db / 20.0) * (1.0 - 1e-9);
        for (int k = 0; k < 20000; ++k)
        {
            // just under the bound (the last 1e-6 of it), anywhere under it, and the bound's own neighbours
            const auto u = rng.next();
            double g = k < 10000 ? below * (1.0 - 1e-6 * u) : below * u;
            if (k == 0)
                g = std::nextafter (below, 0.0);
            if (! (g < below))
                continue;
            ++tested;
            if (! (20.0 * std::log10 (std::max (g, 1e-12)) - db < 0.0) || ! (20.0 * std::log10 (g + 1e-30) - db < 0.0))
                ++bad;
        }
    }
    CHECK (tested > 150000);
    CHECK (bad == 0);
    // Hush: (float) 10^(−gr / 20) is 1.0f for |gr| < 1e-9
    int notOne = 0;
    for (int k = 0; k < 100000; ++k)
    {
        const auto gr = (rng.next() * 2.0 - 1.0) * 0.999999e-9;
        if ((float) std::pow (10.0, -gr / 20.0) != 1.0f)
            ++notOne;
    }
    CHECK ((float) std::pow (10.0, -0.0 / 20.0) == 1.0f);
    CHECK (notOne == 0);
    // wrapPhase = x − floor (x), every bit, in (−1, 2), at its edges and outside
    int wrapBad = 0;
    const double edges[] = { 0.0, -0.0, 1.0, 2.0, -1.0, std::nextafter (1.0, 0.0), std::nextafter (2.0, 0.0), std::nextafter (-1.0, 0.0),
                             std::nextafter (0.0, 1.0), std::nextafter (0.0, -1.0), 1e-300, -1e-300, 3.5, -2.25, 1e9 };
    for (const auto x : edges)
    {
        const auto a = dsp191ga::wrapPhase (x), b = x - std::floor (x);
        if (! dsp191ga::sameBits (&a, &b, sizeof (a)))
            ++wrapBad;
    }
    for (int k = 0; k < 200000; ++k)
    {
        const auto x = rng.next() * 3.0 - 1.0 + (k % 3 == 0 ? 1e-17 * rng.next() : 0.0);
        const auto a = dsp191ga::wrapPhase (x), b = x - std::floor (x);
        if (! dsp191ga::sameBits (&a, &b, sizeof (a)))
            ++wrapBad;
    }
    CHECK (wrapBad == 0);
    // MinPhaseBand: a negative real t: |t| (hypot) = −t and arg t (atan2) = ±π (copysign); complexRoot's settled cases
    int rootBad = 0;
    for (int k = 0; k < 100000; ++k)
    {
        const auto re = -std::exp ((rng.next() - 0.5) * 40.0);
        const std::complex<double> t { re, k % 2 == 0 ? 0.0 : -0.0 };
        const auto a = std::abs (t), b = -t.real(), c = std::arg (t), d = std::copysign (3.14159265358979323846, t.imag());
        if (! dsp191ga::sameBits (&a, &b, sizeof (a)) || ! dsp191ga::sameBits (&c, &d, sizeof (c)))
            ++rootBad;
        // a root's imaginary part relative to its size around 1e-9 (both signs, both parts' orders): the shortcut's answer
        const auto mag = std::exp ((rng.next() - 0.5) * 20.0);
        const auto ratio = std::exp ((rng.next() - 0.5) * 6.0) * 1.2e-9;
        const std::complex<double> r = k % 4 < 2 ? std::complex<double> { mag * (k % 3 == 0 ? -1.0 : 1.0), mag * ratio * (k % 5 == 0 ? -1.0 : 1.0) }
                                                 : std::complex<double> { mag * ratio, mag };
        const auto ai = std::abs (r.imag()), m = std::max (std::abs (r.real()), ai);
        const bool full = ai > 1e-9 * std::abs (r);
        const bool quick = ai > 1.5e-9 * m ? true : ai < 0.99e-9 * m ? false : full;
        if (quick != full)
            ++rootBad;
    }
    CHECK (rootBad == 0);
}

TEST (dsp191ga_prism_band_takes_a_design_bit_for_bit)
{
    int differ = 0, runs = 0;
    dsp191ga::Rng rng { 0x9215eedull };
    for (int t = 0; t < 40; ++t)
    {
        const auto wl = t % 5 == 0 ? 0.0 : 0.02 + 0.3 * rng.next(), wh = t % 7 == 0 ? 0.0 : (wl > 0.0 ? wl : 0.02) * (1.5 + 8.0 * rng.next());
        const int codes[] = { 1, 2, 4, 6, 8 };
        const int ml = codes[t % 5], mh = codes[(t / 5) % 5];
        const bool narrow = t % 2 == 1;
        lynx::minphase::Band a, b, c;
        std::vector<double> ya, yb, yc;
        double x = 0.0;
        for (int i = 0; i < 4000; ++i)
        {
            if (i % 8 == 0)
            {
                const auto g = std::exp ((rng.next() - 0.5) * 4.0);
                a.designM (wl, wh, ml, mh, g, narrow);
                b.takeDesign (a);
                c.designM (wl, wh, ml, mh, g, narrow);
            }
            x = 0.7 * x + (rng.next() - 0.5);
            ya.push_back (a.process (x));
            yb.push_back (b.process (x));
            yc.push_back (c.process (x));
        }
        ++runs;
        if (! dsp191ga::sameBits (yb.data(), yc.data(), yb.size() * sizeof (double)) || ! dsp191ga::sameBits (ya.data(), yc.data(), ya.size() * sizeof (double)))
            ++differ;
    }
    CHECK (runs == 40);
    CHECK (differ == 0);
}

TEST (dsp191ga_voice_shift_rest_fast_paths_bit_for_bit)
{
    using lynx::vocal::PitchDetector;
    using lynx::vocal::Psola;
    int differ = 0, cases = 0;
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
        for (const int variant : { 0, 1, 2 })
        {
            // the shifter: sound (unvoiced marks, a shift), silence until it may idle, then the same span of zeros as
            // process () of zeros and as idleShifted () in odd pieces, then sound again
            Psola a;
            a.prepare (rate, rate / 70.0, (int) (0.03 * rate));
            a.setUnvoicedShift (variant != 0);
            a.setShift (variant == 2 ? 1.12 : 0.89, variant == 2 ? 1.0 : 1.05);
            a.setPitch (0.0, false);
            float in[2], out[2];
            std::int64_t i = 0;
            for (; i < (std::int64_t) (0.4 * rate); ++i)
            {
                in[0] = in[1] = dsp191ga::voice (i, rate);
                a.process (in, out, 2);
            }
            in[0] = in[1] = 0.0f;
            int guard = 0;
            while (! a.idleReadyShifted() && guard++ < 400)
                for (int k = 0; k < 512; ++k, ++i)
                    a.process (in, out, 2);
            CHECK (a.idleReadyShifted());
            auto b = a;
            const auto span = (std::int64_t) ((variant == 1 ? 7.3 : 2.1) * rate);
            for (std::int64_t k = 0; k < span; ++k)
                a.process (in, out, 2);
            static const int pieces[] = { 512, 97, 1, 333, 2048, 64, 441 };
            std::int64_t done = 0;
            for (int p = 0; done < span; ++p)
            {
                const auto n = (int) std::min<std::int64_t> (pieces[p % 7], span - done);
                b.idleShifted (n);
                done += n;
            }
            std::vector<float> oa, ob;
            for (std::int64_t k = 0; k < (std::int64_t) (0.5 * rate); ++k)
            {
                in[0] = in[1] = dsp191ga::voice (i + span + k, rate);
                a.process (in, out, 2);
                oa.push_back (out[0]);
                oa.push_back (out[1]);
                b.process (in, out, 2);
                ob.push_back (out[0]);
                ob.push_back (out[1]);
            }
            ++cases;
            if (! dsp191ga::sameBits (oa.data(), ob.data(), oa.size() * sizeof (float)))
                ++differ;

            // the detector: sound, zeros until it may idle, then push (0) against idle () (its fast-forward past the
            // histories' length), the estimates' count, then sound again: every estimate the same
            PitchDetector d;
            d.prepare (rate, 70.0, 1000.0, (int) std::lround (128.0 * rate / 44100.0));
            std::int64_t j = 0;
            for (; j < (std::int64_t) (0.5 * rate); ++j)
                d.push (dsp191ga::voice (j, rate));
            guard = 0;
            while (! d.idleReady() && guard++ < 400)
                for (int k = 0; k < 512; ++k, ++j)
                    d.push (0.0f);
            CHECK (d.idleReady());
            auto e = d;
            int countA = 0, countB = 0;
            for (std::int64_t k = 0; k < span; ++k)
                countA += d.push (0.0f) ? 1 : 0;
            done = 0;
            for (int p = 0; done < span; ++p)
            {
                const auto n = (int) std::min<std::int64_t> (pieces[p % 7], span - done);
                countB += e.idle (n);
                done += n;
            }
            bool same = countA == countB;
            for (std::int64_t k = 0; k < (std::int64_t) (0.5 * rate) && same; ++k)
            {
                const auto x = dsp191ga::voice (j + span + k, rate);
                const auto ra = d.push (x), rb = e.push (x);
                const auto& ea = d.estimate();
                const auto& eb = e.estimate();
                same = ra == rb && dsp191ga::sameBits (&ea.period, &eb.period, sizeof (double)) && dsp191ga::sameBits (&ea.hz, &eb.hz, sizeof (double))
                       && dsp191ga::sameBits (&ea.clarity, &eb.clarity, sizeof (float)) && dsp191ga::sameBits (&ea.level, &eb.level, sizeof (float))
                       && ea.voiced == eb.voiced;
            }
            ++cases;
            if (! same)
                ++differ;
        }
    CHECK (cases == 18);
    CHECK (differ == 0);
}

TEST (dsp191ga_glow_leveler_rate_refit_revision_28)
{
    const auto slot = lynx::makeEffectSlot (lynx::EffectKind::glowLeveler);
    // 48 kHz: revision 28 is 24 bit for bit (the fit runs at the other rates only)
    const auto a = dsp191ga::render (slot, 24, 48000.0), b = dsp191ga::render (slot, 28, 48000.0);
    CHECK (! a.empty() && a.size() == b.size() && dsp191ga::sameBits (a.data(), b.data(), a.size() * sizeof (float)));
    // 44.1 / 96 kHz: revision 24 as before (another TU's build of the old law is the base's: nativebench's hashes), and
    // revision 28 moves: steady tones at 1 / 5 / 14.5 kHz no further from their 48 kHz levels than before (14.5 kHz:
    // 0.46 / 1.37 dB -> 0.09 / 0.30 dB at 44.1 / 96 kHz), 100 Hz within 0.03 dB of it (the fit's low end: 0.018 at 96 kHz)
    for (const double rate : { 44100.0, 96000.0 })
    {
        for (const double hz : { 1000.0, 5000.0, 14482.0 })
        {
            const auto ref = dsp191ga::steadyDb (slot, 24, 48000.0, hz);
            const auto before = std::abs (dsp191ga::steadyDb (slot, 24, rate, hz) - ref);
            const auto after = std::abs (dsp191ga::steadyDb (slot, 28, rate, hz) - ref);
            std::printf ("  191g-A Glow Leveler at %.0f Hz: %.0f Hz off the 48 kHz level %.3f dB (revision 24) -> %.3f dB (28)\n", rate, hz, before, after);
            CHECK (after <= before + 1e-3);
        }
        const auto low = dsp191ga::steadyDb (slot, 28, rate, 100.0) - dsp191ga::steadyDb (slot, 24, 48000.0, 100.0);
        CHECK (std::abs (low) < 0.03);
        const auto r24 = dsp191ga::render (slot, 24, rate), r28 = dsp191ga::render (slot, 28, rate);
        CHECK (! dsp191ga::sameBits (r24.data(), r28.data(), r24.size() * sizeof (float)));
    }
}
