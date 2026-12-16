// Round 190zk, sub-round A (0.1.35 B2: LYNX's own and the Live-device effects, sleep in silence and CPU).
//  - Exact sleep (core/FxSleep.h): each effect below runs a script with odd block sizes twice on fresh instances, the
//    sleep off and on: silence from the start, a change of settings and tempo in the silence, the programme, the tail,
//    a transport reset, silence again, the programme. The outputs must be the same in every bit, and the kinds that
//    sleep must have skipped blocks.
//  - Revision 22: law 1 of LYNX's reverbs without its tank offset (Engine::setTiny) sleeps from the start; below 22 it
//    keeps the offset (the old samples) and never sleeps.

namespace dsp190zka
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
        const auto pad = std::sin (2.0 * 3.141592653589793 * 220.0 * t) + 0.5 * std::sin (2.0 * 3.141592653589793 * 330.7 * t);
        l[i] = (float) (0.4 * kick + 0.1 * hiss + 0.05 * pad);
        r[i] = (float) (0.4 * kick + 0.08 * hiss + 0.05 * std::sin (2.0 * 3.141592653589793 * 277.0 * t));
    }
}

struct Run
{
    std::vector<float> l, r;
    std::uint64_t skipped = 0;
};

// 0 - 2.5 s zeros (P), 2.5 - 3.6 s zeros (P2, tempo 97 from 2.6 s), 3.6 - 4.2 s the programme (P2), 4.2 - 5.4 s zeros,
// 5.4 s transport reset, 5.4 - 7.6 s zeros (P), 7.6 - 8.0 s the programme
inline Run run (const lynx::EffectSlot& slot, const lynx::EffectParams& p2, double rate, bool sleepOn)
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
    static const int sizes[] = { 333, 512, 97, 256, 480, 128, 441, 64, 389 };
    const auto total = (std::int64_t) (8.0 * rate);
    std::vector<float> l (512), r (512);
    const auto before = lynx::fxsleep::skippedBlocks().load();
    std::int64_t pos = 0;
    int k = 0;
    bool didReset = false;
    while (pos < total)
    {
        auto n = sizes[k++ % (int) std::size (sizes)];
        for (const double mark : { 2.5, 3.6, 4.2, 5.4, 7.6 })
            if (const auto at = (std::int64_t) (mark * rate); pos < at && pos + n > at)
                n = (int) (at - pos);
        n = (int) std::min<std::int64_t> (n, total - pos);
        const auto t = (double) pos / rate;
        if (t >= 5.4 && ! didReset)
        {
            fx->transportReset();
            didReset = true;
        }
        if ((t >= 3.6 && t < 4.2) || t >= 7.6)
            programme (rate, pos, l.data(), r.data(), n);
        else
        {
            std::fill (l.begin(), l.begin() + n, 0.0f);
            std::fill (r.begin(), r.begin() + n, 0.0f);
        }
        const auto& p = (t >= 2.5 && t < 5.4) ? p2 : slot.params;
        fx->process (l.data(), r.data(), n, p, (t >= 2.6 && t < 5.4) ? 97.0 : 120.0);
        o.l.insert (o.l.end(), l.begin(), l.begin() + n);
        o.r.insert (o.r.end(), r.begin(), r.begin() + n);
        pos += n;
    }
    o.skipped = lynx::fxsleep::skippedBlocks().load() - before;
    return o;
}
} // namespace dsp190zka

TEST (dsp190zka_own_effects_sleep_bit_for_bit)
{
    const bool wasOn = lynx::fxsleep::enabled();
    struct Case
    {
        lynx::EffectKind kind;
        bool sleeps; // skipped blocks expected (at the slot's own revision)
    };
    using K = lynx::EffectKind;
    const Case cases[] = { { K::atrium, true }, { K::epochVerb, true }, { K::foilPlate, true }, { K::halo, true }, { K::horizon, true },
                           { K::nebula, true }, { K::corrode, true },
                           { K::quellDenoiser, true }, { K::geminiDoubler, true }, { K::voiceShift, false } };
    for (const auto& c : cases)
        for (const double rate : { 48000.0, 44100.0 })
        {
            auto slot = lynx::makeEffectSlot (c.kind);
            CHECK (slot.engineRev >= 22);
            auto p2 = slot.params;
            for (std::size_t i = 0; i < p2.size(); ++i) // a change in the silence: every second control moved a little
                if (i % 2 == 1 && i < 12)
                    p2[i] = std::clamp (p2[i] + 0.07f, 0.0f, 1.0f);
            const auto on = dsp190zka::run (slot, p2, rate, true);
            const auto off = dsp190zka::run (slot, p2, rate, false);
            const bool same = on.l == off.l && on.r == off.r && ! on.l.empty();
            CHECK (same);
            CHECK (off.skipped == 0);
            CHECK (c.sleeps ? on.skipped > 20 : true);
            double energy = 0.0;
            for (const auto x : on.l)
                energy += (double) x * x;
            CHECK (energy > 0.0);
            if (! same || (c.sleeps && on.skipped <= 20))
                std::printf ("  190zk-A sleep: %s at %.0f Hz: output %s, skipped %llu\n", lynx::effectInfo (c.kind).name, rate,
                             same ? "same" : "DIFF", (unsigned long long) on.skipped);
        }
    lynx::fxsleep::setEnabled (wasOn);
}

TEST (dsp190zka_law1_reverbs_keep_their_samples_below_revision_22)
{
    // below revision 22 law 1 keeps its offset: the old samples (never asleep); from 22 a fresh reverb's silence is exact
    // zeros and its sound differs only where the offset was (far below hearing)
    const bool wasOn = lynx::fxsleep::enabled();
    using K = lynx::EffectKind;
    for (const auto kind : { K::atrium, K::epochVerb, K::foilPlate, K::halo, K::horizon })
    {
        auto slot = lynx::makeEffectSlot (kind);
        slot.engineRev = 20;
        const auto old = dsp190zka::run (slot, slot.params, 48000.0, true);
        CHECK (old.skipped == 0);
        bool silenceOffset = false;
        for (std::size_t i = 0; i < 48000; ++i)
            silenceOffset = silenceOffset || old.l[i] != 0.0f || old.r[i] != 0.0f;
        CHECK (silenceOffset); // (revision 20: the offset reaches the output in the silence)
        slot.engineRev = 22;
        const auto now = dsp190zka::run (slot, slot.params, 48000.0, false);
        bool zeros = true;
        double diff = 0.0, energy = 0.0;
        for (std::size_t i = 0; i < now.l.size(); ++i)
        {
            if (i < (std::size_t) (3.6 * 48000.0))
                zeros = zeros && now.l[i] == 0.0f && now.r[i] == 0.0f;
            diff = std::max (diff, (double) std::abs (now.l[i] - old.l[i]));
            energy += (double) old.l[i] * old.l[i];
        }
        CHECK (zeros);
        CHECK (energy > 1.0);
        CHECK (diff < 1.0e-9); // (−180 dBFS: the offset's own size)
        if (! zeros || diff >= 1.0e-9)
            std::printf ("  190zk-A rev 22: %s: silence zeros %d, largest difference %.3g\n", lynx::effectInfo (kind).name, (int) zeros, diff);
    }
    lynx::fxsleep::setEnabled (wasOn);
}
