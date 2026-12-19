// --- Live set (.als) interop, round 190xe (0.1.35): envelopes as Live 12.4.16 plays them (190ug's renders s2 / s6 / s6b):
// an envelope's first event is its "before the song" event whatever its time, the first of two envelopes on one
// parameter wins, a clip's Track Volume modulation runs −1 … 1, and a MIDI clip's relative modulation of its track's
// Volume / Pan or a Utility's Gain plays as pattern events. docs/analise/ALS_FORMAT.md §31.

#include "core/AlsDevices.h"
#include "core/FacetEq.h"
#include "core/LiveFader.h"
#include "core/MixSuite.h"
#include "core/XmlLite.h"

namespace als190xe
{
using als175a::bytesOf;
using als175a::midiNote;
using als175a::name;
using als175a::v;
using als190ug::clipEnvelope;
using als190ug::dbOf;
using als190ug::fe;
using als190ug::laneOf;
using als190ug::loop;
using als190ug::patternNamed;
using als190ug::reported;

// A MIDI track "Keys" (Volume 100 at `fader` with its modulation target 105, Pan 101 with 106), one arrangement clip "Mod"
// at beat 0 (8 beats, one long note) whose clip envelopes are `envelopes`; the main track's tempo envelopes `tempo`.
inline std::string modSet (const std::string& envelopes, double fader = 1.0, const std::string& tempo = {})
{
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    const auto notes = "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0, 8, 100) + "</Notes>" + v ("MidiKey", "69") + "</KeyTrack></KeyTracks></Notes>";
    const auto clip = "<MidiClip Id=\"0\" Time=\"0\">" + v ("CurrentStart", "0") + v ("CurrentEnd", "8") + v ("Name", "Mod") + loop (0, 8, false) +
                      "<Envelopes><Envelopes>" + envelopes + "</Envelopes></Envelopes>" + notes + "</MidiClip>";
    const auto mixer = "<Mixer><Volume><Manual Value=\"" + std::to_string (fader) + "\" /><AutomationTarget Id=\"100\" /><ModulationTarget Id=\"105\" /></Volume>" +
                       "<Pan><Manual Value=\"0\" /><AutomationTarget Id=\"101\" /><ModulationTarget Id=\"106\" /></Pan><Speaker><Manual Value=\"true\" /></Speaker>" +
                       "<Sends /></Mixer>";
    s += "<MidiTrack Id=\"10\">" + name ("Keys") + v ("TrackGroupId", "-1") + "<DeviceChain>" + mixer + "<AudioOutputRouting>" + v ("Target", "AudioOut/Main") +
         "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events>" + clip +
         "</Events></ArrangerAutomation></ClipTimeable><ClipSlotList /></MainSequencer><DeviceChain><Devices /></DeviceChain></DeviceChain>" +
         "<AutomationEnvelopes><Envelopes /></AutomationEnvelopes></MidiTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" +
         als175a::mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /><AutomationTarget Id=\"950\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
         "</DeviceChain><AutomationEnvelopes><Envelopes>" + tempo + "</Envelopes></AutomationEnvelopes></MainTrack>";
    s += "<Scenes /></LiveSet>\n</Ableton>\n";
    return s;
}

inline std::string tempoEnvelope (const std::string& events)
{
    return "<AutomationEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", "950") + "</EnvelopeTarget><Automation><Events>" + events +
           "</Events></Automation></AutomationEnvelope>";
}

inline std::optional<lynx::Song> load (const std::string& text, lynx::FlpImportReport* report = nullptr) { return als190ug::load (text, report); }

// dB of the track's volume lane at beat `beat` relative to 0 dB
inline double laneDb (const lynx::PatternEvents& lane, double beat) { return dbOf (lane.valueAt ((double) (beat * lynx::ppq))); }
} // namespace als190xe

// Utility's Gain knob law along its travel (core/LiveFader.h): 0 dB at 0.5, +35 at 1, linear in dB down to −17.5 at 0.25,
// gain ∝ q² below; Live's renders of a Gain modulation (m = ½, 0, −½) from 0 dB: −8.75, −17.5, −29.6 dB
TEST (als190xe_utility_gain_knob_law)
{
    using namespace lynx::livefader;
    CHECK (std::abs (utilityGainDb (0.5)) < 1e-9);
    CHECK (std::abs (utilityGainDb (1.0) - 35.0) < 1e-9);
    const auto q0 = utilityPosition (1.0);
    CHECK (std::abs (q0 - 0.5) < 1e-9);
    CHECK (std::abs (utilityGainDb (q0 * 0.75) + 8.75) < 0.01);
    CHECK (std::abs (utilityGainDb (q0 * 0.5) + 17.5) < 0.01);
    CHECK (std::abs (utilityGainDb (q0 * 0.25) + 29.6) < 0.1);
    CHECK (std::isinf (utilityGainDb (0.0)) && utilityGainAt (0.0) == 0.0);
    for (const auto db : { -60.0, -29.6, -17.5, -3.0, 0.0, 12.0, 35.0 }) // (the inverse)
        CHECK (std::abs (utilityGainDb (utilityPosition (std::pow (10.0, db / 20.0))) - db) < 1e-6);
    // the two pieces meet at 0.25 with nearly the same slope (70 dB per unit above, 40 / (0.25 ln 10) = 69.5 below)
    const auto below = (utilityGainDb (0.25) - utilityGainDb (0.25 - 1e-6)) / 1e-6;
    CHECK (std::abs (below - 160.0 / std::log (10.0)) < 0.01);
}

// A MIDI clip's Track Volume modulation plays as pattern events of the track's volume, Live's values: m = 1 → the fader,
// ½ → −8.5 dB, 0 → −17.0, −½ → −32.9, −1 → silence (fader at 0 dB); the fader comes back at the clip's end
TEST (als190xe_midi_clip_volume_modulation_plays_as_live)
{
    using namespace als190xe;
    lynx::FlpImportReport report;
    // steps at beats 0 / 1.6 / 3.2 / 4.8 / 6.4 (190ug's s6b), with the "before the song" event
    const auto steps = fe (-63072000.0, 1.0) + fe (0, 1.0) + fe (1.6, 1.0) + fe (1.6, 0.5) + fe (3.2, 0.5) + fe (3.2, 0.0) + fe (4.8, 0.0) + fe (4.8, -0.5) +
                       fe (6.4, -0.5) + fe (6.4, -1.0) + fe (8, -1.0);
    const auto s = load (modSet (clipEnvelope (105, steps)), &report);
    CHECK (s.has_value());
    if (! s)
        return;
    const auto* p = patternNamed (*s, "Mod");
    CHECK (p != nullptr);
    if (p == nullptr)
        return;
    const auto* vol = laneOf (*p, lynx::AutomationTargetKind::mixerVolume);
    CHECK (vol != nullptr);
    if (vol == nullptr)
        return;
    CHECK (std::abs (laneDb (*vol, 0.5)) < 0.2);
    CHECK (std::abs (laneDb (*vol, 2.4) + 8.5) < 0.3);
    CHECK (std::abs (laneDb (*vol, 4.0) + 17.0) < 0.3);
    CHECK (std::abs (laneDb (*vol, 5.6) + 32.9) < 0.5);
    CHECK (laneDb (*vol, 7.0) < -90.0);
    CHECK (std::abs (laneDb (*vol, 8.0)) < 0.2); // (back to the fader once the clip has played)
    CHECK (reported (report.approximated, "Clip modulation of the track's Volume") == 1);
    CHECK (reported (report.notReproduced, "Clip modulation envelopes") == 0);
}

// An envelope whose first event sits at time 0 (no "before the song" event): Live takes that event as the one before the
// song, so the clip plays the second value from its start (190ug's s6 w0: a 1 → 0 ramp played at −17 dB throughout)
TEST (als190xe_first_event_is_the_before_the_song_event)
{
    using namespace als190xe;
    const auto s = load (modSet (clipEnvelope (105, fe (0, 1.0) + fe (8, 0.0))));
    CHECK (s.has_value());
    if (! s)
        return;
    const auto* p = patternNamed (*s, "Mod");
    const auto* vol = p != nullptr ? laneOf (*p, lynx::AutomationTargetKind::mixerVolume) : nullptr;
    CHECK (vol != nullptr);
    if (vol == nullptr)
        return;
    for (const auto beat : { 0.0, 2.0, 4.0, 7.9 })
        CHECK (std::abs (laneDb (*vol, beat) + 17.0) < 0.3);
    // Track Panning modulation −1 → +1 the same way: hard right from the start (s6 w5)
    const auto s2 = load (modSet (clipEnvelope (106, fe (0, -1.0) + fe (8, 1.0))));
    CHECK (s2.has_value());
    if (! s2)
        return;
    const auto* p2 = patternNamed (*s2, "Mod");
    const auto* pan = p2 != nullptr ? laneOf (*p2, lynx::AutomationTargetKind::mixerPan) : nullptr;
    CHECK (pan != nullptr);
    if (pan != nullptr)
    {
        CHECK (pan->valueAt (0.0) > 0.99f);
        CHECK (pan->valueAt (4.0 * lynx::ppq) > 0.99f);
        CHECK (std::abs (pan->valueAt (8.0 * lynx::ppq) - 0.5f) < 0.01f); // (centred again after the clip)
    }
}

// Two tempo envelopes on the main track: Live plays the first (190ug's s2: the default set's one-event 120 BPM envelope
// before a 120 → 140 ramp added after it; Live's render stays at 120)
TEST (als190xe_first_of_two_envelopes_wins)
{
    using namespace als190xe;
    const auto twice = tempoEnvelope (fe (-63072000.0, 120.0)) + tempoEnvelope (fe (-63072000.0, 120.0) + fe (0, 120.0) + fe (28, 140.0));
    const auto s = load (modSet ({}, 1.0, twice));
    CHECK (s.has_value());
    if (! s)
        return;
    CHECK (std::abs (s->bpm - 120.0) < 1e-6);
    bool tempoAutomation = false;
    for (const auto& a : s->automations)
        tempoAutomation = tempoAutomation || a.target.kind == lynx::AutomationTargetKind::tempo;
    CHECK (! tempoAutomation);
    // the ramp alone still plays
    const auto one = load (modSet ({}, 1.0, tempoEnvelope (fe (-63072000.0, 120.0) + fe (0, 120.0) + fe (28, 140.0))));
    CHECK (one.has_value());
    if (! one)
        return;
    bool ramp = false;
    for (const auto& a : one->automations)
        ramp = ramp || a.target.kind == lynx::AutomationTargetKind::tempo;
    CHECK (ramp);
}

// Lot 7 (round 190xe): Live's guitar devices → LYNX's (core/AlsDevicesLot7.cpp; laws [ASSUMED], reported approximated)
namespace als190xe
{
inline std::optional<lynx::alsdev::Translated> device (const std::string& tag, const std::string& params)
{
    lynx::xml::Document doc;
    doc.parse ("<" + tag + " Id=\"0\"><On><Manual Value=\"true\" /></On>" + params + "</" + tag + ">");
    return lynx::alsdev::effectFromLiveDevice (doc.root(), {});
}
using als190bq::flag;
using als190bq::par;
} // namespace als190xe

TEST (als190xe_amp_cabinet_pedal_tube_translate)
{
    using namespace als190xe;
    namespace f = lynx::mixsuite::fret;
    namespace em = lynx::mixsuite::ember;
    // Amp, Lead model: Fret's guitar amp, gain 5.5 of 11, Bass 10 → +12 dB, Middle 5 flat, Volume 7 → 0 dB
    const auto amp = device ("Amp", par ("AmpType", 4) + par ("Bass", 10) + par ("Middle", 5) + par ("Treble", 2.5) + par ("Presence", 3)
                                        + par ("Gain", 5.5) + par ("Volume", 7) + flag ("DualMono", false) + par ("DryWet", 1));
    CHECK (amp.has_value());
    if (amp)
    {
        CHECK (amp->slot.kind == lynx::EffectKind::fretChannel && amp->approximate && amp->to == "Fret Channel");
        CHECK (std::abs (f::ampDrive (amp->slot.params[f::guitarDrive]) - 5.5) < 1e-3);
        CHECK (std::abs (f::shelfDb (amp->slot.params[f::lowGain]) - 12.0) < 1e-3);
        CHECK (std::abs (f::shelfDb (amp->slot.params[f::midGain])) < 1e-3);
        CHECK (std::abs (f::shelfDb (amp->slot.params[f::highGain]) + 6.0) < 1e-3);
        CHECK (std::abs (f::gainDb (amp->slot.params[f::output])) < 1e-3);
        CHECK (std::abs (f::preAmpDb (amp->slot.params[f::preAmp]) - lynx::alsdev::ampPreAmpDb (4)) < 1e-3);
        CHECK (amp->slot.params[f::driveIn] > 0.5f && amp->slot.params[f::compIn] < 0.5f && amp->slot.params[f::phaseCorrection] < 0.5f);
    }
    // the Bass model on Fret's bass amp
    const auto bassAmp = device ("Amp", par ("AmpType", 6) + par ("Gain", 2.2) + par ("Volume", 6));
    CHECK (bassAmp.has_value() && bassAmp->slot.params[f::driveModel] > 0.5f && std::abs (f::ampDrive (bassAmp->slot.params[f::bassDrive]) - 2.2) < 1e-3);

    // Cabinet 4x12, Far: a band between its low cut and a darker top than Near On-Axis
    const auto far = lynx::alsdev::cabinetCurve (2, 2, false), near = lynx::alsdev::cabinetCurve (2, 0, false);
    CHECK (far.highCutHz < near.highCutHz && far.lowCutHz > near.lowCutHz);
    CHECK (lynx::alsdev::cabinetCurve (0, 0, false).highCutHz > lynx::alsdev::cabinetCurve (2, 0, false).highCutHz); // (1x12 brighter than 4x12)
    const auto cab = device ("Cabinet", par ("CabinetType", 2) + par ("MicrophonePosition", 2) + flag ("MicrophoneTypeSwitch", false) + par ("DryWet", 0.5));
    CHECK (cab.has_value() && cab->slot.kind == lynx::EffectKind::facetEq);
    if (cab)
    {
        CHECK (cab->notes.dropped.size() == 1); // (Dry/Wet 50 %)
        CHECK (std::abs (cab->slot.params[(std::size_t) lynx::facet::param (3, 0)] - lynx::facet::shapeValue (lynx::facet::Shape::highCut)) < 1e-6f);
    }

    // Pedal, Fuzz: Ember's fuzz curve, Gain 0.5 → 18 dB, Output −3 dB, Bass +1 → +12 dB on band 1
    const auto pedal = device ("Pedal", par ("Type", 2) + par ("Gain", 0.5) + par ("Output", -3) + par ("Bass", 1) + par ("Mid", 0) + par ("Treble", 0)
                                            + par ("MidFreq", 1) + flag ("Sub", true) + par ("DryWet", 0.5));
    CHECK (pedal.has_value());
    if (pedal)
    {
        CHECK (pedal->slot.kind == lynx::EffectKind::ember && em::styleOf (pedal->slot.params[em::style]) == em::Style::fuzz);
        CHECK (std::abs (em::driveDb (pedal->slot.params[em::drive]) - 18.0) < 1e-3);
        CHECK (std::abs (em::toneDb (pedal->slot.params[(std::size_t) em::bandExtra (0, 2)]) - 12.0) < 1e-3);
        CHECK (std::abs (pedal->slot.params[em::mix] - 0.5f) < 1e-6f && pedal->slot.params[em::autoGain] == 0.0f);
        CHECK (pedal->notes.dropped.size() == 1); // (Sub)
    }
    // Dynamic Tube: the tube curve, Drive 12 dB
    const auto tube = device ("Tube", par ("Type", 1) + par ("PreDrive", 12) + par ("PostDrive", -2) + par ("Bias", 0.1) + par ("AutoBias", 0) + par ("Tone", 0)
                                          + par ("DryWet", 1));
    CHECK (tube.has_value() && tube->slot.kind == lynx::EffectKind::ember && std::abs (em::driveDb (tube->slot.params[em::drive]) - 12.0) < 1e-3);
    // a device element without its parameters stays untranslated (the importer drops and lists it, as before)
    CHECK (! device ("Amp", par ("Gain", 3)).has_value());
}

// G-alsExport (round 190xe): an effect an .als import translated goes back as the Live device it came from — as it was,
// or with its changed settings mapped back through the translator's law — with its automation on the device's own
// parameter
namespace als190xe
{
// one MIDI track "Keys" (Id 10) with a clip, `devices` and `envelopes` (its automation)
inline std::string deviceSet (const std::string& devices, const std::string& envelopes)
{
    using als175a::mixer;
    using als175a::name;
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    s += "<MidiTrack Id=\"10\">" + name ("Keys") + v ("TrackGroupId", "-1") + "<DeviceChain>" + mixer (100, 1.0, 0.0, true) + "<AudioOutputRouting>" +
         v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events><MidiClip Id=\"0\" Time=\"0\">" +
         v ("CurrentStart", "0") + v ("CurrentEnd", "4") + loop (0, 4, false) + "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0, 1, 100) + "</Notes>" +
         v ("MidiKey", "60") + "</KeyTrack></KeyTracks></Notes></MidiClip></Events></ArrangerAutomation></ClipTimeable></MainSequencer><DeviceChain><Devices>" + devices +
         "</Devices></DeviceChain></DeviceChain><AutomationEnvelopes><Envelopes>" + envelopes + "</Envelopes></AutomationEnvelopes></MidiTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" +
         mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
         "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
    return s;
}
inline std::string utility (double gain, int target)
{
    return "<StereoGain Id=\"3\"><On><Manual Value=\"true\" /></On>" + v ("UserName", "") + "<Gain><Manual Value=\"" + als190bq::num (gain) + "\" />" +
           "<MidiControllerRange><Min Value=\"0\" /><Max Value=\"3.981071711\" /></MidiControllerRange><AutomationTarget Id=\"" + std::to_string (target) + "\" /></Gain>" +
           par ("StereoWidth", 1.0) + par ("Balance", 0.0) + flag ("Mute", false) + flag ("BassMono", false) + flag ("ChannelMode", false) + v ("LegacyMode", "false") +
           "</StereoGain>";
}
// the exported set's first device of track `track` (its tag), and the Manual of its member `member`
inline bool exportedDevice (const std::string& xml, const std::string& tag, const std::string& member, double& manual, std::string* pointee = nullptr)
{
    lynx::xml::Document doc;
    if (! doc.parse (xml))
        return false;
    const auto tracks = doc.root().path ("LiveSet/Tracks");
    for (const auto& t : tracks.children())
        for (const auto& d : t.path ("DeviceChain/DeviceChain/Devices").children())
            if (d.name() == tag)
            {
                manual = d.number (member + "/Manual", -1.0e9);
                if (pointee != nullptr)
                    *pointee = d.path (member + "/AutomationTarget").attr ("Id");
                return true;
            }
    return false;
}
} // namespace als190xe

// Auto Pan-Tremolo's panner (rate in Hz, and in sixteenths) → Auto-pan; Spectrum → Wave Candy
TEST (als190xe_autopan2_and_spectrum_translate)
{
    using namespace lynx;
    const auto pan = [] (int mode, int timeMode) {
        return als190xe::device ("AutoPan2", "<Mode><Manual Value=\"" + std::to_string (mode) + "\" /></Mode>"
                                             "<Modulation_Amount><Manual Value=\"0.33\" /></Modulation_Amount>"
                                             "<Modulation_TimeMode><Manual Value=\"" + std::to_string (timeMode) + "\" /></Modulation_TimeMode>"
                                             "<Modulation_Frequency><Manual Value=\"0.26\" /></Modulation_Frequency>"
                                             "<Modulation_Sixteenth><Manual Value=\"16\" /></Modulation_Sixteenth>"
                                             "<Modulation_Phase><Manual Value=\"180\" /></Modulation_Phase>");
    };
    const auto a = pan (0, 0);
    CHECK (a.has_value() && a->slot.kind == EffectKind::autoPan);
    if (a)
    {
        CHECK (std::abs (autopan::rateHz (a->slot.params[autopan::rate]) - 0.26) < 0.01);
        CHECK (std::abs (a->slot.params[1] - 0.665f) < 1e-3);
    }
    // (round 191h-A: Modulation_TimeMode by AutoFilter2's table — 5 = sixteenths, 2 = the synced list; the tremolo on
    // Fruity PanOMatic: Als191haTests.inc)
    const auto b = pan (0, 5); // 16 sixteenths = 4 beats a cycle
    CHECK (b.has_value() && b->slot.params[autopan::source] == 0.0f && std::abs (b->slot.params[0] - 4.0f / 64.0f) < 1e-6);
    const auto t = pan (1, 0); // the tremolo
    CHECK (t.has_value() && t->slot.kind == EffectKind::fruityPanOMatic);
    const auto c = als190xe::device ("SpectrumAnalyzer", "");
    CHECK (c.has_value() && c->slot.kind == EffectKind::waveCandy && ! c->approximate);
}

TEST (als190xe_live_devices_go_back_as_live_devices)
{
    using namespace als190xe;
    // Utility at −6 dB (0.5012), its Gain automated 0.5 → 1 (0 dB)
    const auto envelope = "<AutomationEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", "700") + "</EnvelopeTarget><Automation><Events>" + fe (-63072000.0, 0.5012) +
                          fe (4.0, 1.0) + "</Events></Automation></AutomationEnvelope>";
    lynx::FlpImportReport report;
    const auto song = load (deviceSet (utility (0.5012, 700), envelope), &report);
    CHECK (song.has_value());
    if (! song)
        return;
    int insert = -1;
    for (std::size_t m = 0; m < song->mixer.size(); ++m)
        for (const auto& fx : song->mixer[m].effects)
            if (fx.kind == lynx::EffectKind::utility && ! fx.liveOrigin.empty())
                insert = (int) m;
    CHECK (insert > 0);
    if (insert <= 0)
        return;
    const auto& slot = song->mixer[(std::size_t) insert].effects.front();
    CHECK (slot.liveOrigin.fingerprint == lynx::liveOriginFingerprint (slot));
    // unchanged: Live's own device, its value as saved, and the automation on its own Gain
    const auto out = lynx::exportAls (*song);
    double gain = 0.0;
    std::string pointee;
    CHECK (exportedDevice (out.xml, "StereoGain", "Gain", gain, &pointee) && std::abs (gain - 0.5012) < 1.0e-6);
    CHECK (out.liveDevicesWritten == 1);
    CHECK (std::none_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Effect not exported") != std::string::npos; }));
    CHECK (std::none_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Automation not exported") != std::string::npos; }));
    {
        lynx::xml::Document doc;
        CHECK (doc.parse (out.xml));
        bool found = false;
        for (const auto& t : doc.root().path ("LiveSet/Tracks").children())
            for (const auto& e : t.path ("AutomationEnvelopes/Envelopes").children ("AutomationEnvelope"))
                if (e.value ("EnvelopeTarget/PointeeId") == pointee)
                {
                    const auto events = e.path ("Automation/Events").children();
                    found = events.size() >= 2 && std::abs (std::stod (events.back().attr ("Value")) - 1.0) < 1.0e-3;
                }
        CHECK (found);
    }
    // edited in LYNX to −12 dB: the device goes back with Gain 0.2512
    auto edited = *song;
    edited.mixer[(std::size_t) insert].effects.front().params[0] = (float) ((-12.0 + 24.0) / 48.0);
    const auto out2 = lynx::exportAls (edited);
    CHECK (exportedDevice (out2.xml, "StereoGain", "Gain", gain) && std::abs (20.0 * std::log10 (gain) + 12.0) < 0.05);
    // (a .lynx save keeps the origin: the selftest's als190xe check, src/Als190xeCheck.inc)
}

// Take lanes (190ww: 26 → 0): an imported track's lanes go back as Live 12's TakeLanes, its main lane as the track's clips
TEST (als190xe_take_lanes_go_back_as_live_take_lanes)
{
    using namespace als190xe;
    using als175a::mixer;
    using als175a::name;
    const auto clip = [] (double at, const std::string& title, int key) {
        return "<MidiClip Id=\"0\" Time=\"" + als190bq::num (at) + "\">" + v ("CurrentStart", als190bq::num (at)) + v ("CurrentEnd", als190bq::num (at + 4)) + loop (0, 4, false) +
               v ("Name", title) + "<Notes><KeyTracks><KeyTrack Id=\"0\"><Notes>" + midiNote (0, 1, 100) + "</Notes>" + v ("MidiKey", std::to_string (key)) +
               "</KeyTrack></KeyTracks></Notes></MidiClip>";
    };
    const auto lane = [] (const std::string& title, const std::string& clips) {
        return "<TakeLane Id=\"0\">" + v ("Height", "51") + "<ClipAutomation><Events>" + clips + "</Events></ClipAutomation>" + v ("Name", title) + "</TakeLane>";
    };
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Ableton MajorVersion=\"5\" MinorVersion=\"12.0_12402\" Creator=\"test\">\n<LiveSet><Tracks>";
    s += "<MidiTrack Id=\"10\">" + name ("Keys") + v ("TrackGroupId", "-1") + "<TakeLanes><TakeLanes>" + lane ("Take 1", clip (0, "a", 60)) + lane ("Take 2", clip (0, "b", 64)) +
         "</TakeLanes>" + v ("AreTakeLanesFolded", "false") + "</TakeLanes><DeviceChain>" + mixer (100, 1.0, 0.0, true) + "<AudioOutputRouting>" +
         v ("Target", "AudioOut/Main") + "</AudioOutputRouting><MainSequencer><ClipTimeable><ArrangerAutomation><Events>" + clip (0, "main", 60) +
         "</Events></ArrangerAutomation></ClipTimeable></MainSequencer><DeviceChain><Devices /></DeviceChain></DeviceChain></MidiTrack>";
    s += "</Tracks><MainTrack><DeviceChain>" +
         mixer (900, 1.0, 0.0, true, {}, "<Tempo><Manual Value=\"120\" /></Tempo><TimeSignature><Manual Value=\"201\" /></TimeSignature>") +
         "</DeviceChain></MainTrack><Scenes /></LiveSet>\n</Ableton>\n";
    const auto song = load (s);
    CHECK (song.has_value());
    if (! song)
        return;
    const auto out = lynx::exportAls (*song);
    CHECK (out.takeLanesWritten == 2);
    lynx::xml::Document doc;
    CHECK (doc.parse (out.xml));
    int midiTracks = 0;
    for (const auto& t : doc.root().path ("LiveSet/Tracks").children ("MidiTrack"))
    {
        ++midiTracks;
        const auto lanes = t.path ("TakeLanes/TakeLanes").children ("TakeLane");
        CHECK (lanes.size() == 2);
        if (lanes.size() != 2)
            continue;
        CHECK (lanes[0].value ("Name") == "Take 1" && lanes[1].value ("Name") == "Take 2");
        const auto first = lanes[0].path ("ClipAutomation/Events").children ("MidiClip");
        const auto second = lanes[1].path ("ClipAutomation/Events").children ("MidiClip");
        CHECK (first.size() == 1 && second.size() == 1);
        if (second.size() == 1)
            CHECK (second[0].value ("TakeId") == "2" && second[0].value ("Disabled") == "false");
        // the main lane: only its own clip, playing
        const auto main = t.path ("DeviceChain/MainSequencer/ClipTimeable/ArrangerAutomation/Events").children ("MidiClip");
        CHECK (main.size() == 1 && (main.empty() || main[0].value ("Disabled") == "false"));
    }
    CHECK (midiTracks == 1);
    // and back: the lanes come in again under their track
    const auto again = lynx::importAls (std::vector<std::uint8_t> (out.bytes.begin(), out.bytes.end()));
    CHECK (again.has_value());
    if (again)
        CHECK (std::count_if (again->playlistTracks.begin(), again->playlistTracks.end(), [] (const lynx::PlaylistTrack& t) { return t.takeLane; }) == 2);
}

// Phaser-Flanger by its Mode: Phaser → Fruity Phaser, Flanger → Fruity Flanger, Doubler → Orbit's Doubler (round 190xe)
TEST (als190xe_phaser_flanger_translates_by_mode)
{
    using namespace lynx;
    const auto pf = [] (int mode, double hz) {
        return als190xe::device ("PhaserNew", "<Mode><Manual Value=\"" + std::to_string (mode) + "\" /></Mode>"
                                              "<Modulation_Amount><Manual Value=\"0.5\" /></Modulation_Amount>"
                                              "<Modulation_Frequency><Manual Value=\"" + std::to_string (hz) + "\" /></Modulation_Frequency>"
                                              "<Notches><Manual Value=\"10\" /></Notches>"
                                              "<CenterFrequency><Manual Value=\"632.4555\" /></CenterFrequency>"
                                              "<FlangerDelayTime><Manual Value=\"0.0025\" /></FlangerDelayTime>"
                                              "<Feedback><Manual Value=\"0.5\" /></Feedback>"
                                              "<DryWet><Manual Value=\"0.75\" /></DryWet>"
                                              "<OutputGain><Manual Value=\"1\" /></OutputGain>");
    };
    const auto phaser = pf (0, 0.5);
    CHECK (phaser.has_value() && phaser->slot.kind == EffectKind::fruityPhaser && phaser->approximate);
    if (phaser)
    {
        const auto& p = phaser->slot.params;
        CHECK (std::abs (phaserfx::sweepHz (p[0], false) - 0.5f) < 1e-3f && p[3] == 0.0f);
        CHECK (std::abs (p[1] - 0.25f) < 1e-3f && std::abs (p[2] - 0.75f) < 1e-3f); // 632 Hz: halfway on 20 Hz … 20 kHz
        CHECK (phaserfx::fromParams (p.data())[5] == 9 && phaserfx::fromParams (p.data())[6] == 500);
        CHECK (std::abs (p[7] - 0.25f) < 1e-6f && std::abs (p[8] - 0.5f) < 1e-6f); // 75 % wet; unity gain
    }
    const auto fast = pf (0, 5.0); // past the small range: the large one
    CHECK (fast.has_value() && fast->slot.params[3] == 1.0f && std::abs (phaserfx::sweepHz (fast->slot.params[0], true) - 5.0f) < 1e-3f);
    const auto flanger = pf (1, 1.0);
    CHECK (flanger.has_value() && flanger->slot.kind == EffectKind::fruityFlanger);
    if (flanger)
    {
        // FL's law: ((k + 1) v) / (k v + 1); 2.5 ms of 20 at k = −0.8, 1 Hz of 5 at k = −0.9
        const auto law = [] (double v, double k) { return ((k + 1.0) * v) / (k * v + 1.0); };
        CHECK (std::abs (law (flanger->slot.params[0], -0.8) * 20.0 - 2.5) < 0.01);
        CHECK (std::abs (law (flanger->slot.params[2], -0.9) * 5.0 - 1.0) < 0.01);
    }
    const auto doubler = pf (2, 0.5);
    CHECK (doubler.has_value() && doubler->slot.kind == EffectKind::orbit);
    if (doubler)
        CHECK (echosuite::orbit::modeOf (doubler->slot.params[echosuite::orbit::mode]) == echosuite::orbit::Mode::doubler && std::abs (doubler->slot.params[echosuite::orbit::mix] - 0.75f) < 1e-6f);
    CHECK (! pf (3, 1.0).has_value());
}

// Operator → Tetra goes back to Live as the Operator it was; the Main track keeps its name (round 190xe)
TEST (als190xe_operator_goes_back_as_operator)
{
    using namespace als190xe;
    auto text = modSet ("");
    const auto at = text.find ("<DeviceChain><Devices /></DeviceChain>");
    CHECK (at != std::string::npos);
    if (at == std::string::npos)
        return;
    text.replace (at, std::string ("<DeviceChain><Devices /></DeviceChain>").size(),
                  "<DeviceChain><Devices>" + als190ed::operatorDevice (0, { 0.8, 0.251188643, 0.000316227757, 0.000316227757 }, 0, 2) + "</Devices></DeviceChain>");
    const auto song = load (text);
    CHECK (song.has_value());
    if (! song)
        return;
    int tetra = -1;
    for (std::size_t i = 0; i < song->channels.size(); ++i)
        if (song->channels[i].instrument == lynx::InstrumentKind::tetra)
            tetra = (int) i;
    CHECK (tetra >= 0);
    if (tetra < 0)
        return;
    const auto& ch = song->channels[(std::size_t) tetra];
    CHECK (! ch.liveOrigin.empty() && ch.liveOrigin.fingerprint == lynx::liveOriginFingerprint (ch));
    const auto countOperators = [] (const std::string& xml, std::string* mainName) {
        lynx::xml::Document doc;
        if (! doc.parse (xml))
            return -1;
        int n = 0;
        for (const auto& t : doc.root().path ("LiveSet/Tracks").children ("MidiTrack"))
            n += (int) t.path ("DeviceChain/DeviceChain/Devices").children ("Operator").size();
        if (mainName != nullptr)
            *mainName = doc.root().path ("LiveSet/MainTrack").value ("Name/EffectiveName");
        return n;
    };
    const auto out = lynx::exportAls (*song);
    std::string mainName;
    CHECK (countOperators (out.xml, &mainName) == 1 && out.liveDevicesWritten >= 1);
    CHECK (mainName == "Main");
    CHECK (std::none_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Instrument not exported") != std::string::npos; }));
    // edited in LYNX: Live's device still goes back, and the report says the edit is not in it
    auto edited = *song;
    // (round 191h-A: an edited value with an element of its own now goes back in it, Als191haTests.inc; this Operator holds no PitchBendRange for the wheel's range)
    edited.channels[(std::size_t) tetra].misc.pitchRange += 7;
    const auto out2 = lynx::exportAls (edited);
    CHECK (countOperators (out2.xml, nullptr) == 1);
    CHECK (std::any_of (out2.notes.begin(), out2.notes.end(), [] (const std::string& n) { return n.find ("instrument imported from Live") != std::string::npos; }));
}

// Lot 7's devices say in the import report that they are approximated (round 190xe)
TEST (als190xe_lot7_reported_as_approximated)
{
    using namespace als190xe;
    const auto amp = device ("Amp", par ("AmpType", 4) + par ("Bass", 5) + par ("Middle", 5) + par ("Treble", 5) + par ("Presence", 5) + par ("Gain", 5)
                                        + par ("Volume", 7) + flag ("DualMono", false) + par ("DryWet", 1));
    CHECK (amp.has_value());
    if (amp)
        CHECK (amp->approximate && std::any_of (amp->notes.approximated.begin(), amp->notes.approximated.end(),
                                                [] (const std::string& n) { return n.find ("approximated") != std::string::npos; }));
}
