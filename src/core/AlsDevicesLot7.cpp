// Live's own devices → LYNX's, lot 7 (round 190xe, G-presets; core/AlsDevices.h has the list and the evidence tags): the
// guitar devices Live's Core Library uses most that were still dropped — Amp → Fret Channel's amp, Cabinet → a Facet EQ
// cabinet curve, Pedal → Ember Saturator with its tone stack, Dynamic Tube → Ember Saturator's tube. Same rules as the
// earlier lots: each conversion is a law in a unit, what has no counterpart becomes a note for the import report, and
// only the device's saved state is read [DATA: the Core Library's 12 Amp, 11 Cabinet, 15 Pedal and 6 Dynamic Tube presets,
// Live 12.4.16; their ranges in docs/analise/ALS_FORMAT.md §31]. Live 12 Trial cannot render or export on this machine
// (unactivated), so these laws are [ASSUMED] from the device's own ranges and Ableton's manual [DOC], not fitted to Live's
// renders as lots 5 and 6 were: every translation is reported as approximated, with what it assumes.

#include "core/AlsDevices.h"
#include "core/StateWords.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/EchoSuite.h"
#include "core/Effects.h"
#include "core/FlangusFastDist.h"
#include "core/FruityPhaser.h"
#include "core/FacetEq.h"
#include "core/MixSuite.h"
#include "core/XmlLite.h"

namespace lynx::alsdev
{
namespace
{
using xml::Element;

float unit (double v) noexcept { return (float) std::clamp (v, 0.0, 1.0); }
float linValue (double v, double lo, double hi) noexcept { return unit ((v - lo) / (hi - lo)); }

std::string text (const char* format, double a, double b = 0.0)
{
    char out[160];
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

void facetBand (EffectParams& p, int b, facet::Shape shape, double hz, double db, double q, int slope = 12)
{
    p[(std::size_t) facet::param (b, 0)] = facet::shapeValue (shape);
    p[(std::size_t) facet::param (b, 1)] = facet::hzValue (hz);
    p[(std::size_t) facet::param (b, 2)] = facet::gainValue (facet::hasGain (shape) ? db : 0.0);
    const auto shelf = shape == facet::Shape::lowShelf || shape == facet::Shape::highShelf;
    p[(std::size_t) facet::param (b, 3)] = facet::qValue (shelf ? std::pow (q / 0.7071, 1.0 / 0.4697) : std::sqrt (2.0) * q);
    p[(std::size_t) facet::param (b, 4)] = facet::slopeValue (slope);
    p[(std::size_t) (facet::powerParam0 + b)] = 0.0f;
}

const char* const ampNames[7] { "Clean", "Boost", "Blues", "Rock", "Lead", "Heavy", "Bass" };
} // namespace

// ================================================================================================ Amp → Fret Channel

double ampPreAmpDb (int type) noexcept
{
    // the model's gain before the amp's drive [ASSUMED: Clean … Heavy in Live's order of rising distortion, DOC]
    static constexpr double db[7] { 0.0, 12.0, 6.0, 12.0, 18.0, 24.0, 0.0 };
    return db[std::clamp (type, 0, 6)];
}

double ampToneDb (double knob) noexcept { return std::clamp ((knob - 5.0) * 2.4, -12.0, 12.0); }

double ampVolumeDb (double volume) noexcept { return std::clamp ((volume - 7.0) * 2.0, -24.0, 24.0); }

bool ampToFret (const Element& device, Translated& out)
{
    namespace f = mixsuite::fret;
    if (! has (device, "AmpType") || ! has (device, "Gain") || ! has (device, "Volume"))
        return false;
    out.slot = makeEffectSlot (EffectKind::fretChannel);
    auto& p = out.slot.params;
    const Put put { device, out };
    // AmpType [DATA 0 … 6; DOC: Clean, Boost, Blues, Rock, Lead, Heavy, Bass]: the Bass model on Fret's bass amp, the
    // others on its guitar amp with a pre-amp gain per model and Boost's own lift
    const auto type = std::clamp (wholeOf (manual (device, "AmpType", 2)), 0, 6);
    const auto bass = type == 6;
    p[f::phaseCorrection] = 0.0f; // (Fret's phase tools: not part of Live's Amp)
    p[f::compIn] = 0.0f;
    p[f::eqIn] = 1.0f;
    p[f::driveIn] = 1.0f;
    p[f::driveModel] = bass ? 1.0f : 0.0f;
    p[f::preAmp] = linValue (ampPreAmpDb (type), -6.0, 30.0);
    p[f::guitarBoost] = type == 1 ? linValue (50.0, -100.0, 100.0) : 0.5f;
    // Gain [DATA 0 … 10] onto the amp's drive (0 … 11), one to one
    put ("Gain", bass ? f::bassDrive : f::guitarDrive, [] (double g) { return linValue (g, 0.0, 11.0); }, 5.0);
    // Bass / Middle / Treble [DATA 0 … 10, 5 = flat; DOC: the amp's tone stack] → Fret's EQ ±12 dB; Presence → its Edge
    put ("Bass", f::lowGain, [] (double v) { return linValue (ampToneDb (v), -12.0, 12.0); }, 5.0);
    put ("Middle", f::midGain, [] (double v) { return linValue (ampToneDb (v), -12.0, 12.0); }, 5.0);
    put ("Treble", f::highGain, [] (double v) { return linValue (ampToneDb (v), -12.0, 12.0); }, 5.0);
    if (! bass)
        put ("Presence", f::guitarEdge, [] (double v) { return linValue (v, 0.0, 10.0); }, 0.0);
    // Volume [DATA 3.6 … 8.3; 7 in most presets] as the output gain, 2 dB a step around 7 [ASSUMED]
    put ("Volume", f::output, [] (double v) { return linValue (ampVolumeDb (v), -24.0, 24.0); }, 7.0);
    put ("DryWet", f::outputMix, [] (double v) { return unit (v); }, 1.0);
    out.notes.approximated.push_back (std::string ("model ") + ampNames[type] + " as Fret's " + (bass ? "bass" : "guitar")
                                      + " amp (gain, tone stack and volume mapped one to one, not fitted to Live)");
    if (bass && manual (device, "Presence", 0.0) > 0.5)
        out.notes.dropped.push_back ("Presence (Fret's bass amp has no Edge)");
    if (manualBool (device, "DualMono", false))
        out.notes.dropped.push_back ("Dual (the two channels as one)");
    return true;
}

// ================================================================================================ Cabinet → Facet EQ

CabinetCurve cabinetCurve (int cabinet, int micPosition, bool condenser) noexcept
{
    // [ASSUMED from the speakers Live names, DOC: 1x12, 2x12, 4x12, 4x10, 4x10 Bass]: a guitar speaker's band (a low cut,
    // its cone's resonance, a steep top end), bigger boxes lower and darker; the mic Near On-Axis brightest, Near
    // Off-Axis darker, Far darker still with less low end; a condenser a little brighter than a dynamic
    static constexpr double lowCut[5] { 90.0, 80.0, 70.0, 75.0, 45.0 };
    static constexpr double resonance[5] { 130.0, 110.0, 95.0, 105.0, 70.0 };
    static constexpr double topEnd[5] { 5500.0, 5000.0, 4200.0, 4800.0, 4000.0 };
    CabinetCurve c;
    const auto k = std::clamp (cabinet, 0, 4);
    const auto mic = std::clamp (micPosition, 0, 2);
    c.lowCutHz = lowCut[k] * (mic == 2 ? 1.3 : 1.0);
    c.resonanceHz = resonance[k];
    c.resonanceDb = mic == 2 ? 2.0 : 4.0;
    c.presenceDb = mic == 0 ? 3.0 : mic == 1 ? 0.0 : -2.0;
    c.highCutHz = topEnd[k] * (mic == 0 ? 1.0 : mic == 1 ? 0.8 : 0.7) * (condenser ? 1.15 : 1.0);
    return c;
}

bool cabinetToFacet (const Element& device, Translated& out)
{
    if (! has (device, "CabinetType") || ! has (device, "MicrophonePosition"))
        return false;
    out.slot = makeEffectSlot (EffectKind::facetEq);
    auto& p = out.slot.params;
    const auto cabinet = wholeOf (manual (device, "CabinetType", 1));
    const auto position = wholeOf (manual (device, "MicrophonePosition", 0));
    const auto condenser = manualBool (device, "MicrophoneTypeSwitch", false);
    const auto c = cabinetCurve (cabinet, position, condenser);
    facetBand (p, 0, facet::Shape::lowCut, c.lowCutHz, 0.0, 0.7071, 24);
    facetBand (p, 1, facet::Shape::bell, c.resonanceHz, c.resonanceDb, 1.4);
    facetBand (p, 2, facet::Shape::bell, 2500.0, c.presenceDb, 0.9);
    facetBand (p, 3, facet::Shape::highCut, c.highCutHz, 0.0, 0.7071, 48);
    static const char* const cabinets[5] { "1x12", "2x12", "4x12", "4x10", "4x10 Bass" };
    static const char* const positions[3] { "Near On-Axis", "Near Off-Axis", "Far" };
    out.notes.approximated.push_back (std::string ("cabinet ") + cabinets[std::clamp (cabinet, 0, 4)] + ", mic " + positions[std::clamp (position, 0, 2)]
                                      + (condenser ? " (condenser)" : " (dynamic)") + " as an EQ curve (a speaker's band, no impulse response)");
    if (manual (device, "DryWet", 1.0) < 0.99)
        out.notes.dropped.push_back (text ("Dry/Wet %.0f %% (the curve is applied in full)", manual (device, "DryWet", 1.0) * 100.0));
    if (manualBool (device, "DualMono", false))
        out.notes.dropped.push_back ("Dual (the two channels as one)");
    return true;
}

// ================================================================================================ Pedal → Ember Saturator

bool pedalToEmber (const Element& device, Translated& out)
{
    namespace em = mixsuite::ember;
    if (! has (device, "Type") || ! has (device, "Gain") || ! has (device, "Output") || ! has (device, "MidFreq"))
        return false;
    out.slot = makeEffectSlot (EffectKind::ember);
    auto& p = out.slot.params;
    const Put put { device, out };
    // Type [DATA 0 … 2; DOC: Overdrive, Distortion, Fuzz] → Ember's tube, transistor and fuzz curves
    const auto type = std::clamp (wholeOf (manual (device, "Type", 0)), 0, 2);
    static constexpr int styleOf[3] { 0, 2, 3 }; // Style: 0 tube, 1 tape, 2 transistor, 3 fuzz
    static const char* const names[3] { "Overdrive as Ember's tube", "Distortion as Ember's transistor", "Fuzz as Ember's fuzz" };
    p[em::style] = (float) styleOf[type] / (float) (em::styles - 1);
    p[(std::size_t) em::law] = 0.0f;
    p[em::autoGain] = 0.0f; // (Live's pedal has no level compensation: its Output trims it)
    // Gain [DATA 0 … 1] → Ember's drive 0 … 36 dB [ASSUMED linear]; Output [DATA −7.6 … +1 dB] → its output (±18 dB)
    put ("Gain", em::drive, [] (double g) { return unit (g); }, 0.0);
    put ("Output", em::output, [] (double db) { return linValue (db, -18.0, 18.0); }, 0.0);
    put ("DryWet", em::mix, [] (double v) { return unit (v); }, 1.0);
    // Bass / Mid / Treble [DATA −1 … 1; DOC: the pedal's EQ after the distortion] → band 1's bass / mid / treble (±18 dB on
    // the saturated signal) at ±12 dB [ASSUMED]; Mid Freq [DATA 0 … 2] has no counterpart (Ember's mid bell is at 800 Hz)
    const auto tone = [] (double v) { return linValue (12.0 * std::clamp (v, -1.0, 1.0), -18.0, 18.0); };
    put ("Bass", em::bandExtra (0, 2), tone, 0.0);
    put ("Mid", em::bandExtra (0, 3), tone, 0.0);
    put ("Treble", em::bandExtra (0, 4), tone, 0.0);
    out.notes.approximated.push_back (std::string ("type ") + names[type] + " (gain on Ember's 0 … 36 dB drive, not fitted to Live)");
    if (wholeOf (manual (device, "MidFreq", 1)) != 1 && std::abs (manual (device, "Mid", 0.0)) > 0.02)
        out.notes.approximated.push_back ("Mid Freq (the mid band stays at Ember's 800 Hz)");
    if (manualBool (device, "Sub", false))
        out.notes.dropped.push_back ("Sub (the low-end boost)");
    return true;
}

// ================================================================================================ Dynamic Tube → Ember Saturator

bool tubeToEmber (const Element& device, Translated& out)
{
    namespace em = mixsuite::ember;
    if (! has (device, "PreDrive") || ! has (device, "PostDrive") || ! has (device, "Bias") || ! has (device, "AutoBias"))
        return false;
    out.slot = makeEffectSlot (EffectKind::ember);
    auto& p = out.slot.params;
    const Put put { device, out };
    p[em::style] = 0.0f; // the tube curve
    p[(std::size_t) em::law] = 0.0f;
    p[em::autoGain] = 0.0f;
    // Drive [DATA −4.3 … +12.1 dB] as Ember's drive (0 … 36 dB) and, below 0 dB, its input; Output [DATA −3.8 … 0 dB];
    // Tone [DATA −0.02 … 1; DOC: the tube's spectral distribution] as Ember's ±6 dB tilt
    put ("PreDrive", em::drive, [] (double db) { return linValue (db, 0.0, 36.0); }, 0.0);
    if (manual (device, "PreDrive", 0.0) < 0.0)
        p[em::inputGain] = linValue (manual (device, "PreDrive", 0.0), -24.0, 24.0);
    put ("PostDrive", em::output, [] (double db) { return linValue (db, -18.0, 18.0); }, 0.0);
    put ("Tone", em::tone, [] (double v) { return unit (0.5 + 0.5 * std::clamp (v, -1.0, 1.0)); }, 0.0);
    put ("DryWet", em::mix, [] (double v) { return unit (v); }, 1.0);
    static const char* const tubes[3] { "A", "B", "C" };
    out.notes.approximated.push_back (std::string ("tube ") + tubes[std::clamp (wholeOf (manual (device, "Type", 0)), 0, 2)]
                                      + " as Ember's tube curve (drive and tone mapped one to one, not fitted to Live)");
    if (manual (device, "Bias", 0.0) > 0.05)
        out.notes.dropped.push_back (text ("Bias %.2f", manual (device, "Bias", 0.0)));
    if (std::abs (manual (device, "AutoBias", 0.0)) > 0.05)
        out.notes.dropped.push_back ("Envelope (the bias following the level)");
    return true;
}
// ================================================================================================ Auto Pan-Tremolo → Auto-pan
// Live 12's Auto Pan-Tremolo (AutoPan2) [DATA: the Core Library's 23 presets]: Mode 0 pans (Modulation_Phase 180°: the
// right side's LFO against the left's, as the legacy Auto Pan's Phase), Mode 1 is the tremolo; Modulation_Amount 0 … 1 as
// the legacy LfoAmount. The rate: round 191h-A reads Modulation_TimeMode by the table of Live 12.4's other new device of
// the same generation, Auto Filter (AutoFilter2's Lfo_TimeMode, measured in round 190ei): 0 Hz, 1 time (s), 2 synced
// (SyncedRate 0 … 21 = 8 bars … 1/64), 3 triplet, 4 dotted, 5 sixteenths — one table, autoFilter2LfoBeats [ASSUMED for
// this device: the presets' names agree ("Trem Ghost Pump" 12 = 1/4, "… Vintage Eights" 15 = 1/8, "Pan Sixteenth
// Stutter" 17 = 1/16, "Trem Soft Eights" mode 5 with 2 sixteenths); 190xe had read mode 2 as a count of sixteenths].
// A pan (Mode 0 with the phase between 90° and 270°) goes on Auto-pan; a tremolo (Mode 1, or a phase nearer 0°) on
// Fruity PanOMatic's volume LFO (tremoloToPanOMatic, core/AlsDevicesLot8.cpp).
double autoPan2Beats (const Element& device, double bpm, bool* synced)
{
    return autoFilter2LfoBeats (wholeOf (manual (device, "Modulation_TimeMode", 0)), manual (device, "Modulation_Frequency", 1.0),
                                manual (device, "Modulation_Time", 1.0), wholeOf (manual (device, "Modulation_SyncedRate", 12)),
                                manual (device, "Modulation_Sixteenth", 4.0), bpm, synced);
}

// Modulation_Waveform [DATA 0 … 8; ASSUMED: 0 sine, 1 triangle, 5 square (the "Trem Gate …" presets)] → PanOMatic's sine,
// triangle, square (−1 = none of them)
int autoPan2PanOMaticShape (int waveform) noexcept { return waveform == 0 ? 0 : waveform == 1 ? 1 : waveform == 5 ? 2 : -1; }

bool autoPan2ToAutoPan (const Element& device, double bpm, Translated& out)
{
    if (! has (device, "Mode") || ! has (device, "Modulation_Amount") || ! has (device, "Modulation_TimeMode"))
        return false;
    // StereoMode 0 = Phase (the sides Modulation_Phase apart), 1 = Spin (the sides at rates Spin apart: as a pan here)
    const auto spin = wholeOf (manual (device, "Modulation_StereoMode", 0)) != 0;
    const auto phase = spin ? 180.0 : std::fmod (std::abs (manual (device, "Modulation_Phase", 180.0)), 360.0);
    const auto tremolo = wholeOf (manual (device, "Mode", 0)) != 0 || phase < 90.0 || phase > 270.0;
    bool synced = false;
    const auto beats = std::max (autoPan2Beats (device, bpm, &synced), 1.0e-3);
    const auto timeMode = std::clamp (wholeOf (manual (device, "Modulation_TimeMode", 0)), 0, 5);
    if (tremolo)
    {
        // the tremolo [ASSUMED: Live's gain falls from 1 to 1 − Amount over the cycle]
        if (! tremoloToPanOMatic (manual (device, "Modulation_Amount", 1.0), beats * 60.0 / std::max (bpm, 1.0),
                                  autoPan2PanOMaticShape (wholeOf (manual (device, "Modulation_Waveform", 0))), out))
            return false;
        out.to = "Fruity PanOMatic (volume LFO)";
        if (wholeOf (manual (device, "Mode", 0)) == 0)
            out.notes.approximated.push_back (text ("panning with the sides %.0f° apart as a tremolo (both sides together)", phase));
        if (synced)
            out.notes.approximated.push_back (text ("synced rate held at %.3g s per cycle (the set's tempo; PanOMatic runs free)", beats * 60.0 / std::max (bpm, 1.0)));
    }
    else
    {
        out.slot = makeEffectSlot (EffectKind::autoPan);
        out.to = "Auto-pan";
        auto& p = out.slot.params;
        const Put put { device, out };
        if (synced || timeMode == 1)
        {
            p[autopan::source] = 0.0f; // the song-locked LFO: a period in beats (v · 64)
            p[0] = unit (beats / 64.0);
            if (timeMode == 1)
                out.notes.approximated.push_back (text ("a cycle of %.3g s held as %.3g beats (the set's tempo)", manual (device, "Modulation_Time", 1.0), beats));
        }
        else
        {
            p[autopan::source] = 0.5f; // the free LFO: a rate in Hz
            const auto hz = manual (device, "Modulation_Frequency", 1.0);
            put ("Modulation_Frequency", autopan::rate, [] (double v) { return autopan::rateValue (v); }, 1.0);
            if (hz > 10.0)
                out.notes.approximated.push_back (text ("rate %.1f Hz (Auto-pan: up to 10 Hz)", hz));
            p[0] = unit (std::max (bpm, 1.0) / 60.0 / std::max (hz, 0.01) / 64.0);
        }
        put ("Modulation_Amount", 1, [] (double v) { return unit (0.5 + 0.5 * v); }, 1.0); // depth: ±100 % around the centre
        p[2] = 0.0f;
        p[3] = 0.5f;
        out.notes.approximated.push_back ("LFO shape (Auto-pan moves in a triangle)");
        if (std::abs (phase - 180.0) > 1.0)
            out.notes.approximated.push_back (text ("the sides %.0f° apart as a pan (180°)", phase));
    }
    if (manual (device, "Modulation_PhaseOffset", 0.0) > 0.5)
        out.notes.dropped.push_back ("LFO offset");
    if (spin && wholeOf (manual (device, "Mode", 0)) == 0)
        out.notes.dropped.push_back ("Spin (the sides' rates apart: panned at 180° instead)");
    if (manualBool (device, "Modulation_Invert", false))
        out.notes.dropped.push_back ("Invert");
    if (manual (device, "AttackTime", 0.0) > 1.0e-3)
        out.notes.dropped.push_back ("Attack (the LFO fading in)");
    if (std::abs (manual (device, "DynamicFrequencyModulation", 0.0)) > 1.0e-3)
        out.notes.dropped.push_back ("dynamic frequency modulation");
    return true;
}

// ================================================================================================ Spectrum → Wave Candy
// Live's Spectrum (SpectrumAnalyzer) only shows the sound: Wave Candy in its spectrum view (its default) passes it the
// same way. Its display settings (block size, channel, refresh, average, scale) are not carried over.
bool spectrumToWaveCandy (const Element& device, Translated& out)
{
    (void) device;
    out.slot = makeEffectSlot (EffectKind::waveCandy);
    out.notes.dropped.push_back ("display settings (block size, refresh, average, scale)");
    return true;
}
// ================================================================================================ Phaser-Flanger
// Round 190xe. Live's Phaser-Flanger (PhaserNew) [DATA: its Core Library presets] is three devices in one, picked by Mode
// (0 Phaser, 1 Flanger, 2 Doubler); each mode goes onto the LYNX effect of its kind, the FL names kept:
//   Phaser  → Fruity Phaser: Notches → the stages (3 … 23), Feedback 0 … 1 → 0 … 1000, Modulation_Frequency (Hz) →
//             the sweep (FL's law: Hz = (e^(4v) − 1) / (e^4 − 1) · 2, or · 10 with the large range), Center Frequency
//             and Modulation_Amount → the sweep's low and high depth around the centre's place on 20 Hz … 20 kHz,
//             Modulation_PhaseOffset (°) → the stereo control (0 … 180°), DryWet → FL's dry-wet (it counts the dry
//             part), OutputGain (a linear gain) → the out gain (FL: v · 2).
//   Flanger → Fruity Flanger: FlangerDelayTime (s) → the delay (FL's law: ms = 20 · 0.2 v / (1 − 0.8 v)), the delay ±
//             Modulation_Amount · delay → the depth (same law), the rate (Hz = 5 · 0.1 v / (1 − 0.9 v)), the phase
//             offset (0 … 360°), Feedback → feed (0 … 100 %), InvertWet → invert wet, DryWet → dry / wet.
//   Doubler → Orbit's Doubler mode: DryWet → mix, the rate (Orbit: ±10 Hz, |x|^3.333), Feedback → feedback.
// All three are approximations (Live's notch spread, warmth, safe bass, envelope follower and LFO shapes have no place).
namespace
{
// v of FL's flanger curve y = ((k + 1) v) / (k v + 1) for y in 0 … 1
float flangerCurveInverse (double y, double k) noexcept
{
    y = std::clamp (y, 0.0, 1.0);
    return unit (y / ((k + 1.0) - k * y));
}
}

// (round 191h-A, G-presets) the Phaser and Flanger laws of Live's Phaser-Flanger, shared with the legacy Phaser and
// Flanger devices (core/AlsDevicesLot8.cpp)
void fruityPhaserOf (const ModFxSettings& s, Translated& out)
{
    out.slot = makeEffectSlot (EffectKind::fruityPhaser);
    auto& p = out.slot.params;
    const auto hz = std::max (0.0, s.hz);
    const auto amount = std::clamp (s.amount, 0.0, 1.0);
    const auto large = hz > 2.0;
    p[3] = large ? 1.0f : 0.0f;
    p[0] = unit (std::log (1.0 + std::min (hz / (large ? 10.0 : 2.0), 1.0) * (std::exp (4.0) - 1.0)) / 4.0);
    if (hz > 10.0)
        out.notes.approximated.push_back (text ("rate %.1f Hz (Fruity Phaser: up to 10 Hz)", hz));
    const auto centre = std::clamp (std::log (std::max (s.centreHz, 20.0) / 20.0) / std::log (1000.0), 0.0, 1.0);
    p[1] = unit (centre - 0.5 * amount);
    p[2] = unit (centre + 0.5 * amount);
    p[4] = unit (std::min (std::clamp (s.offset, 0.0, 360.0), 180.0) / 180.0);
    const auto notches = (int) std::lround (s.notches);
    p[5] = unit ((double) (std::clamp (notches, 3, 23) - 1) / 22.0);
    if (notches > 23)
        out.notes.approximated.push_back (text ("%.0f notches (Fruity Phaser: 23 stages at most)", notches));
    else if (notches < 3)
        out.notes.approximated.push_back (text ("%.0f notches (Fruity Phaser: 3 stages at least)", notches));
    p[6] = unit (std::abs (std::clamp (s.feedback, -1.0, 1.0)));
    p[7] = unit (1.0 - std::clamp (s.dryWet, 0.0, 1.0));
    p[8] = unit (std::max (0.0, s.gain) / 2.0);
    out.notes.approximated.push_back ("the sweep's depth (Center Frequency and Amount placed on Fruity Phaser's low and high depth)");
}

void fruityFlangerOf (const ModFxSettings& s, Translated& out)
{
    out.slot = makeEffectSlot (EffectKind::fruityFlanger);
    auto& p = out.slot.params;
    const auto hz = std::max (0.0, s.hz);
    const auto amount = std::clamp (s.amount, 0.0, 1.0);
    const auto feedback = std::clamp (s.feedback, -1.0, 1.0);
    const auto dryWet = std::clamp (s.dryWet, 0.0, 1.0);
    const auto gain = std::max (0.0, s.gain);
    const auto delayMs = std::max (0.0, s.delayMs);
    p[0] = flangerCurveInverse (delayMs / 20.0, -0.8);
    p[1] = flangerCurveInverse (amount * delayMs / 20.0, -0.8);
    p[2] = flangerCurveInverse (hz / 5.0, -0.9);
    if (hz > 5.0)
        out.notes.approximated.push_back (text ("rate %.1f Hz (Fruity Flanger: up to 5 Hz)", hz));
    if (delayMs > 20.0)
        out.notes.approximated.push_back (text ("delay %.1f ms (Fruity Flanger: up to 20 ms)", delayMs));
    p[3] = unit (std::clamp (s.offset, 0.0, 360.0) / 360.0);
    p[6] = unit (std::abs (feedback));
    p[7] = feedback < 0.0 ? 1.0f : 0.0f;
    p[8] = s.invertWet ? 1.0f : 0.0f;
    p[9] = unit ((1.0 - dryWet) * gain * 0.7);
    p[10] = unit (dryWet * gain * 0.7);
    out.notes.approximated.push_back ("dry / wet levels and the LFO shape");
}

bool phaserFlangerTo (const Element& device, Translated& out)
{
    if (! has (device, "Mode") || ! has (device, "DryWet"))
        return false;
    const auto mode = wholeOf (manual (device, "Mode", 0));
    const auto hz = std::max (0.0, manual (device, "Modulation_Frequency", 0.5));
    const auto amount = std::clamp (manual (device, "Modulation_Amount", 0.5), 0.0, 1.0);
    const auto feedback = std::clamp (manual (device, "Feedback", 0.0), -1.0, 1.0);
    const auto dryWet = std::clamp (manual (device, "DryWet", 1.0), 0.0, 1.0);
    const auto offset = std::clamp (manual (device, "Modulation_PhaseOffset", 0.0), 0.0, 360.0);
    const auto gain = std::max (0.0, manual (device, "OutputGain", 1.0));
    ModFxSettings s;
    s.hz = hz;
    s.amount = amount;
    s.feedback = feedback;
    s.dryWet = dryWet;
    s.offset = offset;
    s.gain = gain;
    if (mode == 0)
    {
        s.centreHz = manual (device, "CenterFrequency", 1000.0);
        s.notches = manual (device, "Notches", 8.0);
        fruityPhaserOf (s, out);
    }
    else if (mode == 1)
    {
        s.delayMs = std::max (0.0, manual (device, "FlangerDelayTime", 0.0025)) * 1000.0;
        s.invertWet = manualBool (device, "InvertWet", false);
        fruityFlangerOf (s, out);
    }
    else if (mode == 2)
    {
        out.slot = makeEffectSlot (EffectKind::orbit);
        auto& p = out.slot.params;
        p[echosuite::orbit::mode] = echosuite::orbit::modeValue (echosuite::orbit::Mode::doubler);
        p[echosuite::orbit::mix] = unit (dryWet);
        p[echosuite::orbit::rate] = unit (0.5 + 0.5 * std::pow (std::min (hz, 10.0) / 10.0, 1.0 / 3.333));
        p[echosuite::orbit::feedback] = unit (0.5 + 0.5 * std::copysign (std::pow (std::min (std::abs (feedback), 0.7) / 0.7, 1.0 / 1.5), feedback));
        out.notes.approximated.push_back ("the doubler's delay and depth (Orbit's Doubler voices)");
    }
    else
        return false;
    if (manual (device, "Warmth", 0.0) > 1.0e-3)
        out.notes.dropped.push_back ("Warmth");
    if (manualBool (device, "Modulation_Sync", false))
        out.notes.approximated.push_back ("the synced LFO rate (its rate in Hz is used)");
    if (manualBool (device, "Modulation_EnvelopeEnabled", false) && std::abs (manual (device, "Modulation_EnvelopeAmount", 0.0)) > 1.0e-3)
        out.notes.dropped.push_back ("the envelope follower");
    return true;
}
} // namespace lynx::alsdev
