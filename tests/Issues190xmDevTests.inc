// Round 190xm, part "dev": issue #474 (raw MIDI ports on Linux, core/RawMidi.h) and issue #472 (FPC's envelope editor,
// core/FpcEnvelopeEdit.h)

#include <cerrno>

#include "core/RawMidi.h"
#include "core/FpcEnvelopeEdit.h"

TEST (issues190xm_raw_midi_port_names)
{
    using namespace lynx::rawmidi;
    // LMMS's device field and the device files
    CHECK (parse ("hw:1,0") == (Address { 1, 0, -1 }));
    CHECK (parse ("  hw:2,1  ") == (Address { 2, 1, -1 }));
    CHECK (parse ("hw:1,0,3") == (Address { 1, 0, 3 }));
    CHECK (parse ("hw:3") == (Address { 3, 0, -1 }));
    CHECK (parse ("/dev/snd/midiC1D0") == (Address { 1, 0, -1 }));
    CHECK (parse ("midiC12D3") == (Address { 12, 3, -1 }));
    for (const char* bad : { "", "hw:", "hw:a,0", "hw:1,", "hw:1,0,", "hw:1;0", "hw:99,0", "hw:1,0x", "/dev/snd/pcmC0D0p", "midiC1", "midiC1D",
                             "/dev/snd/seq", "plughw:1,0", "default" })
        CHECK (! parse (bad).has_value());
    CHECK (alsaName ({ 1, 0, -1 }) == "hw:1,0");
    CHECK (alsaName ({ 1, 0, 2 }) == "hw:1,0,2");
    CHECK (devicePath ({ 1, 0, -1 }) == "/dev/snd/midiC1D0");
    CHECK (portName ({ 1, 0, -1 }, "USB Midi Keyboard") == "USB Midi Keyboard (raw hw:1,0)");
    CHECK (portName ({ 1, 0, -1 }, " ") == "Raw MIDI (hw:1,0)");

    // the ports of a /dev/snd listing (the issue's Armbian board: no "seq", one raw port)
    const auto ports = portsIn ({ "controlC0", "controlC1", "midiC1D0", "pcmC0D0p", "timer", "midiC0D1", "midiC0D0", "by-id" });
    CHECK (ports.size() == 3 && ports[0] == (Address { 0, 0, -1 }) && ports[1] == (Address { 0, 1, -1 }) && ports[2] == (Address { 1, 0, -1 }));

    // listed by themselves (no sequencer), or only the hand-added ones (with the sequencer); a manual port found on the
    // system is listed once, with the card's name; one that is not there is listed as absent
    const std::vector<std::pair<Address, std::string>> found { { { 1, 0, -1 }, "MPK mini" }, { { 2, 0, -1 }, "" } };
    auto list = listPorts (found, true, {});
    CHECK (list.size() == 2 && list[0].name == "MPK mini (raw hw:1,0)" && ! list[0].manual && list[1].name == "Raw MIDI (hw:2,0)");
    list = listPorts (found, true, { "hw:1,0", "hw:5,0" });
    CHECK (list.size() == 3 && list[0].manual && list[2].manual && ! list[2].present && list[2].name == "Raw MIDI (hw:5,0)");
    list = listPorts (found, false, { "/dev/snd/midiC1D0" });
    CHECK (list.size() == 1 && list[0].manual && list[0].present && list[0].name == "MPK mini (raw hw:1,0)");
    CHECK (listPorts (found, false, {}).empty());
    CHECK (listPorts (found, false, { "nonsense" }).empty());

    // the saved hand-added list
    std::vector<std::string> manual;
    CHECK (addManual (manual, " /dev/snd/midiC1D0 ") && manual == std::vector<std::string> { "hw:1,0" });
    CHECK (! addManual (manual, "hw:1,0") && ! addManual (manual, "hw:x") && manual.size() == 1);
    CHECK (addManual (manual, "hw:2,1") && manual.size() == 2);
    CHECK (removeManual (manual, "midiC1D0") && manual == std::vector<std::string> { "hw:2,1" });
    CHECK (! removeManual (manual, "hw:7,0"));

    // why a port did not open
    CHECK (classify (-EBUSY) == Error::busy);
    CHECK (classify (-ENOENT) == Error::notFound && classify (-ENODEV) == Error::notFound);
    CHECK (classify (-EACCES) == Error::permission);
    CHECK (classify (-EIO) == Error::other && classify (0) == Error::none);
}

TEST (issues190xm_raw_midi_byte_stream)
{
    using namespace lynx::rawmidi;
    std::vector<std::vector<std::uint8_t>> got;
    Parser parser (16);
    const auto feed = [&] (std::vector<std::uint8_t> bytes) {
        parser.feed (bytes.data(), bytes.size(), [&] (const std::uint8_t* d, int n) { got.emplace_back (d, d + n); });
    };
    using V = std::vector<std::uint8_t>;

    // a note on, then running status; a message split between two reads
    feed ({ 0x90, 60, 100, 62, 90 });
    feed ({ 0x80, 60 });
    feed ({ 0 });
    CHECK (got.size() == 3 && got[0] == (V { 0x90, 60, 100 }) && got[1] == (V { 0x90, 62, 90 }) && got[2] == (V { 0x80, 60, 0 }));
    got.clear();

    // a clock inside a message passes at once; program change has one data byte (and runs too)
    feed ({ 0x90, 64, 0xf8, 80, 0xc1, 5, 6 });
    CHECK (got.size() == 4 && got[0] == (V { 0xf8 }) && got[1] == (V { 0x90, 64, 80 }) && got[2] == (V { 0xc1, 5 }) && got[3] == (V { 0xc1, 6 }));
    got.clear();

    // system exclusive (with a clock inside), cut at the parser's limit; a system common message clears the running status
    feed ({ 0xf0, 0x7e, 0xf8, 0x7f, 0x06, 0x01, 0xf7 });
    CHECK (got.size() == 2 && got[0] == (V { 0xf8 }) && got[1] == (V { 0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7 }));
    got.clear();
    std::vector<std::uint8_t> big { 0xf0 };
    for (int i = 0; i < 40; ++i)
        big.push_back (1);
    big.push_back (0xf7);
    feed (big);
    CHECK (got.size() == 1 && got[0].size() == 17 && got[0].front() == 0xf0 && got[0].back() == 0xf7);
    got.clear();
    feed ({ 0xf2, 0x10, 0x02, 0x20 }); // song position, then a stray data byte (no running status after F2)
    CHECK (got.size() == 1 && got[0] == (V { 0xf2, 0x10, 0x02 }));
    got.clear();

    // a sysex cut off by a status byte is passed on ended, then the status is read; a status interrupting a message
    // drops the unfinished one; stray data bytes at the start are dropped; tune request is one byte
    parser.reset();
    feed ({ 0x40, 0x41, 0xf0, 0x01, 0x90, 60, 1, 0xb0, 7, 0x90, 61, 2, 0xf6 });
    CHECK (got.size() == 4 && got[0] == (V { 0xf0, 0x01, 0xf7 }) && got[1] == (V { 0x90, 60, 1 }) && got[2] == (V { 0x90, 61, 2 }) && got[3] == (V { 0xf6 }));
    CHECK (Parser::lengthOf (0xd0) == 2 && Parser::lengthOf (0xe0) == 3 && Parser::lengthOf (0xf1) == 2 && Parser::lengthOf (0xfe) == 1 && Parser::lengthOf (0x40) == 0);
}

TEST (issues190xm_raw_midi_settings_saved)
{
    using namespace lynx;
    prefs::MidiPrefs p;
    p.rawInputs = { "hw:1,0", "hw:2,0" };
    p.rawAlways = true;
    const auto back = prefs::MidiPrefs::fromText (p.toText());
    CHECK (back.rawInputs == p.rawInputs && back.rawAlways);
    CHECK (back == p);
    // an older settings file has neither; the defaults write nothing new
    const auto old = prefs::MidiPrefs::fromText ("velocity=linear\npickup=0\n");
    CHECK (old.rawInputs.empty() && ! old.rawAlways);
    CHECK (prefs::MidiPrefs().toText().find ("raw") == std::string::npos);
}

TEST (issues190xm_fpc_envelope_edits)
{
    using namespace lynx;
    namespace E = fpcenv;
    // a pad without envelopes gets FL's two (volume, then pan) when one is edited
    fpc::Pad bare;
    auto& pan = E::envelopeOf (bare, 1);
    CHECK (bare.envelopes.size() == 2 && bare.envelopes[0].index == 0 && pan.index == 1 && pan.points.size() == 1 && pan.points[0].value == 0.5);
    CHECK (bare.envelopes[0] == fpc::emptyKit().pads[0].envelopes[0]);

    auto e = E::defaultEnvelope (0); // FL's: 0 → 1 (0.75) → 0.5 (1.5) → 0 (0.25), decay 1, sustain 2, off
    CHECK (! E::enabled (e) && E::marker (e, E::decayPoint) == 1 && E::marker (e, E::sustainPoint) == 2 && E::marker (e, E::loopStart) == -1);
    E::setEnabled (e, true);
    CHECK (E::enabled (e) && e.tail[1] == -1); // (FL writes −1 for on)
    CHECK (std::abs (E::length (e) - 2.5) < 1e-12 && std::abs (E::startOf (e, 2) - 2.25) < 1e-12);

    // the knobs: FL's wheel ranges
    E::setKnob (e, E::attack, 300);
    E::setKnob (e, E::sustain, -200);
    E::setKnob (e, E::release, 64);
    CHECK (E::knob (e, E::attack) == 256 && E::knob (e, E::sustain) == -128 && E::knob (e, E::release) == 64 && E::knob (e, E::decay) == 128);
    CHECK (e.tail[5] == 256 && e.tail[7] == -128 && e.tail[8] == 64);

    // moving with Slide on: the later points move with it; off: it stays before the next point, which keeps its time
    auto slid = e;
    E::movePoint (slid, 1, 1.0, 0.8, true);
    CHECK (slid.points[1].time == 1.0 && slid.points[1].value == 0.8 && std::abs (E::startOf (slid, 3) - 2.75) < 1e-12);
    auto kept = e;
    E::movePoint (kept, 1, 5.0, 1.5, false);
    CHECK (std::abs (kept.points[1].time - 2.25) < 1e-12 && kept.points[2].time == 0.0 && kept.points[1].value == 1.0 && std::abs (E::startOf (kept, 3) - 2.5) < 1e-12);
    E::movePoint (kept, 0, 3.0, 0.25, true); // (the first point keeps time 0)
    CHECK (kept.points[0].time == 0.0 && kept.points[0].value == 0.25);

    // adding: the segment's shape, the markers follow their points, the later point keeps its place
    auto added = e;
    const auto at = E::addPoint (added, 1.5, 0.9); // between point 1 (0.75) and 2 (2.25)
    CHECK (at == 2 && added.points.size() == 5 && std::abs (added.points[2].time - 0.75) < 1e-12 && std::abs (added.points[3].time - 0.75) < 1e-12);
    CHECK (added.points[2].tension == 0.2f && added.points[2].type == 0x1000000 && std::abs (E::startOf (added, 3) - 2.25) < 1e-12);
    CHECK (E::marker (added, E::decayPoint) == 1 && E::marker (added, E::sustainPoint) == 3);
    CHECK (E::addPoint (added, 10.0, 0.1) == 5 && std::abs (E::startOf (added, 5) - 10.0) < 1e-12);

    // deleting: never the first; a marker on it goes, the later ones follow; the next point keeps its place
    CHECK (! E::deletePoint (added, 0) && ! E::deletePoint (added, 9));
    CHECK (E::deletePoint (added, 3) && E::marker (added, E::sustainPoint) == -1 && std::abs (E::startOf (added, 3) - 2.5) < 1e-12);
    CHECK (E::deletePoint (added, 1) && E::marker (added, E::decayPoint) == -1);

    // the ADSR section's points toggle; tension and mode
    E::toggleMarker (e, E::loopStart, 1);
    CHECK (E::marker (e, E::loopStart) == 1);
    E::toggleMarker (e, E::loopStart, 1);
    CHECK (E::marker (e, E::loopStart) == -1);
    E::toggleMarker (e, E::sustainPoint, 3);
    CHECK (E::marker (e, E::sustainPoint) == 3);
    E::setTension (e, 2, -2.0f);
    E::setMode (e, 2, 9);
    CHECK (e.points[2].tension == -1.0f && E::mode (e, 2) == 9 && e.points[2].type == 0x1000009);
    E::setMode (e, 2, 13); // (not a mode)
    CHECK (E::mode (e, 2) == 9);
    E::setTension (e, 0, 0.5f); // (the first point has no segment)
    CHECK (e.points[0].tension == 0.0f);
}

TEST (issues190xm_fpc_envelope_edit_is_heard)
{
    // Issue #472: an edit in the editor is what the pad plays. One pad, a DC layer; the volume envelope off = the
    // sample's level throughout; switched on = FL's default ADSR (from 0); ATT at 64 halves the attack's time; a moved
    // sustain point holds its new level; the kit is written and read back as edited
    using namespace lynx;
    namespace E = fpcenv;
    auto kit = fpc::emptyKit();
    auto& pad = kit.pads[0];
    pad.note = 36;
    pad.layers = { fpc190z::layer ("dc.wav") };
    const auto samples = [] (const std::string&) { return fpc190z::dc (44100 * 3); };
    constexpr float velocity = 100.0f / 128.0f;
    const auto play = [&] (const fpc::Kit& k, int frames) {
        auto inst = fpc190z::instrument (k, samples);
        inst->noteOn (36, velocity);
        return fpc190z::run (*inst, frames);
    };

    const auto before = play (kit, 44100);
    const auto level = before[1000];
    CHECK (level > 0.01f && before[0] == level && before[40000] == level);

    auto edited = kit;
    E::setEnabled (E::envelopeOf (edited.pads[0], 0), true);
    // (written and read back: the state the channel keeps)
    const auto state = fpc::write (edited);
    const auto reread = fpc::read (state);
    CHECK (reread.has_value() && *reread == edited && fpc::write (*reread) == state);
    const auto on = play (*reread, 44100);
    CHECK (on[0] == 0.0f && on[2000] < level * 0.5f && on[2000] > 0.0f);
    const auto trace = FpcEnvelope (reread->pads[0].envelopes[0], false).trace (44100.0, -1, 1000);
    CHECK (std::abs (on[48 * 300] / level - trace[299]) < 0.02f); // (the gain ramps over each tick from the previous one)

    auto faster = edited;
    E::setKnob (E::envelopeOf (faster.pads[0], 0), E::attack, 64);
    const auto quick = play (faster, 44100);
    // (ATT 64 = ×0.5: the attack reaches its top in half the time)
    const auto reach = [level] (const std::vector<float>& out) {
        for (std::size_t i = 0; i < out.size(); ++i)
            if (out[i] >= 0.98f * level)
                return (int) i;
        return -1;
    };
    const auto full = reach (on), half = reach (quick);
    CHECK (full > 1000 && half > 0 && std::abs ((double) half / full - 0.5) < 0.03);

    auto lifted = edited;
    E::movePoint (E::envelopeOf (lifted.pads[0], 0), 2, E::startOf (E::envelopeOf (lifted.pads[0], 0), 2), 0.8, true);
    const auto held = play (lifted, 44100 * 2);
    CHECK (std::abs (held[44100 + 30000] / level - 0.8f) < 1.0e-3f);

    // an envelope switched off plays nothing of it again
    auto off = lifted;
    E::setEnabled (E::envelopeOf (off.pads[0], 0), false);
    CHECK (play (off, 44100) == before);
}
