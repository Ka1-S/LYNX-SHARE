// Round 190zu (0.1.35 engine part 10), lead items.

namespace engine190zu
{
// item 4 (190zq's note: "renderwav single-channel solo renders don't repeat on stretched audio clips"): a song of keep-pitch
// audio clips stretched to the tempo in every warp mode (one through FL's precomputed effects, so its span is stretched,
// as Stroll Up's DEX clips), rendered as renderwav renders: the factories stretch at build time; LYNX_SOLO = the other
// channels muted. `workers` > 0: the channels on a worker pool, as LYNX_THREADS / the app's engine.
inline lynx::Song stretchedClips()
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.bpm = 97.0;
    s.mode = PlayMode::song;
    s.channels.clear();
    s.playlist.clear();
    const StretchMethod modes[] = { StretchMethod::general, StretchMethod::complex, StretchMethod::beats, StretchMethod::tones,
                                    StretchMethod::texture, StretchMethod::transients, StretchMethod::mono };
    int k = 0;
    for (const auto m : modes)
    {
        ChannelDef c;
        c.name = "Clip " + std::to_string (k + 1);
        c.instrument = InstrumentKind::audioClip;
        c.samplePath = "tone.wav";
        c.uid = 400 + k;
        c.sampler.keepPitch = true;
        c.sampler.stretchBeats = 3.0f + 0.25f * (float) k; // (the 2-s tone at 97 bpm: ratios 0.93 … 1.5)
        c.sampler.stretchMethod = m;
        c.sampler.stretchPitch = k == 3 ? -3.0f : 0.0f;
        if (k == 1) // (precomputed effects: the span is cut first, then stretched)
        {
            c.sampler.precompute.normalize = true;
            c.sampler.precompute.fadeOut = 64;
        }
        s.channels.push_back (c);
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = k;
        clip.track = k;
        clip.start = (std::int64_t) k * (std::int64_t) ticksPerStep;
        clip.length = 12 * (std::int64_t) ticksPerStep;
        s.playlist.push_back (clip);
        ++k;
    }
    return s;
}

inline issue311::Rendered renderStretched (const lynx::Song& s, int workers, double seconds = 2.5)
{
    using namespace lynx;
    const int block = 256;
    RackState::Factories f;
    f.samples = [] (const std::string&) { return issue311::tone(); };
    f.stretchedSamples = [&f] (const std::string& p, double ratio, StretchMethod method, double semitones, const StretchMap& map,
                              const StretchOptions& options) -> std::shared_ptr<const SampleData> {
        const auto original = f.samples (p);
        return map.empty() ? timeStretch (*original, ratio, method, semitones, options) : timeStretchMapped (*original, map, method, semitones, options);
    };
    auto state = RackState::build (s, nullptr, issue311::rate, f);
    std::unique_ptr<WorkerPool> pool = workers > 0 ? std::make_unique<WorkerPool> (workers) : nullptr;
    RackRenderer r;
    if (pool != nullptr)
        r.setWorkerPool (pool.get());
    r.prepare (issue311::rate, block);
    const auto blocks = (int) (seconds * issue311::rate / block);
    issue311::Rendered out;
    out.left.resize ((std::size_t) blocks * (std::size_t) block);
    out.right.resize (out.left.size());
    const auto tps = ticksPerSample (s.bpm, issue311::rate);
    for (int b = 0; b < blocks; ++b)
        r.process (state.get(), true, (double) b * block * tps, block, out.left.data() + (std::size_t) b * (std::size_t) block,
                   out.right.data() + (std::size_t) b * (std::size_t) block);
    return out;
}
} // namespace engine190zu

// Item 4: every channel soloed (the others muted, renderwav's LYNX_SOLO) renders the same samples run after run, serial
// and on 3 workers (and serial = workers), and the full mix too. (The note came from round 190zq's gold attribution; on
// this head ~130 renderwav renders of Stroll Up's 39 audio-clip channels, solo and full, serial and LYNX_THREADS=3, with
// 190zq-i2's resampler fallback restored too, all repeated bit for bit: round 190zu HANDOFF item 4.)
TEST (engine190zu_solo_renders_of_stretched_clips_repeat)
{
    using namespace lynx;
    const auto full = engine190zu::stretchedClips();
    const auto a = engine190zu::renderStretched (full, 0);
    double energy = 0.0;
    for (const auto v : a.left)
        energy += (double) v * v;
    CHECK (energy > 1.0); // (the clips are heard)
    CHECK (engine190zu::renderStretched (full, 0).left == a.left);
    const auto w = engine190zu::renderStretched (full, 3);
    CHECK (w.left == a.left && w.right == a.right);
    for (std::size_t solo = 0; solo < full.channels.size(); ++solo)
    {
        auto s = full;
        for (std::size_t c = 0; c < s.channels.size(); ++c)
            s.channels[c].muted = c != solo;
        const auto x = engine190zu::renderStretched (s, 0), y = engine190zu::renderStretched (s, 3), z = engine190zu::renderStretched (s, 3);
        CHECK (x.left == y.left && x.right == y.right);
        CHECK (y.left == z.left && y.right == z.right);
        CHECK (issue311::change (x, a) > 1.0e-3); // (a solo is not the mix)
    }
}

// Round 190zu (found on item 4's trail; audit E-determinism 427611): the tables the DetMath engines share process-wide
// (Braid's sine, Helix's grain window and sinc, Harmor's top fade) were made on first use under the Scope of whoever asked
// first, so the first channel to ask decided every later channel's table: a revision-22 project rendered after a
// revision-23 one in the same process (the app after opening a new song, a test run) read FastMath's table, or two
// channels of different revisions on two workers raced for it. Braid's table is not the same bits both ways (2 of 4097
// points). Now each maths has its own table: the C library's outside a revision-23 scope, FastMath's inside, whoever asks
// first.
TEST (engine190zu_shared_tables_follow_the_readers_maths)
{
    using namespace lynx;
    constexpr double pi = 3.14159265358979323846;
    int library = 0, fast = 0, between = 0;
    for (int i = 0; i <= 4096; ++i)
    {
        const auto lib = (float) std::sin (2.0 * pi * i / 4096.0);
        float own = 0.0f, readFast = 0.0f;
        {
            const detmath::Scope s (true);
            own = (float) dm::sin (2.0 * pi * i / 4096.0);
            readFast = braid::sineTablePoint (i);
        }
        library += braid::sineTablePoint (i) != lib;
        fast += readFast != own;
        between += lib != own;
    }
    CHECK (library == 0);
    CHECK (fast == 0);
    std::printf ("  Braid's sine table: %d of 4097 points differ between the C library and FastMath\n", between);
    // Helix's grain window, read inside and outside a revision-23 scope: each its own maths' values
    for (int i = 0; i <= 1024; ++i)
    {
        float in = 0.0f, inExpected = 0.0f;
        {
            const detmath::Scope s (true);
            in = wt::grainWindow ((float) i / 1024.0f);
            inExpected = (float) (0.5 - 0.5 * dm::cos (2.0 * pi * (double) i / 1024));
        }
        CHECK (in == inExpected);
        CHECK (wt::grainWindow ((float) i / 1024.0f) == (float) (0.5 - 0.5 * std::cos (2.0 * pi * (double) i / 1024)));
    }
}
