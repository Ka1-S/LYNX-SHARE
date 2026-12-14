// Round 190yo (ledger A-Tetra:6.0:905905, "only 8 unit tests"): more of Tetra's (core/FmSynth.h) laws and engine paths
// under test: the additive waves' partials, the quantised sines, the filter types, transpose, the pan law, velocity,
// the voice cap, determinism, block size and sample rate. Uses the helpers of Tetra190hsTests.inc.

namespace tetra190yo
{
// the partial h of a single-cycle wave (its table read at the table's own points)
inline double wavePartial (int wave, int h)
{
    namespace f = lynx::fm;
    std::complex<double> acc {};
    for (int i = 0; i < f::waveTableSize; ++i)
        acc += (double) f::waveValue (wave, (double) i / f::waveTableSize) * std::polar (1.0, -2.0 * 3.14159265358979 * h * i / f::waveTableSize);
    return 2.0 * std::abs (acc) / f::waveTableSize;
}
} // namespace tetra190yo

TEST (tetra190yo_additive_waves_hold_their_partials)
{
    using namespace tetra190yo;
    namespace f = lynx::fm;
    const double pi = 3.14159265358979;
    // the plain sine: one partial
    CHECK (std::fabs (wavePartial (0, 1) - 1.0) < 1e-3 && wavePartial (0, 2) < 1e-4 && wavePartial (0, 3) < 1e-4);
    // Saw n (waves 3…9): the first n partials of a saw, (2/π)/h, nothing above
    const int saws[] { 3, 4, 6, 8, 16, 32, 64 };
    for (int w = 0; w < 7; ++w)
    {
        const auto n = saws[w];
        CHECK (std::fabs (wavePartial (3 + w, 1) - 2.0 / pi) < 2e-3);
        CHECK (std::fabs (wavePartial (3 + w, n) - 2.0 / pi / n) < 2e-3);
        CHECK (wavePartial (3 + w, n + 1) < 1e-3);
    }
    // Square n (waves 11…17): the first n odd partials, (4/π)/h; no even partial
    for (int w = 0; w < 7; ++w)
    {
        const auto top = 2 * saws[w] - 1;
        CHECK (std::fabs (wavePartial (11 + w, 1) - 4.0 / pi) < 2e-3);
        CHECK (std::fabs (wavePartial (11 + w, top) - 4.0 / pi / top) < 2e-3);
        CHECK (wavePartial (11 + w, 2) < 1e-3 && wavePartial (11 + w, top + 2) < 1e-3);
    }
    // Saw D / Square D: every partial (well above 64 here); Triangle: odd partials falling with h²
    CHECK (std::fabs (wavePartial (10, 100) - 2.0 / pi / 100) < 2e-3);
    CHECK (std::fabs (wavePartial (18, 101) - 4.0 / pi / 101) < 2e-3 && wavePartial (18, 100) < 1e-3);
    CHECK (std::fabs (wavePartial (19, 3) - 8.0 / (pi * pi) / 9.0) < 2e-3 && wavePartial (19, 2) < 1e-3);
    // the quantised sines: a sine's fundamental, fewer distinct steps with fewer bits
    std::set<float> steps4, steps8;
    for (int i = 0; i < f::waveTableSize; ++i)
    {
        steps4.insert (f::waveValue (1, (double) i / f::waveTableSize));
        steps8.insert (f::waveValue (2, (double) i / f::waveTableSize));
    }
    CHECK (wavePartial (1, 1) > 0.8 && wavePartial (2, 1) > 0.95);
    CHECK (steps4.size() < steps8.size() && steps8.size() < (std::size_t) f::waveTableSize / 2);
    // every wave stays finite and bounded at any phase
    for (int w = 0; w < f::waveCount; ++w)
        for (int i = 0; i < 997; ++i)
        {
            const auto v = f::waveValue (w, i / 997.0 * 3.0 - 1.0);
            CHECK (std::isfinite (v) && std::fabs (v) < 2.0f);
        }
}

TEST (tetra190yo_filter_types_cut_where_they_should)
{
    using namespace lynx;
    using namespace tetra190hs;
    namespace f = fm;
    const double fs = 48000.0;
    auto s = state();
    s[(std::size_t) op (0, f::op::wave)] = 10.0; // Saw D at 110 Hz: partials all the way up
    const auto dry = render (s, 45, 0.5, -1.0, fs);
    auto low = s;
    low[(std::size_t) f::g::filterOn] = 1.0;
    low[(std::size_t) f::g::filterType] = 0.0;
    low[(std::size_t) f::g::filterFreq] = 300.0;
    const auto lp = render (low, 45, 0.5, -1.0, fs);
    auto high = low;
    high[(std::size_t) f::g::filterType] = 1.0;
    high[(std::size_t) f::g::filterFreq] = 2000.0;
    const auto hp = render (high, 45, 0.5, -1.0, fs);
    const auto at = [&] (const std::vector<float>& x, double hz) { return db (partial (x, 12000, 24000, hz, fs)); };
    // low pass at 300 Hz: the fundamental stays (within 3 dB), the 10th partial falls by more than 20 dB
    CHECK (std::fabs (at (lp, 110.0) - at (dry, 110.0)) < 3.0);
    CHECK (at (lp, 1100.0) < at (dry, 1100.0) - 20.0);
    // high pass at 2 kHz: the other way round
    CHECK (at (hp, 110.0) < at (dry, 110.0) - 20.0);
    CHECK (std::fabs (at (hp, 4400.0) - at (dry, 4400.0)) < 3.0);
    for (const auto* x : { &lp, &hp })
        CHECK (std::all_of (x->begin(), x->end(), [] (float v) { return std::isfinite (v); }));
}

TEST (tetra190yo_transpose_pan_and_velocity)
{
    using namespace lynx;
    using namespace tetra190hs;
    namespace f = fm;
    const double fs = 48000.0;
    auto s = state();
    const auto base = render (s, 69, 0.5, -1.0, fs);
    const auto a440 = partial (base, 12000, 24000, 440.0, fs);
    // transpose +12 st: the note sounds an octave up
    auto up = s;
    up[(std::size_t) f::g::transpose] = 12.0;
    const auto t = render (up, 69, 0.5, -1.0, fs);
    CHECK (partial (t, 12000, 24000, 880.0, fs) > 0.9 * a440 && partial (t, 12000, 24000, 440.0, fs) < a440 * 1e-3);
    // the pan law: constant power, hard left = nothing on the right and +3 dB on the left
    auto left = s;
    left[(std::size_t) f::g::pan] = -1.0;
    const auto l = render (left, 69, 0.5, -1.0, fs);
    const auto rmsL = rms (l, 12000, 24000, 2, 0), rmsR = rms (l, 12000, 24000, 2, 1), centre = rms (base, 12000, 24000, 2, 0);
    CHECK (rmsR < rmsL * 1e-3);
    CHECK (std::fabs (db (rmsL / centre) - 3.0103) < 0.1);
    // velocity: a softer note is quieter (velocity scaling 30 % by default), never louder; at 0 % scaling no change
    const auto soft = render (s, 69, 0.5, -1.0, fs, 0.3f);
    CHECK (rms (soft, 12000, 24000, 2) < rms (base, 12000, 24000, 2) * 0.99);
    auto flat = s;
    flat[(std::size_t) op (0, f::op::velScale)] = 0.0;
    const auto f1 = render (flat, 69, 0.5, -1.0, fs, 1.0f), f2 = render (flat, 69, 0.5, -1.0, fs, 0.3f);
    CHECK (std::fabs (db (rms (f2, 12000, 24000, 2) / rms (f1, 12000, 24000, 2))) < 0.5);
}

TEST (tetra190yo_voice_cap_determinism_block_and_rate)
{
    using namespace lynx;
    using namespace tetra190hs;
    namespace f = fm;
    // the voice chooser: index 0 = one voice; a chord on a capped engine holds at most the cap
    for (const auto [index, cap] : { std::pair { 0.0, 1 }, std::pair { 1.0, 2 }, std::pair { 5.0, 6 } })
    {
        auto s = state();
        s[(std::size_t) f::g::voices] = index;
        f::Engine e;
        e.prepare (48000.0);
        e.setState (s.data());
        std::vector<float> l (512), r (512);
        for (int k = 0; k < 8; ++k)
        {
            e.note (48 + k, 1.0f);
            e.render (l.data(), r.data(), 512, 120.0, -1.0);
            CHECK (e.activeVoices() <= cap);
        }
        CHECK (e.activeVoices() == std::min (cap, 8));
        e.allNotesOff();
        for (int i = 0; i < 40; ++i)
            e.render (l.data(), r.data(), 512, 120.0, -1.0);
        CHECK (e.idle());
    }
    // the same notes render the same samples, whatever the block size (no LFO, no noise: the default patch + FM)
    auto s = state();
    s[(std::size_t) op (1, f::op::on)] = 1.0;
    s[(std::size_t) op (1, f::op::level)] = 0.25;
    f::RefNote a, b;
    a.key = 60;
    a.release = 9000;
    b.start = 3001;
    b.key = 67;
    b.velocity = 0.6f;
    const auto x1 = f::renderReference (s, { a, b }, 48000.0, 24000, 256), x2 = f::renderReference (s, { a, b }, 48000.0, 24000, 256);
    CHECK (x1 == x2);
    const auto x3 = f::renderReference (s, { a, b }, 48000.0, 24000, 64);
    float worst = 0.0f;
    for (std::size_t i = 0; i < x1.size(); ++i)
        worst = std::max (worst, std::fabs (x1[i] - x3[i]));
    CHECK (worst < 1e-3f);
    // the pitch and level do not depend on the sample rate
    const auto r44 = render (state(), 69, 0.5, -1.0, 44100.0), r96 = render (state(), 69, 0.5, -1.0, 96000.0);
    const auto p44 = partial (r44, 11025, 22050, 440.0, 44100.0), p96 = partial (r96, 24000, 48000, 440.0, 96000.0);
    CHECK (p44 > 0.05 && std::fabs (db (p96 / p44)) < 0.2);
}
