// Round 190wr (0.1.35 fix batch 4: audit W2's tool and engine gaps). Included after AutoTime190tkTests.inc and
// StemPass190gjTests.inc (their rigs are used here).

// Item 1 (W2 X1, D-freeze GAP-01): a freeze stem plays in the pieces the song plays in. FL projects cut their pieces on
// FL's ticks where any automation clip changes (round 190tk); the freeze render took the other channels' automation
// away and lost those cuts, and Harmless / 3x Osc noise made other samples in other pieces (Thief: frozen mix -2.5 dB).
TEST (bugs190wr_freeze_stem_keeps_the_songs_fl_tick_cuts)
{
    using namespace at190tk;
    // an imported FL song (96 PPQ) whose only automation moves another channel's volume
    Rig rig (96, 120.0, ramp, 0.0, 4.0);
    rig.song.channels.emplace_back().name = "Other";
    rig.song.automations[0].target = { lynx::AutomationTargetKind::channelVolume, 1 };
    const auto songState = lynx::RackState::build (rig.song, nullptr, 44100.0);
    CHECK (! songState->flChangeTicks.empty());

    auto stem = rig.song;
    lynx::freeze::lighten (stem, 0);
    CHECK (stem.automations[0].target.kind == lynx::AutomationTargetKind::none && stem.automations[0].cutsOnly);
    const auto stemState = lynx::RackState::build (stem, nullptr, 44100.0);
    CHECK (stemState->flChangeTicks == songState->flChangeTicks);

    // a clip whose target was removed in the project itself never cut (as before), and the flag is not saved
    auto unbound = rig.song;
    unbound.automations[0].target = {};
    CHECK (lynx::RackState::build (unbound, nullptr, 44100.0)->flChangeTicks.empty());
    lynx::Automation a;
    a.target = { lynx::AutomationTargetKind::mixerVolume, 0 };
    lynx::takeTargetAway (a);
    CHECK (a.cutsOnly && a.target.kind == lynx::AutomationTargetKind::none);
    lynx::Automation none;
    lynx::takeTargetAway (none);
    CHECK (! none.cutsOnly);
    CHECK (! lynx::ProjectFile::toJson (stem, false).contains ("cutsOnly"));
}

// Item 1: the bounce / stem render of an insert keeps the song's pieces when the Master's automation is the only one
TEST (bugs190wr_bounce_song_keeps_chunks_and_cuts_of_master_automation)
{
    using namespace at190tk;
    Rig rig (96, 120.0, ramp, 0.0, 4.0); // (the Master's fader is the song's only automation)
    rig.song.channels[0].mixerTrack = 1;
    const auto songState = lynx::RackState::build (rig.song, nullptr, 44100.0);
    const auto bounce = lynx::makeBounceSong (rig.song, 1);
    CHECK (bounce.automations[0].target.kind == lynx::AutomationTargetKind::none);
    const auto bounceState = lynx::RackState::build (bounce, nullptr, 44100.0);
    CHECK (bounceState->hasAutomation == songState->hasAutomation && bounceState->hasAutomation);
    CHECK (bounceState->flChangeTicks == songState->flChangeTicks);
}

// Item 2 (W2 X6): a controller on an insert and the Master's automation no longer send every stem to a render of its
// own: the one render's taps equal each stem's own render, sample for sample
TEST (bugs190wr_split_render_with_a_controller_and_master_automation)
{
    auto s = s190gj::song();
    s.automations.clear(); // the Master's fader is the only automation
    lynx::Automation masterFader;
    masterFader.target = { lynx::AutomationTargetKind::mixerVolume, 0 };
    masterFader.points = { { 0, 0.8f, 0.0f }, { 8 * lynx::ppq, 0.3f, 0.0f } };
    s.automations.push_back (masterFader);
    for (auto& c : s.playlist)
        if (c.kind == lynx::ClipKind::automation)
            c.automation = 0;
    // a Peak Controller on the snare's insert (3) pumps the hat's insert (1) fader, live
    auto peak = lynx::makeEffectSlot (lynx::EffectKind::peakController);
    s.mixer[3].effects.push_back (peak);
    lynx::Automation link;
    link.source.track = 3;
    link.source.slot = (int) s.mixer[3].effects.size() - 1;
    link.target = { lynx::AutomationTargetKind::mixerVolume, 1 };
    s.automations.push_back (link);

    const std::vector<int> channels (s.channels.size(), 0);
    std::vector<std::vector<int>> slots (s.mixer.size());
    for (std::size_t t = 0; t < s.mixer.size(); ++t)
        slots[t].assign (s.mixer[t].effects.size(), 0);
    constexpr int blocks = 420;
    std::vector<lynx::exportopts::StemTap> plans;
    std::vector<int> stems;
    lynx::RackRenderer::RenderTaps taps;
    taps.capacity = 512;
    taps.wanted.assign (s.mixer.size(), 0);
    taps.data.assign (s.mixer.size(), std::vector<float> (1024, 0.0f));
    taps.wanted[0] = 1;
    for (int t = 1; t < (int) s.mixer.size(); ++t)
    {
        auto p = lynx::exportopts::planStemTap (s, t, channels, slots, s190gj::rate);
        if (! p.ok)
            std::printf ("  insert %d: own render (%s)\n", t, p.why.c_str());
        if (p.ok)
        {
            plans.push_back (p);
            stems.push_back (t);
            for (const auto& in : p.inputs)
                taps.wanted[(std::size_t) in.track] = 1;
        }
    }
    CHECK (stems.size() == 7); // (all seven in the one render)
    std::vector<lynx::exportopts::StemMixer> mixers;
    for (const auto& p : plans)
        mixers.emplace_back (p);
    std::vector<std::vector<float>> made (stems.size(), std::vector<float> ((std::size_t) blocks * 1024));
    s190gj::render (s, blocks, &taps, [&] (int b) {
        for (std::size_t k = 0; k < stems.size(); ++k)
        {
            std::vector<const float*> l, r;
            for (const auto& in : plans[k].inputs)
            {
                l.push_back (taps.left (in.track));
                r.push_back (taps.right (in.track));
            }
            auto* out = made[k].data() + (std::size_t) b * 1024;
            mixers[k].mix (taps.left (0), taps.right (0), l.data(), r.data(), out, out + 512, 512);
        }
    });
    for (std::size_t k = 0; k < stems.size(); ++k)
    {
        const auto own = s190gj::render (lynx::makeBounceSong (s, stems[k]), blocks);
        std::size_t differ = 0, sounding = 0;
        for (std::size_t i = 0; i < own.size(); ++i)
        {
            differ += own[i] != made[k][i] ? 1 : 0;
            sounding += own[i] != 0.0f ? 1 : 0;
        }
        CHECK (differ == 0);
        CHECK (sounding > 1000);
        if (differ != 0)
            std::printf ("  stem of insert %d: %zu samples differ\n", stems[k], differ);
    }
    // the hat's stem pumps as in the mix: its own render with the controller's insert silenced (the old stem) differs
    const auto withPump = s190gj::render (lynx::makeBounceSong (s, 1), blocks);
    auto still = s;
    still.mixer[3].effects.pop_back();
    still.automations.pop_back();
    const auto noPump = s190gj::render (lynx::makeBounceSong (still, 1), blocks);
    std::size_t other = 0;
    for (std::size_t i = 0; i < withPump.size(); ++i)
        other += withPump[i] != noPump[i] ? 1 : 0;
    CHECK (other > 1000);
}

// Round 190wr (item 3, audit W2 GAP-D-stems-02/04/05/06; REA 167x F5, F6, F13, F15): what is separated, the rest stem's
// options, FL's track names and default, the disk a run takes
TEST (bugs190wr_stems_region_rest_names_and_defaults)
{
    using namespace lynx;
    using namespace lynx::stemsplit;
    // FL's default When done when never set: Mute source track (F5); the rest stem is off, and round-trips as text
    CHECK (Options {}.whenDone == WhenDone::muteTrack && ! Options {}.rest);
    Options o;
    o.rest = true;
    CHECK (optionsFromText (toText (o)) == o && toText (o).find ("rest=1") != std::string::npos);
    CHECK (optionsFromText ("stems=111100 model=0") .whenDone == WhenDone::muteTrack); // (an older file without done=)
    // FL's track names (F13), LYNX's extra stems the same way
    CHECK (trackName ("drums") == "Drums" && trackName ("instruments") == "Instruments" && trackName (stemName (restStem)) == "Rest"
           && trackName (stemName (5)) == "Piano");
    // the disk: 32-bit float stereo at 44.1 kHz per file (a minute at 48 kHz, 5 files)
    CHECK (stemFileBytes (48000 * 60, 48000.0, 5) == 5 * (44100LL * 60 * 2 * 4 + 4096));
    CHECK (stemFileBytes (0, 44100.0, 4) == 0);

    // the region (F6): a clip that plays 1 s from 0.5 s of a 4 s file at its own speed
    ChannelDef ch;
    ch.instrument = InstrumentKind::audioClip;
    Clip clip;
    clip.kind = ClipKind::audio;
    const double bpm = 120.0, rate = 44100.0;
    const auto ticksPerSecond = bpm / 60.0 * ppq;
    clip.offset = (std::int64_t) (0.5 * ticksPerSecond);
    clip.length = (std::int64_t) (1.0 * ticksPerSecond);
    const auto r = clipRegion (ch, clip, (std::int64_t) (4 * rate), rate, bpm);
    CHECK (r.part && std::llabs (r.from - (std::int64_t) (0.5 * rate)) <= 1 && std::llabs (r.to - (std::int64_t) (1.5 * rate)) <= 1);
    // the whole file: the clip plays it all, loops past its end, is stretched to beats, warped or reversed
    Clip all = clip;
    all.offset = 0, all.length = (std::int64_t) (4 * ticksPerSecond);
    CHECK (! clipRegion (ch, all, (std::int64_t) (4 * rate), rate, bpm).part);
    Clip loops = clip;
    loops.length = (std::int64_t) (8 * ticksPerSecond);
    CHECK (! clipRegion (ch, loops, (std::int64_t) (4 * rate), rate, bpm).part);
    auto stretched = ch;
    stretched.sampler.stretchBeats = 8.0f;
    CHECK (! clipRegion (stretched, clip, (std::int64_t) (4 * rate), rate, bpm).part);
    Clip backwards = clip;
    backwards.reversed = true;
    CHECK (! clipRegion (ch, backwards, (std::int64_t) (4 * rate), rate, bpm).part);
    CHECK (clipRegion (ch, all, (std::int64_t) (4 * rate), rate, bpm).to == (std::int64_t) (4 * rate)); // (whole: from 0 to the end)

    // placement: tracks named, a region's clips start at its file's start (F15), the source's track muted
    Song song;
    ch.name = "song";
    ch.samplePath = "/a/song.wav";
    song.channels.push_back (ch);
    clip.channel = 0;
    clip.track = 0;
    song.playlist.push_back (clip);
    Placement place;
    place.whenDone = Options {}.whenDone;
    place.region = true;
    CHECK (addStemClips (song, 0, "/a/song.wav", { { "drums", "/d.wav" }, { "rest", "/r.wav" } }, place));
    CHECK (song.playlistTracks.size() >= 3 && song.playlistTracks[1].name == "Drums" && song.playlistTracks[2].name == "Rest");
    CHECK (song.playlist[1].offset == 0 && song.playlist[2].offset == 0 && song.playlist[1].start == clip.start && song.playlist[1].length == clip.length);
    CHECK (song.playlistTracks[0].muted && ! song.playlist[0].muted);
    // the whole file: the clips keep the source's offset
    Song whole = song;
    whole.playlist.resize (1);
    place.region = false;
    CHECK (addStemClips (whole, 0, "/a/song.wav", { { "vocals", "/v.wav" } }, place));
    CHECK (whole.playlist[whole.playlist.size() - 1].offset == clip.offset);
}

// Round 190wr (item 3, audit W2 X3): the auto-warp analyses run on a worker; analysis + apply = the one-call versions
TEST (bugs190wr_autowarp_split_matches_the_one_call)
{
    using namespace lynx;
    SampleData loop;
    loop.sampleRate = 44100.0;
    loop.left.assign ((std::size_t) (44100 * 4), 0.0f); // 4 s, a click every 0.5 s (120 BPM)
    for (std::size_t i = 0; i < loop.left.size(); i += 22050)
        for (std::size_t k = 0; k < 400 && i + k < loop.left.size(); ++k)
            loop.left[i + k] = (k % 2 == 0 ? 0.9f : -0.9f) * (1.0f - (float) k / 400.0f);
    Song a;
    a.bpm = 100.0;
    ChannelDef c;
    c.instrument = InstrumentKind::audioClip;
    c.samplePath = "/loop.wav";
    a.channels.push_back (c);
    Clip clip;
    clip.kind = ClipKind::audio;
    clip.channel = 0;
    clip.length = 4 * ppq;
    a.playlist.push_back (clip);
    auto b = a, d = a, e = a;
    const auto placed = clipwarp::autoWarp (a, 0, loop, "drum loop");
    CHECK (clipwarp::applyAutoWarp (b, 0, loop, clipwarp::autoWarpAnalysis (loop, b.bpm, b.beatsPerBar, "drum loop")) == placed);
    CHECK (a.channels[0].sampler.warp == b.channels[0].sampler.warp);
    // the drop's own (Live's Auto-Warp on drop)
    const auto dropped = clipwarp::autoWarpDropped (d, 0, loop, "drum loop");
    CHECK (clipwarp::applyDropWarp (e, 0, loop, "drum loop", clipwarp::dropAnalysis (loop, e.bpm, e.beatsPerBar, "drum loop")) == dropped);
    CHECK (d.channels[0].sampler.warp == e.channels[0].sampler.warp && d.playlist[0].length == e.playlist[0].length);
}

// Round 190wr (item 6, audit W2 D-slicing lead 7): FL's rule for Slicex's auto-slice on load (REA Slicex_x64.dll
// 0x8815a0 event 5, 0x62bcd0): 1 to 30 s, both ends included, at any sample rate
TEST (bugs190wr_slicex_auto_slices_1_to_30_seconds_on_load)
{
    using lynx::slicex::autoSlicesOnLoad;
    CHECK (autoSlicesOnLoad (44100, 44100.0) && autoSlicesOnLoad (30 * 48000, 48000.0) && autoSlicesOnLoad (10 * 96000, 96000.0));
    CHECK (! autoSlicesOnLoad (44099, 44100.0) && ! autoSlicesOnLoad (30 * 44100 + 1, 44100.0) && ! autoSlicesOnLoad (0, 44100.0)
           && ! autoSlicesOnLoad (44100, 0.0));
}

// Round 190wr (item 5, audit W2 X5): the smart audio tools have key-map actions (the command palette lists every action)
// and Tools guide rows that show their keys; none has a default key
TEST (bugs190wr_smart_tools_in_the_palette_and_the_tools_guide)
{
    using namespace lynx;
    for (const char* id : { "tools.extractStems", "tools.convertToMidi", "tools.sliceToMidiTrack", "tools.detectTempo", "tools.detectKey", "tools.detectChords",
                            "tools.autoWarp" })
    {
        const auto* a = keys::findAction (id);
        CHECK (a != nullptr && a->defaults.empty());
        bool row = false;
        for (const auto& i : toolsguide::items())
            row = row || std::string (i.action) == id;
        CHECK (row);
    }
    for (const char* id : { "tool.extractStems", "tool.convertToMidi", "tool.sliceToMidiTrack", "tool.detectTempo", "tool.detectKey", "tool.detectChords",
                            "tool.autoWarp", "tool.slicers" })
    {
        const auto* item = toolsguide::findItem (id);
        CHECK (item != nullptr && item->group == toolsguide::Group::editing && (item->layouts & toolsguide::pattern) != 0);
        CHECK (item != nullptr && (*item->action == 0 || keys::findAction (item->action) != nullptr));
    }
}
