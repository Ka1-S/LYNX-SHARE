// Round 190zk-B (0.1.35 B2: native DSP CPU of the FL-port effects, the controllers / visual effects and the native
// instruments). Every change here is CPU only: the same samples (and control values) as before, to the bit.

#include "core/PeakShapes.h"

namespace zk190b
{
// an effect run through a script with the sleep off and on: silence (asleep after the hold), a parameter change in the
// silence, a tempo change, sound, its tail, a transport reset, silence again, sound; odd block sizes. The two outputs
// must be the same in every bit; returns the blocks the sleep-on run skipped (-1: they differ)
inline long sleepAB (lynx::EffectKind kind, std::uint32_t seed, int settings)
{
    using namespace lynx;
    const double rate = 48000.0;
    const auto total = (std::int64_t) (9.5 * rate);
    const auto slot = makeEffectSlot (kind);
    const auto& info = effectInfo (kind);
    auto p1 = slot.params, p2 = slot.params;
    for (int s = 0; s < settings; ++s)
        for (std::size_t k = 0; k < info.params.size() && k < p1.size(); ++k)
        {
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
            (s == 0 ? p2 : p1)[k] = (float) (seed >> 8) / (float) (1u << 24);
        }
    auto sound = [rate] (std::int64_t i) {
        const auto t = (double) i / rate;
        return (float) (0.3 * std::sin (2.0 * 3.141592653589793 * 220.0 * t) + 0.1 * std::sin (2.0 * 3.141592653589793 * 3150.0 * t));
    };
    static const int sizes[] = { 512, 333, 97, 256, 480, 128, 441, 64, 389 };
    auto run = [&] (bool on, std::vector<float>& outL, std::vector<float>& outR) {
        fxsleep::setEnabled (on);
        const auto before = fxsleep::skippedBlocks().load();
        auto fx = makeEffect (slot);
        fx->setEngineRev (slot.engineRev);
        fx->prepare (rate);
        fx->reset();
        std::int64_t pos = 0;
        int k = 0;
        double ticks = 0.0;
        while (pos < total)
        {
            const auto n = (int) std::min<std::int64_t> (sizes[k++ % 9], total - pos);
            const auto t = (double) pos / rate;
            if (t >= 6.5 && t < 6.5 + (double) n / rate)
                fx->reset();
            const auto& params = t < 2.5 || t >= 9.0 ? p1 : p2;
            const auto bpm = t < 2.6 ? 120.0 : 97.0;
            std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
            const bool loud = (t >= 4.0 && t < 5.0) || t >= 9.0;
            if (loud)
                for (int i = 0; i < n; ++i)
                    l[(std::size_t) i] = sound (pos + i), r[(std::size_t) i] = 0.7f * sound (pos + i + 17);
            fx->setPlaying (true);
            fx->setSongPosition (ticks);
            fx->process (l.data(), r.data(), n, params, bpm);
            outL.insert (outL.end(), l.begin(), l.end());
            outR.insert (outR.end(), r.begin(), r.end());
            ticks += n * bpm / 60.0 * 960.0 / rate;
            pos += n;
        }
        return (long) (fxsleep::skippedBlocks().load() - before);
    };
    const bool wasOn = fxsleep::enabled();
    std::vector<float> offL, offR, onL, onR;
    run (false, offL, offR);
    const auto skipped = run (true, onL, onR);
    fxsleep::setEnabled (wasOn);
    const auto same = offL.size() == onL.size() && std::memcmp (offL.data(), onL.data(), offL.size() * 4) == 0
                      && std::memcmp (offR.data(), onR.data(), offR.size() * 4) == 0;
    return same ? skipped : -1;
}
} // namespace zk190b

// M-nativeCpu ee81a1 / B-PitchCorrection: the built-in Chorus, Pitch shift, Lo-fi, Frequency shifter and Pitch
// correction sleep in silence, bit for bit (their phases / positions stepped while asleep)
TEST (dsp190zkb_builtin_effects_sleep_bit_for_bit)
{
    using namespace lynx;
    for (const auto kind : { EffectKind::chorus, EffectKind::pitchShift, EffectKind::lofi, EffectKind::freqShift, EffectKind::pitchCorrect })
        for (int setting = 0; setting < 5; ++setting)
        {
            const auto skipped = zk190b::sleepAB (kind, 2463534242u + 7919u * (std::uint32_t) setting + 31u * (std::uint32_t) kind, setting);
            if (skipped < 0)
                std::printf ("  190zk-B sleep: %s setting %d: DIFF\n", effectInfo (kind).name, setting);
            CHECK (skipped >= 0);
            if (setting == 0)
                CHECK (skipped > 0); // (its own settings: it did sleep)
        }
}

// B-Tuner / B-Visualizer / B-WaveCandy: a tap whose ring holds only +0.0f takes a block of +0.0f by its count alone; a
// reader sees the same frames as when every block is written
TEST (dsp190zkb_visual_tap_zero_blocks_same_frames)
{
    using namespace lynx;
    const bool wasOn = fxsleep::enabled();
    auto feed = [] (bool on) {
        fxsleep::setEnabled (on);
        auto tap = std::make_unique<visualfx::Tap>();
        std::vector<std::vector<float>> reads;
        std::uint32_t seed = 99u;
        for (int b = 0; b < 400; ++b)
        {
            const int n = 64 + (b * 37) % 900;
            std::vector<float> l ((std::size_t) n, 0.0f), r ((std::size_t) n, 0.0f);
            if ((b / 40) % 3 == 1) // sound in some stretches, silence (longer than the ring) between
                for (int i = 0; i < n; ++i)
                {
                    seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
                    l[(std::size_t) i] = (float) (seed >> 8) / (float) (1u << 24) - 0.5f;
                    r[(std::size_t) i] = i % 7 == 0 ? -0.0f : 0.25f * l[(std::size_t) i];
                }
            tap->write (l.data(), r.data(), n);
            std::vector<float> rl (4096), rr (4096);
            const auto count = tap->read (rl.data(), rr.data(), 4096);
            rl.insert (rl.end(), rr.begin(), rr.end());
            rl.push_back ((float) count);
            reads.push_back (std::move (rl));
        }
        return reads;
    };
    const auto off = feed (false), on = feed (true);
    fxsleep::setEnabled (wasOn);
    CHECK (off.size() == on.size());
    bool same = true;
    for (std::size_t i = 0; i < off.size() && same; ++i)
        same = std::memcmp (off[i].data(), on[i].data(), off[i].size() * 4) == 0;
    CHECK (same);
}

// B-PeakController: the knob curves kept while the knobs stay give the control outputs the old per-block maths gave
// (the formulas as they were, written out here), over random settings, tempo and input levels
TEST (dsp190zkb_peak_controller_outputs_as_before)
{
    using namespace lynx;
    auto tension = [] (double x, double t) {
        if (std::abs (t) < 1e-9)
            return x;
        const auto k = (std::pow (1001.0, std::abs (t) / 128.0) - 1.0) * 0.1;
        const auto y = t > 0.0 ? k - (std::pow (k + 1.0, 1.0 - x) - 1.0) : std::pow (k + 1.0, x) - 1.0;
        return y / k;
    };
    std::uint32_t seed = 4242u;
    auto rnd = [&seed] {
        seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
        return (float) (seed >> 8) / (float) (1u << 24);
    };
    int compared = 0, differ = 0;
    for (int setting = 0; setting < 12; ++setting)
    {
        auto slot = makeEffectSlot (EffectKind::peakController);
        for (int k = 0; k < 10; ++k)
            slot.params[(std::size_t) k] = rnd();
        slot.params[8] = 0.0f; // (the sine: the shape maths is the reference's own below)
        slot.params[peakshapes::extraShapeParam] = 0.0f;
        auto fx = makeEffect (slot);
        fx->setEngineRev (slot.engineRev);
        fx->prepare (48000.0);
        fx->setPlaying (false);
        double detector = 0.0, freePhase = 0.0;
        for (int b = 0; b < 300; ++b)
        {
            const int n = 32 + (b * 53) % 700;
            const double bpm = 90.0 + 40.0 * (double) ((b / 50) % 3);
            if (b % 60 == 59) // a knob moves now and then
                slot.params[(std::size_t) (1 + (b / 60) % 7)] = rnd();
            const auto& p = slot.params;
            std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
            const float level = (b / 25) % 2 == 0 ? 0.0f : rnd();
            for (int i = 0; i < n; ++i)
                l[(std::size_t) i] = level * (rnd() - 0.5f), r[(std::size_t) i] = level * (rnd() - 0.5f);
            float blockPeak = 0.0f;
            for (int i = 0; i < n; ++i)
                blockPeak = std::max ({ blockPeak, std::abs (l[(std::size_t) i]), std::abs (r[(std::size_t) i]) });
            fx->process (l.data(), r.data(), n, p, bpm);
            // the reference: round 190zj's per-block maths
            const auto amountRaw = (std::clamp ((double) p[1], 0.0, 1.0) * 2.0 - 1.0) * 256.0;
            const auto tensionRaw = (std::clamp ((double) p[2], 0.0, 1.0) * 2.0 - 1.0) * 128.0;
            const auto decayRaw = 5.0 + 123.0 * std::clamp ((double) p[3], 0.0, 1.0);
            const auto perBeat = (std::pow (10001.0, decayRaw / 128.0) - 1.0) * 0.0192;
            const auto beats = std::max (1.0, bpm) / 60.0 * n / 48000.0;
            detector = std::max (0.0, detector - perBeat * beats);
            detector = std::max (detector, (double) blockPeak);
            const auto amount = (amountRaw < 0.0 ? -1.0 : 1.0) * (std::pow (6.0, std::abs (amountRaw) / 256.0) - 1.0) * 0.4;
            const auto peak = std::clamp (p[0] + amount * tension (detector, tensionRaw), 0.0, 1.0);
            const auto lfoAmountRaw = (std::clamp ((double) p[5], 0.0, 1.0) * 2.0 - 1.0) * 256.0;
            const auto lfoTension = (std::clamp ((double) p[6], 0.0, 1.0) * 2.0 - 1.0) * 128.0;
            const auto period = std::max (3.0 / 96.0, (std::pow (1001.0, (200.0 + std::clamp ((double) p[7], 0.0, 1.0) * 65336.0) / 65536.0) - 1.0) * 0.128);
            freePhase += beats / period;
            const auto cycles = freePhase + std::clamp ((double) p[9], 0.0, 1.0);
            const auto phase = cycles - std::floor (cycles);
            const auto shaped = (std::sin (6.283185307179586 * phase) + 1.0) * 0.5;
            const auto lfoAmount = (lfoAmountRaw < 0.0 ? -1.0 : 1.0) * (std::pow (6.0, std::abs (lfoAmountRaw) / 256.0) - 1.0) * 0.2;
            const auto lfo = std::clamp (p[4] + lfoAmount * tension (shaped, lfoTension), 0.0, 1.0);
            if (p[11] < 0.5f) // (Ramp off: the outputs are the targets)
            {
                const float want[3] { (float) std::min (1.0, peak + lfo), (float) peak, (float) lfo };
                for (int o = 0; o < 3; ++o)
                {
                    ++compared;
                    if (fx->controlOutput (o) != std::max (0.0f, want[o]))
                        ++differ;
                }
            }
        }
    }
    CHECK (compared > 0);
    CHECK (differ == 0);
}

// A-LiveSampler (DirectWave): idle() keeps its answer while no voice can have started (the voice scan is skipped)
TEST (dsp190zkb_directwave_idle_after_notes)
{
    using namespace lynx;
    auto inst = makeInstrument (InstrumentKind::directwave);
    if (inst == nullptr)
        return;
    ChannelDef c;
    c.instrument = InstrumentKind::directwave;
    inst->configure (c, 120.0);
    inst->prepare (48000.0);
    std::vector<float> l (256), r (256);
    for (int b = 0; b < 8; ++b)
        inst->render (l.data(), r.data(), 256, 1.0f, 1.0f);
    CHECK (inst->idle());
    CHECK (inst->idle()); // (asked again: the kept answer)
}
