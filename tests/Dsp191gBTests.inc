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
