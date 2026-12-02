// Round 190ub (issue #371): an armed insert records the audio routed into it at its "Record" position with no input device
// (FL 2026 live check, docs/analise/REA_rodada190ub.md). The engine's recording is checked end to end by --round190ubtest
// (src/engine/InsertRecord190ubTest.cpp); these are the rules it rests on.
#include "core/Pdc.h"
#include "core/TakeRecording.h"

TEST (insrec190ub_only_an_input_or_external_input_only_needs_the_device)
{
    using namespace lynx;
    CHECK (takes::takeNeedsInput (RecordSource::externalInput, false));
    CHECK (takes::takeNeedsInput (RecordSource::externalInput, true));
    for (const auto p : { RecordSource::externalAndMixer, RecordSource::postEffects, RecordSource::postEq, RecordSource::postLevel, RecordSource::postTrack })
    {
        CHECK (! takes::takeNeedsInput (p, false)); // the routed audio: no device
        CHECK (takes::takeNeedsInput (p, true));    // an input chosen: the device
    }
}

TEST (insrec190ub_a_tapped_take_is_placed_by_its_inserts_input_alignment_only)
{
    using namespace lynx;
    PdcPlan plan;
    plan.inAlign = { 300, 0, 72 };
    CHECK (takes::tapLatency (plan, 0, true) == 300); // (the Master: everything that feeds it)
    CHECK (takes::tapLatency (plan, 1, true) == 0);
    CHECK (takes::tapLatency (plan, 2, true) == 72);
    CHECK (takes::tapLatency (plan, 2, false) == 0); // FL's Latency compensation off: not moved
    CHECK (takes::tapLatency (plan, 3, true) == 0);  // (no such insert)
    CHECK (takes::tapLatency (plan, -1, true) == 0);
    // what that latency does to the clip: the take's first sample was made 72 samples before the song position it was
    // recorded at, so the clip at 0 plays its file from sample 72
    const auto tps = 120.0 * ppq / (60.0 * 48000.0);
    const auto p = takes::place (0.0, 48000.0 * tps, tps, takes::tapLatency (plan, 2, true));
    CHECK (p.start == 0);
    CHECK (std::abs (((double) p.offset + (double) p.offsetFraction) / tps - 72.0) < 1.0e-3);
}

TEST (insrec190ub_the_input_box_warns_only_when_an_armed_insert_records_nothing)
{
    using namespace lynx;
    auto s = Song::makeDefault();
    s.channels.clear();
    s.playlist.clear();
    s.mixer = Song::defaultMixer (6);
    ChannelDef ch;
    ch.mixerTrack = 1;
    s.channels.push_back (ch);
    s.mixer[1].sends.push_back ({ 2, 1.0f }); // 1 -> 2 (a bus)
    CHECK (! takes::armedRecordsNothing (s, 1)); // a channel plays into it
    CHECK (! takes::armedRecordsNothing (s, 2)); // insert 1 routes into it (issue #371)
    CHECK (takes::armedRecordsNothing (s, 3));   // nothing feeds it
    CHECK (! takes::armedRecordsNothing (s, 0)); // (the Master)
    s.mixer[2].recordSource = RecordSource::externalInput;
    CHECK (takes::armedRecordsNothing (s, 2)); // External input only, no input
    s.mixer[2].inputChannel = 0;
    CHECK (! takes::armedRecordsNothing (s, 2)); // an input chosen
    // a Fruity Send on insert 1 aimed at insert 4
    auto send = makeEffectSlot (EffectKind::fruitySend);
    send.params[3] = 4.0f / (float) (maxMixerTracks - 1);
    s.mixer[1].effects.push_back (send);
    CHECK (fruitySendsOf (s, 1).size() == 1 && fruitySendsOf (s, 1).front().target == 4);
    CHECK (! takes::armedRecordsNothing (s, 4));
}
