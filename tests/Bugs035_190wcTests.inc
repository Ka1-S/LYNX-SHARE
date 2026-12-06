// Round 190wc (0.1.35 first bug fixes): #446 Playlist track mute / solo heard at once during playback, #457 the wheel
// setting on every fader and knob, #459 / #460 the pinned actions' overflow menu and list, #455 Simple's Add › instrument.

namespace bugs190wc
{
// one audio clip per track, each on its own channel: a DC of 0.25 (track 0) and 0.125 (track 1), 4 bars long
struct Rig
{
    lynx::Song song;
    double rate = 48000.0, tps = 0.0, tick = 0.0;
    std::shared_ptr<const lynx::RackState> state;
    lynx::RackRenderer renderer;
    std::vector<float> l = std::vector<float> (256), r = std::vector<float> (256);
    lynx::RackState::Factories factories;

    explicit Rig (int tracks = 2)
    {
        song.bpm = 120.0;
        song.mode = lynx::PlayMode::song;
        song.mixer = lynx::Song::defaultMixer (tracks);
        song.patterns.emplace_back();
        for (int t = 0; t < tracks; ++t)
        {
            lynx::ChannelDef c;
            c.instrument = lynx::InstrumentKind::audioClip;
            c.samplePath = t == 0 ? "dc25" : "dc125";
            c.volume = 1.0f;
            c.mixerTrack = t + 1;
            song.channels.push_back (c);
            lynx::Clip clip;
            clip.kind = lynx::ClipKind::audio;
            clip.channel = t;
            clip.track = t;
            clip.length = lynx::ppq * 16;
            song.playlist.push_back (clip);
        }
        song.playlistTracks.resize (8);
        factories.samples = [] (const std::string& path) {
            auto d = std::make_shared<lynx::SampleData>();
            d->sampleRate = 48000.0;
            d->left.assign (48000 * 10, path == "dc25" ? 0.25f : 0.125f);
            return std::shared_ptr<const lynx::SampleData> (d);
        };
        tps = lynx::ticksPerSample (song.bpm, rate);
        renderer.prepare (rate, 256);
        rebuild();
    }
    void rebuild() { state = lynx::RackState::build (song, state.get(), rate, factories); }
    // plays `blocks` blocks; the left output's last sample
    float play (int blocks)
    {
        for (int b = 0; b < blocks; ++b, tick += 256 * tps)
            renderer.process (state.get(), true, tick, 256, l.data(), r.data());
        return l.back();
    }
};
} // namespace bugs190wc

// #446: a Playlist track muted while its audio clip plays goes silent at once (within the declick), and comes back mid-way
// when it is unmuted, without a stop and a start (the Mixer's mute already did)
TEST (bugs190wc_446_playlist_track_mute_is_heard_at_once)
{
    bugs190wc::Rig rig;
    const auto both = rig.play (40);
    CHECK (both > 0.2f); // (the two clips' levels through Master, whatever the law: more than either alone)
    rig.song.playlistTracks[0].muted = true;
    rig.rebuild();
    const auto muted = rig.play (8); // (8 blocks = 43 ms: past any declick)
    rig.song.playlistTracks[0].muted = false;
    rig.rebuild();
    const auto back = rig.play (8);
    // a fresh rig with track 0 muted from the start: what the muted state sounds like
    bugs190wc::Rig only1;
    only1.song.playlistTracks[0].muted = true;
    only1.rebuild();
    const auto alone = only1.play (48);
    CHECK (alone > 0.0f && alone < both - 0.05f);
    CHECK (std::abs (muted - alone) < 1.0e-4f);
    CHECK (std::abs (back - both) < 1.0e-4f);
}

// #446: solo (FL's: every other track muted), a clip muted with the Mute tool, and the unmute that brings a clip back while
// its voice is still fading (it must sound again, not stay silent)
TEST (bugs190wc_446_solo_and_clip_mute_follow_at_once)
{
    bugs190wc::Rig rig;
    const auto both = rig.play (40);
    bugs190wc::Rig only0;
    only0.song.playlistTracks[1].muted = true;
    only0.rebuild();
    const auto alone0 = only0.play (48);
    // solo track 0 (track 1 muted): only track 0 is heard
    rig.song.playlistTracks[1].muted = true;
    rig.rebuild();
    CHECK (std::abs (rig.play (8) - alone0) < 1.0e-4f);
    // back to both, then track 0's clip muted with the Mute tool
    rig.song.playlistTracks[1].muted = false;
    rig.rebuild();
    CHECK (std::abs (rig.play (8) - both) < 1.0e-4f);
    rig.song.playlist[0].muted = true;
    rig.rebuild();
    const auto clipMuted = rig.play (8);
    CHECK (clipMuted < both - 0.05f && clipMuted > 0.0f);
    // muted and un-muted again within one block (the voice still fading out): it sounds again
    rig.song.playlist[0].muted = false;
    rig.rebuild();
    rig.play (8);
    rig.song.playlist[0].muted = true;
    rig.rebuild();
    rig.play (1);
    rig.song.playlist[0].muted = false;
    rig.rebuild();
    CHECK (std::abs (rig.play (8) - both) < 1.0e-4f);
    // and the clip goes on from where the song is, as a start there plays it (its file 10 s of DC: the level is the same)
    CHECK (rig.renderer.scheduledNotesSounding() == 0);
}

// #446: a snapshot the renderer never played (two edits in a row) still leaves it right: the mutes are compared with
// what it played last, not with the snapshot the new one was built from
TEST (bugs190wc_446_mute_edits_in_a_row)
{
    bugs190wc::Rig rig;
    const auto both = rig.play (40);
    rig.song.playlistTracks[0].muted = true;
    rig.rebuild(); // (never played)
    rig.song.playlistTracks[0].muted = false;
    rig.rebuild();
    CHECK (std::abs (rig.play (8) - both) < 1.0e-4f); // nothing stopped, nothing doubled
    rig.song.playlistTracks[0].muted = true;
    rig.rebuild();
    rig.song.playlistTracks[1].muted = true;
    rig.rebuild();
    const auto none = rig.play (8);
    CHECK (std::abs (none) < 1.0e-6f);
    // stopped and started again: as before (a start resumes what plays)
    rig.song.playlistTracks[0].muted = false;
    rig.song.playlistTracks[1].muted = false;
    rig.rebuild();
    CHECK (std::abs (rig.play (8) - both) < 1.0e-4f);
}

// #446 with render-ahead (on by default): the audio clip's channel renders ahead of the song position; a mute is heard
// within the window and the unmute too
TEST (bugs190wc_446_mute_with_render_ahead)
{
    using namespace lynx;
    bugs190wc::Rig base;
    auto song = base.song;
    song.bpm = 128.0;
    const int blocks = 600, window = 1024, editAt = 200, againAt = 300;
    ra190gq::AheadRig rig (song, 0, { 1 }, window); // (channel 1 played live: channel 0, the clip of track 0, renders ahead)
    rig.exchange.publish (RackState::build (song, nullptr, 44100.0, base.factories));
    ra190gq::Callback cb (song, 64, 0.0);
    std::vector<float> l, r;
    float before = 0.0f, during = 0.0f, after = 0.0f;
    int quietFrom = -1, backFrom = -1;
    cb.beforeBlock = [&] (int k) {
        if (k == editAt || k == againAt)
        {
            auto edited = song;
            edited.playlistTracks[0].muted = k == editAt;
            rig.exchange.publish (RackState::build (edited, rig.ahead.currentState(), 44100.0, base.factories));
        }
    };
    cb.run (blocks, l, r, [&] (double start, int n, double tps, float* a, float* b, int k) {
        std::this_thread::sleep_for (std::chrono::microseconds (100));
        rig.block (cb, start, n, tps, a, b);
        const auto v = a[n - 1];
        if (k == editAt - 1)
            before = v;
        if (k > editAt && quietFrom < 0 && v < before - 0.05f)
            quietFrom = k;
        if (k == againAt - 1)
            during = v;
        if (k > againAt && backFrom < 0 && v > during + 0.05f)
            backFrom = k;
        if (k == blocks - 1)
            after = v;
    });
    std::printf ("  render-ahead: the mute heard after %d blocks, the unmute after %d (64 samples; window %d)\n", quietFrom - editAt,
                 backFrom - againAt, window);
    CHECK (before > 0.2f && during > 0.0f && during < before - 0.05f);
    CHECK (quietFrom > editAt && quietFrom - editAt <= window / 64 + 2);
    CHECK (backFrom > againAt && backFrom - againAt <= window / 64 + 2);
    CHECK (std::abs (after - before) < 1.0e-3f);
}

// Quality audit 190we (B4-1): FL's demo "Astes - Bien Duro" has a lone surrogate (0xD83D, an emoji cut in half) in its
// comment; it became bytes that are not UTF-8 and the project could not be saved. FL's UTF-16 text: U+FFFD for it; and
// any text the .lynx writer gets is made valid UTF-8 (core/Utf8Clean.h).
TEST (bugs190wc_utf16_lone_surrogate_and_utf8_clean)
{
    using namespace lynx;
    const auto le = [] (std::initializer_list<std::uint16_t> units) {
        std::vector<std::uint8_t> b;
        for (auto u : units)
            b.push_back ((std::uint8_t) (u & 0xff)), b.push_back ((std::uint8_t) (u >> 8));
        return b;
    };
    const auto lone = le ({ 'H', 'i', ' ', 0xD83D, ' ', '!', 0 });
    const auto text = flp::textFromUtf16 (lone);
    CHECK (text == "Hi \xEF\xBF\xBD !");
    CHECK (utf8clean::isValid (text));
    const auto pair = le ({ 0xD83D, 0xDE00, 0 }); // a whole emoji stays itself
    CHECK (flp::textFromUtf16 (pair) == "\xF0\x9F\x98\x80");
    const auto lowFirst = le ({ 0xDE00, 'a', 0 });
    CHECK (flp::textFromUtf16 (lowFirst) == "\xEF\xBF\xBD" "a");
    const auto highAtEnd = le ({ 'a', 0xD83D });
    CHECK (flp::textFromUtf16 (highAtEnd) == "a\xEF\xBF\xBD");
    // the writer's side
    CHECK (utf8clean::valid ("plain ascii") == "plain ascii");
    CHECK (utf8clean::valid ("caf\xC3\xA9 \xF0\x9F\x98\x80") == "caf\xC3\xA9 \xF0\x9F\x98\x80");
    CHECK (utf8clean::valid (std::string ("a\xED\xA0\xBD" "b")) == "a\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD" "b"); // (an encoded surrogate)
    CHECK (utf8clean::valid ("\xC0\xAF") == "\xEF\xBF\xBD\xEF\xBF\xBD"); // (overlong)
    CHECK (utf8clean::valid ("x\xE2\x82") == "x\xEF\xBF\xBD\xEF\xBF\xBD"); // (cut at the end)
    CHECK (utf8clean::valid ("\xF4\x90\x80\x80") == "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"); // (above U+10FFFF)
    CHECK (utf8clean::isValid (utf8clean::valid ("\xFF\xFE\x80 ok")));
}
