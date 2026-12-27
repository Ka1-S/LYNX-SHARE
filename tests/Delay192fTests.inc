// Round 192f (discussion #577): the Delay above 192 kHz. Its line held 3 s at 192 kHz whatever the rate, so a longer delay
// read outside it while the tempo moved (a crash) and played too early otherwise. The line now follows the rate, off the
// audio thread, and no length is longer than the line.

namespace delay192f
{
inline lynx::EffectSlot slot (float time, float feedback = 0.0f)
{
    auto s = lynx::makeEffectSlot (lynx::EffectKind::delay);
    s.params[0] = time;
    s.params[1] = feedback;
    s.params[2] = 1.0f;
    s.params[3] = 0.0f;
    s.params[4] = 0.0f;
    return s;
}

// where the echo of a click in the first sample comes out, seconds (-1: nowhere in `seconds`)
inline double echoAt (lynx::Effect& fx, const lynx::EffectSlot& s, double rate, double bpm, double seconds)
{
    constexpr int block = 512;
    std::vector<float> l (block), r (block);
    for (int b = 0; b < (int) (seconds * rate / block); ++b)
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
        if (b == 0)
            l[0] = r[0] = 1.0f;
        fx.process (l.data(), r.data(), block, s.params, bpm);
        for (int i = b == 0 ? 1 : 0; i < block; ++i)
            if (std::abs (l[(std::size_t) i]) > 0.25f)
                return (b * (double) block + i) / rate;
    }
    return -1.0;
}

// a tempo that moves all the time: true when every sample stays finite and within what the feedback allows
inline bool glides (lynx::Effect& fx, const lynx::EffectSlot& s, int blocks)
{
    constexpr int block = 512;
    std::vector<float> l (block), r (block);
    for (int b = 0; b < blocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.1f);
        std::fill (r.begin(), r.end(), 0.1f);
        fx.process (l.data(), r.data(), block, s.params, b % 40 < 20 ? 20.0 : 20.0 + b % 200);
        for (int i = 0; i < block; ++i)
            if (! (std::abs (l[(std::size_t) i]) < 4.0f) || ! (std::abs (r[(std::size_t) i]) < 4.0f))
                return false;
    }
    return true;
}
} // namespace delay192f

TEST (delay192f_keeps_its_time_above_192_khz_and_never_reads_outside_its_line)
{
    using namespace lynx;
    const auto longest = delay192f::slot (1.0f); // 1 bar: 4 s at 60 BPM, held at 2.99 s
    for (const double rate : { 48000.0, 192000.0, 352800.0, 384000.0, 768000.0 })
    {
        auto fx = makeEffect (longest);
        fx->prepare (rate);
        CHECK (fx->holdsRate (rate));
        CHECK (std::abs (delay192f::echoAt (*fx, longest, rate, 60.0, 3.2) - 2.99) < 1.0e-4);
        fx->prepare (rate);
        CHECK (delay192f::glides (*fx, delay192f::slot (1.0f, 0.5f), (int) (rate / 100.0)));
    }
}

TEST (delay192f_prepared_on_the_audio_thread_keeps_its_memory_and_the_next_snapshot_makes_it_again)
{
    using namespace lynx;
    const auto longest = delay192f::slot (1.0f);
    // as a snapshot built before the device opened: made for 44.1 kHz, prepared in place for the device's rate
    auto fx = makeEffect (longest);
    fx->prepare (44100.0);
    CHECK (fx->holdsRate (192000.0));
    fx->prepareInPlace (384000.0);
    CHECK (! fx->holdsRate (384000.0)); // (nothing was allocated)
    CHECK (delay192f::glides (*fx, delay192f::slot (1.0f, 0.5f), 4000));

    for (const bool inside : { false, true }) // alone, and in a container
    {
        Song s;
        s.bpm = 60.0;
        s.mixer = Song::defaultMixer (1);
        auto slot = longest;
        if (inside)
        {
            slot = makeEffectSlot (EffectKind::parallel);
            slot.branches.resize (1);
            slot.branches[0].chain.push_back (longest);
        }
        s.mixer[1].effects = std::vector<EffectSlot> { slot };
        const auto before = RackState::build (s, nullptr, 44100.0);
        const auto usual = RackState::build (s, before.get(), 192000.0);
        const auto high = RackState::build (s, before.get(), 384000.0);
        CHECK (usual->effects[1][0] == before->effects[1][0]); // up to 192 kHz: the running one, as before
        CHECK (high->effects[1][0] != before->effects[1][0]);
        CHECK (high->effects[1][0]->holdsRate (384000.0));
        // the renderer's own way: a snapshot of another rate reaches process()
        auto renderer = std::make_unique<RackRenderer>();
        renderer->prepare (384000.0, 512);
        std::vector<float> l (512), r (512);
        for (int b = 0; b < 8; ++b)
            renderer->process (before.get(), true, 0.0, 512, l.data(), r.data());
        CHECK (! before->effects[1][0]->holdsRate (384000.0));
    }
}
