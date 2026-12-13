// Round 190vk (issue #398): Diptych, LYNX's stereo dimension chorus (core/Diptych.h). Checked here: the LFO's phase
// opposition (line A at base + d(t), line B at base − d(t), one triangle), the compander's round trip (2:1 then 1:2 is
// unity in steady state at every level), the mono sum at the full cross-mix (exactly the dry signal), the balanced Input
// (the output level holds from −12 to +24 dB of drive), determinism, the tail to true zero and the idle sleep, no
// denormals, alias products of a −6 dBFS sine, automation without zipper, the presets, the texts, the registration.

#include "core/Diptych.h"
#include "core/EffectPresets.h"
#include "core/PluginLayout.h"
#include "plugin/ExportCatalog.h"

namespace diptych190vk
{
namespace d = lynx::diptych;

inline lynx::EffectParams fresh() { return lynx::makeEffectSlot (lynx::EffectKind::diptych).params; }

inline std::vector<float> noise (int n, std::uint32_t seed, float level)
{
    std::vector<float> x ((std::size_t) n);
    for (auto& v : x)
    {
        seed = seed * 1664525u + 1013904223u;
        v = level * ((float) (seed >> 8) / 8388608.0f - 1.0f);
    }
    return x;
}

// the engine on a stereo pair, in blocks of `block`
inline void run (d::Engine& e, std::vector<float>& l, std::vector<float>& r, const lynx::EffectParams& p, int block = 256)
{
    for (std::size_t at = 0; at < l.size(); at += (std::size_t) block)
        e.process (l.data() + at, r.data() + at, (int) std::min<std::size_t> ((std::size_t) block, l.size() - at), p.data());
}

// the level of a line at f (Blackman-Harris window), dB re full scale
inline double lineDb (const std::vector<float>& x, std::size_t from, double f, double rate)
{
    const auto n = x.size() - from;
    double re = 0.0, im = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto t = 2.0 * 3.141592653589793 * (double) i / (double) (n - 1);
        const auto w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2.0 * t) - 0.01168 * std::cos (3.0 * t);
        const auto ph = 2.0 * 3.141592653589793 * f * (double) i / rate;
        re += w * x[from + i] * std::cos (ph);
        im -= w * x[from + i] * std::sin (ph);
    }
    return 20.0 * std::log10 (std::sqrt (re * re + im * im) / ((double) n * 0.35875 * 0.5) + 1e-30);
}
} // namespace diptych190vk

TEST (diptych190vk_registration_texts_and_presets)
{
    using namespace lynx;
    namespace d = diptych;
    const auto& info = effectInfo (EffectKind::diptych);
    CHECK (std::string (info.name) == "Diptych" && (int) info.params.size() == d::count);
    CHECK ((int) lastEffectKind >= (int) EffectKind::diptych); // (round 190ya: the Surround Panner after it)
    CHECK (plugui::paramIndex (EffectKind::diptych, "Cross-mix") == d::cross);
    const auto p = diptych190vk::fresh();
    CHECK (d::modeOf (p[d::mode]) == 1 && std::abs (d::inputDb (p[d::input])) < 1e-5 && p[d::cross] == 1.0f && ! d::monoInput (p[d::inputMode]));
    CHECK (formatEffectParam (EffectKind::diptych, d::mode, p[d::mode], 120.0) == "2");
    const char* names[] { "1", "2", "3", "4", "1+4", "2+4", "3+4" };
    for (int m = 0; m < d::modeCount; ++m)
        CHECK (formatEffectParam (EffectKind::diptych, d::mode, d::modeValue (m), 120.0) == names[m]);
    CHECK (formatEffectParam (EffectKind::diptych, d::input, 0.0f, 120.0) == "-12.0 dB");
    CHECK (formatEffectParam (EffectKind::diptych, d::input, 1.0f, 120.0) == "+24.0 dB");
    CHECK (formatEffectParam (EffectKind::diptych, d::inputMode, 1.0f, 120.0) == "Mono");
    CHECK (formatEffectParam (EffectKind::diptych, d::output, p[d::output], 120.0) == "+0.0 dB");
    // the combinations: the faster rate, the two depths added, the mean base
    for (int c = 0; c < 3; ++c)
    {
        const auto& a = d::modes[c];
        const auto& four = d::modes[3];
        const auto& both = d::modes[4 + c];
        CHECK (both.rateHz == std::max (a.rateHz, four.rateHz) && std::abs (both.sweepMs - (a.sweepMs + four.sweepMs)) < 1e-9
               && std::abs (both.baseMs - (four.baseMs + a.sweepMs)) < 1e-9);
    }
    // the lines never meet (at least 1 ms apart) and never come under 1.5 ms of delay
    for (const auto& m : d::modes)
    {
        CHECK (2.0 * d::offsetMs (m) - m.sweepMs >= 1.0 - 1e-9);
        CHECK (m.baseMs - d::offsetMs (m) - 0.5 * m.sweepMs >= 1.5);
    }
    // very little pitch wobble: the deepest setting moves the pitch by under 8 cents
    for (const auto& m : d::modes)
        CHECK (1200.0 * std::log2 (1.0 + 2.0e-3 * m.sweepMs * m.rateHz) < 8.0);
    // the presets: one per mode plus "80s vocal" and "Wide guitar", every value resolved
    const auto& bank = presets::factory (EffectKind::diptych);
    CHECK (bank.size() == 9);
    int k = 0;
    for (const auto& preset : bank)
    {
        std::vector<std::string> unresolved;
        const auto q = presets::apply (EffectKind::diptych, preset, 120.0, &unresolved);
        CHECK (unresolved.empty());
        if (k < d::modeCount)
            CHECK (d::modeOf (q[d::mode]) == k);
        ++k;
    }
    CHECK (bank.size() == 9 && bank[7].name == "80s vocal" && bank[8].name == "Wide guitar");
    // the editor: its own layout with the two live displays
    const auto& layout = plugui::layoutFor (EffectKind::diptych);
    int live = 0;
    for (const auto& item : layout.items)
        if (item.type == plugui::Item::display && item.display != nullptr
            && (std::string (item.display) == "diptychlines" || std::string (item.display) == "compander" || std::string (item.display) == "iometer"))
            ++live;
    CHECK (live == 3);
    // the project id round trip and the plugin pack's entry
    auto slot = makeEffectSlot (EffectKind::diptych);
    CHECK (makeEffect (slot) != nullptr);
    int inPack = 0;
    for (const auto& e : plugexport::catalog)
        if (! e.instrument && e.effect == EffectKind::diptych)
            inPack += std::string (e.name) == "LYNX Diptych" && std::string (e.clapId) == "com.ka1-s.lynx.diptych" ? 1 : 100;
    CHECK (inPack == 1);
}

TEST (diptych190vk_lfo_phase_opposition)
{
    namespace d = lynx::diptych;
    for (int m = 0; m < d::modeCount; ++m)
    {
        static d::Engine e;
        e.prepare (48000.0);
        auto p = diptych190vk::fresh();
        p[d::mode] = d::modeValue (m);
        const auto base = d::modes[m].baseMs * 48.0, half = 0.5 * d::modes[m].sweepMs * 48.0, offset = d::offsetMs (d::modes[m]) * 48.0;
        float l = 0.1f, r = 0.1f;
        double worstSum = 0.0, lo = 1.0e9, hi = -1.0e9;
        const auto samples = (int) (48000.0 / d::modes[m].rateHz) + 10; // one whole LFO cycle
        for (int i = 0; i < samples; ++i)
        {
            l = r = 0.1f;
            e.process (&l, &r, 1, p.data());
            const auto a = e.delaySamples (0), b = e.delaySamples (1);
            worstSum = std::max (worstSum, std::abs (a + b - 2.0 * base)); // always mirror images about the base
            lo = std::min (lo, a - base);
            hi = std::max (hi, a - base);
        }
        CHECK (worstSum < 1e-9);
        CHECK (std::abs (hi - (offset + half)) < 0.01 && std::abs (lo - (offset - half)) < 0.01); // line A swings ±half about base + offset (B the other way)
    }
}

TEST (diptych190vk_compander_round_trip)
{
    namespace d = lynx::diptych;
    // 2:1 then 1:2 in steady state: unity at every level, and the compressor's gain is −(L − ref) / 2 in dB
    for (const auto level : { 1.0, 0.3, 0.1, 0.03, 0.01, 0.003 })
        for (const auto hz : { 200.0, 1000.0, 5000.0 })
        {
            d::Compander c;
            c.prepare (48000.0);
            double in = 0.0, out = 0.0, gain = 1.0;
            for (int i = 0; i < 48000; ++i)
            {
                const auto x = level * std::sin (2.0 * 3.141592653589793 * hz * i / 48000.0);
                gain = c.compressGain (x);
                const auto y = x * gain;
                const auto z = y * c.expandGain (y);
                if (i >= 24000)
                {
                    in += x * x;
                    out += z * z;
                }
            }
            CHECK (std::abs (10.0 * std::log10 (out / in)) < 0.05);
            const auto expected = -10.0 * std::log10 (level * 2.0 / 3.141592653589793 / d::compRef); // −(L − ref) / 2
            CHECK (std::abs (20.0 * std::log10 (gain) - expected) < 0.5);
        }
    // below the compressor's floor (+24 dB of gain) the expander works downwards: the line's noise falls with the signal
    d::Compander c;
    c.prepare (48000.0);
    double gain = 0.0;
    for (int i = 0; i < 48000; ++i)
        gain = c.compressGain (1.0e-6 * std::sin (0.1 * i));
    CHECK (std::abs (20.0 * std::log10 (gain) - 24.0) < 1e-6);
}

TEST (diptych190vk_mono_sum_balance_and_determinism)
{
    using namespace diptych190vk;
    namespace d = lynx::diptych;
    // the full cross-mix: (L + R) / 2 is the dry signal to the last bits (the wet parts cancel), in any mode
    for (int m = 0; m < d::modeCount; ++m)
    {
        static d::Engine e;
        e.prepare (44100.0);
        auto p = fresh();
        p[d::mode] = d::modeValue (m);
        auto l = noise (44100, 7, 0.3f), r = noise (44100, 99, 0.3f);
        const auto dl = l, dr = r;
        run (e, l, r, p);
        double err = 0.0, ref = 0.0, side = 0.0;
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            const auto mono = 0.5 * ((double) l[i] + r[i]), dry = 0.5 * ((double) dl[i] + dr[i]);
            err += (mono - dry) * (mono - dry);
            ref += dry * dry;
            const auto s = 0.5 * ((double) l[i] - r[i]) - 0.5 * ((double) dl[i] - dr[i]);
            side += s * s;
        }
        CHECK (10.0 * std::log10 (err / ref + 1e-30) < -120.0); // only float rounding
        CHECK (10.0 * std::log10 (side / ref) > -16.0);          // while the sides carry the effect
    }
    // Input is balanced: the output level holds within 1 dB from −12 to +24 dB of drive (the dirt changes, not the level)
    std::vector<double> levels;
    for (const auto db : { -12.0, 0.0, 12.0, 24.0 })
    {
        static d::Engine e;
        e.prepare (48000.0);
        auto p = fresh();
        p[d::input] = d::inputValue (db);
        p[d::noise] = 0.0f;
        std::vector<float> l (48000), r (48000);
        for (std::size_t i = 0; i < l.size(); ++i)
            l[i] = r[i] = (float) (0.1 * (std::sin (2.0 * 3.141592653589793 * 440.0 * i / 48000.0) + 0.5 * std::sin (2.0 * 3.141592653589793 * 1320.0 * i / 48000.0)));
        const auto x = l;
        run (e, l, r, p);
        double a = 0.0, b = 0.0;
        for (std::size_t i = 24000; i < l.size(); ++i)
        {
            a += (double) x[i] * x[i];
            b += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
        }
        levels.push_back (10.0 * std::log10 (b / a));
    }
    for (const auto v : levels)
        CHECK (std::abs (v - levels[1]) < 1.0);
    // Input mode Mono: both sides take the sum of the channels (one-sided input → the same dry on both sides)
    {
        static d::Engine e;
        e.prepare (48000.0);
        auto p = fresh();
        p[d::inputMode] = 1.0f;
        p[d::mix] = 0.0f; // dry only
        auto l = noise (48000, 3, 0.3f);
        std::vector<float> r (l.size(), 0.0f);
        run (e, l, r, p);
        double diff = 0.0;
        for (std::size_t i = 24000; i < l.size(); ++i)
            diff += std::abs ((double) l[i] - r[i]);
        CHECK (diff < 1e-6);
    }
    // the same input renders the same output, whatever the block size (noise at full)
    std::vector<float> first;
    for (const auto block : { 512, 64, 333 })
    {
        static d::Engine e;
        e.prepare (44100.0);
        auto p = fresh();
        p[d::noise] = 1.0f;
        auto l = noise (44100, 5, 0.25f), r = noise (44100, 6, 0.25f);
        run (e, l, r, p, block);
        if (first.empty())
            first = l;
        else
            CHECK (l == first);
    }
}

TEST (diptych190vk_tail_silence_denormals_and_idle)
{
    using namespace diptych190vk;
    namespace d = lynx::diptych;
    static d::Engine e;
    e.prepare (48000.0);
    auto p = fresh();
    p[d::noise] = 1.0f;
    auto l = noise (48000, 11, 0.5f), r = noise (48000, 12, 0.5f);
    run (e, l, r, p);
    // silence: the tail reaches true zero (noise shut off, every state flushed) within the declared tail, then sleeps
    int zeroFrom = -1, blocks = 0;
    bool denormal = false;
    for (; blocks < 600; ++blocks)
    {
        std::vector<float> sl (256, 0.0f), sr (256, 0.0f);
        e.process (sl.data(), sr.data(), 256, p.data());
        bool zero = true;
        for (std::size_t i = 0; i < sl.size(); ++i)
        {
            zero = zero && sl[i] == 0.0f && sr[i] == 0.0f;
            denormal = denormal || std::fpclassify (sl[i]) == FP_SUBNORMAL || std::fpclassify (sr[i]) == FP_SUBNORMAL;
        }
        if (zero && zeroFrom < 0)
            zeroFrom = blocks;
        if (! zero)
            zeroFrom = -1;
    }
    CHECK (! denormal);
    CHECK (zeroFrom >= 0 && zeroFrom * 256 <= e.tailSamples() + 256);
    CHECK (e.sleeping());
    // the smart-disable tail the effect declares covers that
    auto fx = lynx::makeEffect (lynx::EffectKind::diptych);
    fx->prepare (48000.0);
    CHECK (fx->tailSamples() == e.tailSamples() && fx->tailSamples() < 48000);
    // a new sound after the sleep starts cleanly (no stale delay-line content: the first block's output is the input's)
    std::vector<float> one (256, 0.0f), two (256, 0.0f);
    one[10] = two[10] = 0.5f;
    e.process (one.data(), two.data(), 256, p.data());
    CHECK (std::abs (one[10] - 0.5f) < 0.02f && std::abs (one[0]) == 0.0f);
}

TEST (diptych190vk_alias_and_zipper)
{
    using namespace diptych190vk;
    namespace d = lynx::diptych;
    // a −6 dBFS sine, LFO held, wet only, Input 0 and +24 dB: no line apart from the harmonics above −72 dBFS
    for (const auto rate : { 44100.0, 48000.0 })
        for (const auto drive : { 0.0, 24.0 })
            for (const auto hz : { 1000.0, 4500.0, 9000.0 })
            {
                static d::Engine e;
                e.prepare (rate);
                e.holdLfo (true);
                auto p = fresh();
                p[d::noise] = 0.0f;
                p[d::mix] = 1.0f;
                p[d::cross] = 0.0f;
                p[d::input] = d::inputValue (drive);
                std::vector<float> l (1 << 15), r (1 << 15);
                for (std::size_t i = 0; i < l.size(); ++i)
                    l[i] = r[i] = (float) (0.5 * std::sin (2.0 * 3.141592653589793 * hz * (double) i / rate));
                run (e, l, r, p);
                const auto from = l.size() / 2;
                const auto bin = rate / (double) (l.size() - from);
                double worst = -300.0;
                for (double f = 40.0; f < std::min (20000.0, rate * 0.5 - 100.0); f += bin * 7.0)
                {
                    bool harmonic = false;
                    for (int k = 1; k < 200 && k * hz < rate * 0.5; ++k)
                        harmonic = harmonic || std::abs (f - k * hz) < bin * 10.0;
                    if (! harmonic)
                        worst = std::max (worst, lineDb (l, from, f, rate));
                }
                CHECK (worst < -72.0);
                if (worst >= -72.0)
                    std::printf ("  diptych alias %.0f Hz, %+.0f dB, %.0f Hz: %.1f dBFS\n", rate, drive, hz, worst);
            }
    // automation every 64 samples of every control (mode included) leaves no step: the second difference of a 220 Hz
    // tone stays at the tone's own
    static d::Engine e;
    e.prepare (48000.0);
    auto p = fresh();
    p[d::noise] = 0.0f;
    std::vector<float> l (48000), r (48000);
    for (std::size_t i = 0; i < l.size(); ++i)
        l[i] = r[i] = (float) (0.25 * std::sin (2.0 * 3.141592653589793 * 220.0 * (double) i / 48000.0));
    for (std::size_t at = 0, b = 0; at < l.size(); at += 64, ++b)
    {
        p[d::input] = (b % 2) != 0 ? 0.2f : 0.6f;
        p[d::mix] = (b % 3) != 0 ? 0.3f : 0.7f;
        p[d::cross] = (b % 4) != 0 ? 0.0f : 1.0f;
        p[d::inputMode] = (b % 10) < 5 ? 0.0f : 1.0f;
        p[d::output] = (b % 5) < 2 ? 0.3f : 0.7f;
        p[d::mode] = d::modeValue ((int) ((b / 50) % 7));
        e.process (l.data() + at, r.data() + at, 64, p.data());
    }
    double hf = 0.0, all = 0.0;
    for (std::size_t i = 12000; i < l.size(); ++i)
    {
        const auto dd = (double) l[i] - 2.0 * l[i - 1] + l[i - 2];
        hf += dd * dd;
        all += (double) l[i] * l[i];
    }
    const auto toneOwn = 40.0 * std::log10 (2.0 * 3.141592653589793 * 220.0 / 48000.0);
    CHECK (10.0 * std::log10 (hf / all) < toneOwn + 1.0);
}
