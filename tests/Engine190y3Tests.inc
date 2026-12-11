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

