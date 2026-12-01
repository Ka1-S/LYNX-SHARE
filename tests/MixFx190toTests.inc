// Round 190to (0.1.33, QUEUE item 96 / issue #361 follow-up): FL's per-insert effects switch (MixerTrack::effectsOn; FL .flp
// 0xEC flags bit 0x04, REA_rodada146; FL 2026 live check 190to raw a02-a07, /R renders of the Vocodex demo and SHINE) and
// the Master's "Arm disk recording" tap (raw a09).
#include "core/AlsExport.h"
#include "core/Effects.h"
#include "core/DawProject.h"
#include "core/FlmExport.h"
#include "core/FlpExport.h"
#include "core/FlpImport.h"
#include "core/History.h"
#include "core/LiveInput.h"
#include "core/MixerOps.h"
#include "core/RackRenderer.h"
#include "core/TakeRecording.h"
#include "core/UndoNames.h"
#include "flp/Flp.h"

namespace mixfx190to
{
// insert 1 plays the device input (0.25, monitored) through a Utility at the bottom of its Gain (a mute) and a Delay
// switched off on its own
lynx::Song switchSong()
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.channels.clear();
    s.playlist.clear();
    s.automations.clear();
    s.mixer = Song::defaultMixer (3);
    auto& m = s.mixer[1];
    m.inputChannel = 0;
    m.inputStereo = true;
    m.monitor = InputMonitor::on;
    auto mute = makeEffectSlot (EffectKind::utility);
    mute.params[0] = 0.0f;
    auto delay = makeEffectSlot (EffectKind::delay);
    delay.enabled = false;
    m.effects.push_back (mute);
    m.effects.push_back (delay);
    return s;
}

struct Rig
{
    lynx::RackRenderer renderer;
    lynx::LiveInput input;
    std::vector<float> in = std::vector<float> (256, 0.25f), l = std::vector<float> (256), r = std::vector<float> (256);

    Rig()
    {
        renderer.prepare (48000.0, 512);
        renderer.setLiveInput (&input);
        input.channels[0] = in.data();
        input.channels[1] = in.data();
        input.numChannels = 2;
    }
    // the Master's output at sample 200 of the 12th block
    float render (const lynx::Song& song)
    {
        auto state = lynx::RackState::build (song, nullptr, 48000.0);
        for (int block = 0; block < 12; ++block)
            renderer.process (state.get(), true, 0.0, 256, l.data(), r.data());
        return l[200];
    }
};
} // namespace mixfx190to

TEST (mixfx190to_effects_switch_bypasses_the_chain_and_keeps_the_slots)
{
    using namespace lynx;
    auto s = mixfx190to::switchSong();
    CHECK (s.mixer[1].effectsOn && mixerops::effectsOn (s, 1) && mixerops::effectsPlaying (s, 1));
    CHECK (s.slotActive (s.mixer[1], s.mixer[1].effects[0]) && ! s.slotActive (s.mixer[1], s.mixer[1].effects[1]));
    {
        mixfx190to::Rig rig;
        CHECK (std::abs (rig.render (s)) < 1.0e-4f); // the Utility mutes the input
    }
    mixerops::setEffectsOn (s, 1, false);
    // FL (live check 190tm g05, 190to a03): every slot keeps its own switch; the chain is bypassed
    CHECK (s.mixer[1].effects[0].enabled && ! s.mixer[1].effects[1].enabled && ! mixerops::effectsPlaying (s, 1));
    CHECK (mixerops::anyEffectEnabled (s, 1));
    CHECK (! s.slotActive (s.mixer[1], s.mixer[1].effects[0]) && s.slotActive (s.mixer[1].effects[0]));
    float off = 0.0f, slotsOff = 0.0f;
    {
        mixfx190to::Rig rig;
        off = rig.render (s);
    }
    CHECK (off > 0.1f); // the input passes, the Utility doesn't run
    // the same sound as every slot switched off (0.1.32's way to say it)
    auto folded = s;
    const auto changed = mixerops::foldEffectsSwitch (folded);
    CHECK (changed == std::vector<int> { 1 } && folded.mixer[1].effectsOn && ! mixerops::anyEffectEnabled (folded, 1));
    CHECK (! mixerops::anyEffectsSwitchedOff (folded) && mixerops::anyEffectsSwitchedOff (s));
    {
        mixfx190to::Rig rig;
        slotsOff = rig.render (folded);
    }
    CHECK (off == slotsOff);
    // on again: the mix as it was (the Utility mutes again, the Delay stays off)
    mixerops::setEffectsOn (s, 1, true);
    {
        mixfx190to::Rig rig;
        CHECK (std::abs (rig.render (s)) < 1.0e-4f);
    }
}

TEST (mixfx190to_effects_switch_undo_name_and_history_label)
{
    using namespace lynx;
    const auto before = mixfx190to::switchSong();
    auto after = before;
    mixerops::setEffectsOn (after, 1, false);
    CHECK (! (before.mixer == after.mixer)); // (a change the history sees)
    const auto label = describeChange (before, after);
    CHECK (label.action == undonames::Action::effectsSwitch);
    // FL 2026's History row (raw a06; FLEngine "enable/disable effect plugins")
    CHECK (std::string (undonames::names (undonames::Action::effectsSwitch).fl) == "enable/disable effect plugins");
}

TEST (mixfx190to_flp_insert_flag_0x04_round_trip)
{
    using namespace lynx;
    auto s = mixfx190to::switchSong();
    s.mixer[1].inputChannel = -1;
    s.mixer[1].effects.edit()[0] = makeEffectSlot (EffectKind::delay); // (an effect FL has: Fruity Delay)
    s.mixer[1].effects.edit()[1].enabled = false;
    mixerops::setEffectsOn (s, 1, false);
    flpexport::Report report;
    const auto project = flp::parseProject (flpexport::exportFlp (s, {}, report));
    const auto it = std::find_if (project.mixer.begin(), project.mixer.end(), [] (const flp::MixerInsert& m) { return m.index == 1; });
    CHECK (it != project.mixer.end());
    if (it == project.mixer.end())
        return;
    CHECK ((it->flags & 0x04u) == 0); // FL's "effects on" bit off
    const auto other = std::find_if (project.mixer.begin(), project.mixer.end(), [] (const flp::MixerInsert& m) { return m.index == 2; });
    CHECK (other != project.mixer.end() && (other->flags & 0x04u) != 0);
    const auto back = importFlp (project);
    CHECK (back.mixer.size() > 2 && ! back.mixer[1].effectsOn && back.mixer[2].effectsOn && back.mixer[0].effectsOn);
    if (back.mixer.size() > 2 && back.mixer[1].effects.size() == 2)
        CHECK (back.mixer[1].effects[0].enabled && ! back.mixer[1].effects[1].enabled); // each slot's own switch kept
}

TEST (mixfx190to_formats_without_the_switch_get_every_slot_off)
{
    using namespace lynx;
    auto s = mixfx190to::switchSong();
    s.mixer[1].inputChannel = -1;
    s.channels = Song::makeDefault().channels; // (a channel plays into insert 1: its track carries the devices)
    if (! s.channels.empty())
        s.channels.edit()[0].mixerTrack = 1;
    mixerops::setEffectsOn (s, 1, false);
    auto manual = s;
    mixerops::setEffectsOn (manual, 1, true);
    mixerops::setAllEffectsEnabled (manual, 1, false);
    // Live: no switch for a track's device chain; the devices go over off (the same set as with every slot off)
    {
        const auto a = exportAls (s), b = exportAls (manual);
        CHECK (a.xml == b.xml);
        CHECK (std::any_of (a.notes.begin(), a.notes.end(), [] (const std::string& n) { return n.find ("Effects switched off on 1 insert") == 0; }));
        CHECK (std::none_of (b.notes.begin(), b.notes.end(), [] (const std::string& n) { return n.find ("Effects switched off") == 0; }));
    }
    // DAWproject: each Device's "enabled" only
    {
        const auto a = exportDawProject (s), b = exportDawProject (manual);
        CHECK (a.projectXml == b.projectXml);
        CHECK (std::any_of (a.notes.begin(), a.notes.end(), [] (const std::string& n) { return n.find ("Effects switched off on 1 insert") == 0; }));
    }
    // FL Studio Mobile: one line (the sound stays)
    {
        FlmExportOptions o;
        o.nowSeconds = 1.0e9;
        const auto a = exportFlm (s, o), b = exportFlm (manual, o);
        CHECK (a.bytes == b.bytes);
        CHECK (std::any_of (a.lost.begin(), a.lost.end(), [] (const FlmExportLoss& l) { return l.text.find ("Inserts with their effects switched off") == 0 && ! l.sound; }));
    }
}

TEST (mixfx190to_master_records_through_its_tap)
{
    using namespace lynx;
    // FL 2026's Master has "Arm disk recording" (raw a09): its take holds what leaves the Master and plays through it
    CHECK (armClick (0, false) == ArmClick::arm && armClick (0, true) == ArmClick::disarm && armClick (-1, false) == ArmClick::none);
    auto s = mixfx190to::switchSong();
    mixerops::setEffectsOn (s, 1, false); // (the input reaches the Master)
    CHECK (takes::playbackInsert (s, 0, RecordSource::postEq) == 0 && takes::playbackInsert (s, 0, RecordSource::postTrack) == 0);
    for (const auto point : { RecordSource::postEq, RecordSource::postTrack, RecordSource::postLevel })
    {
        mixfx190to::Rig rig;
        rig.input.recording.store (true);
        rig.input.taps[0].point.store ((int) point);
        rig.input.taps[0].track.store (0);
        rig.input.tapCount.store (1);
        const auto out = rig.render (s);
        const auto take = rig.input.taps[0].data[0][200];
        CHECK (out > 0.1f && std::abs (take - out) < 1.0e-5f); // (the Master at unity: every position holds the output)
    }
}
