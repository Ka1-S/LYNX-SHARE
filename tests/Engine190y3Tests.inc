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

