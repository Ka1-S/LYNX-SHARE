// Round 190zy-B (0.1.35 plugin performance): the native engines' new vector paths render exactly what their scalar loops
// render. Each engine plays the same notes at three dispatch levels (core/CpuFeatures.h, cpu::setLevelForTest):
// baseline (the scalar loops: no SSE2 path), sse2 (Toxic's renderSse and ladder2, Morphine's renderSse2, Ogun's
// two-channel biquad, Granulizer's four-lane sinc) and the CPU's own (AVX2: Toxic's renderAvx2, Morphine's renderAvx2).
// Every output bit must be the same. On a CPU without AVX2 the last two runs are the same path.
// Engines that need FL Studio's files are skipped without them (their LYNX-bank presets still run where they exist).

#include "core/CpuFeatures.h"
#include "core/FileMemo.h"

namespace perf190zyb
{
std::uint64_t hashOf (const std::vector<float>& l, const std::vector<float>& r)
{
    std::uint64_t h = 1469598103934665603ull;
    for (const auto* v : { &l, &r })
        for (const auto x : *v)
        {
            std::uint32_t u;
            std::memcpy (&u, &x, 4);
            h = (h ^ u) * 1099511628211ull;
        }
    return h;
}

// a chord held 1 s, an octave line over it, then 1.5 s of release (48 kHz, blocks of 512)
std::uint64_t play (const lynx::ChannelDef& ch, std::shared_ptr<const lynx::SampleData> sample, double& energy)
{
    auto in = lynx::makeInstrument (ch.instrument, sample);
    if (in == nullptr)
        return 0;
    in->prepare (48000.0);
    in->configure (ch, 128.0);
    std::vector<float> L, R;
    std::vector<float> l (512), r (512);
    energy = 0.0;
    for (int b = 0; b < 235; ++b)
    {
        if (b == 0)
            for (const int k : { 48, 55, 60, 64 })
                in->noteOn (k, 0.8f);
        if (b % 12 == 0 && b < 94)
            in->noteOn (72 + (b / 12) % 5, 0.7f);
        if (b % 12 == 6 && b < 94)
            in->noteOff (72 + (b / 12) % 5);
        if (b == 94)
            in->allNotesOff();
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        in->render (l.data(), r.data(), 512, 1.0f, 1.0f);
        for (int i = 0; i < 512; ++i)
            energy += (double) l[(std::size_t) i] * l[(std::size_t) i] + (double) r[(std::size_t) i] * r[(std::size_t) i];
        L.insert (L.end(), l.begin(), l.end());
        R.insert (R.end(), r.begin(), r.end());
    }
    return hashOf (L, R);
}

std::shared_ptr<const lynx::SampleData> grainSource()
{
    auto d = std::make_shared<lynx::SampleData>();
    d->sampleRate = 44100.0;
    std::uint32_t rng = 12345u;
    for (int i = 0; i < 44100; ++i)
    {
        rng = rng * 1664525u + 1013904223u;
        const auto t = (double) i / 44100.0;
        d->left.push_back ((float) (0.5 * std::sin (6.283185307179586 * 220.0 * t) + 0.1 * ((double) (rng >> 8) / 16777216.0 - 0.5)));
        d->right.push_back ((float) (0.4 * std::sin (6.283185307179586 * 331.0 * t)));
    }
    return d;
}
} // namespace perf190zyb

TEST (perf190zyb_vector_paths_render_the_scalar_bits)
{
    using namespace lynx;
    struct Case
    {
        InstrumentKind kind;
        const char* name;
    };
    const Case cases[] = { { InstrumentKind::toxic, "Toxic Biohazard" }, { InstrumentKind::morphine, "Morphine" },
                           { InstrumentKind::ogun, "Ogun" },           { InstrumentKind::autogun, "Autogun" },
                           { InstrumentKind::granulizer, "Fruity Granulizer" }, { InstrumentKind::kepler, "Kepler" },
                           { InstrumentKind::keplerExo, "Kepler Exo" }, { InstrumentKind::slayer, "FL Slayer" } };
    int compared = 0;
    for (const auto& c : cases)
    {
        const auto ch = natives::makeChannel (c.kind, natives142::flAccess());
        if (! ch)
        {
            std::printf ("  %s: no channel here (needs FL Studio)\n", c.name);
            continue;
        }
        const auto sample = c.kind == InstrumentKind::granulizer ? perf190zyb::grainSource() : nullptr;
        double e0 = 0.0, e1 = 0.0, e2 = 0.0;
        const auto scalar = codegen190kz::atLevel (cpu::baseline, [&] { return perf190zyb::play (*ch, sample, e0); });
        const auto sse2 = codegen190kz::atLevel (cpu::sse2, [&] { return perf190zyb::play (*ch, sample, e1); });
        const auto own = codegen190kz::atLevel (-1, [&] { return perf190zyb::play (*ch, sample, e2); });
        std::printf ("  %-18s baseline %016llx  sse2 %016llx  %s %016llx  energy %.3g\n", c.name, (unsigned long long) scalar,
                     (unsigned long long) sse2, cpu::levelName (cpu::level()), (unsigned long long) own, e0);
        CHECK (scalar == sse2);
        CHECK (scalar == own);
        CHECK (e0 > 1e-6 && std::isfinite (e0));
        ++compared;
    }
    // the LYNX-bank presets of Toxic and Morphine run without FL too, so at least those two are compared everywhere
    CHECK (compared >= 2);
}

// Fruity Convolver's impulse-response resampling (a new instance at a rate other than the impulse's): two (SSE2) and four
// (AVX2) outputs at a time against the scalar loop, through the whole effect (kernel built in prepare, then a burst convolved)
TEST (perf190zyb_convolver_resample_two_lanes_is_the_scalar_kernel)
{
    using namespace lynx;
    const auto slot = natives::makeSlot (EffectKind::convolver, natives142::flAccess());
    if (! slot)
    {
        std::printf ("  Fruity Convolver: no slot here (needs FL Studio)\n");
        return;
    }
    auto run = [&] (double& energy) {
        auto fx = makeEffect (*slot);
        fx->prepare (48000.0);
        std::vector<float> L, R, l (512), r (512);
        std::uint32_t rng = 777u;
        energy = 0.0;
        for (int b = 0; b < 120; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                rng = rng * 1664525u + 1013904223u;
                const float x = b < 8 ? (float) ((double) (rng >> 8) / 16777216.0 - 0.5) : 0.0f;
                l[(std::size_t) i] = x, r[(std::size_t) i] = 0.5f * x;
            }
            fx->process (l.data(), r.data(), 512, slot->params, 120.0);
            for (int i = 0; i < 512; ++i)
                energy += (double) l[(std::size_t) i] * l[(std::size_t) i];
            L.insert (L.end(), l.begin(), l.end());
            R.insert (R.end(), r.begin(), r.end());
        }
        return perf190zyb::hashOf (L, R);
    };
    double e0 = 0.0, e1 = 0.0, e2 = 0.0;
    const auto scalar = codegen190kz::atLevel (cpu::baseline, [&] { return run (e0); });
    const auto two = codegen190kz::atLevel (cpu::sse2, [&] { return run (e2); });
    const auto lanes = codegen190kz::atLevel (-1, [&] { return run (e1); });
    CHECK (scalar == two);
    std::printf ("  Fruity Convolver at 48 kHz: baseline %016llx, %s %016llx, energy %.3g\n", (unsigned long long) scalar,
                 cpu::levelName (cpu::level()), (unsigned long long) lanes, e0);
    CHECK (scalar == lanes);
    CHECK (e0 > 1e-6 && std::isfinite (e0));
}

// core/FileMemo.h: a file's stamp follows its size and time; the kept data is handed out for the same stamp, without a look
// at the file while an instance holds it or within recheckMs of the last look, and read again once the file changed
TEST (perf190zyb_file_memo_follows_the_file)
{
    namespace fs = std::filesystem;
    using namespace lynx;
    const auto dir = fs::temp_directory_path() / "lynx-perf190zyb-memo";
    fs::create_directories (dir);
    const auto path = (dir / "data.bin").string();
    {
        std::ofstream o (path, std::ios::binary);
        o << "abcdef";
    }
    const auto s1 = filememo::stampOf (path);
    CHECK (s1.valid() && s1.size == 6);
    {
        std::ifstream in (path, std::ios::binary);
        const auto b = filememo::readAll (in);
        CHECK (b.size() == 6 && b[0] == 'a' && b[5] == 'f');
    }
    std::map<std::string, filememo::Kept<const int>> cache;
    filememo::Stamp seen;
    CHECK (filememo::find (cache, path, seen) == nullptr && seen == s1); // nothing kept yet: the file's stamp for keep()
    filememo::keep (cache, path, s1, std::make_shared<const int> (7));
    auto got = filememo::find (cache, path, seen);
    CHECK (got != nullptr && *got == 7);
    {
        std::ofstream o (path, std::ios::binary);
        o << "abcdefgh";
    }
    CHECK (filememo::find (cache, path, seen) != nullptr); // looked at recently: trusted
    cache[path].checkedMs = 0;                               // long ago
    CHECK (filememo::find (cache, path, seen) != nullptr);  // but `got` still holds it (an instance alive): as before
    got.reset();
    CHECK (filememo::find (cache, path, seen) == nullptr);  // changed: read again
    CHECK (seen.valid() && seen.size == 8);
    CHECK (! filememo::stampOf ((dir / "missing.bin").string()).valid());
    filememo::keep (cache, path, filememo::Stamp {}, std::make_shared<const int> (8)); // no stamp: nothing kept
    CHECK (cache.find (path) == cache.end());
    std::error_code ec;
    fs::remove_all (dir, ec);
}
