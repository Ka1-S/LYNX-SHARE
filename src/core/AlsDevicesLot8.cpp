// Live's own devices → LYNX's, lot 8 (round 191h-A, G-presets 5136a2 / G-alsImport fa1194; core/AlsDevices.h has the list
// and the evidence tags). The devices Live 12's Core Library still dropped after round 190zz's census, each on the LYNX
// native nearest to it, the FL names kept:
//   Shifter (Pitch mode)               → Pitch shift (semitones, cents, window, mix)
//   Shifter (Frequency / Ring mode)    → FL's Frequency Shifter (its shifter / ring modulator, Wide as the right side's
//                                        mirrored band)
//   Frequency Shifter (legacy)         → FL's Frequency Shifter, the same way
//   Phaser, Flanger (legacy)           → Fruity Phaser, Fruity Flanger (the laws of lot 7's Phaser-Flanger)
//   Auto Pan-Tremolo / Auto Pan tremolo→ Fruity PanOMatic's volume LFO
//   Filter Delay                       → an Audio Effect Rack "Filter Delay": per line an input Utility, Echoform with its
//                                        band-pass, the chain's pan and volume; a dry chain
// Same rules as the earlier lots: each conversion is a law in a unit, what has no counterpart becomes a note for the
// import report, only the device's saved state is read [DATA: the Core Library's presets of each device, Live 12.4; the
// ranges are the parameters' own MidiControllerRange]. Live 12 Trial cannot render on this machine, so the laws below
// are [ASSUMED] from the device's ranges and its presets' names, not fitted to Live's sound: every translation is reported
// as approximated, with what it assumes.

#include "core/AlsDevices.h"
#include "core/StateWords.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/EchoSuite.h"
#include "core/Effects.h"
#include "core/FreqShifterFl.h"
#include "core/FruityBasicFx.h"
#include "core/LynxTune.h"
#include "core/Rack.h"
#include "core/XmlLite.h"
#include "core/physmod/LynxModel.h"

namespace lynx::alsdev
{
namespace
{
using xml::Element;

float unit (double v) noexcept { return (float) std::clamp (v, 0.0, 1.0); }
float linValue (double v, double lo, double hi) noexcept { return unit ((v - lo) / (hi - lo)); }

std::string text (const char* format, double a, double b = 0.0)
{
    char out[200];
    std::snprintf (out, sizeof (out), format, a, b);
    return out;
}

double manual (const Element& device, const std::string& name, double fallback) { return device.number (name + "/Manual", fallback); }
bool manualBool (const Element& device, const std::string& name, bool fallback) { return device.boolean (name + "/Manual", fallback); }
bool has (const Element& device, const std::string& name) { return (bool) device.path (name + "/Manual"); }

struct Put
{
    const Element& device;
    Translated& out;
    void operator() (const std::string& live, int param, std::function<float (double)> law, double fallback) const
    {
        out.slot.params[(std::size_t) param] = law (manual (device, live, fallback));
        out.links.push_back ({ live, param, std::move (law) });
    }
};

// A legacy LFO's rate in Hz: Frequency, or a synced BeatRate held at the set's tempo [DATA: RateType 0 / 1; BeatRate
// through lot 2's table, ASSUMED for these devices (their BeatRate runs 0 … 14)]
double legacyLfoHz (const Element& device, double bpm, bool& synced)
{
    synced = wholeOf (manual (device, "Lfo/RateType", 0)) == 1;
    if (synced)
        return std::max (bpm, 1.0) / 60.0 / std::max (liveBeatRateBeats (wholeOf (manual (device, "Lfo/BeatRate", 4))), 1.0e-3);
    return std::max (0.0, manual (device, "Lfo/Frequency", 1.0));
}
} // namespace

// ================================================================================================ the FL Frequency Shifter law

float flShifterFrequencyValue (double hz, bool ring) noexcept
{
    // FL's 20 kHz range (core/FreqShifterFl.cpp paramText): Hz = ±0.1 · 2^(17.60964 · |s|), s = 2v − 1 (the shifter) or
    // s = v (the ring modulator); 0 Hz at s = 0
    constexpr double k = 17.60964;
    const auto a = std::abs (hz);
    const auto s = a < 0.1 ? 0.0 : std::clamp (std::log2 (a / 0.1) / k, 0.0, 1.0);
    if (ring)
        return unit (s);
    return unit (0.5 + 0.5 * (hz < 0.0 ? -s : s));
}

namespace
{
// FL's Frequency Shifter fully wet on the slot (the slot's own mix = Live's Dry/Wet, a linear crossfade as Live's [ASSUMED]),
// 20 kHz range, no feedback, stereo; `wide`: the right side takes the mirrored band (its shift turned round)
void flShifterSlot (Translated& out, double hz, bool ring, bool wide, double dryWet)
{
    out.slot = makeEffectSlot (EffectKind::flFrequencyShifter);
    fsfl::State s;
    s.raw[0] = 10000;                    // Mix: wet only
    s.raw[1] = ring ? 2 : 0;             // HQ shifter / ring modulator
    s.raw[3] = 0;                        // L/R phase offset
    s.raw[4] = 10000;                    // L shape: the band of the shift's sign
    s.raw[5] = wide && ! ring ? 0 : 10000; // R shape: the mirrored band (−shift) when Wide
    s.raw[6] = 5000;                     // feedback 0 %
    s.raw[7] = 10000;                    // stereo
    s.raw[8] = 0;                        // the 20 kHz range
    fsfl::toParams (s, out.slot.params.data());
    out.slot.params[2] = flShifterFrequencyValue (hz, ring);
    out.slot.mix = unit (dryWet);
    if (std::abs (hz) > 20000.0)
        out.notes.approximated.push_back (text ("shift %.0f Hz held at 20 kHz (FL's Frequency Shifter's range)", hz));
    else if (std::abs (hz) > 0.0 && std::abs (hz) < 0.1)
        out.notes.approximated.push_back (text ("shift %.3f Hz as 0 Hz (FL's Frequency Shifter: 0.1 Hz at least)", hz));
    if (wide && ring)
        out.notes.dropped.push_back ("Wide (a ring modulator has no band to turn round)");
}
} // namespace

// ================================================================================================ Shifter

bool shifterTo (const Element& device, const Context& context, Translated& out)
{
    if (! has (device, "Global_ShifterMode") || ! has (device, "Global_DryWet"))
        return false;
    (void) context;
    // Global_ShifterMode [DATA 0 … 2; the presets: "Wobbly Octave Down" 0 with Pitch_Coarse −12, "Ring" 2 at 440 Hz]:
    // 0 Pitch, 1 Frequency, 2 Ring
    const auto mode = std::clamp (wholeOf (manual (device, "Global_ShifterMode", 0)), 0, 2);
    const auto dryWet = std::clamp (manual (device, "Global_DryWet", 1.0), 0.0, 1.0);
    const auto wide = manualBool (device, "Global_Wide", false);
    const Put put { device, out };
    if (mode == 0)
    {
        out.to = "Pitch shift";
        out.slot = makeEffectSlot (EffectKind::pitchShift);
        // Pitch_Coarse ±24 semitones, Pitch_Fine ±1 semitone [DATA ranges] → Pitch shift's ±24 semitones and ±100 cents
        put ("Pitch_Coarse", 0, [] (double st) { return unit (0.5 + std::round (std::clamp (st, -24.0, 24.0)) / 48.0); }, 0.0);
        put ("Pitch_Fine", 1, [] (double f) { return unit (0.5 + std::clamp (f, -1.0, 1.0) * 100.0 / 200.0); }, 0.0);
        put ("Global_DryWet", 2, [] (double v) { return unit (v); }, 1.0);
        // Pitch_WindowSize 10 … 350 ms [DATA, s] → Pitch shift's window, 20 … 120 ms
        const auto windowMs = manual (device, "Pitch_WindowSize", 0.06) * 1000.0;
        put ("Pitch_WindowSize", 3, [] (double s) { return linValue (s * 1000.0, 20.0, 120.0); }, 0.06);
        if (windowMs < 19.5 || windowMs > 120.5)
            out.notes.approximated.push_back (text ("window %.0f ms held at Pitch shift's 20 … 120 ms", windowMs));
        if (wholeOf (device.number ("Global_PitchMode", 0)) != 0)
            out.notes.dropped.push_back ("MIDI pitch mode (the pitch played from a MIDI track)");
        if (std::abs (manual (device, "Lfo_AmountPitch", 0.0)) > 1.0e-3)
            out.notes.dropped.push_back (text ("the LFO on the pitch (%.2f semitones)", manual (device, "Lfo_AmountPitch", 0.0)));
        if (manualBool (device, "EnvelopeFollower_On", false) && std::abs (manual (device, "EnvelopeFollower_AmountPitch", 0.0)) > 1.0e-3)
            out.notes.dropped.push_back ("the envelope follower on the pitch");
        if (manual (device, "MidiPitch_Glide", 0.0) > 1.0e-3)
            out.notes.dropped.push_back ("Glide");
        out.notes.approximated.push_back ("pitch shifting by Pitch shift's two crossfaded read heads (Live's own grain law not measured)");
    }
    else
    {
        const auto ring = mode == 2;
        out.to = ring ? "FL Frequency Shifter (ring modulator)" : "FL Frequency Shifter";
        // the frequency: Coarse + Fine [ASSUMED from the names; DATA: "DTMF" 960 + 42.6, "Ring" 440 + 0, "Dirty Tremolo"
        // ring 1 + 0.33 Hz]; Coarse ±10 kHz for the shift, 1 … 10 kHz for the ring modulator; Fine ±500 Hz
        const auto fine = manual (device, "ModBasedShifting_Fine", 0.0);
        const auto coarseName = ring ? "ModBasedShifting_RingMod_Coarse" : "ModBasedShifting_FShift_Coarse";
        const auto hz = manual (device, coarseName, ring ? 1000.0 : 0.0) + fine;
        flShifterSlot (out, hz, ring, wide, dryWet);
        out.links.push_back ({ coarseName, 2, [fine, ring] (double c) { return flShifterFrequencyValue (c + fine, ring); } });
        if (ring && manualBool (device, "ModBasedShifting_RingMod_Drive", false))
            out.notes.dropped.push_back (text ("the ring modulator's Drive (%.1f dB)", manual (device, "ModBasedShifting_RingMod_DriveAmount", 0.0)));
        if (std::abs (manual (device, "Lfo_Amount", 0.0)) > 1.0e-3)
            out.notes.dropped.push_back (text ("the LFO on the frequency (±%.0f Hz)", manual (device, "Lfo_Amount", 0.0)));
        if (manualBool (device, "EnvelopeFollower_On", false) && std::abs (manual (device, "EnvelopeFollower_AmountHz", 0.0)) > 1.0e-3)
            out.notes.dropped.push_back ("the envelope follower on the frequency");
        out.notes.approximated.push_back ("Dry/Wet as the slot's mix (a linear crossfade)");
    }
    if (manualBool (device, "Delay_On", false))
        out.notes.dropped.push_back (text ("the delay (feedback %.0f %%)", 100.0 * manual (device, "Delay_Feedback", 0.0)));
    if (manual (device, "Global_Tone", 22000.0) < 21000.0)
        out.notes.dropped.push_back (text ("Tone (a low pass at %.0f Hz)", manual (device, "Global_Tone", 22000.0)));
    if (mode == 0 && wide)
        out.notes.dropped.push_back ("Wide");
    return true;
}

// ================================================================================================ Frequency Shifter (legacy)

bool frequencyShifterTo (const Element& device, const Context& context, Translated& out)
{
    if (! has (device, "ModulationMode") || ! has (device, "Coarse") || ! has (device, "Amount"))
        return false;
    // ModulationMode [DATA 0 / 1: "Ring (Legacy)" 1 at RingModCoarse 440] 0 Shift, 1 Ring; Coarse / RingModCoarse + Fine
    // in Hz as the Shifter's; Amount = Dry/Wet [ASSUMED: 0 … 1, "Freq Shift Flanger" 0.5]; InvertR = Wide
    const auto ring = wholeOf (manual (device, "ModulationMode", 0)) == 1;
    const auto fine = manual (device, "Fine", 0.0);
    const auto coarseName = ring ? "RingModCoarse" : "Coarse";
    const auto hz = manual (device, coarseName, ring ? 1000.0 : 0.0) + fine;
    out.to = ring ? "FL Frequency Shifter (ring modulator)" : "FL Frequency Shifter";
    flShifterSlot (out, hz, ring, manualBool (device, "InvertR", false), manual (device, "Amount", 1.0));
    out.links.push_back ({ coarseName, 2, [fine, ring] (double c) { return flShifterFrequencyValue (c + fine, ring); } });
    if (ring && manualBool (device, "DriveOn", false))
        out.notes.dropped.push_back (text ("Drive (%.1f dB)", manual (device, "Drive", 0.0)));
    if (manualBool (device, "Lfo/IsOn", true) && std::abs (manual (device, "LfoAmount", 0.0)) > 1.0e-3)
    {
        bool synced = false;
        out.notes.dropped.push_back (text ("the LFO on the frequency (±%.0f Hz at %.2f Hz)", manual (device, "LfoAmount", 0.0),
                                           legacyLfoHz (device, context.bpm, synced)));
    }
    out.notes.approximated.push_back ("Dry/Wet as the slot's mix (a linear crossfade)");
    return true;
}

// ================================================================================================ Phaser, Flanger (legacy)

bool phaserLegacyTo (const Element& device, const Context& context, Translated& out)
{
    if (! has (device, "PoleCount") || ! has (device, "CenterFrequency"))
        return false;
    // PoleCount 1 … 8 as the notches, CenterFrequency 70 … 18500 Hz, Feedback 0 … 0.99, LfoAmount 0 … 1 as the sweep
    // around the centre, the LFO's rate and Phase (the right side's offset) as lot 7's Phaser-Flanger [DATA ranges]
    ModFxSettings s;
    bool synced = false;
    s.hz = manualBool (device, "Lfo/IsOn", true) ? legacyLfoHz (device, context.bpm, synced) : 0.0;
    s.amount = manualBool (device, "Lfo/IsOn", true) ? manual (device, "LfoAmount", 0.5) : 0.0;
    s.centreHz = manual (device, "CenterFrequency", 1000.0);
    s.notches = manual (device, "PoleCount", 4.0);
    s.feedback = manual (device, "Feedback", 0.0);
    s.dryWet = manual (device, "DryWet", 1.0);
    s.offset = wholeOf (manual (device, "Lfo/StereoMode", 0)) == 0 ? std::fmod (std::abs (manual (device, "Lfo/Phase", 180.0)), 360.0) : 180.0;
    if (s.offset > 180.0)
        s.offset = 360.0 - s.offset;
    s.gain = 1.0;
    fruityPhaserOf (s, out);
    if (synced)
        out.notes.approximated.push_back (text ("synced LFO rate held at %.3g Hz (the set's tempo)", s.hz));
    if (std::abs (manual (device, "EnvelopeFollower/Amount", 0.0)) > 1.0e-3)
        out.notes.dropped.push_back ("the envelope follower");
    if (wholeOf (manual (device, "Lfo/StereoMode", 0)) != 0)
        out.notes.dropped.push_back ("Spin");
    if (! manualBool (device, "SecondOrder", true))
        out.notes.approximated.push_back ("first-order stages (Fruity Phaser's are its own)");
    return true;
}

bool flangerLegacyTo (const Element& device, const Context& context, Translated& out)
{
    if (! has (device, "DelayTime") || ! has (device, "Feedback") || ! has (device, "Hipass"))
        return false;
    // DelayTime 0.1 … 7 ms, Feedback 0 … 0.99 with FeedbackSign [ASSUMED: true = positive, the default preset's], LfoAmount
    // 0 … 1 as the depth around the delay, the rate and Phase as lot 7's Phaser-Flanger [DATA ranges]
    ModFxSettings s;
    bool synced = false;
    s.hz = manualBool (device, "Lfo/IsOn", true) ? legacyLfoHz (device, context.bpm, synced) : 0.0;
    s.amount = manualBool (device, "Lfo/IsOn", true) ? manual (device, "LfoAmount", 0.5) : 0.0;
    s.delayMs = manual (device, "DelayTime", 2.5);
    s.feedback = manual (device, "Feedback", 0.0) * (manualBool (device, "FeedbackSign", true) ? 1.0 : -1.0);
    s.dryWet = manual (device, "DryWet", 1.0);
    s.offset = wholeOf (manual (device, "Lfo/StereoMode", 0)) == 0 ? std::fmod (std::abs (manual (device, "Lfo/Phase", 180.0)), 360.0) : 180.0;
    s.gain = 1.0;
    fruityFlangerOf (s, out);
    if (synced)
        out.notes.approximated.push_back (text ("synced LFO rate held at %.3g Hz (the set's tempo)", s.hz));
    if (manual (device, "Hipass", 20.0) > 21.0)
        out.notes.dropped.push_back (text ("the high pass at %.0f Hz", manual (device, "Hipass", 20.0)));
    if (std::abs (manual (device, "EnvelopeFollower/Amount", 0.0)) > 1.0e-3)
        out.notes.dropped.push_back ("the envelope follower");
    if (wholeOf (manual (device, "Lfo/StereoMode", 0)) != 0)
        out.notes.dropped.push_back ("Spin");
    return true;
}

// ================================================================================================ tremolo → Fruity PanOMatic

double panOMaticPeriodSeconds (int speed) noexcept
{
    // FL's law at 44.1 kHz (core/FruityBasicFx.cpp, REA_rodada58 §1.2): (50001^(s / 65536) − 1) · s · 2048 / 44100 samples,
    // s = 65536 − speed
    const int s = 65536 - std::clamp (speed, 0, 55000);
    const double x = (double) (float) ((double) s / 65536.0) * std::log (50001.0);
    const float per = ((float) (std::exp (x) - 1.0) * (float) s) * (float) (2048.0 / 44100.0);
    return (double) std::llrint ((double) per) / 44100.0;
}

int panOMaticSpeedFor (double seconds) noexcept
{
    // the period falls as the speed rises: the speed whose period is nearest
    int lo = 0, hi = 55000;
    while (hi - lo > 1)
    {
        const int mid = (lo + hi) / 2;
        (panOMaticPeriodSeconds (mid) > seconds ? lo : hi) = mid;
    }
    return std::abs (panOMaticPeriodSeconds (lo) - seconds) <= std::abs (panOMaticPeriodSeconds (hi) - seconds) ? lo : hi;
}

bool tremoloToPanOMatic (double depth, double seconds, int shape, Translated& out)
{
    // the gain swings between 1 and 1 − depth [ASSUMED]: PanOMatic's volume LFO adds amount · wave to its volume (raw / 256,
    // 256 = 0 dB; amount raw / 256): volume 1 − depth / 2, amount depth / 2
    const auto a = std::clamp (depth, 0.0, 1.0);
    out.slot = makeEffectSlot (EffectKind::fruityPanOMatic);
    flbasic::PanOMaticState st;
    st.pan = 128;
    st.vol = (int) std::lround (256.0 * (1.0 - 0.5 * a));
    st.target = 2; // the volume
    st.amount = (int) std::lround (128.0 * a);
    // PanOMatic's sine, triangle, square (−1: a wave it has not, as a sine)
    st.shape = std::clamp (shape, 0, 2);
    st.speed = panOMaticSpeedFor (seconds);
    flbasic::panOMaticToParams (st, out.slot.params.data());
    const auto held = panOMaticPeriodSeconds (st.speed);
    if (std::abs (held - seconds) > 0.02 * seconds)
        out.notes.approximated.push_back (text ("a cycle of %.3g s held at %.3g s (PanOMatic's range)", seconds, held));
    if (shape < 0 || shape > 2)
        out.notes.approximated.push_back ("the LFO's wave as a sine (PanOMatic: sine, triangle, square)");
    out.notes.approximated.push_back ("the LFO runs free (PanOMatic does not follow the song position)");
    return true;
}

// The legacy Auto Pan with its sides in phase (a tremolo, Phase under 90° or over 270°): PanOMatic's volume LFO
bool autoPanTremoloTo (const Element& device, const Context& context, Translated& out)
{
    if (! has (device, "Lfo/Frequency") || ! has (device, "Lfo/LfoAmount"))
        return false;
    bool synced = false;
    const auto hz = std::max (legacyLfoHz (device, context.bpm, synced), 1.0e-3);
    // Lfo/Type [ASSUMED as Auto Filter's legacy LFO, measured in 190ei: 0 sine, 1 square, 2 triangle, 3 / 4 saws, 5 random]
    const auto type = wholeOf (manual (device, "Lfo/Type", 0));
    tremoloToPanOMatic (manual (device, "Lfo/LfoAmount", 1.0), 1.0 / hz, type == 0 ? 0 : type == 2 ? 1 : type == 1 ? 2 : -1, out);
    const auto phase = std::fmod (std::abs (manual (device, "Lfo/Phase", 0.0)), 360.0);
    if (std::min (phase, 360.0 - phase) > 1.0)
        out.notes.approximated.push_back (text ("the sides %.0f° apart as a tremolo (both sides together)", phase));
    if (synced)
        out.notes.approximated.push_back (text ("synced rate held at %.3g s per cycle (the set's tempo; PanOMatic runs free)", 1.0 / hz));
    if (manual (device, "Lfo/Offset", 0.0) > 0.5)
        out.notes.dropped.push_back ("LFO offset");
    if (manualBool (device, "Lfo/LfoInvert", false))
        out.notes.dropped.push_back ("Invert");
    if (std::abs (manual (device, "Lfo/LfoShape", 0.0)) > 1.0e-3)
        out.notes.dropped.push_back ("Shape");
    return true;
}

// ================================================================================================ Filter Delay → a rack

bool filterDelayToRack (const Element& device, const Context& context, Translated& out)
{
    using namespace echosuite::echoform;
    if (! has (device, "On1") || ! has (device, "DryVolume"))
        return false;
    out.slot = rack::makeRackSlot (RackDoc::Kind::audioEffect);
    auto& doc = out.slot.patcher;
    rack::rackOf (doc)->name = "Filter Delay";
    bool fixedMs = false, first = true, any = false;
    // the three lines [DATA: On1 … 3; DelayTimeSwitch true = synced ("Moving 3-5-6": BeatDelayEnum 2 / 4 / 5 = 3, 5 and 6
    // sixteenths, Delay's table), false = DelayTime 1 … 999 ms; BeatDelayOffset ±0.333 as Delay's offset; MidFreq 50 …
    // 18000 Hz with BandWidth 0.5 … 9 (octaves [ASSUMED], Delay's band-pass); Feedback 0 … 1; Pan ±1; Volume 0 … +6 dB]:
    // line 1 hears the left input, line 2 both, line 3 the right [DOC]
    static const char* const names[3] { "L", "L+R", "R" };
    for (int line = 1; line <= 3; ++line)
    {
        const auto k = std::to_string (line);
        if (! manualBool (device, "On" + k, true))
            continue;
        any = true;
        int chain = 0;
        if (first)
            first = false;
        else
            chain = rack::addChain (doc, names[line - 1]);
        if (chain < 0)
            continue;
        auto& rc = rack::rackOf (doc)->chains[(std::size_t) chain];
        rc.name = names[line - 1];
        rc.pan = (float) std::clamp (manual (device, "Pan" + k, 0.0), -1.0, 1.0);
        rc.volume = (float) std::clamp (manual (device, "Volume" + k, 1.0), 0.0, 1.99526238);
        // the input: one side to both, or the two sides' mean
        auto input = makeEffectSlot (EffectKind::utility);
        auto& u = input.params;
        u[0] = 0.5f; // 0 dB
        u[1] = 0.5f;
        const double ll = line == 1 ? 1.0 : line == 2 ? 0.5 : 0.0, rl = line == 3 ? 1.0 : line == 2 ? 0.5 : 0.0;
        u[2] = linValue (ll, -2.0, 2.0); // out L from in L
        u[3] = linValue (rl, -2.0, 2.0); // out L from in R
        u[4] = linValue (ll, -2.0, 2.0); // out R from in L
        u[5] = linValue (rl, -2.0, 2.0); // out R from in R
        PatchNode in;
        in.effect = std::move (input);
        in.label = std::string ("Input ") + names[line - 1];
        rack::addDevice (doc, chain, std::move (in));
        // the line's echo: Echoform fully wet, both sides at the line's time
        Translated echo;
        echo.slot = makeEffectSlot (EffectKind::echoform);
        auto& p = echo.slot.params;
        p[mode] = modeValue (Mode::clean);
        p[age] = 0.0f;
        p[style] = styleValue (Style::dual);
        p[mix] = 1.0f;
        const auto synced = manualBool (device, "DelayTimeSwitch" + k, true);
        const auto beats = 0.25 * delaySixteenths (wholeOf (manual (device, "BeatDelayEnum" + k, 2))) * (1.0 + manual (device, "BeatDelayOffset" + k, 0.0));
        const auto ms = manual (device, "DelayTime" + k, 100.0);
        for (const auto right : { false, true })
        {
            const auto sync = right ? syncR : syncL, note = right ? noteR : noteL, time = right ? timeR : timeL;
            double heldMs = ms;
            if (synced)
            {
                if (const auto n = echoformNoteOf (beats))
                {
                    p[sync] = echoformSyncValue (n->first);
                    p[note] = echoformNoteValue (n->second);
                    continue;
                }
                heldMs = beats * 60000.0 / std::max (context.bpm, 1.0);
                fixedMs = true;
            }
            p[sync] = echoformSyncValue (0);
            p[time] = timeValue (heldMs);
        }
        p[feedback] = unit (std::clamp (manual (device, "Feedback" + k, 0.0), 0.0, 1.0) / 2.0); // (Delay's law: loop gain 0 … 2)
        if (manualBool (device, "FilterOn" + k, true))
        {
            const auto hz = manual (device, "MidFreq" + k, 1000.0), width = manual (device, "BandWidth" + k, 4.0);
            p[lowCut] = linValue (reverbInputLowHz (hz, width), 10.0, 2000.0);
            p[highCut] = linValue (reverbInputHighHz (hz, width), 200.0, 20000.0);
            p[liveFilter] = 1.0f;
        }
        else
        {
            p[lowCut] = 0.0f;
            p[highCut] = 1.0f;
        }
        PatchNode node;
        node.effect = std::move (echo.slot);
        node.label = std::string ("Delay ") + names[line - 1];
        rack::addDevice (doc, chain, std::move (node));
    }
    if (! any)
    {
        // every line off: only the dry signal (a Utility at the dry level)
        auto& rc = rack::rackOf (doc)->chains.front();
        rc.name = "Dry";
        rc.volume = (float) std::clamp (manual (device, "DryVolume", 1.0), 0.0, 1.0);
    }
    else if (const auto dry = rack::addChain (doc, "Dry"); dry >= 0)
        rack::rackOf (doc)->chains[(std::size_t) dry].volume = (float) std::clamp (manual (device, "DryVolume", 1.0), 0.0, 1.0);
    rack::compile (doc);
    if (fixedMs)
        out.notes.approximated.push_back (text ("a synced time with no note value in Echoform (5 sixteenths or an offset): held in ms at %.4g BPM", context.bpm));
    out.notes.approximated.push_back ("each line's filter as Echoform's Live band-pass in its loop (Live filters in front of the line)");
    return true;
}
// ================================================================================================ Auto Shift → LYNX Tune

bool autoShiftToTune (const Element& device, Translated& out)
{
    namespace lt = lynxtune;
    if (! has (device, "Quantizer_Active") || ! has (device, "PitchShift_ShiftSemitones"))
        return false;
    out.slot = makeEffectSlot (EffectKind::lynxTune);
    auto& p = out.slot.params;
    const Put put { device, out };
    // the quantizer: Amount 0 … 1 as the correction, its smoothing time (0 … 200 ms [DATA, s]) as the retune time
    // (400 · v² ms), Root 0 … 11 as the key; the scale [ASSUMED: Quantizer_InternalScale 0 (every Core Library preset) =
    // chromatic]
    const auto active = manualBool (device, "Quantizer_Active", true);
    put ("Quantizer_Amount", lt::correction, [active] (double a) { return active ? unit (a) : 0.0f; }, 1.0);
    const auto smooth = manualBool (device, "Quantizer_Smooth", true);
    put ("Quantizer_SmoothingTime", lt::retune, [smooth] (double s) { return smooth ? unit (std::sqrt (std::max (0.0, s) * 1000.0 / 400.0)) : 0.0f; }, 0.05);
    p[lt::key] = unit (std::clamp (manual (device, "Quantizer_RootNote", 0.0), 0.0, 11.0) / 11.0);
    p[lt::scale] = 0.0f; // chromatic
    if (wholeOf (manual (device, "Quantizer_InternalScale", 0)) != 0)
        out.notes.approximated.push_back (text ("Live's scale %.0f as chromatic (its scale list is not read)", manual (device, "Quantizer_InternalScale", 0.0)));
    if (manualBool (device, "Global_UseScale", false))
        out.notes.approximated.push_back ("Use Current Scale as chromatic (the set's scale is not applied)");
    // the shift: ±12 semitones [DATA] = LYNX Tune's transpose; the formants: FormantShift ±1 as ±12 semitones on the wide
    // range, FormantFollow (0 … 1) under 0.5 = held (LYNX Tune's formant preserve) [ASSUMED]
    put ("PitchShift_ShiftSemitones", lt::transpose, [] (double st) { return unit ((std::round (std::clamp (st, -12.0, 12.0)) + 12.0) / 24.0); }, 0.0);
    p[lt::wideFormant] = 1.0f;
    put ("PitchShift_FormantShift", lt::formantShift, [] (double f) { return unit (0.5 + std::clamp (f, -1.0, 1.0) * 12.0 / 24.0); }, 0.0);
    p[lt::formantPreserve] = manual (device, "PitchShift_FormantFollow", 1.0) < 0.5 ? 1.0f : 0.0f;
    put ("Global_DryWet", lt::mix, [] (double v) { return unit (v); }, 1.0);
    p[lt::lowLatency] = device.boolean ("Global_LiveMode", false) ? 1.0f : 0.0f;
    // the vibrato [ASSUMED: Vibrato_Amount 0 … 200 cents, Vibrato_RateHz 2 … 15 Hz] → the created vibrato (sine, ≤ 100 c,
    // ≤ 10 Hz)
    if (const auto cents = manual (device, "Vibrato_Amount", 0.0); cents > 0.5)
    {
        p[lt::vibratoShape] = 1.0f / 3.0f; // sine
        p[lt::vibratoDepth] = unit (cents / 100.0);
        p[lt::vibratoRate] = unit ((manual (device, "Vibrato_RateHz", 5.0) - 0.1) / 9.9);
        if (cents > 100.0 || manual (device, "Vibrato_RateHz", 5.0) > 10.0)
            out.notes.approximated.push_back ("the vibrato held at LYNX Tune's 100 cents / 10 Hz");
    }
    if (std::abs (manual (device, "PitchShift_ShiftScaleDegrees", 0.0)) > 0.5)
        out.notes.dropped.push_back ("the shift in scale degrees");
    if (std::abs (manual (device, "PitchShift_Detune", 0.0)) > 0.5)
        out.notes.dropped.push_back (text ("Detune %.0f cents", manual (device, "PitchShift_Detune", 0.0)));
    if (std::abs (manual (device, "Global_InputGain", 0.0)) > 0.05)
        out.notes.dropped.push_back ("the input gain");
    if (device.boolean ("MidiInput_Enabled", false))
        out.notes.dropped.push_back ("MIDI input (the notes played as the targets)");
    if (manualBool (device, "Lfo_Enabled", false))
        out.notes.dropped.push_back ("the LFO (pitch, formant, volume, pan)");
    out.notes.approximated.push_back ("pitch correction by LYNX Tune's own detector and shifter");
    return true;
}

// ================================================================================================ instruments
// No new engines (round 191g owns them): Live's instruments that had no LYNX counterpart go on the nearest LYNX one, with
// what differs in the report. The value laws of their 0 … 1 controls are not readable from a set (Live keeps no unit);
// those marked [ASSUMED] are listed in round 191h-A's handoff with the Live readings that would fix them.
namespace
{
// the channel level for a linear gain (lot 3's setLevel law: the channel's curve tops at 1 = 0 dB)
void setChannelGain (ChannelDef& channel, double gain)
{
    const auto curve = [] (double g) { return g <= 0.0 ? 0.0f : (float) (std::log (10.0 * g + 1.0) / std::log (11.0)); };
    channel.volume = curve (std::clamp (gain, 0.0, 1.0));
}
// a transposition in semitones: the channel's root note with Add to key (notes played (60 − root) semitones away)
void transposeChannel (ChannelDef& channel, double semitones)
{
    const auto st = (int) std::lround (std::clamp (semitones, -48.0, 48.0));
    if (st == 0)
        return;
    channel.misc.rootNote = 60 - st;
    channel.misc.addToKey = true;
}
} // namespace

// ---- Collision → LYNX Model
int collisionModel (int resonatorType, double decay) noexcept
{
    // Resonator Type [DATA 0 … 6; the presets: "Glockenspiel …", "Music Box …" 0; "Marimba …", "Vibes …", "Xylophone …" 1;
    // "… String" 2; pads 3; "Bell Plate Long" 4; 5; "Tube Harp" 6 — DOC: Beam, Marimba, String, Membrane, Plate, Pipe, Tube]
    switch (resonatorType)
    {
        case 0: return lm::glockenspiel;
        // the marimba resonator plays Collision's marimbas, vibes and xylophones; their Decay tells them apart [DATA:
        // xylophones 0.34 … 0.46, marimbas 0.53 … 0.66, vibes 0.66 … 0.76]
        case 1: return decay < 0.5 ? lm::xylophone : decay > 0.656 ? lm::vibraphone : lm::marimba;
        case 4:
        case 5:
        case 6: return lm::tubularBells;
        default: return -1; // a string or a membrane: no struck bar
    }
}

bool collisionToLynxModel (const Element& device, ChannelDef& channel, Notes& notes)
{
    if (device.name() != "Collision" || ! has (device, "Resonator1/Type"))
        return false;
    const auto first = manualBool (device, "Resonator1/OnOff", true) || ! manualBool (device, "Resonator2/OnOff", false) ? 1 : 2;
    const auto stem = "Resonator" + std::to_string (first) + "/";
    const auto model = collisionModel (wholeOf (manual (device, stem + "Type", 1)), manual (device, stem + "Decay", 0.5));
    if (model < 0)
        return false;
    channel.instrument = InstrumentKind::lynxModel;
    channel.modelParams = lynxModelPreset (model);
    auto& m = channel.modelParams;
    // the mallet's Stiffness 0 … 1 as the model's Hardness 0 … 1 [ASSUMED: 0.5 = the recordings' mallet]
    if (manualBool (device, "Mallet/OnOff", true))
        m[(std::size_t) lm::p::hardness] = (float) std::clamp (manual (device, "Mallet/Stiffness", 0.5), 0.0, 1.0);
    else
        notes.approximated.push_back ("excited by the noise source only: struck by the model's mallet");
    transposeChannel (channel, manual (device, stem + "Transpose", 0.0) + manual (device, stem + "FineTranspose", 0.0) / 100.0);
    // Volume [DATA 0 … 1, ASSUMED a linear gain]
    setChannelGain (channel, manual (device, "Volume", 0.5));
    notes.approximated.push_back (std::string ("resonator ") + std::to_string (first) + " as LYNX Model's " + lm::modelName (model)
                                  + " (its own fitted modes; Collision's decay, material and radius not carried)");
    const auto other = first == 1 ? "Resonator2/" : "Resonator1/";
    if (manualBool (device, std::string (other) + "OnOff", false) && first == 1)
        notes.dropped.push_back ("the second resonator");
    if (manualBool (device, "Noise/OnOff", false))
        notes.dropped.push_back ("the noise exciter");
    notes.dropped.push_back ("the LFOs and the modulation targets");
    return true;
}

// ---- Electric → LYNX Model (kalimba)
bool electricToLynxModel (const Element& device, ChannelDef& channel, Notes& notes)
{
    if (device.name() != "LoungeLizard" || ! has (device, "MalletStiffness"))
        return false;
    // Electric is a hammer on a tine with a tone bar and a pickup [DOC]; LYNX Model's kalimba is a struck tine (a
    // clamped-free beam): its modes, not the pickup's tone
    channel.instrument = InstrumentKind::lynxModel;
    channel.modelParams = lynxModelPreset (lm::kalimba);
    channel.modelParams[(std::size_t) lm::p::hardness] = (float) std::clamp (manual (device, "MalletStiffness", 0.5), 0.0, 1.0);
    transposeChannel (channel, manual (device, "KeyboardTranspose", 0.0));
    setChannelGain (channel, manual (device, "Volume", 0.5));
    notes.approximated.push_back ("a struck tine as LYNX Model's kalimba (Electric's tine, tone bar and pickup not modelled)");
    notes.dropped.push_back ("the pickup, the tone bar and the damper");
    return true;
}

// ---- Analog → the built-in synth
bool analogToSynth (const Element& device, ChannelDef& channel, double bpm, Notes& notes)
{
    if (device.name() != "UltraAnalog" || ! has (device, "SignalChain1/OscillatorWaveShape"))
        return false;
    channel.instrument = InstrumentKind::synth;
    auto& s = channel.synth;
    s = SynthSettings {};
    // the oscillators [DATA OscillatorWaveShape 0 … 3 by the presets' names: "… Pure" / "Organ" 0 sine, "Saw …" 1, "Square
    // …" 2 rectangle, 3 noise], octave −3 … 3, semitones −12 … 12, Detune 0 … 1 (0.5 = none, ±1 semitone [ASSUMED]), level
    static constexpr Waveform waves[4] { Waveform::sine, Waveform::saw, Waveform::square, Waveform::noise };
    const auto transpose = manual (device, "Octave", 0.0) * 12.0 + manual (device, "Transpose", 0.0);
    for (int k = 0; k < 2; ++k)
    {
        const auto stem = "SignalChain" + std::to_string (k + 1) + "/";
        auto& o = s.osc[(std::size_t) k];
        o.wave = waves[std::clamp (wholeOf (manual (device, stem + "OscillatorWaveShape", 1)), 0, 3)];
        setOscillatorPitch (o, manual (device, stem + "OscillatorOct", 0.0) * 12.0 + manual (device, stem + "OscillatorSemi", 0.0) + transpose);
        o.detune = (float) std::clamp ((manual (device, stem + "OscillatorDetune", 0.5) - 0.5) * 200.0, -100.0, 100.0);
        o.level = manualBool (device, stem + "OscillatorToggle", true) ? (float) std::clamp (manual (device, stem + "OscillatorLevel", 1.0), 0.0, 1.0) : 0.0f;
        if (manual (device, stem + "OscillatorSubAmount", 0.0) > 1.0e-3)
            notes.dropped.push_back ("oscillator " + std::to_string (k + 1) + "'s sub oscillator");
    }
    s.osc[2].wave = Waveform::noise;
    s.osc[2].level = manualBool (device, "NoiseToggle", false) ? (float) std::clamp (manual (device, "NoiseLevel", 0.0), 0.0, 1.0) : 0.0f;
    // filter 1 [ASSUMED: FilterType 0 low pass 12 dB, 1 low pass 24 dB, 2 notch ("Mellow Notch Brass"); the others as the
    // low pass]; cutoff 0 … 1 as 20 Hz … 20 kHz (log) [ASSUMED], Q 0 … 1 as the resonance
    const auto type = wholeOf (manual (device, "SignalChain1/FilterType", 0));
    s.filterType = type == 2 ? 3 : 0;
    s.ladder = type == 1;
    if (type > 2)
        notes.approximated.push_back (text ("filter type %.0f as a low pass", type));
    s.cutoff = (float) (20.0 * std::pow (1000.0, std::clamp (manual (device, "SignalChain1/FilterCutoffFrequency", 1.0), 0.0, 1.0)));
    s.resonance = (float) std::clamp (manual (device, "SignalChain1/FilterQFactor", 0.0), 0.0, 1.0);
    if (! manualBool (device, "SignalChain1/FilterToggle", true))
        s.cutoff = 20000.0f, s.resonance = 0.0f;
    // the amp envelope (Envelope.1 [ASSUMED: Envelope.0 the filter's, as the panel]): times 0 … 1 as 1 ms … 20 s (log)
    // [ASSUMED], sustain 0 … 1
    const auto seconds = [] (double x) { return (float) (0.001 * std::pow (20000.0, std::clamp (x, 0.0, 1.0))); };
    s.attack = seconds (manual (device, "SignalChain1/Envelope.1/AttackTime", 0.0));
    s.decay = seconds (manual (device, "SignalChain1/Envelope.1/DecayTime", 0.5));
    s.sustain = (float) std::clamp (manual (device, "SignalChain1/Envelope.1/SustainLevel", 1.0), 0.0, 1.0);
    s.release = seconds (manual (device, "SignalChain1/Envelope.1/ReleaseTime", 0.5));
    // Polyphony [DATA 0 … 9; ASSUMED 0 = mono]; glide
    s.mono = wholeOf (manual (device, "Polyphony", 5)) == 0;
    if (manualBool (device, "PortamentoToggle", false))
    {
        s.porta = true;
        s.portaBeats = (float) (std::clamp (manual (device, "PortamentoTime", 0.5), 0.0, 1.0) * bpm / 60.0);
        notes.approximated.push_back ("glide time (0 … 1 as 0 … 1 s)");
    }
    setChannelGain (channel, manual (device, "Volume", 0.5));
    notes.approximated.push_back ("oscillators, filter 1 and the amp envelope on the built-in synth (Analog's value laws assumed, not read in Live)");
    notes.dropped.push_back ("filter 2, the filter envelope, the LFOs, vibrato and unison");
    return true;
}
} // namespace lynx::alsdev
