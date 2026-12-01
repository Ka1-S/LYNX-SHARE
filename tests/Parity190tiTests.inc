// Round 190ti (QUEUE 0.1.33 items 88 and 87): Slicex's masters as FL's automatable parameters, the channel's pitch moving
// sounding slices, and the Playlist's key markers. Uses slicex190l's channel and slicex190hg's sine (included before).
#include "core/FlpExport.h"
#include "core/KeyRegions.h"
#include "core/ModelParams.h"
#include "core/SlicexInstrument.h"

TEST (parity190ti_slicex_master_parameters)
{
    using namespace lynx;
    // FL's numbers, names and the controls' ranges (FL's Browse parameters on Slicex, REA_rodada190h §1.1)
    const auto& list = slicex::automationParams();
    CHECK (list.size() == 6);
    CHECK (list.size() == 6 && list[3].index == 5 && list[3].name == "Master pitch" && list[3].low == -1200.0f && list[3].high == 1200.0f);
    CHECK (list.size() == 6 && list[0].name == "Master level" && list[5].name == "Modulation Y");
    CHECK (! slicex::automatable (0) && ! slicex::automatable (1) && slicex::automatable (2) && slicex::automatable (7) && ! slicex::automatable (8));
    // FL's host: v · 2^30, then min + rint(v · (max − min)) (half to even)
    CHECK (slicex::rawFromValue (slicex::mPitch, 0.0f) == -1200);
    CHECK (slicex::rawFromValue (slicex::mPitch, 1.0f) == 1200);
    CHECK (slicex::rawFromValue (slicex::mPitch, 0.5f) == 0);
    CHECK (slicex::rawFromValue (slicex::mPitch, 0.75f) == 600);
    CHECK (slicex::rawFromValue (slicex::mVolume, 0.8f) == 12800);
    CHECK (slicex::rawFromValue (slicex::mLfo, 0.0f) == -128);

    // the channel's state holds them (the integers after the version word); nothing else of the state changes
    auto def = slicex190l::channel();
    CHECK (modelparams::find (InstrumentKind::slicex, slicex::mPitch) != nullptr);
    CHECK (modelparams::find (InstrumentKind::slicex, 0) == nullptr);
    const auto pitch = modelparams::value01 (def, slicex::mPitch);
    CHECK (pitch && std::abs (*pitch - 0.5f) < 1e-6f);
    const std::vector<std::uint8_t> before (def.pluginState.begin(), def.pluginState.end());
    CHECK (modelparams::setValue01 (def, slicex::mPitch, 0.75f));
    const auto parsed = slicex::parse (def.pluginState);
    CHECK (parsed && parsed->masters[slicex::mPitch] == 600 && parsed->masters[slicex::mVolume] == 12800);
    int changed = 0;
    for (std::size_t i = 0; i < before.size() && i < def.pluginState.size(); ++i)
        changed += before[i] != def.pluginState[i] ? 1 : 0;
    CHECK (changed > 0 && changed <= 4 && before.size() == def.pluginState.size());

    // the Song's value of the target (Create automation clip's first value)
    Song song;
    song.channels.push_back (slicex190l::channel());
    const AutomationTarget t { AutomationTargetKind::channelParam, 0, 0, slicex::mPitch };
    CHECK (std::abs (song.targetValue (t) - 0.5f) < 1e-6f);
    CHECK (song.setTargetValue (t, 1.0f) && std::abs (song.targetValue (t) - 1.0f) < 1e-6f);
}

TEST (parity190ti_slicex_master_pitch_bends_the_sounding_slice)
{
    using namespace lynx;
    const auto a = slicex190hg::sine();
    auto def = slicex190l::channel();
    auto inst = makeSlicexInstrument (a, nullptr);
    inst->prepare (44100.0);
    inst->configure (def, 120.0);
    inst->settleNew();
    const int key = slicex::autoBaseKey (4);
    std::vector<float> l (6144, 0.0f), r (6144, 0.0f);
    inst->setNextNoteExpression (0.0f, 0.0f, false);
    inst->noteOn (key, 0.8f);
    inst->render (l.data(), r.data(), 2048, 1.0f, 1.0f);
    // an automation clip's value 0.75 = +600 cents: the slice that sounds goes up a tritone at once (FL: the master pitch is
    // added to the voice's cents at every render call, Gen_Render 0x880740)
    inst->setParameter (slicex::mPitch, 0.75f);
    inst->render (l.data() + 2048, r.data() + 2048, 4096, 1.0f, 1.0f);
    const auto before = slicex190hg::crossings (l, 200, 2048);          // 441 Hz: ~37 sign changes in 1848 frames
    const auto after = slicex190hg::crossings (l, 2048 + 64, 2048 + 64 + 1848); // 623.7 Hz: ~52
    CHECK (before >= 35 && before <= 39);
    CHECK (after >= 50 && after <= 54);

    // a program rebuilt from an edited state keeps the automated master
    inst->noteOff (key);
    auto edited = def;
    auto st = *slicex::parse (edited.pluginState);
    st.setOptionByte (slicex::oModSmooth, st.optionByte (slicex::oModSmooth) != 0 ? 0 : 1);
    edited.pluginState = slicex::write (st);
    inst->configure (edited, 120.0);
    inst->settleNew();
    std::vector<float> l2 (4096, 0.0f), r2 (4096, 0.0f);
    inst->noteOn (key, 0.8f);
    inst->render (l2.data(), r2.data(), 2048, 1.0f, 1.0f);
    const auto again = slicex190hg::crossings (l2, 200, 2048);
    CHECK (again >= 50 && again <= 54);
    // parameters 0 / 1 (play / pause, live selection) are not automated
    inst->setParameter (0, 1.0f);
    inst->setParameter (1, 1.0f);
}

TEST (parity190ti_slicex_follows_the_channel_pitch_live)
{
    using namespace lynx;
    const auto a = slicex190hg::sine();
    auto def = slicex190l::channel();
    auto inst = makeSlicexInstrument (a, nullptr);
    inst->prepare (44100.0);
    inst->configure (def, 120.0);
    inst->settleNew();
    const int key = slicex::autoBaseKey (4);
    std::vector<float> l (8192, 0.0f), r (8192, 0.0f);
    inst->setChannelPitchNow (0.0f, 0.0f);
    inst->setNextNoteExpression (0.0f, 0.0f, false);
    inst->noteOn (key, 0.8f);
    inst->render (l.data(), r.data(), 2048, 1.0f, 1.0f);
    // the rack hands the channel's PITCH knob (here its automation, +1200 cents) at every block: the sounding slice follows
    inst->setChannelPitchNow (1200.0f, 0.0f);
    inst->render (l.data() + 2048, r.data() + 2048, 2048, 1.0f, 1.0f);
    // the knob back down an octave below; the rest (fine tune, main pitch, the wheel) comes with the notes' own cents and is
    // not added again (FL's render of a +50 cents fine tune: once)
    inst->setChannelPitchNow (-1200.0f, 2400.0f);
    inst->render (l.data() + 4096, r.data() + 4096, 2048, 1.0f, 1.0f);
    const auto at0 = slicex190hg::crossings (l, 200, 2048);
    const auto up = slicex190hg::crossings (l, 2048 + 100, 4096);
    const auto down = slicex190hg::crossings (l, 4096 + 100, 6144);
    CHECK (at0 >= 35 && at0 <= 39);
    CHECK (up >= 75 && up <= 80);   // 882 Hz over 1948 frames: ~77.9
    CHECK (down >= 17 && down <= 21); // 220.5 Hz: ~19.5
    // a re-configure while the rack drives the pitch does not take the knob's saved value back
    def.sampler.pitch = 5.0f;
    inst->configure (def, 120.0);
    std::vector<float> l2 (2048, 0.0f), r2 (2048, 0.0f);
    inst->render (l2.data(), r2.data(), 2048, 1.0f, 1.0f);
    const auto still = slicex190hg::crossings (l2, 100, 2048);
    CHECK (still >= 17 && still <= 21);
}

TEST (parity190ti_slicex_master_automation_goes_to_flp)
{
    using namespace lynx;
    // an automation clip on Slicex's master pitch is FL's plugin parameter 5 of the channel; its value goes over as is
    Song song;
    song.channels.push_back (slicex190l::channel());
    Automation a;
    a.name = "Slicex pitch";
    a.target = { AutomationTargetKind::channelParam, 0, 0, slicex::mPitch };
    a.points = { { 0, 0.0f, 0.0f }, { 4 * ppq, 1.0f, 0.0f } };
    song.automations.push_back (a);
    Clip c;
    c.kind = ClipKind::automation;
    c.automation = 0;
    c.track = 2;
    c.start = 0;
    c.length = 4 * ppq;
    song.playlist.push_back (c);
    flpexport::Report report;
    const auto project = flp::parseProject (flpexport::exportFlp (song, {}, report));
    bool linked = false;
    for (const auto& l : project.automationLinks)
        linked = linked || (l.target.isChannel() && l.target.channel() == 0 && l.target.param() == flp::ControlId::pluginParamBase + slicex::mPitch);
    CHECK (linked);
    int points = 0;
    for (const auto& ch : project.channels)
        if (ch.type == flp::ChannelType::automationClip)
            points += (int) ch.automation.size();
    CHECK (points >= 2);
}

TEST (parity190ti_playlist_key_markers)
{
    using namespace lynx;
    // FL 2026's Playlist › Time markers › Add key marker: a song marker of action Key/Scale named after its key; one there
    // takes the new key; the key in force at a point
    std::vector<Marker> list;
    list.push_back ({ 4 * ppq, "Verse" });
    const keyregions::State dorian { keyregions::State::key, { 0, keyregions::flScaleNamed ("Other Dorian") } };
    const auto i = keyregions::addKeyMarker (list, 0, dorian);
    CHECK (i == 0 && list.size() == 2 && list[0].tick == 0 && list[0].action == Marker::keyScale && list[0].name == "C Other Dorian");
    CHECK (keyregions::stateAt (list, 8 * ppq) == dorian);
    const keyregions::State aMinor { keyregions::State::key, { 9, keyregions::minorScale() } };
    CHECK (keyregions::addKeyMarker (list, 0, aMinor) == 0 && list.size() == 2 && list[0].name == "A Minor Natural (Aeolian)");
    auto song = Song::makeDefault();
    song.markers() = list;
    // FL's file: the marker keeps its key there too (round 190nu's writer, any marker)
    flpexport::Report report;
    const auto parsed = flp::parseProject (flpexport::exportFlp (song, {}, report));
    const auto imported = importFlp (parsed, {});
    CHECK (keyregions::stateAt (imported.markers(), 0) == aMinor);
}
