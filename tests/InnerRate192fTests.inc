#include "core/InnerRate.h"

// Round 192f (discussion #577): above 192 kHz some effects run at half the rate or a quarter (core/InnerRate.h).
namespace inner192f
{
using namespace lynx;

// passes the audio, plus both side inputs; sends its input to two places
struct Through final : Effect
{
    const float *side[4] {};
    float* sends[4] {};
    double rate = 0.0, at = -1.0;
    int calls = 0, longest = 0, keyed = 0;
    void prepare (double r) noexcept override { rate = r; }
    void reset() noexcept override {}
    void setSongPosition (double t) noexcept override { at = t; }
    void setSidechain (const float* l, const float* r) noexcept override { side[0] = l, side[1] = r, ++keyed; }
    void setSidechain2 (const float* l, const float* r) noexcept override { side[2] = l, side[3] = r; }
    void setExtraOutput (int o, float* l, float* r) noexcept override { sends[2 * o] = l, sends[2 * o + 1] = r; }
    void process (float* l, float* r, int n, const EffectParams&, double) noexcept override
    {
        ++calls, longest = std::max (longest, n);
        for (int i = 0; i < n; ++i)
        {
            for (int o = 0; o < 2; ++o)
                if (sends[2 * o] != nullptr)
                    sends[2 * o][i] += l[i], sends[2 * o + 1][i] += r[i];
            for (int k = 0; k < 4; ++k)
                if (side[k] != nullptr)
                    (k % 2 == 0 ? l : r)[i] += side[k][i];
        }
    }
};

inline const EffectSlot& plain() { static const auto s = makeEffectSlot (EffectKind::spreader); return s; }

inline double levelDb (const std::vector<float>& v, std::size_t from)
{
    double sum = 0.0;
    for (std::size_t i = from; i < v.size(); ++i)
        sum += (double) v[i] * v[i];
    return 10.0 * std::log10 (std::max (1.0e-30, 2.0 * sum / (double) (v.size() - from)));
}

const std::vector<EffectKind> kinds { EffectKind::flLowLifter, EffectKind::transmitter, EffectKind::flTransporter, EffectKind::spreader, EffectKind::pocketSpreader,
                                      EffectKind::fruityChorus, EffectKind::fruityDelay3, EffectKind::luxeVerb, EffectKind::flPitchShifter, EffectKind::lynxTune, EffectKind::voiceShift,
                                      EffectKind::fl7BandEq, EffectKind::fruityPhaser, EffectKind::flFrequencyShifter, EffectKind::freqShift, EffectKind::hyperChorus,
                                      EffectKind::pocketGate, EffectKind::harmonia, EffectKind::timeprism };
} // namespace inner192f

TEST (inner192f_nothing_is_made_up_to_192_khz)
{
    using namespace inner192f;
    for (const auto kind : kinds)
    {
        const auto slot = makeEffectSlot (kind);
        for (const double rate : { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
        {
            CHECK (innerrate::halvings (slot, rate) == 0);
            const auto a = innerrate::make (slot, rate);
            auto b = makeEffect (slot);
            b->prepare (rate);
            CHECK (a->innerHalvings() == 0 && a->insideRate() == a.get() && a->latencySamples() == b->latencySamples());
        }
        const auto quarter = kind == EffectKind::luxeVerb || kind == EffectKind::flPitchShifter ? 1 : 0;
        CHECK (innerrate::halvings (slot, 352800.0) == 1 + quarter && innerrate::halvings (slot, 384000.0) == 1 && innerrate::halvings (slot, 768000.0) == 2);
        const auto high = innerrate::make (slot, 384000.0);
        CHECK (high->innerHalvings() == 1 && innerrate::fits (slot, *high, 384000.0) && ! innerrate::fits (slot, *high, 192000.0) && ! innerrate::fits (slot, *high, 768000.0));
        std::printf ("  %-20s 384 kHz: %d samples late, %d of them the converter's\n", effectInfo (kind).name, high->latencySamples(), innerrate::latencyOf (1));
    }
    CHECK (innerrate::halvings (makeEffectSlot (EffectKind::reverb), 384000.0) == 0); // (one that runs at any rate)
    // one made for a rate fits it at the next edit (else every edit would start it again), also two inside each other
    for (const auto kind : kinds)
        for (const double rate : { 352800.0, 384000.0, 768000.0 })
        {
            const auto slot = makeEffectSlot (kind);
            const auto fx = innerrate::make (slot, rate);
            CHECK (innerrate::fits (slot, *fx, rate));
            CHECK (fx->latencySamples() >= innerrate::latencyOf (innerrate::halvings (slot, rate)));
        }
    // prepared for a usual rate on the audio thread, none of the two converts any more
    for (const double rate : { 48000.0, 176400.0, 192000.0 })
    {
        auto through = std::make_shared<Through>();
        const auto fx = innerrate::around (through, 2);
        fx->prepare (352800.0);
        CHECK (std::abs (through->rate - 88200.0) < 1.0e-6 && fx->latencySamples() == innerrate::latencyOf (2));
        fx->prepareInPlace (rate);
        std::vector<float> l (700, 0.25f), r (700, -0.5f);
        fx->process (l.data(), r.data(), 700, plain().params, 120.0);
        CHECK (through->rate == rate && fx->latencySamples() == 0 && l == std::vector<float> (700, 0.25f) && r == std::vector<float> (700, -0.5f));
    }
}

TEST (inner192f_the_filters_figures)
{
    using namespace inner192f;
    struct Case { double rate; int halvings; double flat, stop; }; // stop: from here on nothing may come back into the audible range
    for (const auto& c : { Case { 352800.0, 1, 75000.0, 101400.0 }, Case { 384000.0, 1, 82000.0, 110000.0 }, Case { 352800.0, 2, 37500.0, 136000.0 }, Case { 768000.0, 2, 82000.0, 302000.0 } })
    {
        auto gain = [&] (double hz) {
            auto fx = innerrate::around (std::make_shared<Through>(), c.halvings);
            fx->prepare (c.rate);
            std::vector<float> l (32768), r;
            for (std::size_t i = 0; i < l.size(); ++i)
                l[i] = (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / c.rate);
            r = l;
            // against the same stretch of the input (a few cycles only at 20 Hz: their level by itself says nothing)
            const auto late = (std::size_t) innerrate::latencyOf (c.halvings);
            const auto before = levelDb (std::vector<float> (l.begin() + 4096 - (std::ptrdiff_t) late, l.end() - (std::ptrdiff_t) late), 0);
            fx->process (l.data(), r.data(), (int) l.size(), plain().params, 120.0);
            CHECK (l == r);
            return levelDb (l, 4096) - before;
        };
        double worst = 0.0;
        for (double hz = 20.0; hz <= c.flat; hz *= 1.12)
            worst = std::max (worst, std::abs (gain (hz)));
        worst = std::max (worst, std::abs (gain (c.flat)));
        double left = -300.0;
        for (double hz = c.stop; hz < 0.5 * c.rate; hz += 3777.0)
            left = std::max (left, gain (hz));
        std::printf ("  %.1f kHz, %d halving(s): 20 Hz to %.1f kHz within %.4f dB, from %.0f kHz on %.0f dB, %d samples (%.3f ms)\n", c.rate / 1000.0, c.halvings, c.flat / 1000.0, worst,
                     c.stop / 1000.0, left, innerrate::latencyOf (c.halvings), innerrate::latencyOf (c.halvings) * 1000.0 / c.rate);
        CHECK (worst < 0.1 && left < -80.0);
    }
}

TEST (inner192f_any_block_size_is_the_same_and_the_delay_is_exact)
{
    using namespace inner192f;
    for (const int halvings : { 1, 2 })
    {
        const auto rate = halvings == 1 ? 384000.0 : 352800.0;
        std::mt19937 random (577);
        std::vector<float> in (20000), key (20000);
        for (auto& v : in) v = (float) ((int) (random() % 2001) - 1000) / 2000.0f;
        for (auto& v : key) v = (float) ((int) (random() % 2001) - 1000) / 2000.0f;
        auto run = [&] (int size, std::vector<float>& l, std::vector<float>& send) {
            auto through = std::make_shared<Through>();
            auto fx = innerrate::around (through, halvings);
            fx->prepare (rate);
            l = in, send.assign (in.size(), 0.0f);
            auto r = in, sendR = send;
            for (std::size_t at = 0; at < in.size();)
            {
                const auto n = std::min<std::size_t> (in.size() - at, size > 0 ? (std::size_t) size : 1 + random() % 5000);
                fx->setSidechain (key.data() + at, key.data() + at);
                fx->setExtraOutput (1, send.data() + at, sendR.data() + at);
                fx->process (l.data() + at, r.data() + at, (int) n, plain().params, 120.0);
                at += n;
            }
            CHECK (l == r && send == sendR);
            CHECK (std::abs (through->rate - rate / (1 << halvings)) < 1.0e-6);
        };
        std::vector<float> whole, wholeSend, l, send;
        run ((int) in.size(), whole, wholeSend);
        for (const int size : { 1, 2, 3, 7, 64, 511, 2048, 2049, 0 }) // (0: random, 1 to 5000)
        {
            run (size, l, send);
            CHECK (l == whole && send == wholeSend);
        }

        // a click at an even and at an odd sample: its centre comes out latencyOf() later, the same on the main way, from the
        // side input and at the sends, and what came out is symmetrical about it
        const auto late = innerrate::latencyOf (halvings);
        for (const int at : { 1000, 1001, 1002, 1003 })
            for (const int way : { 0, 1, 2 }) // the input, the side input, a send
            {
                auto fx = innerrate::around (std::make_shared<Through>(), halvings);
                fx->prepare (rate);
                std::vector<float> a (4000), b (4000), c (4000), d (4000), k (4000);
                // (a smooth click: a bell of 25 samples, nothing near the filters' edge)
                for (int i = 0; i < 4000; ++i)
                    k[(std::size_t) i] = (float) std::exp (-0.5 * std::pow ((i - at) / 10.0, 2.0));
                if (way != 1)
                    a = b = k;
                else
                    fx->setSidechain (k.data(), k.data());
                fx->setExtraOutput (0, c.data(), d.data());
                fx->process (a.data(), b.data(), 4000, plain().params, 120.0);
                const auto& got = way == 2 ? c : a;
                double off = 0.0;
                for (int i = late; i < 4000; ++i)
                    off = std::max (off, (double) std::abs (got[(std::size_t) i] - k[(std::size_t) (i - late)]));
                CHECK (off < 1.0e-4);
            }
    }
}

TEST (inner192f_the_position_goes_back_by_the_filter_and_a_side_input_is_only_told_when_set)
{
    using namespace inner192f;
    auto through = std::make_shared<Through>();
    auto fx = innerrate::around (through, 1);
    fx->prepare (384000.0);
    std::vector<float> l (512), r (512);
    fx->setSongPosition (1000.0);
    fx->process (l.data(), r.data(), 512, plain().params, 120.0);
    CHECK (std::abs (through->at - (1000.0 - 0.5 * innerrate::latencyOf (1) * 120.0 * ppq / (60.0 * 384000.0))) < 1.0e-9);
    CHECK (through->keyed == 0);
    fx->setSongPosition (0.0);
    fx->process (l.data(), r.data(), 512, plain().params, 120.0);
    CHECK (through->at == 0.0); // (never before the song)
    fx->setSidechain (nullptr, nullptr);
    fx->process (l.data(), r.data(), 512, plain().params, 120.0);
    CHECK (through->keyed == 1 && through->side[0] == nullptr);
}

TEST (inner192f_beside_a_dry_track_it_is_sample_exact_and_off_is_the_untouched_signal)
{
    using namespace inner192f;
    for (const double rate : { 352800.0, 384000.0 })
        for (const auto kind : { EffectKind::spreader, EffectKind::luxeVerb })
        {
            // a click on two tracks, the second one inverted; the first goes through the effect with the slot's Mix next to 0,
            // so what comes out of it is the dry sound of the converter
            auto play = [&] (bool effect, bool enabled, float mix, bool second) {
                Song s;
                s.bpm = 120.0;
                s.mode = PlayMode::song;
                s.mixer = Song::defaultMixer (3);
                ChannelDef c;
                c.instrument = InstrumentKind::audioClip;
                c.samplePath = "click.wav";
                c.volume = audioClipUnityVolume;
                c.mixerTrack = 1;
                s.channels = { c };
                s.patterns.emplace_back();
                Clip clip;
                clip.kind = ClipKind::audio;
                clip.channel = 0;
                clip.length = ppq;
                s.playlist = { clip };
                s.mixer[1].toMaster = false;
                s.mixer[1].sends = { { 2, 0.25f, false } };
                if (second)
                    s.mixer[1].sends = { { 2, 0.25f, false }, { 3, 0.25f, false } };
                s.mixer[3].invertPhase = true;
                if (effect)
                {
                    auto slot = makeEffectSlot (kind);
                    slot.enabled = enabled;
                    slot.mix = mix;
                    s.mixer[2].effects = std::vector<EffectSlot> { slot };
                }
                const auto provider = [rate] (const std::string&) {
                    auto d = std::make_shared<SampleData>();
                    d->sampleRate = rate;
                    for (int i = 0; i < 20000; ++i)
                        d->left.push_back ((float) (0.8 * std::exp (-0.5 * std::pow ((i - 9001) / 12.0, 2.0))));
                    d->right = d->left;
                    return std::shared_ptr<const SampleData> (d);
                };
                const auto rack = RackState::build (s, nullptr, rate, provider);
                auto renderer = std::make_unique<RackRenderer>();
                renderer->prepare (rate, 512);
                std::vector<float> l (512 * 60), r (512 * 60);
                for (int b = 0; b < 60; ++b)
                    renderer->process (rack.get(), true, b * 512.0 * 120.0 * ppq / (60.0 * rate), 512, l.data() + b * 512, r.data() + b * 512);
                return l;
            };
            auto peak = [] (const std::vector<float>& v) {
                float p = 0.0f;
                for (const auto x : v) p = std::max (p, std::abs (x));
                return p;
            };
            const auto one = play (true, true, 0.0002f, false), nulled = play (true, true, 0.0002f, true), none = play (false, false, 1.0f, false), off = play (true, false, 1.0f, false);
            std::printf ("  %.1f kHz, %s: %.3f alone, %.6f beside the inverted dry track\n", rate / 1000.0, effectInfo (kind).name, peak (one), peak (nulled));
            CHECK (peak (one) > 0.05f && peak (nulled) < 0.002f * peak (one));
            CHECK (peak (none) > 0.05f && off == none); // off: bit for bit what is there without the slot
        }
}

TEST (inner192f_allocates_nothing_on_the_audio_thread)
{
    using namespace inner192f;
    for (const int halvings : { 1, 2 })
    {
        auto fx = innerrate::around (std::make_shared<Through>(), halvings);
        fx->prepare (384000.0);
        std::vector<float> l (5000, 0.1f), r (5000, 0.1f), side (5000, 0.1f), send (5000);
        const auto& params = plain().params; // (made now, not while it counts)
        rt95::allocs.store (0);
        rt95::countAllocs.store (true);
        for (const int n : { 1, 511, 2048, 5000 })
        {
            fx->setSongPosition (100.0);
            fx->setSidechain (side.data(), side.data());
            fx->setExtraOutput (0, send.data(), send.data());
            fx->takeSlotMix (0.5f);
            fx->process (l.data(), r.data(), n, params, 120.0);
        }
        fx->reset();
        for (const double rate : { 48000.0, 352800.0 }) // (a snapshot made for another rate reaches the renderer)
        {
            fx->prepareInPlace (rate);
            fx->process (l.data(), r.data(), 512, params, 120.0);
        }
        rt95::countAllocs.store (false);
        CHECK (rt95::allocs.load() == 0);
    }
}

// Switched off, an effect at an inner rate leaves the delay compensation like every other effect with latency (FL's rule,
// round 190qh); the audio keeps on without a step, and with the slot off it is what the same song without the slot gives.
TEST (inner192f_switching_the_slot_while_it_plays_does_not_jump)
{
    using namespace lynx;
    namespace qh = mixerqol190qh;
    for (const double rate : { 352800.0, 384000.0 })
        for (const auto kind : { EffectKind::spreader, EffectKind::luxeVerb })
        {
            auto factories = qh::factories();
            factories.samples = [rate] (const std::string&) {
                auto d = std::make_shared<SampleData>();
                d->sampleRate = rate;
                d->left = qh::sine ((int) rate, 100.0, rate, 0.4f);
                return std::shared_ptr<const SampleData> (d);
            };
            auto song = [&] (bool with, bool enabled) {
                Song s;
                s.mixer = Song::defaultMixer (2);
                s.channels = { qh::sampler ("sine", 1), qh::sampler ("sine", 2) };
                if (with)
                {
                    auto slot = makeEffectSlot (kind);
                    slot.mix = 0.0002f; // (the converter's own dry sound: with it on or off only the delay differs)
                    slot.enabled = enabled;
                    s.mixer[1].effects.push_back (slot);
                }
                s.patterns.emplace_back();
                uids::normalize (s);
                return s;
            };
            auto play = [&] (bool with, std::vector<int>& latencies) {
                std::vector<std::unique_ptr<const RackState>> states;
                states.push_back (RackState::build (song (with, true), nullptr, rate, factories));
                auto renderer = std::make_unique<RackRenderer>();
                renderer->prepare (rate, 512);
                std::vector<float> out, l (512), r (512);
                for (int part = 0; part < 3; ++part) // on, off, on
                {
                    if (part > 0)
                        states.push_back (RackState::build (song (with, part == 2), states.back().get(), rate, factories));
                    latencies.push_back (states.back()->pdc.total);
                    LiveEventQueue live;
                    for (int c = 0; c < 2 && part == 0; ++c)
                    {
                        NoteEvent on;
                        on.channel = c, on.key = 60, on.velocity = 1.0f;
                        live.push (on);
                    }
                    for (int b = 0; b < 100; ++b)
                    {
                        renderer->process (states.back().get(), false, 0.0, 512, l.data(), r.data(), b == 0 ? &live : nullptr);
                        out.insert (out.end(), l.begin(), l.end());
                    }
                }
                return out;
            };
            std::vector<int> late, none;
            const auto out = play (true, late), plain = play (false, none);
            const std::size_t part = 100 * 512, settled = 20000;
            CHECK (late[0] >= innerrate::latencyOf (1) && late[1] == 0 && late[2] == late[0] && none[0] == 0);
            float peak = 0.0f;
            for (auto i = settled; i < part; ++i)
                peak = std::max (peak, std::abs (out[i]));
            const auto natural = qh::maxStep (out, settled, part), fade = (float) switchFadeSamples (rate);
            const auto step = qh::maxStep (out, part - 1, out.size()), bound = natural + 2.0f * peak / fade * 1.05f + 1.0e-4f;
            std::printf ("  %.1f kHz, %s: %d samples late, largest step %.6f, bound %.6f (steady %.6f, peak %.3f)\n", rate / 1000.0, effectInfo (kind).name, late[0], step, bound, natural, peak);
            CHECK (peak > 0.1f && step <= bound);
            // off, once the switch is over: the song without the slot, bit for bit
            CHECK (std::equal (out.begin() + (std::ptrdiff_t) (part + settled), out.begin() + (std::ptrdiff_t) (2 * part), plain.begin() + (std::ptrdiff_t) (part + settled)));
        }
}
