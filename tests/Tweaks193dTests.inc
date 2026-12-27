// Round 193d (PR #549): the last two tweaked parameters follow what they belong to (core/TweakStore.h). Included by tests.cpp.

namespace t193d
{
using namespace lynx;
using K = AutomationTargetKind;
inline AutomationTarget target (K kind, int index, int slot = 0, int param = 0) { return { kind, index, slot, param }; }
inline bool is (const std::optional<AutomationTarget>& got, const AutomationTarget& want) { return got && *got == want; }

inline Song song()
{
    auto s = Song::makeDefault();
    while (s.channels.size() < 5)
        s.channels.push_back (ChannelDef {});
    while (s.mixer.size() < 6)
        s.mixer.push_back (MixerTrack {});
    EffectSlot fx;
    fx.kind = EffectKind::filter;
    for (int i = 0; i < 3; ++i)
    {
        fx.instance.renew();
        s.mixer[2].effects.push_back (fx);
    }
    return s;
}
}

TEST (tweaks193d_a_channel_deleted_moved_and_undone)
{
    using namespace t193d;
    auto s = song();
    const auto was = s;
    for (const auto kind : { K::channelVolume, K::channelPan, K::channelParam, K::channelAdjust })
    {
        tweaks::Store store;
        store.note (s, target (kind, 2, 0, 1));
        CHECK (is (store.get (s, 0), target (kind, 2, 0, 1)) && ! store.get (s, 1));
        auto edited = s;
        edited.removeChannel (0);
        CHECK (is (store.get (edited, 0), target (kind, 1, 0, 1)));
        CHECK (is (store.get (was, 0), target (kind, 2, 0, 1))); // (undo gives the old song back, with its tags)
        edited.removeChannel (1);
        CHECK (! store.get (edited, 0));
        auto moved = s;
        std::vector<int> rows { 2 };
        moveChannels (moved, rows, -1);
        CHECK (is (store.get (moved, 0), target (kind, 1, 0, 1)));
        store.note (moved, target (kind, 1, 0, 1)); // the same control at its new place: not twice
        CHECK (is (store.get (moved, 0), target (kind, 1, 0, 1)) && ! store.get (moved, 1));
        store.note (moved, target (kind, 2, 0, 1)); // another channel at the old number: a new one
        CHECK (is (store.get (moved, 0), target (kind, 2, 0, 1)) && is (store.get (moved, 1), target (kind, 1, 0, 1)));
    }
}

TEST (tweaks193d_effect_slots_and_mixer_tracks)
{
    using namespace t193d;
    const auto s = song();
    for (const auto kind : { K::effectParam, K::effectMix, K::effectEnabled })
    {
        tweaks::Store store;
        store.note (s, target (kind, 2, 1));
        auto edited = s;
        edited.swapEffectSlots (2, 1, 2);
        CHECK (is (store.get (edited, 0), target (kind, 2, 2)));
        edited.removeEffectSlot (2, 0);
        CHECK (is (store.get (edited, 0), target (kind, 2, 1)));
        mixerops::swapTracks (edited, 2, 3);
        CHECK (is (store.get (edited, 0), target (kind, 3, 1)));
        edited.mixer[4].effects.push_back (edited.mixer[3].effects[1]); // dragged to another track
        edited.removeEffectSlot (3, 1);
        CHECK (is (store.get (edited, 0), target (kind, 4, 0)));
        edited.removeEffectSlot (4, 0);
        CHECK (! store.get (edited, 0));
    }
    for (const auto kind : { K::mixerVolume, K::mixerPan, K::mixerStereo, K::mixerEq })
    {
        tweaks::Store store;
        store.note (s, target (kind, 2));
        auto edited = s;
        mixerops::insertTrack (edited, 1);
        CHECK (is (store.get (edited, 0), target (kind, 3)));
        mixerops::deleteTrack (edited, 3);
        CHECK (! store.get (edited, 0));
    }
    tweaks::Store store;
    store.note (s, target (K::mixerSend, 2, 4));
    auto edited = s;
    mixerops::insertTrack (edited, 3);
    CHECK (is (store.get (edited, 0), target (K::mixerSend, 2, 5)));
    mixerops::deleteTrack (edited, 5);
    CHECK (! store.get (edited, 0));
}

TEST (tweaks193d_another_plugin_in_the_same_place)
{
    using namespace t193d;
    auto s = song();
    tweaks::Store store;
    store.note (s, target (K::effectMix, 2, 1));
    store.note (s, target (K::effectParam, 2, 1, 3));
    s.mixer[2].effects[1].kind = EffectKind::plugin;
    CHECK (! store.get (s, 0) && is (store.get (s, 1), target (K::effectMix, 2, 1))); // (the slot's mix is still the slot's)
    s.mixer[2].effects[1].plugin.id = "one";
    store.note (s, target (K::effectParam, 2, 1, 3));
    CHECK (store.get (s, 0).has_value());
    s.mixer[2].effects[1].plugin.id = "two";
    CHECK (! store.get (s, 0));
    store.note (s, target (K::channelParam, 1, 0, 3));
    s.channels[1].instrument = InstrumentKind::sytrus;
    CHECK (! store.get (s, 0));
}

TEST (tweaks193d_vcas_modulators_and_the_project)
{
    using namespace t193d;
    auto s = song();
    for (int i = 0; i < 3; ++i)
        mixerops::createVca (s, { 1 }, {});
    s.modulators.resize (3);
    tweaks::Store store;
    store.note (s, target (K::vcaLevel, 1));
    store.note (s, target (K::modulatorMacro, 2));
    mixerops::deleteVca (s, 0);
    s.removeModulator (0);
    CHECK (is (store.get (s, 0), target (K::modulatorMacro, 1)) && is (store.get (s, 1), target (K::vcaLevel, 0)));
    s.removeModulator (1);
    mixerops::deleteVca (s, 0);
    CHECK (! store.get (s, 0) && ! store.get (s, 1));
    for (const auto kind : { K::tempo, K::crossfader, K::masterPitch, K::swing })
    {
        store.note (s, target (kind, 0));
        CHECK (is (store.get (s, 0), target (kind, 0)));
    }
    store.clear();
    CHECK (! store.get (s, 0) && ! store.get (s, 1) && ! store.get (s, 2) && ! store.get (s, -1));
    store.note (s, target (K::channelVolume, 99)); // nothing there: not kept
    store.note (s, target (K::none, 0));
    CHECK (! store.get (s, 0));
}
