// Round 192c: the filter picture's law (wt::filterResponse) against the engine: the same looped saw through the filter and
// past it, the difference of its harmonics in dB. Uses the helpers of Helix190jaTests.inc, Helix190mtTests.inc and
// Helix190ocTests.inc. No data file.

namespace helix192c
{
namespace w = lynx::wt;

// one second of the note A2 (110 Hz) with this state, the sample oscillator playing `saw`
inline std::vector<float> play (const std::vector<double>& s, const w::SampleBuffer& saw, bool fit)
{
    w::Engine e;
    e.prepare (48000.0);
    e.setSample (&saw);
    e.setLiveFit (fit);
    e.setState (s.data());
    e.note (45, 1.0f);
    constexpr int length = 48000, block = 256;
    std::vector<float> l ((std::size_t) length), r ((std::size_t) length), both;
    for (int i = 0; i < length; i += block)
        e.render (l.data() + i, r.data() + i, std::min (block, length - i), 120.0, -1.0);
    for (int i = 0; i < length; ++i)
        both.push_back (l[(std::size_t) i]), both.push_back (r[(std::size_t) i]);
    return both;
}
// the saw alone, quiet (the driven circuits bend a loud one), both filters off
inline std::vector<double> patch()
{
    auto s = helix190oc::patch();
    const auto x2 = [&s] (int i) -> double& { return s[(std::size_t) (w::ext2Base + i)]; };
    x2 (w::ext2::sampleOn) = 1.0;
    x2 (w::ext2::sampleRoot) = 45.0;
    x2 (w::ext2::sampleGain) = 0.02;
    s[(std::size_t) (w::filterBase (0) + w::flt::on)] = 0.0;
    s[(std::size_t) (w::filterBase (1) + w::flt::on)] = 0.0;
    return s;
}
inline void set (std::vector<double>& s, int k, const w::FilterView& f)
{
    const auto v = [&] (int field) -> double& { return s[(std::size_t) (w::filterBase (k) + field)]; };
    v (w::flt::on) = 1.0, v (w::flt::type) = f.type, v (f.type <= 1 ? w::flt::circuitLpHp : w::flt::circuitBpNoMo) = f.circuit;
    v (w::flt::slope) = f.steep ? 1.0 : 0.0, v (w::flt::freq) = f.hz, v (w::flt::res) = f.res, v (w::flt::morph) = f.morph, v (w::flt::drive) = 0.0;
    s[(std::size_t) (w::extBase + w::ext::filterType + k)] = f.xtype;
}
// the largest difference (dB) between what the render did to the saw's harmonics and what `drawn` says (above −50 dB)
template <typename Drawn>
double worst (const std::vector<float>& dry, const std::vector<float>& wet, Drawn&& drawn, int& compared)
{
    double most = 0.0;
    for (const int h : { 1, 2, 3, 4, 5, 6, 8, 11, 15, 21, 30, 43, 62, 90, 130 })
    {
        const auto hz = 110.0 * h;
        const auto x = helix190ja::partial (dry, 24000, 48000, hz, 48000.0), y = helix190ja::partial (wet, 24000, 48000, hz, 48000.0);
        const auto want = helix190ja::db (std::abs (drawn (hz)));
        if (want < -50.0 || x < 1.0e-7)
            continue;
        ++compared;
        most = std::max (most, std::abs (helix190ja::db (y / x) - want));
    }
    return most;
}
} // namespace helix192c

TEST (helix192c_the_filter_picture_is_what_plays)
{
    namespace w = lynx::wt;
    const auto saw = helix190mt::saw (110.0, 4.0);
    const auto dry = helix192c::play (helix192c::patch(), saw, true);
    const auto view = [] (int type, int circuit, bool steep, double hz, double res, double morph = 0.0, int xtype = w::xfilter::live, bool fitted = true) {
        w::FilterView f;
        f.type = type, f.circuit = circuit, f.steep = steep, f.hz = hz, f.res = res, f.morph = morph, f.xtype = xtype, f.fitted = fitted;
        return f;
    };
    const w::FilterView filters[] {
        view (0, 0, false, 640.0, 0.0),  view (0, 0, false, 640.0, 0.5),       view (0, 0, true, 1200.0, 0.8),
        view (0, 0, false, 640.0, 0.5, 0.0, w::xfilter::live, false),          view (1, 0, true, 900.0, 0.3),
        view (2, 0, false, 1500.0, 0.6), view (3, 0, false, 800.0, 0.2),       view (4, 0, false, 700.0, 0.4, 0.1),
        view (4, 0, true, 700.0, 0.4, 0.6), view (0, 1, false, 1000.0, 0.4),   view (0, 2, true, 1000.0, 0.7),
        view (1, 3, false, 500.0, 0.5),  view (0, 4, false, 2000.0, 1.0),      view (2, 1, true, 700.0, 0.2),
        view (0, 0, false, 330.0, 0.5, 0.0, w::xfilter::combPlus),             view (0, 0, false, 517.0, 0.9, 0.0, w::xfilter::combMinus),
        view (0, 0, false, 640.0, 0.5, 0.3, w::xfilter::formant),              view (0, 0, false, 900.0, 0.0, 0.8, w::xfilter::formant),
        view (0, 0, false, 800.0, 0.0, 0.5, w::xfilter::phaser),               view (0, 0, false, 800.0, 0.9, 1.0, w::xfilter::phaser),
    };
    for (const auto& f : filters)
    {
        auto s = helix192c::patch();
        helix192c::set (s, 0, f);
        int compared = 0;
        const auto d = helix192c::worst (dry, helix192c::play (s, saw, f.fitted), [&f] (double hz) { return w::filterResponse (f, hz, 48000.0); }, compared);
        if (d > 0.3 || compared < 4)
            std::fprintf (stderr, "type %d circuit %d %s %g Hz res %g morph %g own type %d: %.2f dB over %d harmonics\n", f.type, f.circuit,
                          f.steep ? "24" : "12", f.hz, f.res, f.morph, f.xtype, d, compared);
        CHECK (d <= 0.3 && compared >= 4);
    }
    // no resonance: no bump anywhere, the corner 6 dB down
    for (double hz = 20.0; hz < 20000.0; hz *= 1.05)
        CHECK (std::abs (w::filterResponse (filters[0], hz, 48000.0)) <= 1.0 + 1.0e-9);
    CHECK (std::fabs (helix190ja::db (std::abs (w::filterResponse (filters[0], 640.0, 48000.0))) + 6.02) < 0.01);
}

TEST (helix192c_two_filters_join_as_drawn)
{
    namespace w = lynx::wt;
    const auto saw = helix190mt::saw (110.0, 4.0);
    const auto dry = helix192c::play (helix192c::patch(), saw, true);
    w::FilterView low, high, comb;
    low.type = 0, low.hz = 900.0, low.res = 0.3;
    high.type = 1, high.hz = 1400.0, high.res = 0.2, high.steep = true;
    comb.xtype = w::xfilter::combPlus, comb.hz = 330.0, comb.res = 0.4;
    const auto check = [&] (const w::FilterView& a, const w::FilterView& b, int route, auto&& join) {
        auto s = helix192c::patch();
        helix192c::set (s, 0, a);
        helix192c::set (s, 1, b);
        s[(std::size_t) w::routing] = route;
        int compared = 0;
        const auto d = helix192c::worst (dry, helix192c::play (s, saw, true),
                                         [&] (double hz) { return join (w::filterResponse (a, hz, 48000.0), w::filterResponse (b, hz, 48000.0)); }, compared);
        return d <= 0.3 && compared >= 4;
    };
    using C = std::complex<double>;
    CHECK (check (low, high, w::routeSerial, [] (C a, C b) { return a * b; }));
    CHECK (check (low, high, w::routeParallel, [] (C a, C b) { return 0.5 * (a + b); }));
    CHECK (check (low, comb, w::routeParallel, [] (C a, C b) { return a + b; })); // (with a Filter+ type the two are not halved)
}

// The factory presets' macros: every preset but Init has some; those added in this round (left at 0) change not one bit of
// the preset, and each of them, turned up alone, is heard and stays in level.
TEST (helix192c_factory_macros)
{
    using namespace lynx;
    namespace w = wt;
    const auto& bank = banks::bankOf (InstrumentKind::helix);
    const auto play = [] (const std::vector<double>& s, const w::HelixUserData& data, bool fit) {
        w::Engine e;
        e.prepare (48000.0);
        e.setLiveFit (fit);
        std::array<std::shared_ptr<const w::Table>, 3> own {}; // (held while it renders)
        for (int k = 0; k < 3; ++k)
            if (! data.tables[(std::size_t) k].empty())
            {
                own[(std::size_t) k] = w::userTableBuilt (data.tables[(std::size_t) k]);
                e.setUserTable (k, own[(std::size_t) k].get());
            }
        std::shared_ptr<const w::SampleLevels> levels;
        if (data.sample.frames() > 0)
        {
            levels = w::sampleLevels (data.sample);
            e.setSample (&data.sample);
            e.setSampleLevels (levels.get());
        }
        if (! data.spectral.empty())
            e.setSpectral (&data.spectral);
        e.setState (s.data());
        const auto chord = [&e] (float velocity) {
            for (const int key : { 48, 55, 60 })
                e.note (key, velocity);
        };
        chord (0.9f);
        constexpr int length = 72000, block = 256;
        std::vector<float> l ((std::size_t) length), r ((std::size_t) length);
        for (int i = 0; i < length; i += block)
        {
            if (i == 188 * block) // (after a second: the release is heard too)
                chord (0.0f);
            e.render (l.data() + i, r.data() + i, std::min (block, length - i), 120.0, -1.0);
        }
        l.insert (l.end(), r.begin(), r.end());
        return l;
    };
    int withNew = 0;
    for (int i = 0; i < (int) bank.size(); ++i)
    {
        const auto& name = bank[(std::size_t) i].name;
        ChannelDef c;
        c.instrument = InstrumentKind::helix;
        const auto loaded = banks::withPreset (c, i);
        CHECK (loaded.has_value());
        if (! loaded)
            continue;
        const auto state = helixState (*loaded);
        w::HelixUserData data;
        (void) w::decodeUserData (loaded->pluginState, data);
        std::vector<int> used;     // (the macros with a cell)
        auto without = state;      // (the same preset, the cells of its macros at 0 taken out)
        for (int j = 0; j < w::macroCount; ++j)
        {
            bool any = false;
            for (int t = 0; t < w::allTargetCount; ++t)
                if (auto& cell = without[(std::size_t) w::cellIndex (t, w::src::macro1 + j)]; cell != 0.0)
                {
                    any = true;
                    if (state[(std::size_t) w::macroIndex (j)] == 0.0)
                        cell = 0.0;
                }
            if (any)
                used.push_back (j);
        }
        CHECK (used.empty() == (name == "Init"));
        if (used.size() < 2 || state[(std::size_t) w::macroIndex (used.front())] != 0.0)
            continue;
        ++withNew;
        for (const bool fit : { false, true })
        {
            const auto base = play (without, data, fit), same = play (state, data, fit);
            CHECK (base == same);
            if (base != same)
                std::printf ("  %s: another sound with its macros at 0 (fit %d)\n", name.c_str(), (int) fit);
            if (! fit)
                continue;
            double energy = 0.0;
            float basePeak = 0.0f;
            for (const auto v : base)
                energy += (double) v * v, basePeak = std::max (basePeak, std::abs (v));
            for (const int j : used)
            {
                auto turned = state;
                turned[(std::size_t) w::macroIndex (j)] = 1.0;
                const auto out = play (turned, data, fit);
                double difference = 0.0, level = 0.0;
                float peak = 0.0f;
                for (std::size_t n = 0; n < out.size(); ++n)
                {
                    difference += ((double) out[n] - base[n]) * ((double) out[n] - base[n]);
                    level += (double) out[n] * out[n];
                    peak = std::max (peak, std::abs (out[n]));
                }
                const auto change = 10.0 * std::log10 (std::max (difference, 1e-12) / std::max (energy, 1e-12));
                const auto gain = 10.0 * std::log10 (std::max (level, 1e-12) / std::max (energy, 1e-12));
                // heard, and no jump in loudness. The allowance above +9 dB is for Noise Riser's Time: its envelope opens over
                // seconds, so these 1.5 s hold only its quiet start; made faster, the same rise comes inside them. That is
                // what the macro is for, not a louder preset, as long as its peak stays below 0.5
                const bool ok = change > -20.0 && gain > -9.0 && (gain < 9.0 || peak < 0.5f) && peak < std::max (1.5f, 1.2f * basePeak);
                CHECK (ok);
                std::printf ("  %-18s macro %d: change %+.1f dB, level %+.1f dB, peak %.2f (%.2f)%s\n", name.c_str(), j + 1, change, gain, (double) peak, (double) basePeak, ok ? "" : "  <--");
            }
        }
    }
    CHECK (withNew == 18);
}

// the amounts' texts: a pitch row at 12 / targetSemitones moves its source by an octave, as its own Transpose does
TEST (helix192c_an_amount_in_semitones_is_what_plays)
{
    namespace w = lynx::wt;
    using namespace w::tgt;
    const auto saw = helix190mt::saw (110.0, 4.0);
    struct Row
    {
        int target, transpose, on;
    };
    const Row rows[] { { pitch, w::transpose, w::oscIndex (0, w::osc::on) },
                       { oscPitch, w::oscIndex (0, w::osc::transpose), w::oscIndex (0, w::osc::on) },
                       { oscStride + oscPitch, w::oscIndex (1, w::osc::transpose), w::oscIndex (1, w::osc::on) },
                       { osc3 + oscPitch, w::oscIndex (2, w::osc::transpose), w::oscIndex (2, w::osc::on) },
                       { samplePitch, w::ext2Base + w::ext2::sampleTranspose, w::ext2Base + w::ext2::sampleOn },
                       { grainPitch, w::ext3Base + w::ext3::grainPitch, w::ext3Base + w::ext3::grainOn } };
    for (const auto& row : rows)
    {
        auto s = helix192c::patch();
        for (const auto& r : rows)
            s[(std::size_t) r.on] = 0.0;
        s[(std::size_t) row.on] = 1.0;
        s[(std::size_t) w::macroIndex (0)] = 1.0;
        const auto plain = helix192c::play (s, saw, true);
        auto moved = s, set = s;
        CHECK (w::targetSemitones (row.target) > 0.0);
        moved[(std::size_t) w::cellIndex (row.target, w::src::macro1)] = 12.0 / w::targetSemitones (row.target);
        set[(std::size_t) row.transpose] += 12.0;
        const auto a = helix192c::play (moved, saw, true), b = helix192c::play (set, saw, true);
        double all = 0.0, apart = 0.0, same = 0.0;
        for (std::size_t i = 0; i < b.size(); ++i)
        {
            all += (double) b[i] * b[i];
            same += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
            apart += ((double) plain[i] - b[i]) * ((double) plain[i] - b[i]);
        }
        std::printf ("  %-14s an octave by its amount: %.1f dB from its Transpose, %.1f dB from the note below\n", w::targetName (row.target).c_str(),
                     10.0 * std::log10 (std::max (same, 1e-12) / std::max (all, 1e-12)), 10.0 * std::log10 (std::max (apart, 1e-12) / std::max (all, 1e-12)));
        CHECK (all > 1e-6 && same < 1e-4 * all && apart > 0.1 * all);
    }
    CHECK (w::targetSemitones (filterFreq) == 0.0 && w::targetSemitones (oscPos) == 0.0 && w::targetSemitones (-1) == 0.0);
}
