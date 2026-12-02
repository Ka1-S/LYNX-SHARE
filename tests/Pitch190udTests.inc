// Round 190ud (issue #375, HalanoSiblee): the channel's PITCH reaches what already sounds (FL 2026 /R renders of a PITCH
// step: a Sampler note and an audio clip jump at the step, no glide; docs/analise/REA_rodada190ud.md). The rack is
// rendered block by block and the knob moved between two blocks, as an edit does.

namespace pitch190ud
{
using namespace lynx;

// cents from 440 Hz in [from, from + n) by interpolated upward zero crossings (9999: too few)
inline double centsAt (const std::vector<float>& x, int from, int n)
{
    std::vector<double> t;
    for (int i = std::max (0, from); i + 1 < std::min ((int) x.size(), from + n); ++i)
        if (x[(std::size_t) i] <= 0.0f && x[(std::size_t) i + 1] > 0.0f)
            t.push_back (i + (double) x[(std::size_t) i] / ((double) x[(std::size_t) i] - (double) x[(std::size_t) i + 1]));
    if (t.size() < 4)
        return 9999.0;
    return 1200.0 * std::log2 ((double) (t.size() - 1) * 48000.0 / (t.back() - t.front()) / 440.0);
}

// 2 s of a channel playing a 4 s 440 Hz sine (a Sampler note at `key`, or an audio clip, with `clipPitch` of its own),
// its PITCH knob moved by `knob` semitones between the blocks around 1 s
inline std::vector<float> render (bool clip, bool keep, int key, float clipPitch, float knob)
{
    auto data = std::make_shared<SampleData>();
    const int total = 48000 * 4;
    data->sampleRate = 48000.0;
    data->left.resize ((std::size_t) total);
    data->right.resize ((std::size_t) total);
    for (int i = 0; i < total; ++i)
        data->left[(std::size_t) i] = data->right[(std::size_t) i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 440.0 * i / 48000.0);
    Song song;
    song.bpm = 120.0;
    song.mixer = Song::defaultMixer (1);
    ChannelDef ch;
    ch.instrument = clip ? InstrumentKind::audioClip : InstrumentKind::sampler;
    ch.samplePath = "/pitch190ud/sine.wav";
    ch.mixerTrack = 1;
    ch.sampler.keepPitch = keep;
    song.channels.push_back (ch);
    if (clip)
    {
        Clip c;
        c.kind = ClipKind::audio;
        c.channel = 0;
        c.length = 8 * ppq;
        c.pitch = clipPitch;
        song.playlist.push_back (c);
    }
    else
    {
        auto& p = song.patterns.emplace_back();
        p.lengthTicks = 16 * ppq;
        p.notes.push_back ({ 0, 8 * ppq, 0, key, 0.8f });
        Clip c;
        c.kind = ClipKind::pattern;
        c.pattern = 0;
        c.length = 16 * ppq;
        song.playlist.push_back (c);
    }
    song.mode = PlayMode::song;
    const auto provide = [&] (const std::string&) { return std::shared_ptr<const SampleData> (data); };
    std::shared_ptr<const RackState> state = RackState::build (song, nullptr, 48000.0, provide);
    RackRenderer renderer;
    renderer.prepare (48000.0, 512);
    const auto tps = ticksPerSample (song.bpm, 48000.0);
    std::vector<float> out, l (512), r (512);
    for (int pos = 0; pos < 96000; pos += 512)
    {
        if (pos == 48128 && knob != 0.0f) // (block 94 starts at 48128 samples: the move lands just after 1 s)
        {
            song.channels[0].sampler.pitch += knob;
            state = RackState::build (song, state.get(), 48000.0, provide);
        }
        renderer.process (state.get(), true, pos * tps, 512, l.data(), r.data());
        out.insert (out.end(), l.begin(), l.end());
    }
    return out;
}
} // namespace pitch190ud

// an audio clip follows the channel's PITCH while it plays (LYNX ignored it until a seek); a Sampler note did already
TEST (pitch190ud_a_playing_audio_clip_follows_the_channel_pitch)
{
    using namespace pitch190ud;
    const auto clip = render (true, false, 60, 0.0f, 2.0f);
    CHECK (std::abs (centsAt (clip, 40000, 4096)) < 1.0);
    CHECK (std::abs (centsAt (clip, 48128 + 512, 4096) - 200.0) < 1.0); // (one block after the move)
    const auto note = render (false, false, 60, 0.0f, 2.0f);
    CHECK (std::abs (centsAt (note, 48128 + 512, 4096) - 200.0) < 1.0);
    // nothing moves: exactly what it played before
    const auto a = render (true, false, 60, 0.0f, 0.0f), b = render (true, false, 60, 0.0f, 0.0f);
    CHECK (a == b);
    CHECK (std::abs (centsAt (a, 48128 + 512, 4096)) < 1.0);
}

// a voice on its pitch shifter (keep length) hears the move at once: its shifter starts again where the voice is (before,
// the move came out after the shifter's ~100 ms latency); an audio clip with a pitch of its own (its own shifter) too
TEST (pitch190ud_a_shifted_voice_hears_the_move_within_a_block)
{
    using namespace pitch190ud;
    // (the restarted shifter settles within a few cents in its first blocks: ±5 cents one block after the move, exact
    // ±1 cent 10 blocks after; before, the old pitch played on for 120-160 ms)
    const auto keep = render (false, true, 67, 0.0f, 2.0f);
    CHECK (std::abs (centsAt (keep, 40000, 4096) - 700.0) < 2.0);
    const auto keepAfter = centsAt (keep, 48128 + 512, 2048), keepLater = centsAt (keep, 48128 + 10 * 512, 4096);
    if (std::abs (keepAfter - 900.0) >= 5.0 || std::abs (keepLater - 900.0) >= 1.0)
        std::printf ("  keep length: %.1f cents one block after the move, %.1f ten blocks after\n", keepAfter, keepLater);
    CHECK (std::abs (keepAfter - 900.0) < 5.0);
    CHECK (std::abs (keepLater - 900.0) < 1.0);
    const auto own = render (true, false, 60, 3.0f, 2.0f);
    CHECK (std::abs (centsAt (own, 40000, 4096) - 300.0) < 2.0);
    const auto ownAfter = centsAt (own, 48128 + 512, 2048), ownLater = centsAt (own, 48128 + 10 * 512, 4096);
    if (std::abs (ownAfter - 500.0) >= 5.0 || std::abs (ownLater - 500.0) >= 1.0)
        std::printf ("  clip with its own pitch: %.1f cents one block after the move, %.1f ten blocks after\n", ownAfter, ownLater);
    CHECK (std::abs (ownAfter - 500.0) < 5.0);
    CHECK (std::abs (ownLater - 500.0) < 1.0);
}

// the Sampler page's time-stretching PITCH: while dragged it stays in Resample (a sounding note follows it), the end of the
// drag switches Resample to keep length (FL's StretchTimeWheelRelease); a notch / typed value switches at once (as before)
TEST (pitch190ud_the_stretch_pitch_switches_the_mode_when_the_drag_ends)
{
    using namespace lynx;
    SamplerSettings s;
    samplerpage::turnStretchPitch (s, 300, false);
    CHECK (! s.keepPitch && s.flStretchPitch == 300 && std::abs (s.pitch - 3.0f) < 1.0e-5f);
    samplerpage::turnStretchPitch (s, 500, false);
    CHECK (! s.keepPitch && s.flStretchPitch == 500 && std::abs (s.pitch - 5.0f) < 1.0e-5f);
    samplerpage::releaseStretchPitch (s);
    CHECK (s.keepPitch && s.stretchMethod == StretchMethod::general && s.flStretchMode == 5);
    SamplerSettings back;
    samplerpage::turnStretchPitch (back, 200, false);
    samplerpage::turnStretchPitch (back, 0, false);
    samplerpage::releaseStretchPitch (back); // (back at 0: the mode stays)
    CHECK (! back.keepPitch);
    SamplerSettings notch;
    samplerpage::turnStretchPitch (notch, 100); // (a notch: at once)
    CHECK (notch.keepPitch);
}
