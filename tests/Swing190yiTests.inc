// Round 190yi (notes B43, issue #479 "the swing knob does nothing"): the headless check the issue asked for. An off-beat
// sixteenth (the second 1/16 step) moves half a step later at swing 100 %, in Pattern mode and in Song mode, on the
// real-time path and with render-ahead (bit-exact with it); a channel's Swing mix at 0 % keeps it straight, and a note
// on the beat or on an eighth never moves (FL's rule). The reporter's project (TESTBEAT.lynx, 12-09) has every drum
// channel's Swing mix at 0 % and every drum note on an eighth: swing cannot be heard there in FL either.

namespace sw190yi
{
using namespace lynx;

Song makeSong (bool songMode, float swing, double beat, float swingMix = 1.0f)
{
    Song s;
    s.bpm = 120.0;
    s.swing = swing;
    s.mixer = Song::defaultMixer (2);
    ChannelDef ch;
    ch.name = "Hat";
    ch.instrument = InstrumentKind::synth;
    ch.volume = 0.8f;
    ch.mixerTrack = 1;
    ch.swingMix = swingMix;
    s.channels.push_back (ch);
    auto& p = s.patterns.emplace_back();
    p.notes.push_back (ra190gq::note (0, beat, 0.05, 72, 0.9f));
    if (songMode)
    {
        Clip clip;
        clip.pattern = 0;
        clip.track = 0;
        clip.start = 0;
        clip.length = 4 * ppq;
        s.playlist.push_back (clip);
        s.mode = PlayMode::song;
    }
    else
        s.mode = PlayMode::pattern;
    return s;
}

int onset (const std::vector<float>& l)
{
    for (std::size_t i = 0; i < l.size(); ++i)
        if (std::abs (l[i]) > 1.0e-4f)
            return (int) i;
    return -1;
}

// the onset on the real-time path; `ahead`: the same with render-ahead, and whether both are bit-exact
int render (const Song& song, bool& exact)
{
    const int blocks = 44100 / 64; // 1 s = two beats at 120 BPM
    std::vector<float> l0, r0, l1, r1;
    ra190gq::renderPlain (song, blocks, 64, 0.0, 0, l0, r0);
    ra190gq::AheadRig rig (song, 0, {});
    ra190gq::Callback cb (song, 64, 0.0);
    cb.run (blocks, l1, r1, [&] (double start, int n, double tps, float* a, float* b, int) { rig.block (cb, start, n, tps, a, b); });
    exact = ra190gq::same (l0, l1) && ra190gq::same (r0, r1);
    return onset (l0);
}
} // namespace sw190yi

TEST (swing190yi_offbeat_sixteenth_moves_in_both_modes_and_with_render_ahead)
{
    using namespace sw190yi;
    const int step = 44100 / 8;       // a sixteenth at 120 BPM: 1/8 s
    const int half = step / 2;        // swing 100 %: half a step later
    for (const auto songMode : { false, true })
    {
        bool exact = false;
        const auto straight = render (makeSong (songMode, 0.0f, 0.25), exact);
        CHECK (exact);
        const auto swung = render (makeSong (songMode, 1.0f, 0.25), exact);
        CHECK (exact);
        const auto halfSwing = render (makeSong (songMode, 0.5f, 0.25), exact);
        CHECK (exact);
        const auto mixOff = render (makeSong (songMode, 1.0f, 0.25, 0.0f), exact);
        CHECK (exact);
        const auto eighth = render (makeSong (songMode, 1.0f, 0.5), exact);
        const auto eighthStraight = render (makeSong (songMode, 0.0f, 0.5), exact);
        CHECK (std::abs (straight - step) <= 64);
        CHECK (std::abs (swung - straight - half) <= 64);         // 100 %: half a step
        CHECK (std::abs (halfSwing - straight - half / 2) <= 64); // 50 %: a quarter step
        CHECK (mixOff == straight);                               // Swing mix 0 %: straight
        CHECK (eighth == eighthStraight && eighth > 0);           // an eighth never moves
        if (std::abs (swung - straight - half) > 64)
            std::printf ("  swing190yi: %s mode: straight %d, swung %d, half %d, mix off %d, eighth %d / %d\n", songMode ? "Song" : "Pattern", straight,
                         swung, halfSwing, mixOff, eighth, eighthStraight);
    }
}
