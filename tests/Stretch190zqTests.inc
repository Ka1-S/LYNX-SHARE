// Round 190zq-C (0.1.35 engine part 9, B15 time-stretch rows): the pitch track at the attack splice's frames only (exact).

TEST (stretch190zq_pitch_track_at_frames_is_the_whole_tracks)
{
    using namespace lynx;
    // a gliding tone gated on and off, with and without noise hits, at three rates: every asked frame bit for bit as in the
    // whole track, the frames not asked NaN
    int compared = 0, pitched = 0, differ = 0;
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
        for (int v = 0; v < 2; ++v)
        {
            const auto n = (long) (rate * 2.0);
            std::vector<float> x ((std::size_t) n);
            std::uint32_t seed = 190u + (std::uint32_t) v;
            for (long i = 0; i < n; ++i)
            {
                seed = seed * 1664525u + 1013904223u;
                const auto t = (double) i / rate;
                const auto tone = std::sin (2.0 * 3.141592653589793 * (110.0 * (1 + v) + 40.0 * t) * t) * (std::fmod (t, 0.5) < 0.3 ? 0.5 : 0.0);
                const auto hit = std::exp (-30.0 * std::fmod (t, 0.37)) * ((double) (seed >> 8) / 8388608.0 - 1.0) * 0.4;
                x[(std::size_t) i] = (float) (v == 1 ? tone + hit : tone);
            }
            const auto full = warpengine::pitchTrack (x.data(), n, rate);
            std::vector<long> asked;
            for (long k = 0; k < (long) full.semitones.size() + 5; k += 3)
                asked.push_back (k);
            asked.push_back (-1);
            const auto part = warpengine::pitchTrackAt (x.data(), n, rate, asked);
            CHECK (part.hop == full.hop && part.hop == warpengine::pitchTrackHop (rate));
            CHECK (part.semitones.size() == full.semitones.size());
            if (part.semitones.size() != full.semitones.size())
                continue;
            for (std::size_t k = 0; k < full.semitones.size(); ++k)
            {
                const auto a = full.semitones[k], b = part.semitones[k];
                if (k % 3 == 0)
                {
                    ++compared;
                    pitched += std::isnan (a) ? 0 : 1;
                    differ += std::memcmp (&a, &b, sizeof a) != 0 ? 1 : 0;
                }
                else
                    differ += std::isnan (b) ? 0 : 1;
            }
        }
    std::printf ("  pitchTrackAt: %d frames compared (%d pitched), %d differ\n", compared, pitched, differ);
    CHECK (pitched > 100);
    CHECK (differ == 0);
}
