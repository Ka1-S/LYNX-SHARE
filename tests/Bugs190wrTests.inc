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
