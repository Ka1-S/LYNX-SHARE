// Live's own devices → LYNX's, lot 3 (round 190ed; core/AlsDevices.h has the list and the evidence tags). The same
// rules as lots 1 and 2: each conversion is a law in a unit, what is fitted or has no counterpart becomes a note for the
// import report, only the device's saved state is read, and each translator records which Live parameter drives
// which LYNX parameter (ParamLink) so automation and rack macros follow. Round 190ek refit the laws to Live 12.4's renders
// (round 190ei): [MEASURED] = read off those renders, [FITTED] = LYNX's stages fitted to them, [ASSUMED] = still a guess.

#include "core/AlsDevices.h"
#include "core/StateWords.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>

#include "core/AnvilBus.h"
#include "core/DynamicsSuite.h"
#include "core/Effects.h"
#include "core/LiveAutoFilter.h"
#include "core/FacetEq.h"
#include "core/MixSuite.h"
#include "core/Rack.h"
#include "core/XmlLite.h"

namespace lynx::alsdev
{
namespace
{
using xml::Element;

float unit (double v) noexcept { return (float) std::clamp (v, 0.0, 1.0); }
float linValue (double v, double lo, double hi) noexcept { return unit ((v - lo) / (hi - lo)); }
float logValue (double v, double lo, double hi) noexcept { return unit (std::log (std::clamp (v, lo, hi) / lo) / std::log (hi / lo)); }

std::string text (const char* format, double a, double b = 0.0, double c = 0.0)
{
    char out[240];
    std::snprintf (out, sizeof (out), format, a, b, c);
    return out;
}

double manual (const Element& device, const std::string& name, double fallback) { return device.number (name + "/Manual", fallback); }
bool manualBool (const Element& device, const std::string& name, bool fallback) { return device.boolean (name + "/Manual", fallback); }
bool has (const Element& device, const std::string& name) { return (bool) device.path (name + "/Manual"); }

// Live's floor of a linear gain control (−70 dB) is shown as −inf [DATA: 0.0003162277571 at the bottom of the ranges]
bool isFloor (double gain) noexcept { return gain <= 0.000317; }
} // namespace

// ================================================================================================ EQ Three

bool eqThreeToPrism (const Element& device, Translated& out)
{
    using namespace dyn::prism;
    if (! has (device, "GainLo") || ! has (device, "FreqLo") || ! has (device, "FreqHi"))
        return false;
    out.slot = makeEffectSlot (EffectKind::prismMultiband);
    auto& p = out.slot.params;
    p[bandCountParam] = bandCountValue (3);
    // the crossover sum (Live's EQ Three splits the signal into three bands and sums them [DOC]): Prism's minimum-phase
    // mode, the all-pass compensated crossover tree; 24 / 48 dB/oct [DOC; DATA Slope 0 … 1, ASSUMED 0 = 24]
    p[processingMode] = 1.0f;
    const auto slopeDb = manual (device, "Slope", 1.0) > 0.5 ? 48 : 24;
    out.links.push_back ({ "FreqLo", crossoverParam (0), [] (double hz) { return crossoverValue (hz); } });
    out.links.push_back ({ "FreqHi", crossoverParam (1), [] (double hz) { return crossoverValue (hz); } });
    auto lo = std::clamp (manual (device, "FreqLo", 250.0), 30.0, 18000.0), hi = std::clamp (manual (device, "FreqHi", 2500.0), 30.0, 18000.0);
    if (hi < lo)
        std::swap (lo, hi);
    p[(std::size_t) crossoverParam (0)] = crossoverValue (lo);
    p[(std::size_t) crossoverParam (1)] = crossoverValue (hi);
    p[slope] = (float) (slopeDb == 48 ? 1.0 : 0.5);
    for (int k = 0; k < 2; ++k)
        p[(std::size_t) (xoverSlope0 + k)] = crossoverSlopeValue (slopeDb);
    // no dynamics: each band only a level (its range 0 dB, ratio 1 : 1)
    static const char* const gains[3] { "GainLo", "GainMid", "GainHi" };
    static const char* const ons[3] { "LowOn", "MidOn", "HighOn" };
    std::array<bool, 3> sounds {};
    bool clamped = false;
    for (int b = 0; b < 3; ++b)
    {
        const auto gain = manual (device, gains[b], 1.0);
        sounds[(std::size_t) b] = manualBool (device, ons[b], true) && ! isFloor (gain);
        p[(std::size_t) param (b, fRange)] = 0.5f;
        p[(std::size_t) param (b, fRatio)] = 0.0f;
        p[(std::size_t) param (b, fEnabled)] = 1.0f;
        // a linear gain [DATA: 0.000316 … 1.995 = −70 … +6 dB] → Prism's band level (−30 … +30 dB)
        const auto db = dbOfGain (gain);
        p[(std::size_t) param (b, fLevel)] = linValue (db, -30.0, 30.0);
        clamped = clamped || (db < -30.0 && ! isFloor (gain));
        out.links.push_back ({ gains[b], param (b, fLevel), [] (double g) { return linValue (dbOfGain (g), -30.0, 30.0); } });
    }
    const auto alive = (int) std::count (sounds.begin(), sounds.end(), true);
    if (alive < 3)
        for (int b = 0; b < 3; ++b)
            p[(std::size_t) param (b, fSolo)] = sounds[(std::size_t) b] ? 1.0f : 0.0f;
    if (alive == 0)
    {
        p[output] = 0.0f; // Prism's lowest output (−36 dB): no setting of Prism is silent
        out.notes.approximated.push_back ("all three bands off: Prism's output at -36 dB (Live: silence)");
    }
    if (clamped)
        out.notes.approximated.push_back ("a band gain under -30 dB (Prism's lowest band level)");
    p[mix] = 1.0f;
    out.notes.approximated.push_back (text ("the bands as Prism's minimum-phase crossover sum at %.0f dB/oct (Live's filters: law assumed)", slopeDb));
    // round 190zj (owner decision R2 a): the slot opens on Prism's Live EQ Three face, its L / M / H keys as Live's band
    // switches (hidden parameters, never read by Prism's engine: the solos above play the kills)
    p[(std::size_t) eqThreeFace] = 1.0f;
    for (int b = 0; b < 3; ++b)
        p[(std::size_t) (eqThreeKill0 + b)] = sounds[(std::size_t) b] ? 0.0f : 1.0f;
    return true;
}

// ================================================================================================ Drum Buss

// The laws below were fitted to Live 12.4's renders of round 190ei (one Drum Buss per track: noise, a 1 kHz sine
// staircase, an impulse and a drum loop through it; LYNX's rack run on the same inputs, round 190ek's error table)
namespace
{
double interpolate (const double* xs, const double* ys, int n, double x) noexcept
{
    if (x <= xs[0])
        return ys[0];
    for (int i = 1; i < n; ++i)
        if (x <= xs[i])
            return ys[i - 1] + (ys[i] - ys[i - 1]) * (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
    return ys[n - 1];
}
constexpr double driveAmounts[4] { 0.0, 0.25, 0.5, 1.0 };
} // namespace

double drumBussDriveGainDb (int type, double drive) noexcept
{
    // the small-signal gain over the neutral device [MEASURED, 1 kHz at −60 dBFS: +1.97 dB at drive 0 for every type;
    // type 0: +3.92 / +8.91 / +11.52, type 1: +5.73 / +9.48 / +16.98, type 2: +5.94 / +7.75 / +14.23 dB at 25 / 50 / 100 %]
    static constexpr double gains[3][4] { { 0.0, 1.95, 6.94, 9.55 }, { 0.0, 3.76, 7.51, 15.01 }, { 0.0, 3.97, 5.78, 12.26 } };
    return interpolate (driveAmounts, gains[std::clamp (type, 0, 2)], 4, std::clamp (drive, 0.0, 1.0));
}

DrumBussDriveStage drumBussDriveStage (int type, double drive) noexcept
{
    // Ember's voicing, drive and output per type and amount (core/AlsDevices.h drumbuss)
    DrumBussDriveStage st;
    const auto t = std::clamp (type, 0, 2);
    const auto d = std::clamp (drive, 0.0, 1.0);
    st.driveDb = interpolate (driveAmounts, drumbuss::emberDriveDb[t], 4, d);
    st.eqDb = drumbuss::typeEqDb[t] * d;
    // the analog prototype's gain at 1 kHz (a bell for Medium, a cookbook low shelf for Hard), so the measured 1 kHz levels hold
    const auto s = std::complex<double> (0.0, 1000.0 / drumbuss::typeEqHz[t]);
    const auto q = drumbuss::typeEqQ[t];
    const auto A = std::pow (10.0, st.eqDb / 40.0);
    const auto h = t == 2 ? A * (s * s + std::sqrt (A) / q * s + A) / (A * s * s + std::sqrt (A) / q * s + 1.0) : (s * s + s * A / q + 1.0) / (s * s + s / (A * q) + 1.0);
    st.outputDb = drumbuss::emberOutputDb - (t == 0 ? 0.0 : 20.0 * std::log10 (std::abs (h)));
    return st;
}

BoomBands drumBussBoom (double amount, double hz, double decay) noexcept
{
    // [FITTED on the four renders at amount 0.5, rms 0.24 … 0.78 dB below 600 Hz: a bell at the Boom frequency and a
    // resonant 12 dB/oct high pass] decay 0.2: bell +13.75 dB, Q 3.32, high pass Q 0.581 at 1.470 × f; decay 1.0: bell
    // +18.65 dB, Q 2.18, high pass Q 0.476 at 0.816 × f; linear in the decay between (and beyond, held to sane ends).
    // The amount [ASSUMED]: a resonance added in proportion to it (the bell's linear gain − 1 ∝ the amount: 0.5 = the
    // fit, 1.0 = +24.1 dB at decay 1), the high pass sliding down from 0 to its place as the amount rises to 0.5
    BoomBands b;
    const auto a = std::clamp (amount, 0.0, 1.0);
    const auto x = (std::clamp (decay, 0.0, 1.0) - 0.2) / 0.8;
    b.hz = std::clamp (hz, 30.0, 90.0);
    const auto atHalf = std::pow (10.0, (13.75 + (18.65 - 13.75) * x) / 20.0) - 1.0;
    b.bellDb = std::clamp (20.0 * std::log10 (1.0 + atHalf * a / 0.5), 0.0, 30.0);
    b.bellQ = std::clamp (3.32 + (2.18 - 3.32) * x, 1.0, 6.0);
    b.cutQ = std::clamp (0.581 + (0.476 - 0.581) * x, 0.3, 1.5);
    b.cutHz = std::max (10.0, b.hz * std::clamp (1.470 + (0.816 - 1.470) * x, 0.5, 2.0) * std::min (1.0, a / 0.5));
    return b;
}

double drumBussCrunchDb (double crunch) noexcept
{
    // [FITTED on Crunch 0.5: +6.28 dB between a low shelf at 95 Hz and a high shelf at 9041 Hz, rms 0.07 dB; ASSUMED the
    // added band in proportion to the amount: 20·log10 (1 + 2.14 · crunch)]
    return 20.0 * std::log10 (1.0 + 2.14 * std::clamp (crunch, 0.0, 1.0));
}

namespace
{
// a Facet EQ band from an analog prototype: a bell's textbook Q, a cookbook shelf Q, a 12 dB/oct cut's Q
void facetBand (EffectParams& p, int b, facet::Shape shape, double hz, double db, double q, int slope = 12)
{
    p[(std::size_t) facet::param (b, 0)] = facet::shapeValue (shape);
    p[(std::size_t) facet::param (b, 1)] = facet::hzValue (hz);
    p[(std::size_t) facet::param (b, 2)] = facet::gainValue (facet::hasGain (shape) ? db : 0.0);
    // Facet's prototypes (core/AlsDevices.h, EQ Eight): bell and 12 dB cut Q = Qfacet / √2; a shelf's cookbook Q =
    // 0.7071 · Qfacet^0.4697
    const auto shelf = shape == facet::Shape::lowShelf || shape == facet::Shape::highShelf;
    p[(std::size_t) facet::param (b, 3)] = facet::qValue (shelf ? std::pow (q / 0.7071, 1.0 / 0.4697) : std::sqrt (2.0) * q);
    p[(std::size_t) facet::param (b, 4)] = facet::slopeValue (slope);
    p[(std::size_t) (facet::powerParam0 + b)] = 0.0f;
}
} // namespace

bool drumBussToRack (const Element& device, Translated& out)
{
    namespace em = mixsuite::ember;
    namespace sh = mixsuite::shell;
    namespace cr = dyn::crest;
    if (! has (device, "DriveAmount") || ! has (device, "TransientShaping") || ! has (device, "BoomAmount"))
        return false;

    // 1. Ember "Drive": the input trim, the drive (its own curve per type and the gain the type gives each amount: Soft /
    // Medium / Hard [DOC order; DATA DriveType 0 … 2]), Damping as its 6 dB/oct high cut [MEASURED: a first-order low
    // pass, −3 dB at 1020 / 6662 Hz for 1 / 6 kHz], no level compensation
    auto ember = makeEffectSlot (EffectKind::ember);
    auto& e = ember.params;
    const auto type = std::clamp (wholeOf (manual (device, "DriveType", 0)), 0, 2);
    const auto driveAmount = std::clamp (manual (device, "DriveAmount", 0.2), 0.0, 1.0);
    const auto stage = drumBussDriveStage (type, driveAmount);
    const auto stageAt = [type] (double d) { return drumBussDriveStage (type, d); };
    e[em::voice] = (float) stage.voice / (float) em::voices;
    e[em::autoGain] = 0.0f;
    e[(std::size_t) em::law] = 0.0f; // (rollup 0.1.28, 190fk x 190fj: round 190ek's rack was fitted on the Classic tape)
    e[em::drive] = linValue (stage.driveDb, 0.0, 36.0);
    e[em::output] = linValue (stage.outputDb, -18.0, 18.0);
    const auto trimDb = dbOfGain (manual (device, "InputTrim", 1.0));
    e[em::inputGain] = linValue (trimDb, -24.0, 24.0);
    const auto damping = std::clamp (manual (device, "DampingFrequency", 20000.0), 500.0, 20000.0);
    e[em::wideCuts] = 1.0f;
    e[em::highCutWide] = damping >= 19999.0 ? 1.0f : logValue (damping, 1000.0, 20000.0);
    e[em::mix] = 1.0f;

    // 2. Facet EQ "Colour": the device's own colour, there at every setting [MEASURED at all-zero settings: a "smile",
    // +5 dB around 150 Hz and 4 kHz, +1.85 dB between; FITTED as three bells and the output, rms 0.14 dB], Crunch's mid band
    // [MEASURED 0.5: +6.3 dB 300 Hz … 4 kHz] as two shelves under the output's lift, Boom's resonance as a bell and a
    // resonant high pass
    auto colour = makeEffectSlot (EffectKind::facetEq);
    auto& c = colour.params;
    facetBand (c, 0, facet::Shape::bell, drumbuss::lowBellHz, drumbuss::lowBellDb, drumbuss::lowBellQ);
    facetBand (c, 1, facet::Shape::bell, drumbuss::highBellHz, drumbuss::highBellDb, drumbuss::highBellQ);
    facetBand (c, 6, facet::Shape::bell, drumbuss::dipBellHz, drumbuss::dipBellDb, drumbuss::dipBellQ);
    facetBand (c, 7, type == 2 ? facet::Shape::lowShelf : facet::Shape::bell, drumbuss::typeEqHz[type], stage.eqDb, drumbuss::typeEqQ[type]);
    const auto crunch = std::clamp (manual (device, "CrunchAmount", 0.0), 0.0, 1.0);
    const auto crunchDb = drumBussCrunchDb (crunch);
    facetBand (c, 4, facet::Shape::lowShelf, drumbuss::crunchLowHz, -crunchDb, drumbuss::crunchLowQ);
    facetBand (c, 5, facet::Shape::highShelf, drumbuss::crunchHighHz, -crunchDb, drumbuss::crunchHighQ);
    const auto boomAmount = std::clamp (manual (device, "BoomAmount", 0.0), 0.0, 1.0);
    const auto boomHz = std::clamp (manual (device, "BoomFrequency", 50.0), 30.0, 90.0);
    const auto boomDecay = std::clamp (manual (device, "BoomDecay", 0.5), 0.0, 1.0);
    const auto boom = drumBussBoom (boomAmount, boomHz, boomDecay);
    facetBand (c, 2, facet::Shape::bell, boom.hz, boom.bellDb, boom.bellQ);
    facetBand (c, 3, facet::Shape::lowCut, boom.cutHz, 0.0, boom.cutQ);
    c[facet::outputParam] = (float) ((std::clamp (drumbuss::colourGainDb + crunchDb, -24.0, 24.0) + 24.0) / 48.0);

    // 3. Crest "Comp" (only when on): Live's fixed drum compressor [MEASURED on the staircase: about 4 : 1 above
    // −21 dBFS, +11 dB of make-up]
    const auto compOn = device.boolean ("EnableCompression/Manual", device.boolean ("EnableCompression", false));
    EffectSlot comp;
    if (compOn)
    {
        comp = makeEffectSlot (EffectKind::crestCompressor);
        auto& k = comp.params;
        k[cr::revision] = 0.0f; // round 190kw: this map was measured on the fitted laws (revision 0)
        k[cr::style] = cr::styleValue (cr::Style::clean);
        k[cr::voicing] = 0.0f;
        k[cr::threshold] = linValue (drumbuss::compThresholdDb, -60.0, 0.0);
        k[cr::ratio] = cr::ratioValue (drumbuss::compRatio);
        k[cr::knee] = linValue (drumbuss::compKneeDb, 0.0, 72.0);
        k[cr::range] = 1.0f;
        k[cr::attack] = cr::attackValue (drumbuss::compAttackMs);
        k[cr::release] = cr::releaseValue (drumbuss::compReleaseMs);
        k[cr::autoRelease] = 0.0f;
        k[cr::lookahead] = 0.0f;
        k[cr::maxLookahead] = 0.0f;
        k[cr::output] = linValue (drumbuss::compMakeupDb, -36.0, 36.0);
        k[cr::autoGain] = 0.0f;
        k[cr::mix] = 1.0f;
        k[cr::dryGain] = 0.0f;
    }

    // 4. Shell Channel "Shape": the transient shaper (−1 … +1: Amount = |t|, Invert below 0) and the output gain
    auto shell = makeEffectSlot (EffectKind::shellChannel);
    auto& s = shell.params;
    const auto transients = std::clamp (manual (device, "TransientShaping", 0.0), -1.0, 1.0);
    s[sh::tsOn] = std::abs (transients) > 1.0e-4 ? 1.0f : 0.0f;
    s[sh::tsAmount] = (float) std::abs (transients);
    s[sh::tsInvert] = transients < 0.0 ? 1.0f : 0.0f;
    s[sh::lfOn] = 0.0f;
    s[sh::hfOn] = 0.0f;
    s[sh::lmcOn] = 0.0f;
    const auto outDb = dbOfGain (manual (device, "OutputGain", 1.0));
    s[sh::output] = linValue (outDb, -20.0, 20.0);
    s[sh::outputMix] = 1.0f;

    // the rack: "Drum Buss" chain (Ember → Facet → Crest → Shell) and, when the device is not fully wet or a macro moves
    // Dry/Wet, a "Dry" chain beside it [MEASURED: out = 0.5 · input + 0.5 · wet at 50 %, the dry branch the raw input]
    out.slot = rack::makeRackSlot (RackDoc::Kind::audioEffect);
    auto& doc = out.slot.patcher;
    if (auto* r = rack::rackOf (doc); r != nullptr && ! r->chains.empty())
        r->chains.front().name = "Drum Buss";
    const auto add = [&doc] (EffectSlot&& fx, const char* label) {
        PatchNode node;
        node.effect = std::move (fx);
        node.label = label;
        return rack::addDevice (doc, 0, std::move (node));
    };
    const auto emberNode = add (std::move (ember), "Drive");
    const auto colourNode = add (std::move (colour), "Colour");
    const auto compNode = compOn ? add (std::move (comp), "Comp") : 0;
    const auto shellNode = add (std::move (shell), "Shape");
    if (emberNode < 0 || colourNode < 0 || compNode < 0 || shellNode < 0)
        return false;
    const auto dryWet = std::clamp (manual (device, "DryWet", 1.0), 0.0, 1.0);
    // (a macro on Dry/Wet: KeyMidi on channel 16 [DATA]; an envelope on it without a dry chain stays listed)
    const auto wetMoves = wholeOf (device.number ("DryWet/KeyMidi/Channel", -1)) == 16;
    int dry = -1;
    if (dryWet < 0.9999 || wetMoves)
    {
        dry = rack::addChain (doc, "Dry");
        if (auto* r = rack::rackOf (doc); r != nullptr && dry >= 0)
        {
            r->chains[0].volume = (float) dryWet;
            r->chains[(std::size_t) dry].volume = (float) (1.0 - dryWet);
        }
    }

    // the macros, named after Live's controls; each macro's 0 … 127 is its Live control's whole range (Live's
    // parameters reach them through `links`), mapped onto the LYNX controls between their values at the two ends
    auto* r = rack::rackOf (doc);
    if (r == nullptr)
        return false;
    const auto valueOf = [&doc] (int node, int param) { return doc.nodes[(std::size_t) node].effect.params[(std::size_t) param]; };
    struct Target
    {
        int node, param;
        float min, max;
    };
    const auto mapMacro = [&doc] (int macro, const char* name, std::initializer_list<Target> targets) {
        for (const auto& t : targets)
        {
            RackMapping m;
            m.node = t.node;
            m.param = t.param;
            m.min = t.min;
            m.max = t.max;
            rack::map (doc, macro, m);
        }
        rack::rackOf (doc)->macros[(std::size_t) macro].name = name;
    };
    // a mapping's line through the control's value now at the macro's place now (`t`), so the rack sounds as imported
    // (the patcher's macro wires drive the controls) and a macro move follows the measured law in a straight line: from
    // its value at Live's 0, or — when that line would leave 0 … 1 (the wires' range) — back from its value at Live's 1
    const auto line = [&valueOf] (int node, int param, float atZero, double t, float atOne) {
        const auto now = (double) valueOf (node, param);
        Target out { node, param, atZero, atOne };
        if (t < 0.01)
            return out;
        if (const auto top = atZero + (now - atZero) / t; top >= 0.0 && top <= 1.0)
            out.max = (float) top;
        else if (t < 0.99)
            out.min = (float) std::clamp (now - (atOne - now) * t / (1.0 - t), 0.0, 1.0);
        return out;
    };
    const auto lo = stageAt (0.0), hi = stageAt (1.0);
    const auto g0 = facet::gainValue (0.0);
    mapMacro (dbDrive, "Drive", { line (emberNode, em::drive, linValue (lo.driveDb, 0.0, 36.0), driveAmount, linValue (hi.driveDb, 0.0, 36.0)),
                                  line (emberNode, em::output, linValue (lo.outputDb, -18.0, 18.0), driveAmount, linValue (hi.outputDb, -18.0, 18.0)),
                                  line (colourNode, facet::param (7, 2), g0, driveAmount, facet::gainValue (hi.eqDb)) });
    const auto top = drumBussCrunchDb (1.0);
    const auto outZero = (float) ((drumbuss::colourGainDb + 24.0) / 48.0);
    mapMacro (dbCrunch, "Crunch", { line (colourNode, facet::param (4, 2), g0, crunch, facet::gainValue (-top)),
                                    line (colourNode, facet::param (5, 2), g0, crunch, facet::gainValue (-top)),
                                    line (colourNode, facet::outputParam, outZero, crunch, (float) ((std::clamp (drumbuss::colourGainDb + top, -24.0, 24.0) + 24.0) / 48.0)) });
    mapMacro (dbDamping, "Damping", { { emberNode, em::highCutWide, 0.0f, 1.0f } });
    mapMacro (dbTransients, "Transients", { { shellNode, sh::tsAmount, 0.0f, 1.0f } });
    const auto boomTop = drumBussBoom (1.0, boomHz, boomDecay);
    mapMacro (dbBoom, "Boom", { line (colourNode, facet::param (2, 2), g0, boomAmount, facet::gainValue (boomTop.bellDb)),
                                line (colourNode, facet::param (3, 1), facet::hzValue (10.0), boomAmount, facet::hzValue (boomTop.cutHz)) });
    mapMacro (dbBoomFreq, "Boom Freq", { line (colourNode, facet::param (2, 1), facet::hzValue (30.0), (boomHz - 30.0) / 60.0, facet::hzValue (90.0)) });
    mapMacro (dbTrim, "Trim", { { emberNode, em::inputGain, 0.0f, 1.0f } });
    mapMacro (dbOutput, "Output", { { shellNode, sh::output, 0.0f, 1.0f } });
    if (dry >= 0)
    {
        RackMapping wet, dryMap;
        wet.target = dryMap.target = RackMapping::Target::chainVolume;
        wet.chain = 0;
        dryMap.chain = dry;
        wet.min = dryMap.max = 0.0f;
        wet.max = dryMap.min = rack::volumeValue (1.0f);
        rack::map (doc, dbDryWet, wet);
        rack::map (doc, dbDryWet, dryMap);
        r = rack::rackOf (doc);
        r->macros[(std::size_t) dbDryWet].name = "Dry/Wet";
    }
    // each macro where Live's control is now (nothing moves)
    r = rack::rackOf (doc);
    const auto at = [&r] (int macro, double v) { r->macros[(std::size_t) macro].value = (float) (127.0 * std::clamp (v, 0.0, 1.0)); };
    at (dbDrive, driveAmount);
    at (dbCrunch, crunch);
    at (dbDamping, valueOf (emberNode, em::highCutWide));
    at (dbTransients, std::abs (transients));
    at (dbBoom, boomAmount);
    at (dbBoomFreq, (boomHz - 30.0) / 60.0);
    at (dbTrim, valueOf (emberNode, em::inputGain));
    at (dbOutput, valueOf (shellNode, sh::output));
    if (dry >= 0)
        at (dbDryWet, (double) rack::volumeValue ((float) dryWet) / rack::volumeValue (1.0f));
    r->shownMacros = dry >= 0 ? 10 : 8;
    r->name = "Drum Buss";
    rack::compile (doc);

    // Live's parameters → the macros (the macro's 0..1 is the Live control's range)
    out.links.push_back ({ "DriveAmount", dbDrive, [] (double v) { return unit (v); } });
    out.links.push_back ({ "CrunchAmount", dbCrunch, [] (double v) { return unit (v); } });
    out.links.push_back ({ "DampingFrequency", dbDamping, [] (double hz) { return hz >= 19999.0 ? 1.0f : logValue (hz, 1000.0, 20000.0); } });
    if (transients >= 0.0)
        out.links.push_back ({ "TransientShaping", dbTransients, [] (double t) { return unit (t); } }); // (the positive side: Invert stays off)
    out.links.push_back ({ "BoomAmount", dbBoom, [] (double v) { return unit (v); } });
    out.links.push_back ({ "BoomFrequency", dbBoomFreq, [] (double hz) { return unit ((hz - 30.0) / 60.0); } });
    out.links.push_back ({ "InputTrim", dbTrim, [] (double g) { return linValue (dbOfGain (g), -24.0, 24.0); } });
    out.links.push_back ({ "OutputGain", dbOutput, [] (double g) { return linValue (dbOfGain (g), -20.0, 20.0); } });
    if (dry >= 0)
        out.links.push_back ({ "DryWet", dbDryWet, [] (double x) {
                                   return (float) std::clamp ((double) rack::volumeValue ((float) std::clamp (x, 0.0, 1.0)) / rack::volumeValue (1.0f), 0.0, 1.0);
                               } });

    // the report: what is a fit, what has no counterpart (a dedicated drum-bus engine would carry these)
    static const char* const typeNames[3] { "Soft", "Medium", "Hard" };
    out.notes.approximated.push_back (std::string ("drive type ") + typeNames[type] + " as Ember's " + em::voiceName (stage.voice) + " voicing at the measured drive gain"
                                      + (type == 0 ? std::string() : std::string (" and the type's EQ (fitted at 100 %, in proportion below)")));
    if (type == 0 && driveAmount > 0.25)
        out.notes.approximated.push_back ("drive type Soft folds the loudest peaks over (a wave folder): the voicing clips them instead");
    out.notes.approximated.push_back ("the device's own colour (EQ and soft clipping at every setting) as Facet EQ bands and Ember's curve");
    if (s[sh::tsOn] > 0.5f)
        out.notes.approximated.push_back ("transients as Shell Channel's transient shaper (Live also lifts the tail)");
    if (boomAmount > 1.0e-4)
        out.notes.approximated.push_back ("Boom as a resonant bell and high pass (fitted at amount 0.5; no ringing tail of its own)");
    if (crunch > 1.0e-4)
        out.notes.approximated.push_back ("Crunch as its mid-band level (fitted; its distortion is not carried)");
    if (compOn)
        out.notes.approximated.push_back ("the compressor as Crest Compressor at about 4 : 1 (fitted)");
    if (dry >= 0)
        out.notes.approximated.push_back ("Dry/Wet as the rack's dry and wet chains");
    if (damping < 1000.0)
        out.notes.approximated.push_back (text ("damping %.0f Hz as 1 kHz (Ember's high cut: from 1 kHz)", damping));
    if (trimDb < -24.0)
        out.notes.approximated.push_back (text ("input trim %.1f dB (Ember's input: down to -24 dB)", trimDb));
    if (std::abs (outDb) > 20.0)
        out.notes.approximated.push_back (text ("output %.1f dB (Shell Channel's output: +/-20 dB)", outDb));
    if (transients < 0.0)
        out.notes.approximated.push_back ("negative transients: automation / macros of Transients are not carried");
    return true;
}

// Round 190fk (owner decision O20): Drum Buss onto LYNX's own drum-bus engine, Anvil Bus (core/AnvilBus.h), whose laws
// were fitted to the same renders of Live 12.4 (rounds 190ei / 190fk). Every control maps one to one; Live's parameters
// reach the engine's through `links`, so envelopes and rack macros on them are carried. The rack above stays for the
// A/B harness and its tests (Context::drumBussRack); projects that already hold the rack keep it as it is.
bool drumBussToEngine (const Element& device, Translated& out)
{
    namespace an = anvil;
    if (! has (device, "DriveAmount") || ! has (device, "TransientShaping") || ! has (device, "BoomAmount"))
        return false;
    out.slot = makeEffectSlot (EffectKind::anvilBus);
    auto& p = out.slot.params;
    const auto type = std::clamp (wholeOf (manual (device, "DriveType", 0)), 0, 2);
    p[an::drive] = unit (manual (device, "DriveAmount", 0.2));
    p[an::driveType] = an::typeValue ((an::Type) type);
    p[an::crunch] = unit (manual (device, "CrunchAmount", 0.0));
    const auto dampHz = std::clamp (manual (device, "DampingFrequency", 20000.0), 500.0, 20000.0);
    const auto dampOf = [] (double hz) { return hz >= 19999.0 ? 1.0f : an::dampValue (hz); };
    p[an::damp] = dampOf (dampHz);
    p[an::transients] = an::transientsValue (manual (device, "TransientShaping", 0.0));
    p[an::boom] = unit (manual (device, "BoomAmount", 0.0));
    p[an::boomFreq] = an::boomHzValue (manual (device, "BoomFrequency", 50.0));
    p[an::boomDecay] = unit (manual (device, "BoomDecay", 0.5));
    p[an::comp] = device.boolean ("EnableCompression/Manual", device.boolean ("EnableCompression", false)) ? 1.0f : 0.0f;
    const auto trimDb = dbOfGain (manual (device, "InputTrim", 1.0));
    const auto outDb = dbOfGain (manual (device, "OutputGain", 1.0));
    p[an::trim] = an::trimValue (trimDb);
    p[an::output] = an::outputValue (outDb);
    p[an::dryWet] = unit (manual (device, "DryWet", 1.0));
    p[an::revision] = 1.0f; // round 190y3: Medium's type EQ before the curve, as Live (live-rows §4)
    p[an::liveCeilingOn] = 1.0f; // round 190ym: Live's 0 dBFS output ceiling (190ei e1: no Drum Buss render peaks over 1.0)

    out.links.push_back ({ "DriveAmount", an::drive, [] (double v) { return unit (v); } });
    out.links.push_back ({ "DriveType", an::driveType, [] (double v) { return an::typeValue ((an::Type) std::clamp ((int) std::lround (v), 0, 2)); } });
    out.links.push_back ({ "CrunchAmount", an::crunch, [] (double v) { return unit (v); } });
    out.links.push_back ({ "DampingFrequency", an::damp, dampOf });
    out.links.push_back ({ "TransientShaping", an::transients, [] (double t) { return an::transientsValue (t); } });
    out.links.push_back ({ "BoomAmount", an::boom, [] (double v) { return unit (v); } });
    out.links.push_back ({ "BoomFrequency", an::boomFreq, [] (double hz) { return an::boomHzValue (hz); } });
    out.links.push_back ({ "BoomDecay", an::boomDecay, [] (double v) { return unit (v); } });
    out.links.push_back ({ "EnableCompression", an::comp, [] (double v) { return v >= 0.5 ? 1.0f : 0.0f; } });
    out.links.push_back ({ "InputTrim", an::trim, [] (double g) { return an::trimValue (dbOfGain (g)); } });
    out.links.push_back ({ "OutputGain", an::output, [] (double g) { return an::outputValue (dbOfGain (g)); } });
    out.links.push_back ({ "DryWet", an::dryWet, [] (double v) { return unit (v); } });

    // the report: what the engine holds as a fit rather than a measurement at that very setting
    // (round 190gx: the measured settings are Live's 190ei and 190gu renders)
    const auto drive = (double) p[an::drive];
    const auto measured = [] (double v, std::initializer_list<double> at) {
        return std::any_of (at.begin(), at.end(), [v] (double a) { return std::abs (v - a) < 1.0e-3; });
    };
    if (drive > 0.0 && ! measured (drive, { 0.25, 0.5, 1.0 }) && ! (type == 0 && measured (drive, { 0.75 })))
        out.notes.approximated.push_back ("drive between the measured amounts (0, 25, 50, 100 %; Soft also 75 %): curve and gain interpolated");
    if (drive > 0.0 && ! measured (drive, { 0.25, 0.5, 1.0 }))
        out.notes.approximated.push_back ("the drive type's EQ fitted at 25, 50 and 100 % and interpolated between");
    if (p[an::boom] > 0.0f && ! measured ((double) p[an::boom], { 0.25, 0.5, 1.0 }))
        out.notes.approximated.push_back ("Boom fitted at amounts 0.25, 0.5 and 1.0; amounts between interpolate its lift and resonance");
    if (p[an::crunch] > 0.0f)
        out.notes.approximated.push_back ("Crunch as its mid-band level (fitted at 0.25, 0.5 and 1.0; its grit is not carried)");
    if (outDb > 12.0)
        out.notes.approximated.push_back (text ("output %.1f dB (Anvil Bus: up to +12 dB)", outDb));
    if (device.boolean ("BoomAudition/Manual", false))
        out.notes.dropped.push_back ("Boom audition (the boom heard alone): Anvil Bus plays the whole device");
    return true;
}

// ================================================================================================ Auto Filter modulation

float peakAmountValue (double k) noexcept
{
    const auto raw = (k < 0.0 ? -1.0 : 1.0) * 256.0 * std::log (1.0 + std::min (std::abs (k), 2.0) / 0.4) / std::log (6.0);
    return unit ((raw / 256.0 + 1.0) * 0.5);
}

float peakLfoAmountValue (double k) noexcept
{
    const auto raw = (k < 0.0 ? -1.0 : 1.0) * 256.0 * std::log (1.0 + std::min (std::abs (k), 1.0) / 0.2) / std::log (6.0);
    return unit ((raw / 256.0 + 1.0) * 0.5);
}

float peakLfoSpeedValue (double beats) noexcept
{
    const auto raw = 65536.0 * std::log (std::max (beats, 3.0 / 96.0) / 0.128 + 1.0) / std::log (1001.0);
    return unit ((raw - 200.0) / 65336.0);
}

float peakDecayValue (double ms, double bpm) noexcept
{
    // per quarter note the peak falls by perBeat (1 = the whole range): 1 / (the release in quarter notes)
    const auto perBeat = 60000.0 / (std::max (ms, 0.1) * std::max (bpm, 1.0));
    const auto d = 128.0 * std::log (perBeat / 0.0192 + 1.0) / std::log (10001.0);
    return unit ((d - 5.0) / 123.0);
}

CutoffModulation cutoffModulation (double c0, double lfoDepth, double envDepth, bool turnOver, double envHeadroom, int points, double top) noexcept
{
    // the output o = E'·peak + L'·(w + 1)/2 (bases 0) and the cutoff = y0 + S·o: S = ±(2L + |E|) carries both at full
    // scale without clipping the output; a negative E (or `turnOver`, an LFO alone) turns the curve over, and the LFO
    // with it (half a cycle later)
    CutoffModulation m;
    const auto L = std::abs (lfoDepth), E = envDepth;
    const auto sign = E < 0.0 || (turnOver && std::abs (E) < 1.0e-12) ? -1.0 : 1.0;
    const auto span = std::max (2.0 * L + std::abs (E) * std::max (1.0, envHeadroom), 1.0e-6);
    const auto S = sign * span;
    m.invert = sign < 0.0;
    m.lfoAmount = peakLfoAmountValue (2.0 * L / span);
    m.peakAmount = peakAmountValue (std::abs (E) / span);
    const auto y0 = c0 - sign * L;
    const auto n = std::max (2, points);
    const auto highest = std::clamp (top, 0.0, 1.0);
    for (int i = 0; i < n; ++i)
        m.curve.push_back ((float) std::clamp (y0 + S * (double) i / (double) (n - 1), 0.0, highest));
    return m;
}

double autoFilter2SyncedBeats (int index) noexcept
{
    // the same 22 note values as the older device's BeatRate, in the other order: 8 bars at 0 … 1/64 at 21 [MEASURED
    // 190ei: index 9 = 1.5 beats = 3/8 (the older table's 12 = 21 − 9), its triplet / dotted 1.0 / 2.25 beats; BIN: the
    // engine holds the same 22 labels for both]
    return liveBeatRateBeats (21 - std::clamp (index, 0, 21));
}

double autoFilter2LfoBeats (int timeMode, double hz, double seconds, int syncedRate, double sixteenths, double bpm, bool* synced) noexcept
{
    // Lfo_TimeMode [MEASURED 190ei at 120 BPM: 0 Hz (1 Hz → 1.000 s), 1 time (0.8 s → 0.799 s), 2 synced (index 9 →
    // 0.750 s), 3 triplet (× 2/3: 0.500 s), 4 dotted (× 1.5: 1.126 s), 5 sixteenths (3 → 0.375 s)]
    const auto beatsPerSecond = std::max (bpm, 1.0) / 60.0;
    const auto mode = std::clamp (timeMode, 0, 5);
    if (synced != nullptr)
        *synced = mode >= 2;
    switch (mode)
    {
        case 1: return std::max (seconds, 0.001) * beatsPerSecond;
        case 2: return autoFilter2SyncedBeats (syncedRate);
        case 3: return autoFilter2SyncedBeats (syncedRate) * 2.0 / 3.0;
        case 4: return autoFilter2SyncedBeats (syncedRate) * 1.5;
        case 5: return std::max (sixteenths, 1.0) * 0.25;
        default: return beatsPerSecond / std::max (hz, 0.01);
    }
}

void autoFilterModulation (const Element& device, const Context& context, Translated& out)
{
    const auto newer = device.name() == "AutoFilter2";
    // the depths in the Filter's cutoff units (0..1 = 20 Hz … 20 kHz, log: one unit = log2 (1000) octaves)
    constexpr double octavesPerUnit = 9.965784284662087;
    // [MEASURED 190ei, the cutoff tracked as the resonant peak of the output] the older device: LFO Amount [DATA 0 … 30]
    // in semitones of its cutoff (12 → ±12.04, 30 → ±29.80); the envelope's ModHub [DATA −127 … 127] 0.94 semitone per
    // unit at a full-scale peak (Δ = 0.94 · ModHub · peak: 56.4 st per unit of sine peak at ±60, linear in the peak's
    // amplitude). The new one: Lfo_Amount [DATA 0 … 1] 94 semitones per 1.0 (0.5 → ±47 st) and Envelope_Amount [DATA
    // −1 … 1] 96 semitones per 1.0 at a full-scale peak (0.5 → 47.8 st per unit of peak, −0.5 the mirror)
    const auto lfoRaw = manual (device, newer ? "Lfo_Amount" : "LfoAmount", 0.0);
    const auto envRaw = manual (device, newer ? "Envelope_Amount" : "ModHub", 0.0);
    const auto lfoSemitones = newer ? std::clamp (lfoRaw, 0.0, 1.0) * af2LfoSemitonesPerUnit : lfoRaw;
    const auto envSemitones = newer ? std::clamp (envRaw, -1.0, 1.0) * af2EnvelopeSemitonesPerUnit : envRaw * legacyEnvelopeSemitonesPerUnit;
    const auto lfoDepth = lfoSemitones / 12.0 / octavesPerUnit;
    const auto envDepth = envSemitones / 12.0 / octavesPerUnit;
    const auto lfoOn = (newer || manualBool (device, "Lfo/IsOn", true)) && std::abs (lfoDepth) > 1.0e-5;
    const auto envOn = std::abs (envDepth) > 1.0e-5;
    if (! lfoOn && ! envOn)
        return;
    // the shape [MEASURED 190ei on the older device at 1 Hz: 0 sine (0 rising at song time 0), 1 square (+ first), 2
    // triangle (from the bottom), 3 saw up, 4 saw down, 5 and 6 random steps four per cycle; DATA new 0 … 7: ASSUMED the
    // same first six] → the controller's sine 0, triangle 1 (it starts at its top: half a cycle later), square 2, saw 3
    // (rising), random 4
    const auto type = wholeOf (manual (device, newer ? "Lfo_Waveform" : "Lfo/Type", 0));
    const auto random = type == 5 || (type == 6 && ! newer);
    // a falling saw alone (no envelope) is the rising one with the curve turned over
    const auto fallingSaw = lfoOn && ! envOn && type == 4;
    // (round 190zv-A) the follower's level passes 1 on loud input and Live's cutoff follows it to the range's ends: the curve
    // carries it up to 4 × (legacy) / 6 × (AutoFilter2), in 1025 points; the legacy device's cutoff stops at pitch 135
    const auto m = cutoffModulation (out.slot.params[1], lfoOn ? lfoDepth : 0.0, envOn ? envDepth : 0.0, fallingSaw, newer ? 6.0 : 4.0, 1025,
                                     newer ? 1.0 : (double) filterCutoffValue (hzOfLiveNote (135.0)));
    Translated::Modulator mod;
    mod.controller = makeEffectSlot (EffectKind::peakController);
    auto& p = mod.controller.params;
    p[0] = 0.0f;                                         // Base
    p[1] = envOn ? m.peakAmount : 0.5f;                  // Amount (0.5 = none)
    p[2] = 0.5f;                                         // Tension (linear)
    p[4] = 0.0f;                                         // LFO base
    p[5] = lfoOn ? m.lfoAmount : 0.5f;                   // LFO amount (0.5 = none)
    p[6] = 0.5f;                                         // LFO tension (linear)
    p[10] = 0.0f;                                        // Mute off: the audio passes
    p[11] = 0.0f;                                        // Ramp off
    // round 190zv-A: the controller plays Live's Auto Filter law (hidden; core/LiveAutoFilter.h, EffectSlot::engineRev 24 on):
    // the follower's attack / release as the device's own, the LFO on the legacy device's grid (its lead set by Hz or synced)
    const auto lfoSynced = newer || wholeOf (manual (device, "Lfo/RateType", 0)) == 1;
    p[liveaf::lawParam] = liveaf::lawValue (newer ? liveaf::autoFilter2 : lfoSynced ? liveaf::legacySynced : liveaf::legacyFree);
    mod.param = 1;
    mod.curve = m.curve;
    if (envOn)
    {
        // the follower's release → the peak's linear fall from full scale; its attack: the peak rises at once
        const auto release = newer ? manual (device, "Envelope_Release", 0.25) * 1000.0 : manual (device, "Release", 200.0); // [DATA s / ms]
        const auto attack = newer ? manual (device, "Envelope_Attack", 0.001) * 1000.0 : manual (device, "Attack", 6.0);
        p[3] = peakDecayValue (release, context.bpm);
        // (round 190zv-A) the law's follower [MEASURED: the legacy device's Attack / Release are its time constants;
        // AutoFilter2's measured at one setting, taken as proportional]
        p[liveaf::attackParam] = liveaf::secondsValue (attack / 1000.0 * (newer ? liveaf::af2AttackScale : 1.0));
        p[liveaf::releaseParam] = liveaf::secondsValue (release / 1000.0 * (newer ? liveaf::af2ReleaseScale : 1.0));
        // (round 190zv-A: the controller follows with Live's attack / release and smoother at revision 24 on)
        mod.notes.push_back (text ("envelope follower: amount %.2f as %.1f semitones per unit of its level (measured)", envRaw, envSemitones)
                             + text (", attack %.1f ms, release %.0f ms", attack, release));
        if (manualBool (device, "SideChain/OnOff", false))
        {
            const auto side = sideInputOf (device);
            mod.sideTrackId = side.trackId;
            mod.sideOther = side.trackId < 0;
        }
    }
    if (lfoOn)
    {
        // the rate: Hz or a time (fixed at the set's tempo) or a note value [DATA: older RateType 0 / 1, BeatRate 0 … 21]
        double beats = 1.0;
        bool synced = false;
        if (newer)
            beats = autoFilter2LfoBeats (wholeOf (manual (device, "Lfo_TimeMode", 0)), manual (device, "Lfo_Frequency", 1.0), manual (device, "Lfo_Time", 1.0),
                                         wholeOf (manual (device, "Lfo_SyncedRate", 9)), manual (device, "Lfo_Sixteenth", 4.0), context.bpm, &synced);
        else
        {
            synced = wholeOf (manual (device, "Lfo/RateType", 0)) == 1;
            beats = synced ? liveBeatRateBeats (wholeOf (manual (device, "Lfo/BeatRate", 4))) : context.bpm / 60.0 / std::max (manual (device, "Lfo/Frequency", 1.0), 0.01);
        }
        // random steps: four per cycle of the rate [MEASURED 190ei at 1 Hz: a new value every 0.25 s] = one per period
        // of the controller's random
        p[7] = peakLfoSpeedValue (random ? beats / 4.0 : beats);
        static constexpr int shapes[6] { 0, 2, 1, 3, 3, 4 };
        p[8] = (float) (random ? 4 : shapes[std::clamp (type, 0, 5)]) / 4.0f;
        // the phase offset (degrees), the triangle's half cycle and the half cycle a turned-over curve needs
        auto phase = manual (device, newer ? "Lfo_PhaseOffset" : "Lfo/Offset", 0.0) / 360.0;
        if (type == 2)
            phase += 0.5;
        if (m.invert && ! fallingSaw)
            phase += 0.5;
        p[9] = (float) (phase - std::floor (phase));
        mod.notes.push_back (text ("LFO: amount %.2f as %.1f semitones either side (measured)", lfoRaw, lfoSemitones));
        if (! synced)
            mod.notes.push_back (text ("LFO rate %.2f Hz held as a note length at the set's tempo", beats > 0.0 ? context.bpm / 60.0 / beats : 0.0));
        if (type == 4 && ! fallingSaw)
            mod.notes.push_back ("LFO falling saw as a rising one (the envelope follower shares the curve)");
        if (newer && type > 5)
            mod.notes.push_back ("LFO shape as a sine");
        if (std::abs (manual (device, newer ? "Lfo_Spin" : "Lfo/Spin", 0.0)) > 1.0e-4
            || (newer ? manual (device, "Lfo_Phase", 0.0) : manual (device, "Lfo/Phase", 0.0)) > 1.0e-3)
            mod.notes.push_back ("LFO stereo offset between left and right (one cutoff for both sides)");
    }
    mod.what = lfoOn && envOn ? "LFO and envelope follower" : (lfoOn ? "LFO" : "envelope follower");
    out.modulator = std::move (mod);
}

// ================================================================================================ Drift (Operator: core/AlsDevicesFm.cpp)

void setOscillatorPitch (SynthOscillator& osc, double semitones) noexcept
{
    const auto whole = std::round (semitones);
    auto st = wholeOf (whole);
    osc.detune = (float) std::clamp ((semitones - whole) * 100.0, -100.0, 100.0);
    osc.octave = std::clamp (st / 12, -3, 3); // (toward zero: ±11 semitones stay in the octave)
    osc.semitones = std::clamp (st - 12 * osc.octave, -11, 11);
}

namespace
{
// the synth's level and the channel volume for a linear gain (the channel's curve tops at 1 = 0 dB); above 1 (round
// 190y3) the channel's Levels adjustment multiplier carries the rest (up to its ×12)
void setLevel (ChannelDef& channel, double gain)
{
    const auto curve = [] (double g) { return g <= 0.0 ? 0.0f : (float) (std::log (10.0 * g + 1.0) / std::log (11.0)); };
    const auto g = std::max (0.0, gain);
    channel.volume = curve (std::min (g, 1.0));
    if (g > 1.0)
        channel.misc.levels.volume = std::min (2.0f, curve (g));
}

// round 190y3 (live-rows §10) [MEASURED: Live 190ei m1, osc tracks r00 / r01 / r04 (sine, triangle, saw at gain 1,
// Global_Volume 0.316) 5.39 dB above the synth; the noise tracks r20 / r22 (below the filter) 4.08 dB under it after that]
constexpr double driftLevelTrim = 1.8597;  // +5.39 dB
constexpr double driftNoiseTrim = 0.33613; // −9.47 dB (the synth's noise against Drift's, before the level trim)

// Round 190yg (A-LiveDrift): Drift's oscillator waves at Shape 0 as the synth's spectral table, harmonics 1 … 88 (amplitude
// in the table's units, a sine of peak 1 = π / 2, relative to type 0's first harmonic; phase in cycles of a sine)
// [MEASURED: Live 190ei m1 renders r00 … r06 at C3 (261.63 Hz), 1 s of the held note, harmonics below −66 dBc left out;
// oscillator 2's types are the same waves, r10 … r14]. Type 0 is no pure sine (H2 −27, H3 −21 dBc), type 1 no pure
// triangle (H3 −22 dBc), type 2 (shark tooth) = type 1 up to H6 with a slow 1 / n tail above it, type 3 (saturated) has
// H2 2.6 dB above H1, type 5 (pulse) is a 1 : 4 pulse (no H5, H10, H15). Saw (4) and rectangle (6) stay the synth's own
// waves (1 / n and odd 1 / n within 0.8 dB). Order: osc 1 types 0, 1, 2, 3, 5.
struct DriftWave
{
    float amplitude[88];
    float phase[88];
};
constexpr DriftWave driftWaves[5] {
// generated by round 190yg py/drift_tables.py from Live m1 renders (190ei), Shape 0, 88 harmonics
    { { 1.5708f, 0.0687817f, 0.138642f, 0.0346104f, 0.00107212f, 0.0035714f, 0.0f, 0.00759618f, 0.0087332f, 0.00335423f, 0.00133031f, 0.00249981f, 0.00218829f, 0.00225121f, 0.00138461f, 0.0f, 0.00186371f, 0.00147258f, 0.0f, 0.0f, 0.0f, 0.000937222f, 0.000970354f },
      { 0.0f, 0.238f, 0.9778f, 0.7171f, 0.4881f, 0.2066f, 0.0f, 0.1816f, 0.924f, 0.6744f, 0.9181f, 0.6517f, 0.3864f, 0.1384f, 0.8709f, 0.0f, 0.851f, 0.6061f, 0.0f, 0.0f, 0.0f, 0.06468f, 0.8151f } },
    { { 1.28533f, 0.0267022f, 0.0991772f, 0.0253195f, 0.021571f, 0.021207f, 0.00382228f, 0.0161991f, 0.0f, 0.0113181f, 0.0f, 0.0070685f, 0.00124652f, 0.00356631f, 0.00232031f, 0.00128678f, 0.00297926f, 0.0f, 0.00293375f, 0.0f, 0.0023043f, 0.0f, 0.00149308f, 0.0f, 0.00079881f, 0.000987824f, 0.0f, 0.00110206f, 0.0f, 0.00105331f, 0.0f, 0.000844553f },
      { 0.0f, 0.2383f, 0.4776f, 0.7174f, 0.959f, 0.2018f, 0.4491f, 0.685f, 0.0f, 0.1658f, 0.0f, 0.6505f, 0.8983f, 0.1357f, 0.3764f, 0.6138f, 0.8551f, 0.0f, 0.3414f, 0.0f, 0.8266f, 0.0f, 0.3031f, 0.0f, 0.7871f, 0.03259f, 0.0f, 0.5164f, 0.0f, 0.9914f, 0.0f, 0.4756f } },
    { { 1.28515f, 0.0264491f, 0.0975859f, 0.0243285f, 0.020359f, 0.0190836f, 0.012928f, 0.0134238f, 0.0152119f, 0.00898626f, 0.0135143f, 0.00633676f, 0.0096709f, 0.00594252f, 0.005896f, 0.00580575f, 0.00405997f, 0.00505439f, 0.00472579f, 0.00418448f, 0.00503499f, 0.00340457f, 0.00429704f, 0.00320523f, 0.00320263f, 0.00316032f, 0.00243772f, 0.0028432f, 0.00259837f, 0.00249815f, 0.00278659f, 0.00213769f, 0.00249405f, 0.00201444f, 0.00201288f, 0.00198672f, 0.0016163f, 0.00180885f, 0.00165776f, 0.00163196f, 0.00175354f, 0.00142545f, 0.0015982f, 0.00134909f, 0.00134872f, 0.00132769f, 0.00111032f, 0.00120968f, 0.00112175f, 0.00111739f, 0.00117247f, 0.000978131f, 0.0010689f, 0.000931132f, 0.000936677f, 0.000920075f, 0.000777979f, 0.000828927f, 0.000777135f, 0.000782711f, 0.000811149f, 0.000685227f, 0.000732307f, 0.000651307f, 0.000660076f, 0.000645281f },
      { 0.0f, 0.2039f, 0.4652f, 0.6496f, 0.8642f, 0.09269f, 0.141f, 0.52f, 0.5515f, 0.9217f, 0.999f, 0.2893f, 0.4387f, 0.6512f, 0.8452f, 0.04552f, 0.1829f, 0.4461f, 0.5415f, 0.8387f, 0.9564f, 0.2147f, 0.3754f, 0.5828f, 0.7754f, 0.9722f, 0.1333f, 0.3651f, 0.4897f, 0.7539f, 0.8915f, 0.1326f, 0.299f, 0.5017f, 0.6936f, 0.8895f, 0.05968f, 0.2778f, 0.4168f, 0.6628f, 0.8116f, 0.04252f, 0.2116f, 0.4102f, 0.6005f, 0.7953f, 0.9697f, 0.1802f, 0.326f, 0.5602f, 0.715f, 0.9383f, 0.1081f, 0.3027f, 0.4913f, 0.6838f, 0.8587f, 0.06259f, 0.2121f, 0.4379f, 0.5954f, 0.8105f, 0.978f, 0.1682f, 0.355f, 0.5447f } },
    { { 0.619398f, 0.835701f, 0.222595f, 0.000559486f, 0.0461515f, 0.07502f, 0.0252129f, 0.00768843f, 0.00903259f, 0.0214106f, 0.00515203f, 0.00730565f, 0.000951404f, 0.00766249f, 0.0f, 0.00639755f, 0.00154709f, 0.00266092f, 0.00161798f, 0.00531249f, 0.00214577f, 0.000704843f, 0.00191219f, 0.00422703f, 0.00200244f, 0.0f, 0.00166757f, 0.00318937f, 0.00155763f, 0.0f, 0.00124418f, 0.00227788f, 0.00102956f, 0.0f, 0.000783973f, 0.00153021f, 0.000551633f, 0.0f, 0.000376112f, 0.000945568f, 0.0f, 0.000489414f, 0.0f, 0.000529517f, 0.0f, 0.000609366f, 0.0f, 0.0f, 0.0f, 0.000641619f, 0.0f, 0.0f, 0.0f, 0.000602241f, 0.0f, 0.0f, 0.0f, 0.000507686f, 0.0f, 0.0f, 0.0f, 0.000385742f },
      { 0.0f, 0.7376f, 0.478f, 0.6549f, 0.9604f, 0.7014f, 0.4426f, 0.6827f, 0.9289f, 0.6679f, 0.4063f, 0.6519f, 0.9057f, 0.6355f, 0.0f, 0.6189f, 0.3556f, 0.6038f, 0.8447f, 0.5856f, 0.3253f, 0.5791f, 0.8072f, 0.5516f, 0.2937f, 0.0f, 0.7708f, 0.5161f, 0.2601f, 0.0f, 0.7348f, 0.4798f, 0.226f, 0.0f, 0.6971f, 0.4412f, 0.1896f, 0.0f, 0.6623f, 0.4008f, 0.0f, 0.3775f, 0.0f, 0.3592f, 0.0f, 0.3402f, 0.0f, 0.0f, 0.0f, 0.3012f, 0.0f, 0.0f, 0.0f, 0.2588f, 0.0f, 0.0f, 0.0f, 0.2102f, 0.0f, 0.0f, 0.0f, 0.1551f } },
    { { 1.07723f, 0.867401f, 0.576442f, 0.265611f, 0.00162392f, 0.178487f, 0.245463f, 0.213141f, 0.115585f, 0.00162219f, 0.0961633f, 0.140438f, 0.127991f, 0.0719755f, 0.0016115f, 0.0646491f, 0.0962483f, 0.0892934f, 0.0508492f, 0.00158442f, 0.0477171f, 0.0715404f, 0.066886f, 0.0382451f, 0.00153615f, 0.0370179f, 0.0556051f, 0.0521616f, 0.0298348f, 0.0014655f, 0.0295927f, 0.0444299f, 0.041729f, 0.0238328f, 0.00137781f, 0.0241267f, 0.036165f, 0.0339697f, 0.0193552f, 0.00128014f, 0.0199463f, 0.0298323f, 0.0280043f, 0.0159058f, 0.00118578f, 0.0166648f, 0.0248533f, 0.0233024f, 0.0131843f, 0.00109851f, 0.0140344f, 0.0208583f, 0.0195215f, 0.0109906f, 0.0010218f, 0.0118916f, 0.0176f, 0.0164279f, 0.00919819f, 0.000951489f, 0.0101153f, 0.0148998f, 0.0138664f, 0.00772008f, 0.000879505f, 0.00861954f, 0.0126403f, 0.0117291f, 0.00649989f, 0.000799299f, 0.00734706f, 0.0107415f, 0.00994204f, 0.00549369f, 0.000715394f, 0.00626513f, 0.00914589f, 0.00844145f, 0.00465392f, 0.000644744f, 0.00535271f, 0.00780061f, 0.00716336f, 0.00393122f, 0.000595998f, 0.00456188f, 0.00658897f, 0.00594745f },
      { 0.0f, 0.7371f, 0.4773f, 0.2179f, 0.456f, 0.2006f, 0.9416f, 0.6831f, 0.4243f, 0.6631f, 0.4074f, 0.1485f, 0.8901f, 0.6312f, 0.8711f, 0.6143f, 0.3555f, 0.09692f, 0.838f, 0.0804f, 0.821f, 0.562f, 0.3033f, 0.04412f, 0.2899f, 0.02705f, 0.7677f, 0.5087f, 0.2492f, 0.4984f, 0.232f, 0.9722f, 0.7128f, 0.4528f, 0.7049f, 0.4351f, 0.1748f, 0.9149f, 0.6542f, 0.9078f, 0.6359f, 0.3749f, 0.1143f, 0.8529f, 0.1063f, 0.8335f, 0.5717f, 0.3103f, 0.04798f, 0.2998f, 0.02686f, 0.7641f, 0.5017f, 0.2382f, 0.488f, 0.2149f, 0.9508f, 0.6871f, 0.4221f, 0.6706f, 0.3959f, 0.13f, 0.8644f, 0.5973f, 0.8455f, 0.5676f, 0.2991f, 0.03107f, 0.761f, 0.008725f, 0.7263f, 0.4544f, 0.1829f, 0.909f, 0.1534f, 0.8666f, 0.5901f, 0.3137f, 0.03449f, 0.27f, 0.9794f, 0.6958f, 0.4115f, 0.1234f, 0.3468f, 0.04453f, 0.7465f, 0.4433f } },
};
// osc 1 type → driftWaves row (−1: the synth's own wave); osc 2 types 0 … 4 = osc 1 types 0, 1, 3, 4, 6
constexpr int driftWaveRow1[7] { 0, 1, 2, 3, -1, 4, -1 };
constexpr int driftWaveRow2[5] { 0, 1, 3, -1, -1 };

} // namespace

bool driftToSynth (const Element& device, ChannelDef& channel, double bpm, Notes& notes)
{
    if (! has (device, "Oscillator1_Type") || ! has (device, "Filter_Frequency") || ! has (device, "Envelope1_Attack"))
        return false;
    channel.instrument = InstrumentKind::synth;
    auto& s = channel.synth;
    s = SynthSettings {};
    // oscillator 1 [DOC order: sine, triangle, shark tooth, saturated, saw, pulse, rectangle; DATA 0 … 6] and 2 [DOC:
    // sine, triangle, saturated, saw, rectangle; DATA 0 … 4] as the synth's nearest waves; octaves [DATA −2 … 3 / −3 … 2]
    // (round 190y3: shark tooth as the triangle [MEASURED 190ei: = type 1 up to H6; m1 r02 octave-band error 11.8 dB as the
    // saw, 2.4 as the triangle])
    static constexpr Waveform waves1[7] { Waveform::sine, Waveform::triangle, Waveform::triangle, Waveform::sine, Waveform::saw, Waveform::square, Waveform::square };
    static constexpr Waveform waves2[5] { Waveform::sine, Waveform::triangle, Waveform::sine, Waveform::saw, Waveform::square };
    const auto t1 = std::clamp (wholeOf (manual (device, "Oscillator1_Type", 0)), 0, 6);
    const auto t2 = std::clamp (wholeOf (manual (device, "Oscillator2_Type", 0)), 0, 4);
    const auto transpose = manual (device, "Global_Transpose", 0.0);
    s.osc[0].wave = waves1[t1];
    setOscillatorPitch (s.osc[0], 12.0 * manual (device, "Oscillator1_Transpose", 0.0) + transpose);
    s.osc[0].level = manualBool (device, "Mixer_OscillatorOn1", true) ? (float) std::clamp (manual (device, "Mixer_OscillatorGain1", 1.0), 0.0, 1.0) : 0.0f;
    s.osc[1].wave = waves2[t2];
    setOscillatorPitch (s.osc[1], 12.0 * manual (device, "Oscillator2_Transpose", 0.0) + manual (device, "Oscillator2_Detune", 0.0) + transpose);
    s.osc[1].level = manualBool (device, "Mixer_OscillatorOn2", true) ? (float) std::clamp (manual (device, "Mixer_OscillatorGain2", 1.0), 0.0, 1.0) : 0.0f;
    s.osc[2].wave = Waveform::noise;
    s.osc[2].level = manualBool (device, "Mixer_NoiseOn", true) ? (float) (driftNoiseTrim * std::clamp (manual (device, "Mixer_NoiseLevel", 0.0), 0.0, 1.0)) : 0.0f;
    // round 190yg: at Shape 0, Drift's own waves through the synth's spectral table (one table per channel: the louder
    // oscillator takes it, the other keeps the nearest wave)
    const auto shaped = std::abs (manual (device, "Oscillator1_Shape", 0.0)) > 1.0e-3;
    const int row1 = shaped ? -1 : driftWaveRow1[t1], row2 = driftWaveRow2[t2];
    int row = -1, onOsc = -1;
    if (row1 >= 0 && s.osc[0].level > 0.0f && (row2 < 0 || s.osc[1].level <= 0.0f || row2 == row1 || s.osc[0].level >= s.osc[1].level))
        row = row1, onOsc = 0;
    else if (row2 >= 0 && s.osc[1].level > 0.0f)
        row = row2, onOsc = 1;
    if (row >= 0)
    {
        for (int h = 0; h < 88; ++h)
            s.spectrum[(std::size_t) h] = driftWaves[row].amplitude[h], s.spectrumPhase[(std::size_t) h] = driftWaves[row].phase[h];
        s.osc[(std::size_t) onOsc].wave = Waveform::spectral;
        if (onOsc == 0 && row2 == row1 && s.osc[1].level > 0.0f)
            s.osc[1].wave = Waveform::spectral;
    }
    if ((t1 == 2 || t1 == 3 || t2 == 2) && (s.osc[0].wave != Waveform::spectral || (t2 == 2 && s.osc[1].level > 0.0f && s.osc[1].wave != Waveform::spectral)))
        notes.approximated.push_back ("shark tooth / saturated waves as the synth's triangle / sine");
    if (shaped)
        notes.dropped.push_back ("oscillator 1 shape");
    // the filter: low pass [DOC: type I 12 dB/oct, II 24 dB/oct ladder; DATA Filter_Type 0 … 1], key tracking, the high pass
    s.filterType = 0;
    s.ladder = wholeOf (manual (device, "Filter_Type", 0)) == 1;
    s.cutoff = (float) std::clamp (manual (device, "Filter_Frequency", 20000.0), 20.0, 20000.0);
    s.resonance = (float) std::clamp (manual (device, "Filter_Resonance", 0.0), 0.0, 1.0);
    s.keyTrack = (float) std::clamp (manual (device, "Filter_Tracking", 0.0), 0.0, 1.0);
    if (manual (device, "Filter_HiPassFrequency", 10.0) > 20.0)
        notes.dropped.push_back ("the high pass before the filter");
    // envelope 1 = the amp envelope [DOC] in seconds [DATA]
    s.attack = (float) manual (device, "Envelope1_Attack", 0.001);
    s.decay = (float) manual (device, "Envelope1_Decay", 0.6);
    s.sustain = (float) std::clamp (manual (device, "Envelope1_Sustain", 1.0), 0.0, 1.0);
    s.release = (float) manual (device, "Envelope1_Release", 0.6);
    // voice mode [MEASURED 190ei, the menu: 0 Poly, 1 Mono, 2 Stereo, 3 Unison] and glide (s) at the set's tempo
    const auto voiceMode = wholeOf (manual (device, "Global_VoiceMode", 0));
    s.mono = voiceMode == 1;
    if (voiceMode == 2)
        notes.dropped.push_back ("stereo voices");
    else if (voiceMode == 3)
        notes.dropped.push_back ("unison voices");
    const auto glide = manual (device, "Global_Glide", 0.0);
    s.porta = glide > 0.001;
    s.portaBeats = (float) (glide * bpm / 60.0);
    // (round 190y3) the ladder's feedback lowers its pass band by 1 + feedback (Instruments.cpp setLadder: feedback =
    // resonance · R(fc)); Drift's type II keeps it [MEASURED m1 r22 / r23: res 0.5 at 1 kHz 10.3 dB under res 0]
    auto passBand = 1.0;
    if (s.ladder && s.resonance > 0.0f)
    {
        const auto fc = std::clamp ((double) s.cutoff, 32.0, 16384.0), f = 2.0 * fc / 44100.0;
        const auto kk = 3.6 * f - 1.6 * f * f - 1.0, p = (kk + 1.0) / 2.0;
        const auto u = std::clamp ((std::log2 (fc) - 5.0) / 9.0, 0.0, 1.0);
        const auto r = 1.96 * std::pow (1.0 - u, 1.5) + 0.98 * (0.95 * std::exp ((1.0 - p) * 1.386249) + (u > 0.7 ? 8.0 / 9.0 * (u - 0.7) * (u - 0.7) : 0.0));
        passBand = 1.0 + (double) s.resonance * r;
    }
    setLevel (channel, driftLevelTrim * passBand * manual (device, "Global_Volume", 0.5));
    // what the built-in synth has no place for
    notes.dropped.push_back ("modulation (envelope 2, LFO, cycling envelope and the modulation matrix)");
    if (manual (device, "Global_DriftDepth", 0.0) > 1.0e-3)
        notes.dropped.push_back ("drift (the random detune of each voice)");
    notes.approximated.push_back ("oscillators, filter and amp envelope on the built-in synth");
    return true;
}
} // namespace lynx::alsdev
