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

