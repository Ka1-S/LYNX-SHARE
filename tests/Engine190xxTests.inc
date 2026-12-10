// Round 190xx (0.1.35, engine parity batch B4 part 3): an audio clip sliced while it plays, the Ogun / Autogun bank data,
// the song end in renders, the export's latency trim.

namespace engine190xx
{
// smallbugs190sr's sine clip (16 beats at 120 BPM) rendered from tick 0; at `swapFrame` (a block start) the song becomes
// `edited`, built from the playing state as a live edit is (the instruments and their voices kept)
inline std::vector<float> renderSwap (const lynx::Song& s, const lynx::Song& edited, int frames, int swapFrame)
{
    auto provider = [] (const std::string&) {
        auto d = std::make_shared<lynx::SampleData>();
        d->left.resize (48000 * 10);
        for (std::size_t i = 0; i < d->left.size(); ++i)
            d->left[i] = 0.5f * (float) std::sin (2.0 * 3.14159265358979323846 * 220.05 * (double) i / 48000.0);
        d->sampleRate = 48000.0;
        return std::shared_ptr<const lynx::SampleData> (d);
    };
    auto state = lynx::RackState::build (s, nullptr, 48000.0, provider);
    std::unique_ptr<const lynx::RackState> next;
    lynx::RackRenderer r;
    r.prepare (48000.0, 512);
    std::vector<float> all, l (512), rr (512);
    const auto tps = lynx::ticksPerSample (s.bpm, 48000.0);
    const lynx::RackState* now = state.get();
    for (int done = 0; done < frames; done += 512)
    {
        if (done == swapFrame)
        {
            next = lynx::RackState::build (edited, now, 48000.0, provider);
            now = next.get();
        }
        r.process (now, true, done * tps, 512, l.data(), rr.data());
        all.insert (all.end(), l.begin(), l.end());
    }
    all.resize ((std::size_t) frames);
    return all;
}
} // namespace engine190xx

TEST (engine190xx_probe_slice_playing_clip)
{
    using namespace lynx;
    using namespace smallbugs190sr;
    const auto whole = sineSong();
    const auto frames = 48000 * 8;
    const auto before = render (whole, frames);
    for (const auto cutSeconds : { 5.0, 2.0 })
    {
        const auto cutAt = (std::int64_t) (cutSeconds * 2 * ppq);
        auto s = whole;
        s.playlist.push_back (splitClip (s.playlist[0], cutAt));
        clipops::updateCrossfades (s);
        const int swap = 512 * 281; // ~3.0 s
        const auto after = engine190xx::renderSwap (whole, s, frames, swap);
        std::printf ("slice at %.1f s (swap at %.2f s): maxDiff %.6f, peak after swap %.4f, peak 6-7 s %.4f\n", cutSeconds, swap / 48000.0,
                     maxDiff (before, after, 0, frames), peak (after, swap, swap + 4800), peak (after, 48000 * 6, 48000 * 7));
        auto d = whole;
        d.playlist.clear();
        const auto del = engine190xx::renderSwap (whole, d, frames, swap);
        std::printf ("deleted: peak 0.1 s after swap %.4f\n", peak (del, swap + 4800, swap + 9600));
    }
}
