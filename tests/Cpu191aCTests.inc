// Round 191a-C (0.1.35 engine part 11, B2 native CPU leftovers): exact CPU wins, each proved against the way it was.
//  - Pocket SuperSaw: the delay's 4-s hold after the last voice (Delay mix 0) walks its line when the line is next read
//    instead of block by block. A script with gaps longer than the hold, the delay's length / filter / feedback / mix
//    and the tempo changed in the holds, odd blocks: the deferred and the old walk give the same bits.
//    Through the rack's protocol (beginChunk, idle(), restedLastChunk) the instrument also sleeps through the hold; each
//    skipped chunk's time is given to the engine at the next call: fxsleep on / off give the same bits.
//  - Ember Saturator: the post-curve loop on both channels at once (SSE2 lanes) against channel by channel, random
//    settings, odd blocks.
//  - Quell Denoiser: reductionDb's per-block part worked out once (BandLaw) against the old formula.
//  - Anvil Bus: softCurve / fastSin on four values per vector (nearbyint as glibc's arithmetic) against the scalar
//    functions, every bit, over a wide spread of values (ties, ±0, tiny, huge, NaN / inf).
//  - spectral::Fft (Timeprism, Harmonia, Live's Spectral Time / Resonator, Newtone, AudioFeatures): the stages from len 4
//    on two butterflies per SSE vector, against the scalar loop as it was, forward and inverse, every size.

#include "core/AnvilBus.h"
#include "core/EmberClassic.h"
#include "core/FxSleep.h"
#include "core/Instruments.h"
#include "core/PocketSuperSaw.h"
#include "core/VoiceTools.h"
#include "core/SpectralCore.h"

namespace cpu191ac
{
inline bool sameBits (const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && ! a.empty() && std::memcmp (a.data(), b.data(), a.size() * sizeof (float)) == 0;
}

inline double energyOf (const std::vector<float>& a)
{
    double e = 0.0;
    for (const auto x : a)
        e += (double) x * x;
    return e;
}

// the script: a chord, a gap of 5 s (the hold runs out: the walk waits), a note, a gap of 2.5 s with the tempo, the
// delay's filter and feedback changed inside it, a note, a gap of 1.5 s, the Delay mix raised in the silence (the line is
// read: its echoes must be the ones the old walk left), a gap, a note with the mix up
inline std::vector<float> superSawScript (double rate, bool deferred, int variant)
{
    lynx::pocketsaw::setDeferredHold (deferred);
    lynx::pocketsaw::Engine e;
    e.prepare (rate);
    e.seed (7);
    namespace f = lynx::pocketsaw::flm;
    if (variant == 1)
        e.setParam (f::delayFilter, 0.8f); // (the high-pass side of the line's filter)
    if (variant == 2)
        e.setParam (f::delayFeedback, 0.9f);
    static const int sizes[] = { 333, 512, 97, 256, 480, 128, 441, 64, 389, 1 };
    std::vector<float> out;
    const auto total = (std::int64_t) (16.0 * rate);
    std::vector<float> l (512), r (512);
    std::int64_t pos = 0;
    int k = 0;
    double tempo = 120.0;
    auto at = [rate] (double s) { return (std::int64_t) (s * rate); };
    struct Ev
    {
        double t;
        int what;
    };
    const Ev evs[] = { { 0.0, 1 }, { 0.6, 2 }, { 5.6, 3 }, { 5.9, 4 }, { 6.6, 5 }, { 7.0, 6 }, { 8.4, 7 }, { 8.7, 8 },
                       { 9.5, 9 }, { 10.6, 10 }, { 11.0, 11 }, { 13.5, 12 }, { 13.8, 13 } };
    std::size_t next = 0;
    while (pos < total)
    {
        while (next < std::size (evs) && at (evs[next].t) <= pos)
        {
            switch (evs[next].what)
            {
                case 1: e.note (60, 0.9f); e.note (64, 0.8f); e.note (67, 0.7f); break;
                case 2: e.note (60, 0.0f); e.note (64, 0.0f); e.note (67, 0.0f); break;
                case 3: e.note (72, 1.0f); break;
                case 4: e.note (72, 0.0f); break;
                case 5: tempo = 97.0; break;
                case 6: e.setParam (f::delayFilter, variant == 1 ? 0.3f : 0.7f); e.setParam (f::delayFeedback, 0.6f); break;
                case 7: e.note (55, 0.7f); break;
                case 8: e.note (55, 0.0f); break;
                case 9: e.setParam (f::delayTime, 0.3f); break;
                case 10: e.setParam (f::delayMix, 0.8f); break; // (inside the hold after note 55: the line is read again)
                case 11: tempo = 140.0; e.setParam (f::delayMix, 0.0f); break;
                case 12: e.setParam (f::delayMix, 0.6f); break; // (after the hold ran out: the line as the walk left it)
                case 13: e.note (62, 0.8f); break;
                default: break;
            }
            ++next;
        }
        auto n = sizes[k++ % (int) std::size (sizes)];
        if (next < std::size (evs))
            n = (int) std::min<std::int64_t> (n, std::max<std::int64_t> (1, at (evs[next].t) - pos));
        n = (int) std::min<std::int64_t> (n, total - pos);
        std::fill (l.begin(), l.begin() + n, 0.0f);
        std::fill (r.begin(), r.begin() + n, 0.0f);
        if (! e.idle() || e.activeVoices() > 0)
            e.render (l.data(), r.data(), n, tempo, -1.0);
        for (int i = 0; i < n; ++i)
        {
            out.push_back (l[(std::size_t) i]);
            out.push_back (r[(std::size_t) i]);
        }
        pos += n;
    }
    lynx::pocketsaw::setDeferredHold (true);
    return out;
}

// the instrument as the rack drives it (RackRenderer::renderChannelT): beginChunk, then a chunk without events whose
// instrument says idle() is skipped (restedLastChunk), else the events and render(). fxsleep on: the instrument sleeps
// through the delay's holds; off: it renders every chunk of a hold, as before. Automation-like setParameter calls in the
// silences (the Delay mix raised after a hold ran out, and inside a hold).
inline std::vector<float> superSawRack (double rate, bool sleepOn, std::uint64_t& skipped, bool transportPlays = false)
{
    lynx::fxsleep::setEnabled (sleepOn);
    auto inst = lynx::makePocketSuperSawInstrument();
    inst->prepare (rate);
    static const int sizes[] = { 512, 333, 97, 256, 480, 128, 441, 64, 389 };
    std::vector<float> out, l (512), r (512);
    const auto total = (std::int64_t) (15.0 * rate);
    auto at = [rate] (double s) { return (std::int64_t) (s * rate); };
    struct Ev
    {
        double t;
        int what;
    };
    // LYNX parameter = FLM's - 1: delayTime 53, delayFeedback 54, delayMix 55, delayFilter 56
    const Ev evs[] = { { 0.1, 1 }, { 0.7, 2 }, { 5.8, 3 }, { 6.0, 4 }, { 6.5, 5 }, { 7.9, 6 }, { 8.1, 7 }, { 9.0, 8 },
                       { 9.4, 9 }, { 13.2, 10 }, { 13.4, 11 } };
    std::size_t next = 0;
    std::int64_t pos = 0;
    int k = 0;
    skipped = 0;
    while (pos < total)
    {
        auto n = sizes[k++ % (int) std::size (sizes)];
        n = (int) std::min<std::int64_t> (n, total - pos);
        if (transportPlays) // (the rack's setSongPosition before beginChunk: the ticks move while the transport plays)
            inst->setSongPosition ((double) pos * 96.0 * 2.0 / rate);
        inst->beginChunk (n);
        const bool events = next < std::size (evs) && at (evs[next].t) < pos + n;
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        if (! events && inst->idle())
        {
            inst->restedLastChunk = true;
            ++skipped;
        }
        else
        {
            inst->restedLastChunk = false;
            while (next < std::size (evs) && at (evs[next].t) < pos + n)
            {
                switch (evs[next].what)
                {
                    case 1: inst->noteOn (60, 0.9f); inst->noteOn (67, 0.7f); break;
                    case 2: inst->noteOff (60); inst->noteOff (67); break;
                    case 3: inst->setParameter (55, 0.7f); break; // (the mix up after the hold ran out: the line is heard)
                    case 4: inst->noteOn (72, 1.0f); break;
                    case 5: inst->noteOff (72); break;
                    case 6: inst->setParameter (55, 0.0f); inst->setParameter (56, 0.8f); break;
                    case 7: inst->noteOn (55, 0.8f); break;
                    case 8: inst->noteOff (55); break;
                    case 9: inst->setParameter (54, 0.7f); inst->setParameter (53, 0.4f); break; // (inside the next hold)
                    case 10: inst->setParameter (55, 0.5f); break;
                    case 11: inst->noteOn (64, 0.8f); break;
                    default: break;
                }
                ++next;
            }
            inst->render (l.data(), r.data(), n, 0.8f, 0.7f);
        }
        for (int i = 0; i < n; ++i)
        {
            out.push_back (l[(std::size_t) i]);
            out.push_back (r[(std::size_t) i]);
        }
        pos += n;
    }
    lynx::fxsleep::setEnabled (true);
    return out;
}

inline std::vector<float> emberRun (const lynx::EffectSlot& slot, double rate, bool paired)
{
    lynx::emberclassic::setPairedPost (paired);
    std::vector<float> out;
    auto fx = lynx::makeEffect (slot);
    if (fx != nullptr)
    {
        fx->setEngineRev (slot.engineRev);
        fx->prepare (rate);
        fx->reset();
        fx->setPlaying (true);
        static const int sizes[] = { 333, 512, 97, 256, 480, 128, 441, 64, 389, 2048, 1 };
        const auto total = (std::int64_t) (1.5 * rate);
        std::vector<float> l (2048), r (2048);
        std::int64_t pos = 0;
        int k = 0;
        while (pos < total)
        {
            const auto n = (int) std::min<std::int64_t> (sizes[k++ % (int) std::size (sizes)], total - pos);
            dsp190zka::programme (rate, pos, l.data(), r.data(), n);
            fx->process (l.data(), r.data(), n, slot.params, 120.0);
            for (int i = 0; i < n; ++i)
            {
                out.push_back (l[(std::size_t) i]);
                out.push_back (r[(std::size_t) i]);
            }
            pos += n;
        }
    }
    lynx::emberclassic::setPairedPost (true);
    return out;
}

// reductionDb as it was before round 191a-C (VoiceTools.cpp)
inline double oldReductionDb (const lynx::voicetools::quell::Tuning& t, int b, double levelDb, double amount)
{
    using namespace lynx::voicetools::quell;
    b = std::clamp (b, 0, bands - 1);
    amount = std::clamp (amount, 0.0, 1.0);
    const auto thr = t.thr0[b] + (t.thr1[b] - t.thr0[b]) * amount;
    const auto range = t.range0[b] + (t.range1[b] - t.range0[b]) * amount;
    const auto cut = t.floorCut0[b] + (t.floorCut1[b] - t.floorCut0[b]) * amount;
    const auto under = thr - levelDb, half = 0.5 * t.knee;
    double r;
    if (under <= -half)
        r = 0.0;
    else if (under >= half || t.knee <= 0.0)
        r = t.slope * under;
    else
        r = t.slope * (under + half) * (under + half) / (2.0 * t.knee);
    return std::min (range, std::max (0.0, r)) + cut;
}

// spectral::Fft::run as it was before round 191a-C
inline void oldFft (std::vector<lynx::spectral::cpx>& a, bool inverse)
{
    using lynx::spectral::cpx;
    const int n = (int) a.size();
    std::vector<cpx> twiddle ((std::size_t) n / 2);
    for (int i = 0; i < n / 2; ++i)
        twiddle[(std::size_t) i] = std::polar (1.0f, (float) (-2.0 * lynx::spectral::pi * i / n));
    int bits = 0;
    while ((1 << bits) < n)
        ++bits;
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b)
            r |= ((i >> b) & 1) << (bits - 1 - b);
        if (i < r)
            std::swap (a[(std::size_t) i], a[(std::size_t) r]);
    }
    const float sign = inverse ? -1.0f : 1.0f;
    for (int len = 2; len <= n; len <<= 1)
    {
        const int half = len >> 1, step = n / len;
        for (int i = 0; i < n; i += len)
            for (int j = 0; j < half; ++j)
            {
                const auto& t = twiddle[(std::size_t) (j * step)];
                const float wr = t.real(), wi = sign * t.imag();
                const auto u = a[(std::size_t) (i + j)], x = a[(std::size_t) (i + j + half)];
                const cpx v (x.real() * wr - x.imag() * wi, x.real() * wi + x.imag() * wr);
                a[(std::size_t) (i + j)] = u + v;
                a[(std::size_t) (i + j + half)] = u - v;
            }
    }
}
} // namespace cpu191ac

TEST (cpu191ac_fft_vector_stages_bit_for_bit)
{
    std::mt19937 rng (4096);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    int differ = 0, runs = 0;
    for (int n = 1; n <= 8192; n <<= 1)
        for (int k = 0; k < 6; ++k)
            for (const bool inverse : { false, true })
            {
                std::vector<lynx::spectral::cpx> a ((std::size_t) n);
                for (auto& z : a) // (zeros of both signs and tiny values among the samples: the signs of zeros must hold too)
                {
                    const auto pick = rng() % 8u;
                    const float re = pick == 0 ? 0.0f : pick == 1 ? -0.0f : pick == 2 ? 1.0e-30f * u (rng) : u (rng);
                    const float im = pick == 3 ? -0.0f : pick == 4 ? 0.0f : u (rng) * (k == 5 ? 1.0e6f : 1.0f);
                    z = lynx::spectral::cpx (re, im);
                }
                auto b = a;
                lynx::spectral::Fft fft;
                fft.prepare (n);
                fft.run (a.data(), inverse);
                cpu191ac::oldFft (b, inverse);
                ++runs;
                differ += std::memcmp (a.data(), b.data(), a.size() * sizeof (a[0])) != 0 ? 1 : 0;
            }
    CHECK (runs == 14 * 6 * 2);
    CHECK (differ == 0);
    if (differ != 0)
        std::printf ("  191a-C Fft: %d of %d runs differ\n", differ, runs);
}

TEST (cpu191ac_pocket_supersaw_deferred_hold_bit_for_bit)
{
    for (const double rate : { 48000.0, 44100.0 })
        for (int variant = 0; variant < 3; ++variant)
        {
            const auto deferred = cpu191ac::superSawScript (rate, true, variant);
            const auto old = cpu191ac::superSawScript (rate, false, variant);
            const bool same = cpu191ac::sameBits (deferred, old);
            CHECK (same);
            CHECK (cpu191ac::energyOf (deferred) > 0.0);
            // the last note sounds with the mix up, over the echoes the line kept through the holds
            double late = 0.0;
            for (auto i = (std::size_t) (2.0 * 13.8 * rate); i < (std::size_t) (2.0 * 16.0 * rate) && i < deferred.size(); ++i)
                late += (double) deferred[i] * deferred[i];
            CHECK (late > 0.0);
            if (! same)
                std::printf ("  191a-C Pocket SuperSaw hold at %.0f Hz, variant %d: DIFF\n", rate, variant);
        }
}

TEST (cpu191ac_pocket_supersaw_sleeps_through_the_hold_bit_for_bit)
{
    const bool wasOn = lynx::fxsleep::enabled();
    for (const double rate : { 48000.0, 44100.0 })
    {
        std::uint64_t skippedOn = 0, skippedOff = 0, skippedPlaying = 0, skippedPlayingOff = 0;
        const auto on = cpu191ac::superSawRack (rate, true, skippedOn);
        const auto off = cpu191ac::superSawRack (rate, false, skippedOff);
        const bool same = cpu191ac::sameBits (on, off);
        CHECK (same);
        CHECK (cpu191ac::energyOf (on) > 0.0);
        CHECK (skippedOn > skippedOff + 100); // (it slept through the holds)
        // while the transport plays it renders every chunk of a hold as before (no block pays for another's walk)
        const auto playing = cpu191ac::superSawRack (rate, true, skippedPlaying, true);
        const auto playingOff = cpu191ac::superSawRack (rate, false, skippedPlayingOff, true);
        CHECK (cpu191ac::sameBits (playing, playingOff));
        CHECK (skippedPlaying == skippedPlayingOff);
        if (! same || skippedOn <= skippedOff + 100)
            std::printf ("  191a-C Pocket SuperSaw rack at %.0f Hz: %s, skipped %llu / %llu chunks\n", rate, same ? "same" : "DIFF",
                         (unsigned long long) skippedOn, (unsigned long long) skippedOff);
    }
    lynx::fxsleep::setEnabled (wasOn);
}

TEST (cpu191ac_ember_paired_post_bit_for_bit)
{
    std::mt19937 rng (191);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    for (const double rate : { 48000.0, 44100.0 })
        for (int c = 0; c < 8; ++c)
        {
            auto slot = lynx::makeEffectSlot (lynx::EffectKind::ember);
            if (c > 0) // (case 0: the defaults; then random settings)
                for (auto& v : slot.params)
                    v = u (rng);
            const auto paired = cpu191ac::emberRun (slot, rate, true);
            const auto old = cpu191ac::emberRun (slot, rate, false);
            const bool same = cpu191ac::sameBits (paired, old);
            CHECK (same);
            CHECK (cpu191ac::energyOf (paired) > 0.0);
            if (! same)
                std::printf ("  191a-C Ember paired post at %.0f Hz, case %d: DIFF\n", rate, c);
        }
}

TEST (cpu191ac_quell_band_law_bit_for_bit)
{
    const auto& t = lynx::voicetools::quell::defaultTuning();
    int differ = 0;
    for (int b = -1; b <= lynx::voicetools::quell::bands; ++b)
        for (const double amount : { -0.5, 0.0, 0.13, 0.5, 0.77, 1.0, 1.4 })
            for (double level = -320.0; level <= 20.0; level += 0.173)
            {
                const auto a = lynx::voicetools::quell::reductionDb (t, b, level, amount);
                const auto o = cpu191ac::oldReductionDb (t, b, level, amount);
                differ += std::memcmp (&a, &o, sizeof a) != 0 ? 1 : 0;
            }
    CHECK (differ == 0);
}

TEST (cpu191ac_anvil_curve_vector_bit_for_bit)
{
#if LYNX_ANVIL_CURVE4 // (round 191f: x86 only; ARM64 runs the scalar curve)
    std::mt19937 rng (1097);
    std::vector<float> xs { 0.0f, -0.0f, 1.0e-40f, -1.0e-40f, 1.0e-30f, 0.5f, -0.5f, 1.5f, -1.5f, 2.5f, 3.14159265f, -3.14159265f,
                            6.28318530718f, 1.0e7f, -1.0e7f, 8388607.5f, 8388608.0f, -8388609.0f, 3.0e9f, -3.0e9f,
                            std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
                            std::numeric_limits<float>::quiet_NaN() };
    for (int k = -64; k <= 64; ++k) // (the fold's reduction ties: x / 2π at k + ½, and its neighbours)
        for (const float e : { -1.0e-6f, 0.0f, 1.0e-6f })
            xs.push_back ((float) ((k + 0.5) * 6.283185307179586) + e);
    std::uniform_real_distribution<float> u (-40.0f, 40.0f);
    std::uniform_real_distribution<float> big (-1.0e6f, 1.0e6f);
    for (int i = 0; i < 200000; ++i)
        xs.push_back (i % 3 == 0 ? big (rng) : u (rng));
    while (xs.size() % 4 != 0)
        xs.push_back (0.25f);
    int differ = 0;
    for (std::size_t i = 0; i < xs.size(); i += 4)
    {
        alignas (16) float s4[4], c4[4];
        _mm_store_ps (s4, lynx::anvil::fastSin4 (_mm_loadu_ps (xs.data() + i)));
        _mm_store_ps (c4, lynx::anvil::softCurve4 (_mm_loadu_ps (xs.data() + i)));
        for (int j = 0; j < 4; ++j)
        {
            const float a = lynx::anvil::fastSin (xs[i + (std::size_t) j]), b = lynx::anvil::softCurve (xs[i + (std::size_t) j]);
            const bool nanA = a != a && s4[j] != s4[j], nanB = b != b && c4[j] != c4[j]; // (NaN payloads aside)
            differ += (std::memcmp (&a, &s4[j], 4) != 0 && ! nanA) || (std::memcmp (&b, &c4[j], 4) != 0 && ! nanB) ? 1 : 0;
        }
    }
    CHECK (differ == 0);
    if (differ != 0)
        std::printf ("  191a-C Anvil curve: %d values differ\n", differ);
#endif
}
