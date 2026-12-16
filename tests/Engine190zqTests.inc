// Round 190zq (0.1.35 engine part 9): live edits that put a channel in before others keep every other channel's sound
// (item 2: the renderer's per-channel state and the Playlist's audio clips follow their channel by identity)

namespace engine190zq
{
// the 190zk PDC song (two samplers on inserts 1 / 2) + two audio clip channels playing the tone from the Playlist, and a
// slide note on channel B (its keys' properties and slide ticks are per-channel renderer state)
inline lynx::Song audioSong()
{
    using namespace lynx;
    auto s = engine190zk::pdcSong();
    for (int k = 0; k < 2; ++k)
    {
        ChannelDef c;
        c.name = "Audio " + std::to_string (k + 1);
        c.instrument = InstrumentKind::audioClip;
        c.samplePath = "tone.wav";
        c.mixerTrack = 1 + k;
        c.uid = 200 + k;
        s.channels.push_back (c);
        Clip clip;
        clip.kind = ClipKind::audio;
        clip.channel = (int) s.channels.size() - 1;
        clip.track = 3 + k;
        clip.start = (std::int64_t) (k * 2) * (std::int64_t) ticksPerStep;
        clip.length = 24 * (std::int64_t) ticksPerStep;
        s.playlist.push_back (clip);
    }
    Note slide;
    slide.start = 10 * (std::int64_t) ticksPerStep;
    slide.length = 2 * (std::int64_t) ticksPerStep;
    slide.channel = 1;
    slide.key = 74;
    slide.velocity = 0.9f;
    slide.slide = true;
    s.patterns[0].notes.push_back (slide);
    std::stable_sort (s.patterns[0].notes.begin(), s.patterns[0].notes.end(), [] (const Note& x, const Note& y) { return x.start < y.start; });
    return s;
}
} // namespace engine190zq

TEST (engine190zq_channel_put_in_keeps_the_others_sound)
{
    using namespace lynx;
    const auto s0 = engine190zq::audioSong();
    const int swap = 60; // (blocks of 256: 0.35 s, the audio clips sound)
    const auto plain = engine190zk::renderSwap (s0, s0, swap);
    CHECK (issue311::change (plain, issue311::render (s0)) == 0.0); // (a rebuild with no edit goes on bit for bit)
    // the clips are heard: without them the render differs
    {
        auto none = s0;
        none.playlist.erase (std::remove_if (none.playlist.begin(), none.playlist.end(), [] (const Clip& c) { return c.kind == ClipKind::audio; }),
                             none.playlist.end());
        CHECK (issue311::change (plain, engine190zk::renderSwap (none, none, swap)) > 1.0e-3);
    }
    // a silent channel put in first, as the Channel rack's insert does (every audio clip's channel number moves by one)
    auto first = s0;
    {
        auto c = issue311::sampler();
        c.name = "New";
        c.uid = 300;
        c.mixerTrack = 0;
        insertChannel (first, 0, c);
    }
    CHECK (first.channels.size() == s0.channels.size() + 1);
    CHECK (first.playlist.back().channel == s0.playlist.back().channel + 1);
    const auto a = engine190zk::renderSwap (s0, first, swap);
    std::printf ("  channel put in first mid-song, change vs no edit: %.3g\n", issue311::change (plain, a));
    CHECK (a.left == plain.left && a.right == plain.right);
    // a channel moved from the end to the top (A, B and the audio channels all move down one)
    auto moved = s0;
    {
        std::vector<int> order { (int) moved.channels.size() - 1 };
        for (int c = 0; c + 1 < (int) moved.channels.size(); ++c)
            order.push_back (c);
        permuteChannels (moved, order);
    }
    const auto b = engine190zk::renderSwap (s0, moved, swap);
    std::printf ("  last channel moved to the top mid-song, change vs no edit: %.3g\n", issue311::change (plain, b));
    CHECK (b.left == plain.left && b.right == plain.right);
}

// Round 190zq (190zj's Q1, EffectSlot 23): in an imported FL project (flAutomationPpq) Fruity Squeeze is called once per FL
// tick, as FL's mixer calls it: a call whose input is (near-)silent is left untouched, so from the first FL tick after the
// input ends the output is the input again (FL: 0 from its tick 98 in the Default render; LYNX's 512-sample calls rang on to
// the block's end). A LYNX song, and a slot below 23, are called as before.
TEST (engine190zq_squeeze_called_per_fl_tick)
{
    using namespace lynx;
    auto base = issue311::song (issue311::sampler());
    base.mode = PlayMode::song;
    base.channels[0].mixerTrack = 1;
    while (base.mixer.size() < 2)
        base.mixer.emplace_back();
    base.flAutomationPpq = 96;
    // (the song runs on silent for three more bars: an empty pattern's clip at bar 4, so it does not loop the notes)
    base.patterns.emplace_back().lengthTicks = base.patterns[0].lengthTicks;
    {
        Clip rest;
        rest.pattern = 1;
        rest.track = 1;
        rest.start = 3 * base.patterns[0].lengthTicks;
        rest.length = base.patterns[0].lengthTicks;
        base.playlist.push_back (rest);
    }
    auto withSqueeze = [&base] (int rev, int ppq) {
        auto s = base;
        s.flAutomationPpq = ppq;
        auto slot = makeEffectSlot (EffectKind::squeeze);
        slot.engineRev = rev;
        s.mixer[1].effects.push_back (slot);
        return s;
    };
    const auto dry = issue311::render (base, 6.0);
    // the input's last sample above Squeeze's silence test (1e-6) and the first FL tick that starts after it
    std::size_t last = 0;
    for (std::size_t i = 0; i < dry.left.size(); ++i)
        if (std::abs (dry.left[i]) > 1.0e-6f || std::abs (dry.right[i]) > 1.0e-6f)
            last = i;
    const auto spt = issue311::rate * 60.0 / (base.bpm * 96.0);
    std::size_t tickStart = 0;
    for (std::int64_t k = 0; tickStart <= last; ++k)
        tickStart = (std::size_t) std::max (0.0, std::ceil ((double) k * spt - 0.5));
    CHECK (last > 0 && tickStart + 1000 < dry.left.size());
    const auto r23 = issue311::render (withSqueeze (23, 96), 6.0);
    auto untouched = true;
    for (std::size_t i = tickStart; i < dry.left.size() && untouched; ++i)
        untouched = r23.left[i] == dry.left[i] && r23.right[i] == dry.right[i];
    CHECK (untouched);
    // below 23, and in a LYNX song at 23: the calls as before (the same samples)
    const auto r22 = issue311::render (withSqueeze (22, 96), 6.0);
    const auto lynx22 = issue311::render (withSqueeze (22, 0), 6.0);
    const auto lynx23 = issue311::render (withSqueeze (23, 0), 6.0);
    CHECK (lynx22.left == lynx23.left && lynx22.right == lynx23.right);
    std::size_t ring = 0;
    for (std::size_t i = tickStart; i < dry.left.size(); ++i)
        ring += r22.left[i] != dry.left[i] || r22.right[i] != dry.right[i] ? 1 : 0;
    std::printf ("  Squeeze after the input ends: input's last sample %zu, next FL tick %zu; samples still ringing there: rev 22 %zu, rev 23 0\n",
                 last, tickStart, ring);
}
