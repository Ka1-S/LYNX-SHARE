// Round 192c (Discussion 534): what the Piano roll's lane chooser lists (src/core/LaneTargets.h).
TEST (lanes192c_the_channels_controls_are_always_listed)
{
    using namespace lynx;
    using K = AutomationTargetKind;
    Song song;
    song.mixer = Song::defaultMixer (2);
    for (int c = 0; c < 2; ++c)
    {
        song.channels.emplace_back();
        song.channels.back().instrument = InstrumentKind::kick;
    }
    Pattern pattern;
    const AutomationTarget pan { K::channelPan, 1, 0, 0 }, volume { K::channelVolume, 1, 0, 0 }, pitch { K::channelParam, 1, 0, channelPitchParam };
    const auto empty = lanetargets::list (song, pattern, 1, {}, {});
    CHECK (empty.channel == 3 && empty.pattern == 0 && empty.recent == 0);
    CHECK (empty.targets == std::vector<AutomationTarget> ({ pan, volume, pitch }));

    // a control is listed once: the channel's own stays among those, with events or moved last
    const AutomationTarget tempo { K::tempo, 0, 0, 0 }, other { K::channelVolume, 0, 0, 0 }, master { K::mixerVolume, 0, 0, 0 };
    eventedit::setEvent (eventedit::laneFor (pattern, volume), 0, 0.5f);
    eventedit::setEvent (eventedit::laneFor (pattern, other), 0, 0.5f);
    eventedit::laneFor (pattern, master); // (no events: not a control of the pattern)
    const auto full = lanetargets::list (song, pattern, 1, { volume, tempo, other }, { tempo });
    CHECK (full.targets == std::vector<AutomationTarget> ({ pan, volume, pitch, other, tempo }));
    CHECK (full.channel == 3 && full.pattern == 2 && full.recent == 0);
    const auto recent = lanetargets::list (song, pattern, 1, { master, volume }, {});
    CHECK (recent.recent == 1 && recent.targets.back() == master && recent.find (other) == 3 && recent.find (tempo) == -1);

    // no such channel: none of its controls
    CHECK (lanetargets::list (song, Pattern(), 7, {}, {}).targets.empty());
    CHECK (lanetargets::ofChannel (pan) && lanetargets::ofChannel (volume) && lanetargets::ofChannel (pitch) && ! lanetargets::ofChannel (master)
           && ! lanetargets::ofChannel (AutomationTarget { K::channelParam, 1, 0, 3 }));
}
