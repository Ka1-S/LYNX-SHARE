// Round 191g-B (0.1.35 leftover instrument rows): exact CPU work on Sytrus (the note-on spikes: the band-limited tables'
// inverse FFT one butterfly per SSE2 vector) and Helix (Live's filter on both sides at once). Each vector path must give
// the scalar loop's bits: the same notes are played at the dispatch levels baseline (the scalar loops) and the CPU's own
// (core/CpuFeatures.h, codegen190kz::atLevel). On a CPU / build without SSE2 both runs are the scalar loop.

#include "core/LynxBanks.h"
#include "core/SytrusEngine.h"

namespace dsp191gb
{
// every Helix bank preset (routes serial / parallel / split, steep, morph, driven circuits) through perf190zyb::play
int helixPresetsAtBothLevels (int& differ)
{
    using namespace lynx;
    const auto& bank = banks::bankOf (InstrumentKind::helix);
    int played = 0;
    differ = 0;
    for (std::size_t i = 0; i < bank.size(); ++i)
    {
        ChannelDef ch;
        ch.instrument = InstrumentKind::helix;
        bank[i].apply (ch);
        double e0 = 0.0, e1 = 0.0;
        const auto scalar = codegen190kz::atLevel (cpu::baseline, [&] { return perf190zyb::play (ch, nullptr, e0); });
        const auto own = codegen190kz::atLevel (-1, [&] { return perf190zyb::play (ch, nullptr, e1); });
        if (scalar != own || e0 != e1)
        {
            ++differ;
            std::printf ("  Helix preset %zu \"%s\": baseline %016llx, %s %016llx\n", i, bank[i].name.c_str(), (unsigned long long) scalar,
                         cpu::levelName (cpu::level()), (unsigned long long) own);
        }
        ++played;
    }
    return played;
}
} // namespace dsp191gb

TEST (dsp191gb_sytrus_fft_vector_butterflies_are_the_scalar_bits)
{
    using cd = std::complex<double>;
    // a Hermitian spectrum of 4 096 and 16 384 points (as bandLimited's), and a plain complex one, forward and inverse
    for (const std::size_t n : { (std::size_t) 4096, (std::size_t) 16384, (std::size_t) 64 })
        for (const bool inverse : { true, false })
        {
            std::vector<cd> x (n);
            std::uint32_t rng = 0x2545f491u + (std::uint32_t) n;
            for (std::size_t k = 0; k < n; ++k)
            {
                rng = rng * 1664525u + 1013904223u;
                const auto a = ((double) (rng >> 8) / 16777216.0 - 0.5) / (1.0 + (double) k);
                rng = rng * 1664525u + 1013904223u;
                const auto b = ((double) (rng >> 8) / 16777216.0 - 0.5) / (1.0 + (double) k);
                x[k] = cd (a, b);
            }
            auto scalar = x, own = x;
            codegen190kz::atLevel (lynx::cpu::baseline, [&] { lynx::sytrus::testing::fft (scalar, inverse); return 0; });
            codegen190kz::atLevel (-1, [&] { lynx::sytrus::testing::fft (own, inverse); return 0; });
            CHECK (std::memcmp (scalar.data(), own.data(), n * sizeof (cd)) == 0);
            CHECK (std::isfinite (scalar[n / 3].real()));
        }
}

TEST (dsp191gb_sytrus_band_irfft_is_the_full_irfft)
{
    using cd = std::complex<double>;
    // bandLimited's tables: a spectrum that is 0 above bin `top` (some of the zeros negative, as X · 0 can give), its
    // band-pruned irfft against the full one, at the scalar and the vector dispatch: every value equal (a zero may
    // differ in sign only, which the tables turn into +0)
    int checked = 0, unequal = 0;
    for (const std::size_t n : { (std::size_t) 4096, (std::size_t) 16384 })
        for (const std::size_t top : { (std::size_t) 0, (std::size_t) 1, (std::size_t) 7, (std::size_t) 50, (std::size_t) 333,
                                       (std::size_t) 1000, n / 4, n / 2 - 2, n / 2 - 1, n / 2 })
        {
            std::vector<cd> X (n / 2 + 1);
            std::uint32_t rng = 0x9e3779b9u + (std::uint32_t) (n + top);
            for (std::size_t k = 0; k <= n / 2; ++k)
            {
                rng = rng * 1664525u + 1013904223u;
                const auto re = ((double) (rng >> 8) / 16777216.0 - 0.5) / (1.0 + (double) k);
                rng = rng * 1664525u + 1013904223u;
                const auto im = ((double) (rng >> 8) / 16777216.0 - 0.5) / (1.0 + (double) k);
                X[k] = k <= top ? cd (re, im) : cd ((rng & 1) ? -0.0 : 0.0, (rng & 2) ? -0.0 : 0.0);
            }
            for (const int level : { (int) lynx::cpu::baseline, -1 })
            {
                std::vector<double> full, band;
                codegen190kz::atLevel (level, [&] { lynx::sytrus::testing::irfft (X, n, n, full); return 0; });
                codegen190kz::atLevel (level, [&] { lynx::sytrus::testing::irfft (X, n, top, band); return 0; });
                CHECK (full.size() == n && band.size() == n);
                for (std::size_t i = 0; i < n && i < band.size(); ++i)
                    if (! (full[i] == band[i]))
                        ++unequal;
                ++checked;
            }
        }
    std::printf ("  band irfft: %d spectra, %d values unequal\n", checked, unequal);
    CHECK (checked == 40);
    CHECK (unequal == 0);
}

TEST (dsp191gb_sytrus_renders_the_scalar_bits)
{
    using namespace lynx;
    const auto ch = natives::makeChannel (InstrumentKind::sytrus, natives142::flAccess());
    if (! ch)
    {
        std::printf ("  Sytrus: no channel here (needs FL Studio)\n");
        return;
    }
    double e0 = 0.0, e1 = 0.0;
    const auto scalar = codegen190kz::atLevel (cpu::baseline, [&] { return perf190zyb::play (*ch, nullptr, e0); });
    const auto own = codegen190kz::atLevel (-1, [&] { return perf190zyb::play (*ch, nullptr, e1); });
    CHECK (scalar == own);
    CHECK (e0 > 1e-6 && std::isfinite (e0));
}

TEST (dsp191gb_helix_paired_filters_are_the_scalar_bits)
{
    int differ = 0;
    const auto played = dsp191gb::helixPresetsAtBothLevels (differ);
    std::printf ("  Helix: %d bank presets at both levels, %d differ\n", played, differ);
    CHECK (played >= 10);
    CHECK (differ == 0);
}

// GMS, ChannelDef revision 28 (A-GMS:4.0:610f30): FL's song lock of a tempo-synced LFO writes LFO 1's phase for either LFO
// (FUN_1800f5f00 hands FUN_1800efb10 LFO 1's phase address twice). "Prophet Alive LS" (LFO 1 free on the sync ratio,
// LFO 2 synced 8 beats) plays differently from 28 while the song plays; stopped, and for a preset without a synced LFO 2
// ("Synth Epic Builder"), 28 plays as 27 bit for bit.
TEST (dsp191gb_gms_synced_lfo2_locks_lfo1_from_revision_28)
{
    using namespace lynx;
    if (realFlpDir.empty())
        return;
    const auto dir = std::filesystem::path (realFlpDir) / "Patches" / "Plugin presets" / "Generators" / "GMS";
    auto load = [&] (const char* rel) {
        const auto path = dir / rel;
        return std::filesystem::exists (path) ? natives::channelFromPresetFile (InstrumentKind::gms, path.string(), natives142::flAccess())
                                              : std::nullopt;
    };
    const auto prophet = load ("Leads & Synths/Prophet Alive LS.gmsynth"), epic = load ("WiseLabs/Synth Epic Builder.gmsynth");
    if (! prophet || ! epic)
    {
        std::printf ("  GMS presets not here (they come from FL's install)\n");
        return;
    }
    auto run = [&] (const std::optional<ChannelDef>& preset, int rev, bool playing) {
        auto d = *preset;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        if (inst == nullptr)
            return std::vector<float> {};
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        return engine190yg::run (*inst, { 256 }, playing, engine190yg::song());
    };
    const auto p27 = run (prophet, 27, true), p28 = run (prophet, 28, true);
    CHECK (! p27.empty() && noflnatives190rh::rms (p27) > 1e-4);
    CHECK (p27 != p28);
    // stopped (GMS reads the transport from the song position moving between blocks: held at 0, no song lock)
    auto stopped = [&] (int rev) {
        auto d = *prophet;
        d.engineRev = rev;
        auto inst = makeInstrument (d.instrument);
        std::vector<float> out;
        if (inst == nullptr)
            return out;
        inst->prepare (44100.0);
        inst->configure (d, 120.0);
        std::vector<float> l (256), r (256);
        for (int b = 0; b < 3 * 44100 / 256; ++b)
        {
            inst->setSongTempo (0.0);
            inst->setSongPlaying (false, 96);
            inst->setSongPosition (0.0);
            if (b == 0)
                inst->noteOn (48, 0.8f);
            if (b == 44100 / 256)
                inst->noteOff (48);
            std::fill (l.begin(), l.end(), 0.0f);
            std::fill (r.begin(), r.end(), 0.0f);
            inst->render (l.data(), r.data(), 256, 1.0f, 1.0f);
            out.insert (out.end(), l.begin(), l.end());
            out.insert (out.end(), r.begin(), r.end());
        }
        return out;
    };
    const auto s27 = stopped (27);
    CHECK (noflnatives190rh::rms (s27) > 1e-4);
    CHECK (s27 == stopped (28));
    CHECK (run (epic, 27, true) == run (epic, 28, true));         // (no synced LFO 2: nothing moves)
    std::printf ("  Prophet Alive rms revision 27 %.5f, 28 %.5f\n", noflnatives190rh::rms (p27), noflnatives190rh::rms (p28));
}
