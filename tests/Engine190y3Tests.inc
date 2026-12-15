// Round 190y3 (0.1.35 engine parity part 4): Autogun's Magic Dust stage made cheaper without changing a sample.
//
// Maximus::process now runs the crossover's cascades in pairs (four AVX2 lanes) and its gain-table and saturation reads
// eight / four samples at a time. Each kernel must render exactly what the plain loops render (hlfx::kernels190y3MatchReference:
// random filters, states, tables and blocks, with the edge levels: 0, −0, negative, NaN, infinite, past the tables' ends).

TEST (engine190y3_maximus_avx2_kernels_match_the_plain_loops)
{
    int same = 0;
    for (std::uint32_t seed = 1; seed <= 24; ++seed)
        if (lynx::hlfx::kernels190y3MatchReference (seed * 2654435761u))
            ++same;
        else
            std::printf ("  Maximus AVX2 kernels differ from the plain loops (seed %u)\n", seed);
    CHECK (same == 24);
}

// Round 190y3 (live-rows §8): Live's Glue Compressor has no reduction limit at Range >= 50 (190cz z3: 78.6 dB of reduction
// where Crest stopped at 60). The translator sets Crest's hidden rangeOpen; Range at its top then limits at 120 dB.
TEST (engine190y3_glue_range_open_past_60_db)
{
    using namespace lynx;
    using als190cf::par;
    namespace c = dyn::crest;
    const auto glue = als190cf::translate ("<GlueCompressor>" + par ("Threshold", -40.0) + par ("Range", 70.0) + par ("Makeup", 0.0) + par ("Attack", 0) +
                                           par ("Ratio", 2) + par ("Release", 0) + par ("DryWet", 1.0) + "</GlueCompressor>");
    CHECK (glue.has_value());
    if (! glue)
        return;
    CHECK (glue->slot.params[(std::size_t) c::rangeOpen] == 1.0f && glue->slot.params[(std::size_t) c::range] == 1.0f);
    CHECK (c::rangeLimitDb (glue->slot.params) == 120.0);
    auto lower = glue->slot.params;
    lower[(std::size_t) c::range] = 0.5f; // Range below its top limits as before, open or not
    CHECK (c::rangeLimitDb (lower) == 30.0);
    auto closed = glue->slot.params;
    closed[(std::size_t) c::rangeOpen] = 0.0f; // every project before: 60 dB
    closed[(std::size_t) c::liveGlue] = 0.0f;  // (round 190yu: and no input clamp)
    CHECK (c::rangeLimitDb (closed) == 60.0);
    // a 1 kHz sine at +60 dBFS (96 dB over the threshold): about 87 dB of reduction open, 60 closed
    const auto grOf = [&glue] (const EffectParams& params) {
        auto slot = glue->slot;
        slot.params = params;
        auto fx = makeEffect (slot);
        fx->prepare (48000.0);
        const double amplitude = 1000.0;
        std::vector<float> l (96000), r (96000);
        for (int n = 0; n < 96000; ++n)
            l[(std::size_t) n] = r[(std::size_t) n] = (float) (amplitude * std::sin (2.0 * 3.14159265358979323846 * 1000.0 * n / 48000.0));
        for (int at = 0; at < 96000; at += 480)
            fx->process (l.data() + at, r.data() + at, 480, slot.params, 120.0);
        double e = 0.0;
        for (int n = 48000; n < 96000; ++n)
            e += (double) l[(std::size_t) n] * l[(std::size_t) n];
        return 10.0 * std::log10 (e / 48000.0) - 20.0 * std::log10 (amplitude / std::sqrt (2.0));
    };
    const auto open = grOf (glue->slot.params), shut = grOf (closed);
    std::printf ("  Glue ratio 10 at +60 dBFS: reduction %.1f dB with rangeOpen, %.1f dB without\n", open, shut);
    CHECK (open < -75.0 && shut > -61.0 && shut < -55.0);
}

// Round 190y3 (X4): FL's /R render of a project puts a Sawer instance through 4 rate sets before its first note (read with
// Frida in FL's process: the DLL's voice-reset generator at the first note-on is its fresh value after 576 draws); LYNX's
// instance had 1. ChannelDef::engineRev 12 gives FL's 4 (its voices start with FL's phases; the lab render of Sawer Default
// then equals FL's first note at −32 dB); revision 11 and before keep 1, sample for sample.
TEST (engine190y3_sawer_fl_rate_sets_from_revision_12)
{
    using namespace lynx;
    ChannelDef base;
    base.instrument = InstrumentKind::sawer;
    auto c = banks::withPreset (base, 0);
    CHECK (c.has_value());
    if (! c)
        return;
    auto at = [&c] (int rev) {
        auto d = *c;
        d.engineRev = rev;
        return noflnatives190rh::render (d);
    };
    const auto r0 = at (0), r11 = at (11), r12 = at (12);
    CHECK (! r11.empty() && r0 == r11);
    CHECK (r12.size() == r11.size() && r12 != r11);
    const auto a = noflnatives190rh::rms (r11), b = noflnatives190rh::rms (r12);
    std::printf ("  Sawer bank preset 0: rms revision 11 %.4f, revision 12 %.4f\n", a, b);
    CHECK (a > 1e-4 && std::abs (20.0 * std::log10 (b / a)) < 1.5);
}

// Round 190y3 (live-rows §4): Anvil's hidden revision 1 puts the Medium type's EQ before the curve (Live's order, fitted
// on Live's renders); Soft and Hard, and every type at drive 0, are untouched; the Drum Buss translator sets it.
TEST (engine190y3_anvil_revision_1_moves_medium_only)
{
    using namespace lynx;
    namespace an = anvil;
    const auto run = [] (an::Type type, float drive, float rev) {
        auto p = makeEffectSlot (EffectKind::anvilBus).params;
        p[an::drive] = drive;
        p[an::driveType] = an::typeValue (type);
        p[an::revision] = rev;
        an::Engine e;
        e.prepare (48000.0);
        std::vector<float> l (48000), r (48000);
        std::uint32_t s = 12345u;
        for (int n = 0; n < 48000; ++n)
        {
            s = s * 1664525u + 1013904223u;
            l[(std::size_t) n] = r[(std::size_t) n] = 0.5f * ((float) (s >> 8) / 16777216.0f - 0.5f) + 0.4f * std::sin (6.2831853f * 80.0f * (float) n / 48000.0f);
        }
        for (int at = 0; at < 48000; at += 480)
            e.process (l.data() + at, r.data() + at, 480, p.data());
        return l;
    };
    CHECK (run (an::Type::soft, 1.0f, 0.0f) == run (an::Type::soft, 1.0f, 1.0f));
    CHECK (run (an::Type::hard, 1.0f, 0.0f) == run (an::Type::hard, 1.0f, 1.0f));
    CHECK (run (an::Type::medium, 0.0f, 0.0f) == run (an::Type::medium, 0.0f, 1.0f));
    CHECK (run (an::Type::medium, 1.0f, 0.0f) != run (an::Type::medium, 1.0f, 1.0f));
    const auto t = als190ed::translate (als190ek::drumBuss (1.0, 1));
    CHECK (t && t->slot.kind == EffectKind::anvilBus && t->slot.params[an::revision] == 1.0f);
    CHECK (makeEffectSlot (EffectKind::anvilBus).params[an::revision] == 0.0f);
}

// Round 190y3 (live-rows §10): Drift's level against Live's renders (190ei m1: the synth 5.39 dB under Drift's oscillators,
// its noise 4.08 dB over Drift's); above the channel curve's 0 dB the Levels adjustment multiplier carries the rest
TEST (engine190y3_drift_level_matches_live)
{
    using namespace lynx;
    using namespace lynx::alsdev;
    const auto drift = [] (double volume) {
        return "<Drift Id=\"8\">" + als190ek::on() + als190ek::par ("Oscillator1_Type", 0) + als190ek::par ("Oscillator2_Type", 0) +
               als190ek::par ("Filter_Frequency", 20000.0) + als190ek::par ("Envelope1_Attack", 0.001) + als190ek::par ("Mixer_NoiseLevel", 1.0) +
               als190ek::par ("Global_Volume", volume) + "</Drift>";
    };
    for (const auto volume : { 0.3162286282, 1.0 })
    {
        xml::Document doc;
        CHECK (doc.parse (drift (volume)));
        ChannelDef c;
        Notes n;
        CHECK (driftToSynth (doc.root(), c, 120.0, n));
        const auto gain = (double) channelGain (c.volume) * (double) levelAdjustGain (c.misc.levels.volume);
        std::printf ("  Drift Global_Volume %.3f: channel gain %.4f (%.2f dB)\n", volume, gain, 20.0 * std::log10 (gain));
        CHECK (std::abs (20.0 * std::log10 (gain / volume) - 5.39) < 0.02);
        CHECK (std::abs (c.synth.osc[2].level - 0.33613f) < 1e-5f);
    }
}

// Round 190y3 (X4): SimSynth's random-table index after FL's project load (Frida on FL's /R render of the Default and
// BassTounged presets: 780 / 552 at the first note, LYNX's create → state → rate order 696 / 468): revision 12 adds the
// load's draws (+60 before the state, +24 after); revision 11 and before keep LYNX's order, sample for sample.
TEST (engine190y3_simsynth_fl_load_draws_from_revision_12)
{
    using namespace lynx;
    ChannelDef base;
    base.instrument = InstrumentKind::simsynth;
    auto c = banks::withPreset (base, 0);
    CHECK (c.has_value());
    if (! c)
        return;
    std::vector<std::int64_t> a, b;
    simsynth::RefNote note;
    note.release = 4410;
    const std::vector<simsynth::RefNote> notes { note };
    simsynth::renderReference (c->pluginState, notes, 44100.0, 8820, 512, &a, false);
    simsynth::renderReference (c->pluginState, notes, 44100.0, 8820, 512, &b, true);
    CHECK (a.size() == 4 && b.size() == 4 && b[0] == a[0] + 84 && b[1] == a[1]);
    auto at = [&c] (int rev) {
        auto d = *c;
        d.engineRev = rev;
        return noflnatives190rh::render (d);
    };
    // (revision 2 already plays FL's velocity law, round 190om: 2 … 11 render alike)
    const auto r2 = at (2), r11 = at (11), r12 = at (12);
    CHECK (! r11.empty() && r2 == r11);
    CHECK (r12.size() == r11.size() && r12 != r11);
}

// Round 190yu: Live's Glue clamps its input at ±20 (+26 dBFS) and reduces deeper past 11.5 dB (Crest's hidden liveGlue,
// set by the Glue translator: 1, or 0.5 = the clamp only at Range 50 … 60). A 1 kHz sine at +40 dBFS comes out as a
// square (third harmonic about 9.5 dB under the fundamental, as Live's 190cz z3 d404), and without liveGlue as a sine
TEST (engine190yu_glue_input_clamp_and_deeper_law)
{
    using namespace lynx;
    using als190cf::par;
    namespace c = dyn::crest;
    const auto glue = [] (double range) {
        return als190cf::translate ("<GlueCompressor>" + par ("Threshold", -40.0) + par ("Range", range) + par ("Makeup", 0.0) + par ("Attack", 0) +
                                    par ("Ratio", 2) + par ("Release", 0) + par ("DryWet", 1.0) + "</GlueCompressor>");
    };
    const auto g70 = glue (70.0), g50 = glue (50.0), g40 = glue (40.0);
    CHECK (g70 && g50 && g40);
    if (! g70 || ! g50 || ! g40)
        return;
    CHECK (g70->slot.params[(std::size_t) c::liveGlue] == 1.0f && g50->slot.params[(std::size_t) c::liveGlue] == 0.5f
           && g40->slot.params[(std::size_t) c::liveGlue] == 1.0f);
    const auto h3 = [] (const EffectSlot& slot) { // the third harmonic against the fundamental (dB), last 0.5 s
        auto fx = makeEffect (slot);
        fx->prepare (48000.0);
        std::vector<float> l (48000), r (48000);
        for (int n = 0; n < 48000; ++n)
            l[(std::size_t) n] = r[(std::size_t) n] = (float) (100.0 * std::sin (2.0 * 3.14159265358979323846 * 1000.0 * n / 48000.0));
        for (int at = 0; at < 48000; at += 480)
            fx->process (l.data() + at, r.data() + at, 480, slot.params, 120.0);
        double re1 = 0.0, im1 = 0.0, re3 = 0.0, im3 = 0.0;
        for (int n = 24000; n < 48000; ++n)
        {
            const auto w = 2.0 * 3.14159265358979323846 * 1000.0 * n / 48000.0;
            re1 += l[(std::size_t) n] * std::cos (w), im1 += l[(std::size_t) n] * std::sin (w);
            re3 += l[(std::size_t) n] * std::cos (3.0 * w), im3 += l[(std::size_t) n] * std::sin (3.0 * w);
        }
        return 10.0 * std::log10 ((re3 * re3 + im3 * im3 + 1e-30) / (re1 * re1 + im1 * im1 + 1e-30));
    };
    auto off = g70->slot;
    off.params[(std::size_t) c::liveGlue] = 0.0f;
    const auto on = h3 (g70->slot), plain = h3 (off);
    std::printf ("  Glue at +40 dBFS: H3 %.1f dB with liveGlue, %.1f dB without\n", on, plain);
    CHECK (on > -11.0 && on < -8.0 && plain < -40.0);
}
