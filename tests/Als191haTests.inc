// --- Live set (.als) / Live preset interop, round 191h-A (0.1.35, G-presets 5136a2, G-alsImport fa1194, G-alsExport
// 874f25): lot 8 of Live's devices on LYNX natives (core/AlsDevicesLot8.cpp), Auto Pan-Tremolo's rate table, and an
// edited translated device written back as the Live device it came from.

#include "core/AlsDevices.h"
#include "core/AlsExport.h"
#include "core/EchoSuite.h"
#include "core/FmSynth.h"
#include "core/FreqShifterFl.h"
#include "core/FruityBasicFx.h"
#include "core/LynxTune.h"
#include "core/Rack.h"
#include "core/XmlLite.h"
#include "core/physmod/LynxModel.h"

namespace als191ha
{
using als175a::v;
using als190bq::flag;
using als190bq::par;

inline std::optional<lynx::alsdev::Translated> device (const std::string& tag, const std::string& params, double bpm = 120.0)
{
    lynx::xml::Document doc;
    doc.parse ("<" + tag + " Id=\"0\"><On><Manual Value=\"true\" /></On>" + params + "</" + tag + ">");
    lynx::alsdev::Context context;
    context.bpm = bpm;
    return lynx::alsdev::effectFromLiveDevice (doc.root(), context);
}
inline bool hasNote (const std::vector<std::string>& notes, const std::string& part)
{
    return std::any_of (notes.begin(), notes.end(), [&] (const std::string& n) { return n.find (part) != std::string::npos; });
}
// the report keeps its lines as text -> count
inline bool hasNote (const std::map<std::string, int>& notes, const std::string& part)
{
    return std::any_of (notes.begin(), notes.end(), [&] (const auto& n) { return n.first.find (part) != std::string::npos; });
}
// the frequency of a steady tone by its rising zero crossings over `n` samples from `from`
inline double toneHz (const std::vector<float>& x, std::size_t from, std::size_t n, double rate)
{
    int crossings = 0;
    std::size_t first = 0, last = 0;
    for (std::size_t i = from + 1; i < from + n && i < x.size(); ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            if (crossings == 0)
                first = i;
            last = i;
            ++crossings;
        }
    return crossings > 1 ? (crossings - 1) * rate / (double) (last - first) : 0.0;
}
} // namespace als191ha

// Shifter: Pitch mode on Pitch shift, Frequency / Ring mode on FL's Frequency Shifter (Wide = the right side's mirrored
// band, Dry/Wet = the slot's mix); the legacy Frequency Shifter the same way
TEST (als191ha_shifter_and_frequency_shifter_translate)
{
    using namespace lynx;
    using namespace als191ha;
    const auto pitch = device ("Shifter", par ("Global_ShifterMode", 0) + par ("Pitch_Coarse", -12) + par ("Pitch_Fine", 0.25) + par ("Pitch_WindowSize", 0.06)
                                              + par ("Global_DryWet", 0.5) + flag ("Global_Wide", false) + par ("Lfo_AmountPitch", 0.0) + flag ("Delay_On", true)
                                              + par ("Delay_Feedback", 0.4));
    CHECK (pitch && pitch->slot.kind == EffectKind::pitchShift && pitch->approximate);
    if (pitch)
    {
        CHECK (formatEffectParam (EffectKind::pitchShift, 0, pitch->slot.params[0], 120.0) == "-12 st");
        CHECK (formatEffectParam (EffectKind::pitchShift, 1, pitch->slot.params[1], 120.0) == "+25 ct");
        CHECK (formatEffectParam (EffectKind::pitchShift, 3, pitch->slot.params[3], 120.0) == "60 ms");
        CHECK (std::abs (pitch->slot.params[2] - 0.5f) < 1e-6f);
        CHECK (hasNote (pitch->notes.dropped, "the delay"));
    }
    // Frequency mode: 960 + 42.6 Hz, Wide, 40 % wet
    const auto shift = device ("Shifter", par ("Global_ShifterMode", 1) + par ("ModBasedShifting_FShift_Coarse", 960) + par ("ModBasedShifting_Fine", 42.6)
                                              + par ("ModBasedShifting_RingMod_Coarse", 1000) + par ("Global_DryWet", 0.4) + flag ("Global_Wide", true)
                                              + par ("Lfo_Amount", 450.0));
    CHECK (shift && shift->slot.kind == EffectKind::flFrequencyShifter);
    if (shift)
    {
        float p[fsfl::numParams];
        std::copy (shift->slot.params.begin(), shift->slot.params.begin() + fsfl::numParams, p);
        CHECK (fsfl::paramText (2, p[2], p) == "1002.6 Hz (20 kHz range)");
        CHECK (fsfl::paramText (1, p[1]) == "Frequency shifter HQ");
        CHECK (p[4] == 1.0f && p[5] == 0.0f && p[0] == 1.0f && std::abs (shift->slot.mix - 0.4f) < 1e-6f);
        CHECK (hasNote (shift->notes.dropped, "LFO on the frequency"));
        CHECK (! shift->links.empty() && shift->links[0].live == "ModBasedShifting_FShift_Coarse");
    }
    // Ring mode at 440 Hz
    const auto ring = device ("Shifter", par ("Global_ShifterMode", 2) + par ("ModBasedShifting_RingMod_Coarse", 440) + par ("ModBasedShifting_Fine", 0)
                                             + par ("Global_DryWet", 1.0) + flag ("ModBasedShifting_RingMod_Drive", true) + par ("ModBasedShifting_RingMod_DriveAmount", 6));
    CHECK (ring && ring->slot.kind == EffectKind::flFrequencyShifter);
    if (ring)
    {
        float p[fsfl::numParams];
        std::copy (ring->slot.params.begin(), ring->slot.params.begin() + fsfl::numParams, p);
        CHECK (fsfl::paramText (1, p[1]) == "Ring modulator" && fsfl::paramText (2, p[2], p) == "440.0 Hz (20 kHz range)");
        CHECK (hasNote (ring->notes.dropped, "Drive"));
    }
    // the legacy device: Shift mode −320 + 28.9 Hz, 71 % wet, InvertR
    const auto legacy = device ("FrequencyShifter", par ("ModulationMode", 0) + par ("Coarse", -320) + par ("Fine", 28.9) + par ("RingModCoarse", 1000)
                                                        + par ("Amount", 0.71) + flag ("InvertR", true) + flag ("DriveOn", false) + par ("LfoAmount", 0.0));
    CHECK (legacy && legacy->slot.kind == EffectKind::flFrequencyShifter && legacy->from == "Frequency Shifter");
    if (legacy)
    {
        float p[fsfl::numParams];
        std::copy (legacy->slot.params.begin(), legacy->slot.params.begin() + fsfl::numParams, p);
        CHECK (fsfl::paramText (2, p[2], p) == "-291.1 Hz (20 kHz range)");
        CHECK (p[5] == 0.0f && std::abs (legacy->slot.mix - 0.71f) < 1e-6f);
    }
    // the law and its ends
    CHECK (alsdev::flShifterFrequencyValue (0.0, false) == 0.5f && alsdev::flShifterFrequencyValue (0.0, true) == 0.0f);
    CHECK (alsdev::flShifterFrequencyValue (30000.0, false) == 1.0f && alsdev::flShifterFrequencyValue (-30000.0, false) == 0.0f);
    CHECK (! device ("Shifter", par ("Pitch_Coarse", 3)).has_value());
}

// FL's Frequency Shifter as the Shifter's Wide sets it: the left side shifts a 1 kHz tone up by 100 Hz, the right side
// (its mirrored band) down
TEST (als191ha_wide_shifts_the_right_side_the_other_way)
{
    using namespace lynx;
    const auto t = als191ha::device ("Shifter", als191ha::par ("Global_ShifterMode", 1) + als191ha::par ("ModBasedShifting_FShift_Coarse", 100)
                                                    + als191ha::par ("ModBasedShifting_Fine", 0) + als191ha::par ("Global_DryWet", 1.0) + als191ha::flag ("Global_Wide", true));
    CHECK (t.has_value());
    if (! t)
        return;
    auto fx = makeEffect (t->slot);
    constexpr double rate = 48000.0;
    fx->prepare (rate);
    const int n = 48000;
    std::vector<float> l ((std::size_t) n), r ((std::size_t) n);
    for (int i = 0; i < n; ++i)
        l[(std::size_t) i] = r[(std::size_t) i] = (float) (0.5 * std::sin (2.0 * 3.14159265358979 * 1000.0 * i / rate));
    for (int at = 0; at < n; at += 512)
        fx->process (l.data() + at, r.data() + at, std::min (512, n - at), t->slot.params, 120.0);
    const auto hzL = als191ha::toneHz (l, 12000, 36000, rate), hzR = als191ha::toneHz (r, 12000, 36000, rate);
    CHECK (std::abs (hzL - 1100.0) < 2.0);
    CHECK (std::abs (hzR - 900.0) < 2.0);
}

// The legacy Phaser and Flanger on Fruity Phaser / Fruity Flanger by lot 7's laws
TEST (als191ha_legacy_phaser_and_flanger_translate)
{
    using namespace lynx;
    using namespace als191ha;
    const auto lfo = [] (double hz, int rateType, double phase) {
        return "<Lfo>" + par ("Type", 0) + par ("Frequency", hz) + par ("RateType", rateType) + par ("BeatRate", 9) + par ("StereoMode", 0) + par ("Phase", phase)
               + flag ("IsOn", true) + "</Lfo>";
    };
    const auto ph = device ("Phaser", par ("DryWet", 1) + flag ("SecondOrder", true) + par ("PoleCount", 4) + par ("Q", 1) + par ("CenterFrequency", 1000)
                                          + par ("Feedback", 0.5) + par ("LfoAmount", 0.5) + "<EnvelopeFollower>" + par ("Amount", 0.0) + "</EnvelopeFollower>"
                                          + lfo (0.5, 0, 180));
    CHECK (ph && ph->slot.kind == EffectKind::fruityPhaser && ph->from == "Phaser");
    if (ph)
    {
        alsdev::ModFxSettings s;
        s.hz = 0.5;
        s.amount = 0.5;
        s.centreHz = 1000.0;
        s.notches = 4.0;
        s.feedback = 0.5;
        s.offset = 180.0;
        alsdev::Translated same;
        alsdev::fruityPhaserOf (s, same);
        for (int k = 0; k < 9; ++k)
            CHECK (std::abs (ph->slot.params[(std::size_t) k] - same.slot.params[(std::size_t) k]) < 1e-6f);
    }
    // the flanger, synced at a quarter note at 120 BPM (2 Hz), negative feedback, a 500 Hz high pass listed
    const auto fl = device ("Flanger", par ("DryWet", 0.5) + par ("DelayTime", 2.5) + par ("Feedback", 0.6) + flag ("FeedbackSign", false) + par ("LfoAmount", 1.0)
                                           + par ("Hipass", 500) + "<EnvelopeFollower>" + par ("Amount", 0.0) + "</EnvelopeFollower>" + lfo (0.1, 1, 180));
    CHECK (fl && fl->slot.kind == EffectKind::fruityFlanger);
    if (fl)
    {
        CHECK (fl->slot.params[7] == 1.0f && std::abs (fl->slot.params[6] - 0.6f) < 1e-6f);
        CHECK (hasNote (fl->notes.dropped, "high pass at 500 Hz") && hasNote (fl->notes.approximated, "synced LFO rate held at 2 Hz"));
    }
}

// Auto Pan-Tremolo: Modulation_TimeMode read by Auto Filter's (AutoFilter2) table — the one table; a tremolo on Fruity
// PanOMatic's volume LFO (volume 1 − a / 2, amount a / 2); the legacy Auto Pan in phase the same way
TEST (als191ha_auto_pan_tremolo_rate_table_and_tremolo)
{
    using namespace lynx;
    using namespace als191ha;
    const auto ap = [] (int mode, int timeMode, int synced, double sixteenths, double phase, int wave = 0) {
        return device ("AutoPan2", par ("Mode", mode) + par ("Modulation_Amount", 1.0) + par ("Modulation_Waveform", wave) + par ("Modulation_TimeMode", timeMode)
                                       + par ("Modulation_Frequency", 2.0) + par ("Modulation_Time", 1.0) + par ("Modulation_SyncedRate", synced)
                                       + par ("Modulation_Sixteenth", sixteenths) + par ("Modulation_Phase", phase) + par ("Modulation_StereoMode", 0)
                                       + par ("Modulation_Spin", 0.15625));
    };
    // "Pan Sixteenth Stutter": TimeMode 2, SyncedRate 17 = 1/16 (190xe read its Sixteenth 16 as 4 beats)
    const auto stutter = ap (0, 2, 17, 16, 180);
    CHECK (stutter && stutter->slot.kind == EffectKind::autoPan && std::abs (stutter->slot.params[0] * 64.0 - 0.25) < 1e-5);
    CHECK (stutter && ! hasNote (stutter->notes.dropped, "Spin")); // (Spin is only Live's StereoMode 1)
    // the table: 12 = 1/4, 15 = 1/8, triplet and dotted, sixteenths
    CHECK (std::abs (alsdev::autoFilter2LfoBeats (2, 1.0, 1.0, 12, 4.0, 120.0) - 1.0) < 1e-9);
    CHECK (std::abs (alsdev::autoFilter2LfoBeats (2, 1.0, 1.0, 15, 4.0, 120.0) - 0.5) < 1e-9);
    const auto triplet = ap (0, 3, 12, 4, 180), dotted = ap (0, 4, 12, 4, 180), soft = ap (0, 5, 12, 2, 180);
    CHECK (triplet && std::abs (triplet->slot.params[0] * 64.0 - 2.0 / 3.0) < 1e-5);
    CHECK (dotted && std::abs (dotted->slot.params[0] * 64.0 - 1.5) < 1e-5);
    CHECK (soft && std::abs (soft->slot.params[0] * 64.0 - 0.5) < 1e-5);
    // the tremolo ("Trem Vintage Eights": 1/8 at 120 BPM = 0.25 s), full depth: volume 0.5, amount 0.5, square for wave 5
    const auto trem = ap (1, 2, 15, 33, 180, 5);
    CHECK (trem && trem->slot.kind == EffectKind::fruityPanOMatic && trem->to == "Fruity PanOMatic (volume LFO)");
    if (trem)
    {
        const auto st = flbasic::panOMaticFromParams (trem->slot.params.data());
        CHECK (st.target == 2 && st.vol == 128 && st.amount == 128 && st.shape == 2 && st.pan == 128);
        CHECK (std::abs (alsdev::panOMaticPeriodSeconds (st.speed) - 0.25) < 0.005);
    }
    // a pan whose sides are 16° apart is a tremolo; 90° … 270° a pan
    const auto near0 = ap (0, 5, 12, 2, 16), wide = ap (0, 0, 12, 4, 264);
    CHECK (near0 && near0->slot.kind == EffectKind::fruityPanOMatic && wide && wide->slot.kind == EffectKind::autoPan);
    // the speed inverse over PanOMatic's range
    for (const auto s : { 0.06, 0.25, 1.0, 4.0, 30.0 })
        CHECK (std::abs (alsdev::panOMaticPeriodSeconds (alsdev::panOMaticSpeedFor (s)) - s) < 0.01 * s + 1e-4);
    // the legacy Auto Pan with Phase 0 at a synced quarter note, depth 0.6
    const auto legacy = device ("AutoPan", "<Lfo>" + par ("Type", 0) + par ("Frequency", 1.0) + par ("RateType", 1) + par ("BeatRate", 9) + par ("StereoMode", 0)
                                               + par ("Phase", 0.0) + par ("Offset", 0.0) + par ("LfoAmount", 0.6) + flag ("LfoInvert", false) + "</Lfo>");
    CHECK (legacy && legacy->slot.kind == EffectKind::fruityPanOMatic && legacy->from == "Auto Pan");
    if (legacy)
    {
        const auto st = flbasic::panOMaticFromParams (legacy->slot.params.data());
        CHECK (st.vol == 179 && st.amount == 77 && std::abs (alsdev::panOMaticPeriodSeconds (st.speed) - 0.5) < 0.005);
    }
}

// Filter Delay: a rack of its three lines (input Utility → Echoform with its band-pass; the chain's pan and volume) and a
// dry chain
TEST (als191ha_filter_delay_rack)
{
    using namespace lynx;
    using namespace als191ha;
    std::string params;
    const double pans[3] { -1.0, 0.0, 1.0 }, vols[3] { 1.0, 0.5, 1.5 };
    for (int k = 1; k <= 3; ++k)
    {
        const auto s = std::to_string (k);
        params += flag ("On" + s, true) + flag ("FilterOn" + s, k != 3) + par ("MidFreq" + s, 1000) + par ("BandWidth" + s, 2.0)
                  + flag ("DelayTimeSwitch" + s, k != 1) + par ("BeatDelayEnum" + s, k == 2 ? 2 : 3) + par ("BeatDelayOffset" + s, 0.0) + par ("DelayTime" + s, 250)
                  + par ("Feedback" + s, 0.5) + par ("Pan" + s, pans[k - 1]) + par ("Volume" + s, vols[k - 1]);
    }
    params += par ("DryVolume", 0.8);
    const auto t = device ("FilterDelay", params);
    CHECK (t && rack::isRack (t->slot) && t->approximate);
    if (! t)
        return;
    const auto* r = rack::rackOf (t->slot.patcher);
    CHECK (r != nullptr && r->chains.size() == 4 && r->name == "Filter Delay");
    if (r == nullptr || r->chains.size() != 4)
        return;
    CHECK (r->chains[0].name == "L" && r->chains[1].name == "L+R" && r->chains[2].name == "R" && r->chains[3].name == "Dry");
    CHECK (r->chains[0].pan == -1.0f && r->chains[2].pan == 1.0f && std::abs (r->chains[1].volume - 0.5f) < 1e-6f && std::abs (r->chains[3].volume - 0.8f) < 1e-6f);
    // line 1: 250 ms, its input the left side; line 2: 3 sixteenths = a dotted eighth; line 3 without its filter
    namespace e = echosuite::echoform;
    const auto& d1 = rack::devices (*r, 0);
    CHECK (d1.size() == 2);
    if (d1.size() == 2)
    {
        const auto& in = t->slot.patcher.nodes[(std::size_t) d1[0]].effect;
        const auto& echo = t->slot.patcher.nodes[(std::size_t) d1[1]].effect;
        CHECK (in.kind == EffectKind::utility && std::abs (in.params[2] - 0.75f) < 1e-6f && std::abs (in.params[3] - 0.5f) < 1e-6f);
        CHECK (echo.kind == EffectKind::echoform && std::abs (e::timeMs (echo.params[e::timeL]) - 250.0) < 1.0 && echo.params[e::mix] == 1.0f);
        CHECK (echo.params[e::liveFilter] == 1.0f && std::abs (echo.params[e::feedback] - 0.25f) < 1e-6f);
    }
    const auto& d2 = rack::devices (*r, 1);
    if (d2.size() == 2)
    {
        const auto& echo = t->slot.patcher.nodes[(std::size_t) d2[1]].effect;
        const auto n = alsdev::echoformNoteOf (0.75);
        CHECK (n.has_value() && echo.params[e::syncL] == alsdev::echoformSyncValue (n->first) && echo.params[e::noteL] == alsdev::echoformNoteValue (n->second));
    }
    const auto& d3 = rack::devices (*r, 2);
    if (d3.size() == 2)
        CHECK (t->slot.patcher.nodes[(std::size_t) d3[1]].effect.params[e::liveFilter] == 0.0f);
}

// Auto Shift on LYNX Tune: correction, retune time, key, transpose, formants, the vibrato
TEST (als191ha_auto_shift_on_lynx_tune)
{
    using namespace lynx;
    using namespace als191ha;
    namespace lt = lynxtune;
    const auto t = device ("AutoShift", flag ("Quantizer_Active", true) + par ("Quantizer_Amount", 0.5) + flag ("Quantizer_Smooth", true)
                                            + par ("Quantizer_SmoothingTime", 0.1) + par ("Quantizer_RootNote", 9) + par ("Quantizer_InternalScale", 0)
                                            + flag ("Global_UseScale", false) + par ("PitchShift_ShiftSemitones", 7) + par ("PitchShift_FormantShift", -0.5)
                                            + par ("PitchShift_FormantFollow", 1) + par ("PitchShift_Detune", 0) + par ("Global_DryWet", 0.4)
                                            + par ("Vibrato_Amount", 35) + par ("Vibrato_RateHz", 4.7) + v ("MidiInput_Enabled", "true"));
    CHECK (t && t->slot.kind == EffectKind::lynxTune && t->to == "LYNX Tune");
    if (! t)
        return;
    const auto& p = t->slot.params;
    CHECK (std::abs (p[lt::correction] - 0.5f) < 1e-6f && std::abs (lt::retuneMs (p[lt::retune]) - 100.0) < 0.01);
    CHECK (lt::keyIndex (p[lt::key]) == 9 && lt::scaleIndex (p[lt::scale]) == 0 && lt::transposeSemitones (p[lt::transpose]) == 7);
    CHECK (std::abs (lt::formantSemitones (p[lt::formantShift], true) + 6.0) < 1e-4 && p[lt::formantPreserve] == 0.0f && std::abs (p[lt::mix] - 0.4f) < 1e-6f);
    CHECK (lt::vibratoShapeIndex (p[lt::vibratoShape]) == 1 && std::abs (p[lt::vibratoDepth] - 0.35f) < 1e-6f);
    CHECK (hasNote (t->notes.dropped, "MIDI input"));
}

// Collision's struck bars and Electric's tines on LYNX Model, Analog on the built-in synth — through the .als importer
TEST (als191ha_collision_electric_analog_instruments)
{
    using namespace lynx;
    using namespace als191ha;
    CHECK (alsdev::collisionModel (1, 0.40) == lm::xylophone && alsdev::collisionModel (1, 0.53) == lm::marimba && alsdev::collisionModel (1, 0.70) == lm::vibraphone);
    CHECK (alsdev::collisionModel (0, 0.5) == lm::glockenspiel && alsdev::collisionModel (6, 0.5) == lm::tubularBells && alsdev::collisionModel (2, 0.5) == -1);
    const auto collision = [] (int type, double decay) {
        return "<Collision Id=\"1\"><On><Manual Value=\"true\" /></On>" + v ("UserName", "") + "<Mallet>" + flag ("OnOff", true) + par ("Stiffness", 0.8) + "</Mallet>"
               + "<Noise>" + flag ("OnOff", false) + "</Noise><Resonator1>" + flag ("OnOff", true) + par ("Type", type) + par ("Decay", decay) + par ("Transpose", 12)
               + par ("FineTranspose", 0) + "</Resonator1><Resonator2>" + flag ("OnOff", false) + par ("Type", 0) + "</Resonator2>" + par ("Volume", 0.5) + "</Collision>";
    };
    FlpImportReport report;
    const auto song = als190ug::load (als190xe::deviceSet (collision (1, 0.53), ""), &report);
    CHECK (song.has_value() && ! song->channels.empty());
    if (song && ! song->channels.empty())
    {
        const auto& c = song->channels.front();
        CHECK (c.instrument == InstrumentKind::lynxModel && c.modelParams.size() == (std::size_t) lm::stateSize);
        if (c.modelParams.size() == (std::size_t) lm::stateSize)
            CHECK ((int) c.modelParams[lm::p::model] == lm::marimba && std::abs (c.modelParams[lm::p::hardness] - 0.8f) < 1e-6f);
        CHECK (c.misc.rootNote == 48 && c.misc.addToKey);
        CHECK (hasNote (report.partialEffects, "Collision -> LYNX Model"));
    }
    // a string resonator: still listed as unsupported
    FlpImportReport stringReport;
    const auto strings = als190ug::load (als190xe::deviceSet (collision (2, 0.5), ""), &stringReport);
    CHECK (strings && ! hasNote (stringReport.partialEffects, "Collision -> LYNX Model") && hasNote (stringReport.unsupported, "Collision"));
    // Electric → the kalimba
    lynx::xml::Document doc;
    doc.parse ("<LoungeLizard Id=\"0\">" + par ("MalletStiffness", 0.44) + par ("KeyboardTranspose", 12) + par ("Volume", 0.56) + "</LoungeLizard>");
    ChannelDef ep;
    alsdev::Notes notes;
    CHECK (alsdev::electricToLynxModel (doc.root(), ep, notes) && ep.instrument == InstrumentKind::lynxModel && (int) ep.modelParams[lm::p::model] == lm::kalimba);
    CHECK (ep.misc.rootNote == 48 && hasNote (notes.dropped, "pickup"));
    // Analog: saw + rectangle, an octave down, the low pass
    lynx::xml::Document an;
    an.parse ("<UltraAnalog Id=\"0\">" + par ("Octave", 0) + par ("Transpose", 0) + par ("Volume", 0.5) + par ("Polyphony", 0) + flag ("NoiseToggle", false)
              + "<SignalChain1>" + flag ("OscillatorToggle", true) + par ("OscillatorWaveShape", 1) + par ("OscillatorOct", -1) + par ("OscillatorSemi", 0)
              + par ("OscillatorDetune", 0.5) + par ("OscillatorLevel", 0.8) + flag ("FilterToggle", true) + par ("FilterType", 1) + par ("FilterCutoffFrequency", 0.5)
              + par ("FilterQFactor", 0.3) + "<Envelope.1>" + par ("AttackTime", 0) + par ("DecayTime", 0.5) + par ("SustainLevel", 0.7) + par ("ReleaseTime", 0.5)
              + "</Envelope.1></SignalChain1><SignalChain2>" + flag ("OscillatorToggle", true) + par ("OscillatorWaveShape", 2) + par ("OscillatorOct", 0)
              + par ("OscillatorSemi", 7) + par ("OscillatorDetune", 0.55) + par ("OscillatorLevel", 0.5) + "</SignalChain2></UltraAnalog>");
    ChannelDef synth;
    alsdev::Notes analogNotes;
    CHECK (alsdev::analogToSynth (an.root(), synth, 120.0, analogNotes) && synth.instrument == InstrumentKind::synth);
    CHECK (synth.synth.osc[0].wave == Waveform::saw && synth.synth.osc[0].octave == -1 && synth.synth.osc[1].wave == Waveform::square && synth.synth.osc[1].semitones == 7);
    CHECK (std::abs (synth.synth.osc[1].detune - 10.0f) < 1e-3f && synth.synth.ladder && synth.synth.mono && std::abs (synth.synth.sustain - 0.7f) < 1e-6f);
    CHECK (std::abs (synth.synth.cutoff - (float) (20.0 * std::sqrt (1000.0))) < 0.1f);
}

// G-alsExport b27041 (round 191h-A): a census tool, off unless LYNX_ALS191HA_SET names a set — the set imported and exported
// again to LYNX_ALS191HA_OUT (the exported .als), so the device-parameter envelopes Live saved (their PointeeId = the
// parameter's AutomationTarget Id) can be counted on both sides (the round's envscan.py); prints the export's notes
TEST (als191ha_device_envelope_export_census)
{
    const auto* in = std::getenv ("LYNX_ALS191HA_SET");
    const auto* outPath = std::getenv ("LYNX_ALS191HA_OUT");
    if (in == nullptr || outPath == nullptr || *in == 0)
        return;
    std::ifstream f (in, std::ios::binary);
    const std::vector<std::uint8_t> bytes ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    lynx::FlpImportReport report;
    lynx::AlsImportOptions options;
    options.common.report = &report;
    const auto song = lynx::importAls (bytes, options);
    CHECK (song.has_value());
    if (! song)
        return;
    const auto result = lynx::exportAls (*song);
    std::ofstream o (outPath, std::ios::binary);
    o.write (reinterpret_cast<const char*> (result.bytes.data()), (std::streamsize) result.bytes.size());
    std::map<std::string, int> notes;
    for (const auto& n : result.notes)
        ++notes[n.substr (0, n.find (':'))];
    for (const auto& [n, k] : notes)
        std::printf ("als191ha census: %d x %s\n", k, n.c_str());
    std::map<std::string, int> missed; // which envelopes stay behind, by name
    for (const auto& n : result.notes)
        if (n.rfind ("Automation not exported", 0) == 0)
            ++missed[n];
    for (const auto& [n, k] : missed)
        std::printf ("als191ha census:   %d x %s\n", k, n.c_str());
    int devices = 0;
    for (const auto& a : song->automations)
        devices += a.target.kind == lynx::AutomationTargetKind::effectParam || a.target.kind == lynx::AutomationTargetKind::channelParam;
    std::printf ("als191ha census: %d device / channel parameter automation clips imported\n", devices);
}

// G-alsExport 874f25: an edited device goes back with the edit only where Live's device can hold it exactly — Utility at
// the top of LYNX's travel (+24 dB) is beyond Live's Gain (+12 dB at most): it keeps its imported value and the report
// says so; an edited Operator (Tetra keeps Operator's units) goes back with the edited value in its own element
TEST (als191ha_edited_devices_go_back_exactly_or_as_imported)
{
    using namespace lynx;
    using namespace als191ha;
    const auto song = als190xe::load (als190xe::deviceSet (als190xe::utility (0.5012, 700), ""));
    CHECK (song.has_value());
    if (! song)
        return;
    int insert = -1;
    for (std::size_t m = 0; m < song->mixer.size(); ++m)
        for (const auto& fx : song->mixer[m].effects)
            if (fx.kind == EffectKind::utility && ! fx.liveOrigin.empty())
                insert = (int) m;
    CHECK (insert > 0);
    if (insert <= 0)
        return;
    auto edited = *song;
    edited.mixer[(std::size_t) insert].effects.front().params[0] = 1.0f;
    const auto out = exportAls (edited);
    double gain = 0.0;
    CHECK (als190xe::exportedDevice (out.xml, "StereoGain", "Gain", gain) && std::abs (gain - 0.5012) < 1.0e-6);
    CHECK (std::any_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("cannot hold exactly") != std::string::npos; }));

    // Operator: Tone 0.7 → 0.4 in LYNX
    const auto op = als190ug::load (als190xe::deviceSet (als190ed::operatorDevice (0, { 0.8, 0.251188643, 0.000316227757, 0.000316227757 }, 0, 2), ""));
    CHECK (op.has_value());
    if (! op)
        return;
    int tetra = -1;
    for (std::size_t i = 0; i < op->channels.size(); ++i)
        if (op->channels[i].instrument == InstrumentKind::tetra)
            tetra = (int) i;
    CHECK (tetra >= 0);
    if (tetra < 0)
        return;
    auto toned = *op;
    toned.channels[(std::size_t) tetra].modelParams[(std::size_t) fm::g::tone] = 0.4f;
    const auto out2 = exportAls (toned);
    CHECK (als190xe::exportedDevice (out2.xml, "Operator", "Globals/Tone", gain) && std::abs (gain - 0.4) < 1.0e-6);
    CHECK (std::none_of (out2.notes.begin(), out2.notes.end(), [] (const std::string& n) { return n.find ("instrument imported from Live") != std::string::npos; }));
    // the wheel's range has no element of its own here: Live's device goes back as imported, and the report says so
    auto bent = *op;
    bent.channels[(std::size_t) tetra].misc.pitchRange += 7;
    const auto out3 = exportAls (bent);
    CHECK (als190xe::exportedDevice (out3.xml, "Operator", "Globals/Tone", gain) && std::abs (gain - 0.7) < 1.0e-6);
    CHECK (std::any_of (out3.notes.begin(), out3.notes.end(), [] (const std::string& n) { return n.find ("instrument imported from Live") != std::string::npos; }));
    // with Operator's own PitchBendRange the range goes back in it
    auto withRange = als190ed::operatorDevice (0, { 0.8, 0.251188643, 0.000316227757, 0.000316227757 }, 0, 2);
    withRange.insert (withRange.find ("</Globals>"), par ("PitchBendRange", 5));
    const auto op2 = als190ug::load (als190xe::deviceSet (withRange, ""));
    CHECK (op2.has_value() && op2->channels.size() > (std::size_t) tetra);
    if (! op2 || op2->channels.size() <= (std::size_t) tetra)
        return;
    auto bent2 = *op2;
    bent2.channels[(std::size_t) tetra].misc.pitchRange = 12;
    const auto out4 = exportAls (bent2);
    CHECK (als190xe::exportedDevice (out4.xml, "Operator", "Globals/PitchBendRange", gain) && std::abs (gain - 12.0) < 1.0e-6);
    CHECK (std::none_of (out4.notes.begin(), out4.notes.end(), [] (const std::string& n) { return n.find ("instrument imported from Live") != std::string::npos; }));
}

// G-alsExport b27041 / G-alsImport 5f37f9: an envelope on Operator's Tone comes in on Tetra's Tone and goes back as the
// Operator parameter's own envelope (PointeeId = the parameter's AutomationTarget Id), in Live's units
TEST (als191ha_operator_envelope_round_trip)
{
    using namespace lynx;
    using namespace als191ha;
    auto device = als190ed::operatorDevice (0, { 0.8, 0.251188643, 0.000316227757, 0.000316227757 }, 0, 2);
    const auto at = device.find ("<Tone>");
    CHECK (at != std::string::npos);
    if (at == std::string::npos)
        return;
    device.insert (at + 6, "<AutomationTarget Id=\"800\" />");
    const auto envelope = "<AutomationEnvelope Id=\"0\"><EnvelopeTarget>" + v ("PointeeId", "800") + "</EnvelopeTarget><Automation><Events>" + als190ug::fe (-63072000.0, 0.7)
                          + als190ug::fe (4.0, 0.2) + "</Events></Automation></AutomationEnvelope>";
    FlpImportReport report;
    const auto song = als190ug::load (als190xe::deviceSet (device, envelope), &report);
    CHECK (song.has_value());
    if (! song)
        return;
    int lanes = 0;
    for (const auto& a : song->automations)
        lanes += a.target.kind == AutomationTargetKind::channelParam && a.target.param == fm::g::tone;
    CHECK (lanes == 1);
    const auto out = exportAls (*song);
    double tone = 0.0;
    std::string pointee;
    CHECK (als190xe::exportedDevice (out.xml, "Operator", "Globals/Tone", tone, &pointee) && ! pointee.empty());
    xml::Document doc;
    CHECK (doc.parse (out.xml));
    bool found = false;
    for (const auto& t : doc.root().path ("LiveSet/Tracks").children())
        for (const auto& e : t.path ("AutomationEnvelopes/Envelopes").children ("AutomationEnvelope"))
            if (e.value ("EnvelopeTarget/PointeeId") == pointee)
            {
                const auto events = e.path ("Automation/Events").children();
                found = events.size() >= 2 && std::abs (std::stod (events.back().attr ("Value")) - 0.2) < 1.0e-3;
            }
    CHECK (found);
    CHECK (std::none_of (out.notes.begin(), out.notes.end(), [] (const std::string& n) { return n.find ("Automation not exported") != std::string::npos; }));
}
