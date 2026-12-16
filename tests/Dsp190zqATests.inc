// Round 190zq, sub-round A (0.1.35 engine part 9): exact sleep in silence for Lattice Mod (its drive's noise), Echoform's
// echo path and Voice Shift (core/FxSleep.h). Each effect runs a script with odd block sizes twice on fresh instances, the
// sleep off and on, under FTZ / DAZ (as the renderer runs effects): silence from the start (settings P), a change of
// settings and tempo in the silence (P2), the programme, a tail of zeros (long enough, with a short loop, for the state to
// come back to exact zeros and sleep again), the programme, a transport reset, silence (P), the programme. The outputs must
// be the same in every bit; the default settings must have slept (skipped blocks).

#include "core/EchoSuite.h"
#include "core/FxSleep.h"
#include "core/VoiceShift.h"
#if defined(__SSE2__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace dsp190zqa
{
inline void programme (double rate, std::int64_t pos, float* l, float* r, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const auto t = (double) (pos + i) / rate;
        const auto beat = std::fmod (t, 0.5);
        const auto kick = std::exp (-beat * 18.0) * std::sin (2.0 * 3.141592653589793 * (50.0 + 80.0 * std::exp (-beat * 40.0)) * beat);
        auto seed = (std::uint32_t) (pos + i) * 2654435761u;
        seed ^= seed >> 15;
        const auto hiss = ((double) (seed & 0xffff) / 65535.0 - 0.5) * std::exp (-std::fmod (t, 0.25) * 60.0);
        // a sung-like tone (Voice Shift's detector finds it voiced) with a vibrato
        const auto voice = std::sin (2.0 * 3.141592653589793 * (196.0 * t + 0.8 * std::sin (2.0 * 3.141592653589793 * 5.0 * t)));
        l[i] = (float) (0.3 * kick + 0.08 * hiss + 0.2 * voice);
        r[i] = (float) (0.3 * kick + 0.06 * hiss + 0.15 * voice + 0.05 * std::sin (2.0 * 3.141592653589793 * 277.0 * t));
    }
}

struct Run
{
    std::vector<float> l, r;
    std::uint64_t skipped = 0;
};

// 0 - 2.5 s zeros (P), 2.5 - 3.6 s zeros (P2, tempo 97 from 2.6 s), 3.6 - 4.2 s the programme (P2), 4.2 - (4.2 + tail) s
// zeros, then 0.3 s of the programme; a transport reset; 2 s of zeros (P), 0.3 s of the programme
inline Run run (const lynx::EffectSlot& slot, const lynx::EffectParams& p2, double rate, bool sleepOn, double tail, bool mono = false)
{
    lynx::fxsleep::setEnabled (sleepOn);
    Run o;
    auto fx = lynx::makeEffect (slot);
    if (fx == nullptr)
        return o;
    fx->setEngineRev (slot.engineRev);
    fx->prepare (rate);
    fx->reset();
    fx->setPlaying (true);
    const double back = 4.2 + tail, resetAt = back + 0.3, again = resetAt + 2.0, end = again + 0.3;
    static const int sizes[] = { 333, 512, 97, 256, 480, 128, 441, 64, 389 };
    const auto total = (std::int64_t) (end * rate);
    std::vector<float> l (512), r (512);
    const auto before = lynx::fxsleep::skippedBlocks().load();
    std::int64_t pos = 0;
    int k = 0;
    bool didReset = false;
    while (pos < total)
    {
        auto n = sizes[k++ % (int) std::size (sizes)];
        for (const double mark : { 2.5, 2.6, 3.6, 4.2, back, resetAt, again })
            if (const auto at = (std::int64_t) (mark * rate); pos < at && pos + n > at)
                n = (int) (at - pos);
        n = (int) std::min<std::int64_t> (n, total - pos);
        const auto t = (double) pos / rate;
        if (t >= resetAt && ! didReset)
        {
            fx->transportReset();
            didReset = true;
        }
        if ((t >= 3.6 && t < 4.2) || (t >= back && t < resetAt) || t >= again)
            programme (rate, pos, l.data(), r.data(), n);
        else
        {
            std::fill (l.begin(), l.begin() + n, 0.0f);
            std::fill (r.begin(), r.begin() + n, 0.0f);
        }
        if (mono)
            std::copy (l.begin(), l.begin() + n, r.begin());
        const auto& p = (t >= 2.5 && t < resetAt) ? p2 : slot.params;
        fx->process (l.data(), mono ? l.data() : r.data(), n, p, (t >= 2.6 && t < resetAt) ? 97.0 : 120.0);
        o.l.insert (o.l.end(), l.begin(), l.begin() + n);
        o.r.insert (o.r.end(), r.begin(), r.begin() + n);
        pos += n;
    }
    o.skipped = lynx::fxsleep::skippedBlocks().load() - before;
    return o;
}

struct Rng
{
    std::uint32_t s;
    float next() noexcept
    {
        s ^= s << 13, s ^= s >> 17, s ^= s << 5;
        return (float) (s >> 8) / (float) (1u << 24);
    }
};

// the renderer's FTZ / DAZ for the scope (tails come back to exact zeros only so)
struct Ftz
{
#if defined(__SSE2__) || defined(_M_X64)
    unsigned before = _mm_getcsr();
    Ftz() { _mm_setcsr (before | 0x8040u); }
    ~Ftz() { _mm_setcsr (before); }
#endif
};

// sleep on / off over one slot and its P2 at both rates; returns the number of differing runs (prints them)
inline int check (const char* what, const lynx::EffectSlot& slot, const lynx::EffectParams& p2, double tail, std::uint64_t* skipped = nullptr,
                  bool mono = false)
{
    int bad = 0;
    for (const double rate : { 48000.0, 44100.0 })
    {
        const auto on = run (slot, p2, rate, true, tail, mono);
        const auto off = run (slot, p2, rate, false, tail, mono);
        const bool same = ! on.l.empty() && on.l == off.l && on.r == off.r;
        if (skipped != nullptr)
            *skipped += on.skipped;
        if (! same)
        {
            ++bad;
            std::size_t at = 0;
            while (at < on.l.size() && on.l[at] == off.l[at] && on.r[at] == off.r[at])
                ++at;
            std::printf ("  190zq-A sleep: %s at %.0f Hz: DIFF at %.4f s (skipped %llu)\n", what, rate, (double) at / rate,
                         (unsigned long long) on.skipped);
        }
    }
    return bad;
}
// the blocks a longer tail adds to the skipped ones (sleep on): > 0 once the tail came back to rest and slept
inline std::int64_t tailSkips (const lynx::EffectSlot& slot, const lynx::EffectParams& p2, double shortTail, double longTail)
{
    const auto a = run (slot, p2, 48000.0, true, shortTail), b = run (slot, p2, 48000.0, true, longTail);
    return (std::int64_t) b.skipped - (std::int64_t) a.skipped;
}
} // namespace dsp190zqa

TEST (dsp190zqa_lattice_mod_sleeps_bit_for_bit)
{
    const bool wasOn = lynx::fxsleep::enabled();
    const dsp190zqa::Ftz ftz;
    using namespace lynx::echosuite;
    auto slot = lynx::makeEffectSlot (lynx::EffectKind::latticeMod);
    const auto& info = latticeInfo();
    std::uint64_t skipped = 0;
    // the default (asleep from the start), its tail (Feedback 30 %), the drive on (pre and post, Mix 0: the wet muted
    // while the noise runs into the line: never asleep)
    auto p2 = slot.params;
    p2[lattice::feedback] = 0.3f;
    // (its tail does not come back to exact zeros under FTZ: the 10 Hz low cut's one-pole state stops at ~1e-35, where its
    // step a · z underflows to zero, and the output keeps that offset: no rest to find, the run only has to stay exact)
    CHECK (dsp190zqa::check ("Lattice Mod default", slot, p2, 6.0, &skipped) == 0);
    CHECK (skipped > 40);
    const auto latticeTail = dsp190zqa::tailSkips (slot, p2, 1.0, 6.0);
    std::printf ("  190zq-A Lattice Mod: %llu blocks skipped, %lld more with a 6-s tail\n", (unsigned long long) skipped, (long long) latticeTail);
    for (const float post : { 0.0f, 1.0f })
    {
        auto s = slot;
        s.params[lattice::driveOn] = 1.0f;
        s.params[lattice::drivePost] = post;
        s.params[lattice::mix] = 0.0f;
        s.params[lattice::delay] = 0.9f;
        auto q = s.params;
        q[lattice::delay] = 0.7f;
        CHECK (dsp190zqa::check ("Lattice Mod drive, Mix 0", s, q, 1.0) == 0);
    }
    // random settings (the hidden revision too)
    dsp190zqa::Rng rng { 0x190a5eedu };
    int bad = 0;
    for (int k = 0; k < 24; ++k)
    {
        auto s = slot;
        auto q = slot.params;
        for (std::size_t i = 0; i < info.params.size(); ++i)
        {
            s.params[i] = rng.next();
            q[i] = rng.next();
        }
        s.params[lattice::revision] = q[lattice::revision] = rng.next() < 0.5f ? 1.0f : 0.0f;
        bad += dsp190zqa::check ("Lattice Mod random", s, q, 1.0);
    }
    CHECK (bad == 0);
    lynx::fxsleep::setEnabled (wasOn);
}

TEST (dsp190zqa_echoform_sleeps_bit_for_bit)
{
    const bool wasOn = lynx::fxsleep::enabled();
    const dsp190zqa::Ftz ftz;
    using namespace lynx::echosuite;
    namespace ef = lynx::echosuite::echoform;
    auto slot = lynx::makeEffectSlot (lynx::EffectKind::echoform);
    const auto& info = echoformInfo();
    // the default (the measured tape: asleep from the start; its tail at Feedback 0 comes back to zeros)
    {
        std::uint64_t skipped = 0;
        auto q = slot.params;
        q[ef::feedback] = 0.0f;
        // (its tail does not rest either: the low cut's one-pole state stops above zero under FTZ, as Lattice Mod's)
        CHECK (dsp190zqa::check ("Echoform default", slot, q, 6.0, &skipped) == 0);
        CHECK (skipped > 60);
        const auto echoTail = dsp190zqa::tailSkips (slot, q, 1.0, 6.0);
        std::printf ("  190zq-A Echoform: %llu blocks skipped, %lld more with a 6-s tail\n", (unsigned long long) skipped, (long long) echoTail);
    }
    // every mode and style (a short loop, so their tails rest), the old engine revision too
    int bad = 0;
    std::uint64_t skippedModes = 0;
    for (int m = 0; m < ef::modeCount; ++m)
        for (int st = 0; st < ef::styleCount; ++st)
        {
            auto s = slot;
            s.params[ef::mode] = ((float) m + 0.5f) / (float) ef::modeCount;
            s.params[ef::style] = ((float) st + 0.5f) / (float) ef::styleCount;
            s.params[ef::feedback] = 0.1f;
            s.params[ef::age] = (m == (int) ef::Mode::bucket || m == (int) ef::Mode::analog) ? 0.0f : 0.6f;
            s.params[ef::diffusion] = st % 2 == 0 ? 0.4f : 0.0f;
            s.params[ef::ducking] = st == 1 ? 0.5f : 0.0f;
            s.engineRev = (m + st) % 3 == 0 ? 0 : slot.engineRev;
            auto q = s.params;
            q[ef::timeL] = 0.35f;
            q[ef::syncL] = 0.0f;
            char what[64];
            std::snprintf (what, sizeof what, "Echoform mode %d style %d", m, st);
            bad += dsp190zqa::check (what, s, q, 2.5, &skippedModes);
        }
    CHECK (bad == 0);
    CHECK (skippedModes > 1000);
    // random settings on the echo path (no hybrid, no tape voicing; the hidden laws too), long times (the lazy lines grow)
    dsp190zqa::Rng rng { 0xec40f0e5u };
    bad = 0;
    for (int k = 0; k < 40; ++k)
    {
        auto s = slot;
        auto q = slot.params;
        for (std::size_t i = 0; i < info.params.size(); ++i)
        {
            s.params[i] = rng.next();
            q[i] = rng.next();
        }
        for (auto* p : { &s.params, &q })
        {
            (*p)[ef::hybrid] = 0.0f;
            (*p)[ef::tapeVoicing] = 0.0f;
            (*p)[ef::feedback] *= 0.8f;
            if (rng.next() < 0.7f) // (mostly no voicing: the modes' own characters)
                (*p)[ef::voicing] = 0.0f;
            if (rng.next() < 0.5f) // (shorter times, mostly)
                (*p)[ef::timeL] *= 0.6f, (*p)[ef::timeR] *= 0.6f;
            (*p)[ef::revision] = rng.next() < 0.5f ? 1.0f : 0.0f;
            (*p)[ef::lineLaw] = rng.next() < 0.25f ? 1.0f : 0.0f;
            (*p)[ef::valhallaLaw] = rng.next() < 0.25f ? 1.0f : 0.0f;
            (*p)[ef::liveFilter] = rng.next() < 0.25f ? 1.0f : 0.0f;
        }
        s.engineRev = k % 4 == 0 ? 0 : slot.engineRev;
        bad += dsp190zqa::check ("Echoform random", s, q, 1.0);
    }
    CHECK (bad == 0);
    // what does not sleep: a tape voicing, the hybrid echo, bucket with Age (the output stays the same either way)
    {
        auto s = slot;
        s.params[ef::mode] = ((float) ef::Mode::bucket + 0.5f) / (float) ef::modeCount;
        s.params[ef::age] = 0.5f;
        s.params[ef::mix] = 0.0f;
        std::uint64_t skipped = 0;
        CHECK (dsp190zqa::check ("Echoform bucket Age, Mix 0", s, s.params, 1.0, &skipped) == 0);
        CHECK (skipped == 0);
    }
    lynx::fxsleep::setEnabled (wasOn);
}

TEST (dsp190zqa_voice_shift_sleeps_bit_for_bit)
{
    const bool wasOn = lynx::fxsleep::enabled();
    const dsp190zqa::Ftz ftz;
    namespace vs = lynx::voiceshift;
    auto slot = lynx::makeEffectSlot (lynx::EffectKind::voiceShift);
    std::uint64_t skipped = 0;
    auto q = slot.params;
    q[vs::pitch] = 0.7f;
    q[vs::formant] = 0.4f;
    CHECK (dsp190zqa::check ("Voice Shift default", slot, q, 3.0, &skipped) == 0);
    CHECK (dsp190zqa::check ("Voice Shift default, mono", slot, q, 3.0, &skipped, true) == 0);
    CHECK (skipped > 100);
    const auto shiftTail = dsp190zqa::tailSkips (slot, q, 1.0, 3.0);
    CHECK (shiftTail > 10);
    std::printf ("  190zq-A Voice Shift: %llu blocks skipped, %lld more with a 3-s tail\n", (unsigned long long) skipped, (long long) shiftTail);
    dsp190zqa::Rng rng { 0x0517f7u };
    int bad = 0;
    for (int k = 0; k < 24; ++k)
    {
        auto s = slot;
        auto p2 = slot.params;
        for (std::size_t i = 0; i < vs::count; ++i)
        {
            s.params[i] = rng.next();
            p2[i] = rng.next();
        }
        for (auto* p : { &s.params, &p2 })
        {
            (*p)[vs::midi] = 0.0f; // (no rack: no held notes)
            (*p)[vs::revision] = rng.next() < 0.5f ? 1.0f : 0.0f;
        }
        bad += dsp190zqa::check ("Voice Shift random", s, p2, 2.0, nullptr, k % 3 == 0);
    }
    CHECK (bad == 0);
    lynx::fxsleep::setEnabled (wasOn);
}
