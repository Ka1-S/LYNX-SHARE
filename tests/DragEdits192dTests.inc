// Round 192d (PR #427): what is moved while the song plays is heard as if it had been there from the start: a pattern clip, a
// note, an automation point and an audio clip, each dragged ahead of the play head in several steps (a new state each, built from
// the one before as the live engine builds it), with the running delay lines of a latent slot. Bit for bit, never silent.

namespace dragedits192d
{
constexpr int block = 256;

inline lynx::Song song()
{
    using namespace lynx;
    auto s = engine190zk::pdcSong(); // (bar 1: two channels, one behind a latent slot)
    const auto bar = (std::int64_t) s.barTicks();
    const auto step = (std::int64_t) ticksPerStep;
    // bar 2 plays a pattern of its own; bar 3 an audio clip; insert 2's fader is automated over all of it
    s.patterns.push_back (s.patterns[0]);
    s.patterns[1].uid = 0;
    auto second = s.playlist[0];
    second.uid = 0;
    second.pattern = 1;
    second.start = bar;
    s.playlist.push_back (second);
    ChannelDef audio;
    audio.name = "Audio";
    audio.instrument = InstrumentKind::audioClip;
    audio.samplePath = "tone.wav";
    audio.uid = 103;
    audio.mixerTrack = 1;
    s.channels.push_back (audio);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 2;
    clip.track = 1;
    clip.start = 2 * bar;
    clip.length = 8 * step;
    s.playlist.push_back (clip);
    Automation a;
    a.name = "Fader";
    a.target = { AutomationTargetKind::mixerVolume, 2 };
    a.points = { { 0, 0.8f, 0.0f }, { bar, 0.8f, 0.0f }, { bar + 8 * step, 0.3f, 0.0f }, { 2 * bar, 0.8f, 0.0f }, { 4 * bar, 0.8f, 0.0f } };
    s.automations.push_back (a);
    Clip lane;
    lane.kind = ClipKind::automation;
    lane.automation = 0;
    lane.track = 2;
    lane.start = 0;
    lane.length = 4 * bar;
    s.playlist.push_back (lane);
    return s;
}

// plays `steps` one after the other: the first from the start, the next from `swapBlock` on, a new one every fourth block
inline issue311::Rendered play (const std::vector<lynx::Song>& steps, int swapBlock)
{
    using namespace lynx;
    RackState::Factories f;
    f.samples = [] (const std::string&) { return issue311::tone(); };
    f.movePdcLines = true;
    std::vector<std::unique_ptr<const RackState>> states;
    states.push_back (RackState::build (steps[0], nullptr, issue311::rate, f));
    RackRenderer r;
    r.prepare (issue311::rate, block);
    const auto blocks = (int) (8.0 * issue311::rate / block); // (120 BPM: four bars)
    issue311::Rendered out;
    out.left.resize ((std::size_t) blocks * (std::size_t) block);
    out.right.resize (out.left.size());
    const auto tps = ticksPerSample (steps[0].bpm, issue311::rate);
    for (int k = 0; k < blocks; ++k)
    {
        if (k >= swapBlock && (k - swapBlock) % 4 == 0 && states.size() < steps.size())
            states.push_back (RackState::build (steps[states.size()], states.back().get(), issue311::rate, f));
        r.process (states.back().get(), true, (double) k * block * tps, block, out.left.data() + (std::size_t) k * (std::size_t) block,
                   out.right.data() + (std::size_t) k * (std::size_t) block);
    }
    return out;
}

inline double level (const issue311::Rendered& r, double fromSeconds, double toSeconds)
{
    double sum = 0.0;
    const auto from = (std::size_t) (fromSeconds * issue311::rate), to = std::min (r.left.size(), (std::size_t) (toSeconds * issue311::rate));
    for (auto i = from; i < to; ++i)
        sum += (double) r.left[i] * r.left[i];
    return std::sqrt (sum / (double) std::max<std::size_t> (1, to - from));
}
} // namespace dragedits192d

TEST (dragedits192d_an_edit_while_playing_sounds_as_if_it_had_been_there)
{
    using namespace lynx;
    const auto before = dragedits192d::song();
    const auto step = (std::int64_t) ticksPerStep;
    struct Case
    {
        const char* name;
        std::function<void (Song&, int)> move; // (to step 1..6 of the drag)
    };
    const Case cases[] {
        { "pattern clip", [step] (Song& s, int k) { s.playlist[1].start += k * step + k; } },
        { "note", [step] (Song& s, int k) { s.patterns[1].notes.back().key += k; s.patterns[1].notes.back().start -= k * step / 2; } },
        { "automation point", [] (Song& s, int k) { s.automations[0].points[2].value = 0.3f + 0.1f * (float) k; } },
        { "audio clip", [step] (Song& s, int k) { s.playlist[2].start += k * step + k; } },
    };
    const auto plain = dragedits192d::play ({ before }, 0);
    CHECK (dragedits192d::level (plain, 0.0, 2.0) > 1.0e-3);
    CHECK (dragedits192d::level (plain, 4.0, 5.0) > 1.0e-3); // (the audio clip)
    for (const auto& c : cases)
    {
        std::vector<Song> drag { before };
        for (int k = 1; k <= 6; ++k)
        {
            drag.push_back (before);
            c.move (drag.back(), k);
        }
        const auto dragged = dragedits192d::play (drag, 100);            // (from 0.58 s on, in bar 1)
        const auto straight = dragedits192d::play ({ drag.back() }, 0); // (the whole song with it)
        const auto edit = issue311::change (plain, straight), off = issue311::change (straight, dragged);
        std::printf ("  %s dragged while playing: the edit changes the sound by %.3g, dragged against there from the start %.3g\n", c.name, edit, off);
        CHECK (edit > 1.0e-2); // (the edit is heard: else the next line says nothing)
        CHECK (dragged.left == straight.left && dragged.right == straight.right);
        for (double t = 0.0; t < 5.0; t += 1.0)
            CHECK ((dragedits192d::level (dragged, t, t + 1.0) > 1.0e-4) == (dragedits192d::level (straight, t, t + 1.0) > 1.0e-4));
    }
}
