// Round 190zf (health2, 0.1.35 audit rows A-Synth:4.5:fa0e49 and B-HushDeEsser:4.0:d43329).
//  - LYNX Synth, ChannelDef::engineRev 20: a 4-point band-limited step (saw / square) and ramp (triangle corners). The
//    default patch's energy off the harmonics at C6 / 48 kHz was -70.9 dBc (2-point polyBLEP); the own-engine line is
//    -80 dBc. A channel saved before (revision 19 or less) keeps the 2-point law bit for bit.
//  - Hush De-esser, EffectSlot::engineRev 20: the split and the detector keep their 48 kHz response at every rate (the
//    bilinear low-pass of x - LP(x) moved the reduced band by up to 1.4 dB between 44.1 / 48 / 96 kHz). At 48 kHz the
//    new law is the old one bit for bit; a slot saved before keeps the old law at every rate.

#include "core/AudioEditTools.h"

namespace health190zf
{
using namespace lynx;

inline std::uint64_t fnv (const std::vector<float>& x)
{
    std::uint64_t h = 1469598103934665603ull;
    for (const auto v : x)
    {
        std::uint32_t bits;
        std::memcpy (&bits, &v, 4);
        h = (h ^ bits) * 1099511628211ull;
    }
    return h;
}

// one held note of the built-in synth (left channel), `seconds` long, rendered in blocks of `block`
inline std::vector<float> synthNote (const SynthSettings& s, int rev, int key, double rate, double seconds, int block = 512)
{
    auto in = makeInstrument (InstrumentKind::synth);
    ChannelDef ch;
    ch.instrument = InstrumentKind::synth;
    ch.synth = s;
    ch.engineRev = rev;
    in->configure (ch, 120.0);
    in->prepare (rate);
    const auto total = (int) (seconds * rate);
    std::vector<float> out ((std::size_t) total), l ((std::size_t) block), r ((std::size_t) block);
    in->noteOn (key, 0.8f);
    for (int pos = 0; pos < total; pos += block)
    {
        const auto n = std::min (block, total - pos);
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        in->render (l.data(), r.data(), n, 1.0f, 1.0f);
        std::copy (l.begin(), l.begin() + n, out.begin() + pos);
    }
    return out;
}

// energy away from the harmonics of f0 (outside ±max(f0/8, 3 bins) of every k·f0, 20 Hz … Nyquist) re the total, dB
// (the audit's dspmetrics.off_harmonic_dbc), over a Hann-windowed power-of-two piece starting at `from`
inline double offHarmonicDb (const std::vector<float>& x, double rate, double f0, std::size_t from)
{
    std::size_t n = 1;
    while (n * 2 <= x.size() - from)
        n *= 2;
    std::vector<double> re (n), im (n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        re[i] = x[from + i] * (0.5 - 0.5 * std::cos (6.283185307179586 * (double) i / (double) (n - 1)));
    audioedit::fftInPlace (re, im, false);
    const auto df = rate / (double) n, tol = std::max (f0 / 8.0, 3.0 * df);
    double total = 0.0, off = 0.0;
    for (std::size_t k = 1; k <= n / 2; ++k)
    {
        const auto f = (double) k * df;
        if (f <= 20.0 || f >= rate / 2.0)
            continue;
        const auto p = re[k] * re[k] + im[k] * im[k];
        total += p;
        const auto h = std::round (f / f0);
        if (! (h >= 1.0 && std::abs (f - h * f0) <= tol))
            off += p;
    }
    return 10.0 * std::log10 (std::max (off, 1e-30) / std::max (total, 1e-30));
}

inline double midiHz (int key) { return 440.0 * std::pow (2.0, (key - 69) / 12.0); }

inline double offAt (const SynthSettings& s, int rev, int key, double rate)
{
    const auto x = synthNote (s, rev, key, rate, 1.0);
    return offHarmonicDb (x, rate, midiHz (key), (std::size_t) (0.3 * rate));
}

inline SynthSettings shape (Waveform w)
{
    SynthSettings s;
    s.osc[0].wave = w;
    return s;
}

inline double rmsDb (const std::vector<float>& x, std::size_t from)
{
    double e = 0.0;
    for (auto i = from; i < x.size(); ++i)
        e += (double) x[i] * x[i];
    return 10.0 * std::log10 (std::max (e / (double) (x.size() - from), 1e-30));
}

// a steady tone (amplitude 0.25, both sides) through a Hush slot: its coherent level at the tone over the last 0.5 s, dB
// re the input
inline double hushTone (int rev, double rate, double hz, int block = 512)
{
    auto slot = makeEffectSlot (EffectKind::hushDeEsser);
    slot.engineRev = rev;
    auto fx = makeEffect (slot);
    fx->prepare (rate);
    const auto total = (int) (1.5 * rate), from = (int) (1.0 * rate);
    std::vector<float> l ((std::size_t) block), r ((std::size_t) block);
    double cr = 0.0, ci = 0.0;
    int count = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        const auto n = std::min (block, total - pos);
        for (int i = 0; i < n; ++i)
            l[(std::size_t) i] = r[(std::size_t) i] = (float) (0.25 * std::sin (6.283185307179586 * hz * (pos + i) / rate));
        fx->process (l.data(), r.data(), n, slot.params, 120.0);
        for (int i = 0; i < n; ++i)
            if (pos + i >= from)
            {
                const auto ph = 6.283185307179586 * hz * (pos + i) / rate;
                cr += l[(std::size_t) i] * std::cos (ph);
                ci += l[(std::size_t) i] * std::sin (ph);
                ++count;
            }
    }
    return 20.0 * std::log10 (2.0 * std::sqrt (cr * cr + ci * ci) / count / 0.25);
}

inline std::vector<float> hushRender (int rev, double rate, int block)
{
    auto slot = makeEffectSlot (EffectKind::hushDeEsser);
    slot.engineRev = rev;
    auto fx = makeEffect (slot);
    fx->prepare (rate);
    std::uint32_t seed = 12345;
    const auto total = (int) rate;
    std::vector<float> outL, outR, l ((std::size_t) block), r ((std::size_t) block);
    for (int pos = 0; pos < total; pos += block)
    {
        const auto n = std::min (block, total - pos);
        for (int i = 0; i < n; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const auto noise = ((float) (seed >> 8) / 16777216.0f - 0.5f) * 0.6f;
            const auto t = (pos + i) / rate;
            l[(std::size_t) i] = noise * (float) (0.5 + 0.5 * std::sin (6.283185307179586 * 3.0 * t)) + 0.2f * (float) std::sin (6.283185307179586 * 220.0 * t);
            r[(std::size_t) i] = 0.7f * l[(std::size_t) i] + 0.1f * noise;
        }
        fx->process (l.data(), r.data(), n, slot.params, 120.0);
        outL.insert (outL.end(), l.begin(), l.begin() + n);
        outR.insert (outR.end(), r.begin(), r.begin() + n);
    }
    outL.insert (outL.end(), outR.begin(), outR.end());
    return outL;
}
} // namespace health190zf

TEST (health190zf_synth_four_point_band_limiting_from_revision_20)
{
    using namespace health190zf;
    const SynthSettings def; // (one saw through the 2.5 kHz low-pass)
    // the default patch, C5 / C6 / C7 at 48 kHz: the own-engine line −80 dBc at C6 (revision 19: −70.9 dBc)
    const auto old84 = offAt (def, 19, 84, 48000.0), new84 = offAt (def, 20, 84, 48000.0);
    const auto new72 = offAt (def, 20, 72, 48000.0), new96 = offAt (def, 20, 96, 48000.0);
    std::printf ("  default saw, dBc off the harmonics at 48 kHz: C6 revision 19 %.1f -> 20 %.1f; C5 %.1f, C7 %.1f\n", old84, new84, new72, new96);
    CHECK (old84 > -73.0 && old84 < -69.0); // (the 2-point law kept)
    CHECK (new84 <= -80.0);
    CHECK (new72 <= -85.0 && new96 <= -90.0);
    CHECK (offAt (def, 20, 84, 44100.0) <= -79.0);
    CHECK (offAt (def, 20, 84, 96000.0) <= -95.0);
    // the square and the triangle (its corners: the 2-point law had no correction, −62 dBc)
    const auto sq = offAt (shape (Waveform::square), 20, 84, 48000.0);
    const auto triOld = offAt (shape (Waveform::triangle), 19, 84, 48000.0), triNew = offAt (shape (Waveform::triangle), 20, 84, 48000.0);
    std::printf ("  C6 at 48 kHz: square %.1f dBc, triangle revision 19 %.1f -> 20 %.1f dBc\n", sq, triOld, triNew);
    CHECK (sq <= -82.0);
    CHECK (triOld > -66.0);
    CHECK (triNew <= -95.0);
    // the tone stays: the kernel's droop is the 2-point law's to 0.1 dB (C4, the whole spectrum)
    auto open = def;
    open.cutoff = 20000.0f;
    const auto a = synthNote (open, 19, 60, 48000.0, 0.5), b = synthNote (open, 20, 60, 48000.0, 0.5);
    std::printf ("  C4 open filter: level revision 19 %.3f dB, 20 %.3f dB\n", rmsDb (a, 4800), rmsDb (b, 4800));
    CHECK (std::abs (rmsDb (a, 4800) - rmsDb (b, 4800)) < 0.05);
}

TEST (health190zf_synth_old_revisions_keep_the_two_point_law)
{
    using namespace health190zf;
    for (const auto w : { Waveform::saw, Waveform::square, Waveform::triangle })
    {
        const auto s = shape (w);
        const auto r0 = synthNote (s, 0, 84, 44100.0, 0.25), r18 = synthNote (s, 18, 84, 44100.0, 0.25), r19 = synthNote (s, 19, 84, 44100.0, 0.25);
        const auto r20 = synthNote (s, 20, 84, 44100.0, 0.25);
        CHECK (r0 == r18 && r18 == r19);
        CHECK (r19 != r20);
    }
#if defined(__x86_64__) && defined(__linux__)
    // the 2-point law's samples as the parent of round 190zf rendered them (glibc's libm; other C libraries may round
    // the coefficients' tan / pow differently)
    const auto h = fnv (synthNote (SynthSettings {}, 19, 84, 44100.0, 0.25)), hp = fnv (synthNote (synthPresets()[3].second, 19, 64, 48000.0, 0.25));
    std::printf ("  revision 19 hashes %016llx %016llx\n", (unsigned long long) h, (unsigned long long) hp);
    CHECK (h == 0x878a0cd8260a8d5dull);
    CHECK (hp == 0xffa27483906ff359ull);
#endif
}

// the voice loop and the four lanes give the same samples with the new law too (as round 190gp's test with random
// settings, every revision)
TEST (health190zf_synth_lanes_bit_identical_at_revision_20)
{
    using namespace synthlanes190gp;
    for (const int rev : { 19, 20 })
        for (std::uint32_t seed = 1; seed <= 12; ++seed)
        {
            std::uint64_t hashes[2] {};
            for (int lanes = 0; lanes < 2; ++lanes)
            {
                lynx::setSynthVoiceLanes (lanes == 1);
                Rng g { seed * 7919u };
                auto in = lynx::makeInstrument (lynx::InstrumentKind::synth);
                in->prepare (48000.0);
                lynx::ChannelDef ch;
                ch.instrument = lynx::InstrumentKind::synth;
                ch.synth = randomSettings (g);
                ch.engineRev = rev;
                in->configure (ch, 128.0);
                std::uint64_t h = 1469598103934665603ull;
                std::vector<float> l (512), r (512);
                for (int block = 0; block < 120; ++block)
                {
                    const auto n = 1 + g.below (512);
                    if (g.chance (0.3f))
                        in->noteOn (40 + g.below (60), 0.2f + 0.8f * g.unit()); // (high keys: the corrections overlap)
                    if (g.chance (0.1f))
                        in->noteOff (40 + g.below (60));
                    std::fill (l.begin(), l.end(), 0.0f);
                    std::fill (r.begin(), r.end(), 0.0f);
                    in->render (l.data(), r.data(), n, 0.8f, 0.6f);
                    for (int i = 0; i < n; ++i)
                        for (const auto x : { l[(std::size_t) i], r[(std::size_t) i] })
                        {
                            std::uint32_t bits;
                            std::memcpy (&bits, &x, 4);
                            h = (h ^ bits) * 1099511628211ull;
                        }
                }
                hashes[lanes] = h;
            }
            CHECK (hashes[0] == hashes[1]);
        }
    lynx::setSynthVoiceLanes (true);
}

TEST (health190zf_hush_keeps_its_48k_response_at_every_rate_from_revision_20)
{
    using namespace health190zf;
    const double freqs[] = { 1000.0, 3000.0, 6000.0, 8000.0, 10240.0, 12000.0, 14482.0, 16000.0 };
    double worstOld = 0.0, worstNew = 0.0;
    for (const auto f : freqs)
    {
        const auto ref = hushTone (19, 48000.0, f);
        CHECK (hushTone (20, 48000.0, f) == ref); // (48 kHz: the old law bit for bit)
        for (const auto rate : { 44100.0, 96000.0 })
        {
            const auto o = hushTone (19, rate, f), w = hushTone (20, rate, f);
            worstOld = std::max (worstOld, std::abs (o - ref));
            worstNew = std::max (worstNew, std::abs (w - ref));
            std::printf ("  %5.0f Hz at %.0f: revision 19 %+.3f dB, 20 %+.3f dB vs 48 kHz (%.2f dB)\n", f, rate, o - ref, w - ref, ref);
        }
    }
    std::printf ("  worst deviation from 48 kHz, 1 - 16 kHz: revision 19 %.3f dB, 20 %.3f dB\n", worstOld, worstNew);
    CHECK (worstOld > 1.0); // (the old law moved by up to 1.4 dB)
    CHECK (worstNew < 0.2);
    // 88.2 / 192 kHz (the 44.1 kHz fit on every 2nd sample, the 48 kHz filter on every 4th)
    for (const auto f : { 6000.0, 10240.0, 14482.0 })
    {
        const auto ref = hushTone (20, 48000.0, f);
        CHECK (std::abs (hushTone (20, 88200.0, f) - ref) < 0.2);
        CHECK (std::abs (hushTone (20, 192000.0, f) - ref) < 0.2);
    }
}

TEST (health190zf_hush_old_revisions_unchanged_and_block_independent)
{
    using namespace health190zf;
    for (const auto rate : { 44100.0, 96000.0 })
    {
        const auto o18 = hushRender (18, rate, 512), o19 = hushRender (19, rate, 512);
        CHECK (o18 == o19);
        const auto n = hushRender (20, rate, 512);
        CHECK (n != o19);
        for (const auto block : { 37, 128, 1024 }) // (the grid position runs on across blocks)
        {
            CHECK (hushRender (20, rate, block) == n);
            CHECK (hushRender (19, rate, block) == o19); // (as the old law)
        }
    }
    CHECK (hushRender (20, 48000.0, 512) == hushRender (19, 48000.0, 512));
#if defined(__x86_64__) && defined(__linux__)
    const auto h = fnv (hushRender (19, 44100.0, 512));
    std::printf ("  revision 19 hash %016llx\n", (unsigned long long) h);
    CHECK (h == 0xd4f1263084a5f354ull);
#endif
}
