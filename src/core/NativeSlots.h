#pragma once

// A new instance of the FL effects whose settings live in the plugin's own state, without FL (round 190rh): a state LYNX writes
// from the documented layout with neutral or plainly useful values. Nothing of FL's preset files is in it. With FL
// installed a new one still starts from FL's Default preset (core/NativeEngines.h).

#include <array>
#include <optional>

#include "core/Song.h"

namespace lynx::nativeslots
{
std::optional<EffectSlot> make (EffectKind kind); // nullopt: no state of its own here

// Round 190tn: LYNX's own Fruity Convolver rooms (its preset bank, core/EffectBanks190tnState.inc): a stereo impulse of
// decorrelated noise after a short gap, under an exponential decay that is faster for the highs (the diffuse-field
// model of the own start's room). The defaults are the own start's room (`make (EffectKind::convolver)`).
struct Room
{
    double seconds = 1.4;                  // impulse length
    int gap = 220;                         // samples at 44.1 kHz before the tail (the pre-delay of the room)
    double lowDecay = 1.3, highDecay = 0.6; // T60 in seconds of the low and the high part
    double lowSmoothing = 0.25;            // the one-pole that splits low from high (larger = brighter low part)
    double level = 0.16;
    bool steppedDecay = false;             // the decays as one factor per sample (the preset rooms; the own start: off)
};
std::optional<EffectSlot> convolverRoom (const Room& room);

// --- LYNX's own Maximus states (round 190sn), written from the documented layout: a new Maximus' start and the
// Maximus presets of LYNX's own (core/EffectBanks190sn.inc)
struct Law
{
    double thresholdDb = 0.0, ratio = 1.0, kneeDb = 6.0, gainDb = 0.0, ceilingDb = 9.5;
};
struct MaximusBand
{
    // the band's 13 parameters in Maximus' order (mode, pre gain, post gain, stereo separation, saturation threshold,
    // saturation ceiling, attack, release 2, attack curve, release, release curve, sustain, envelope mode): the reset values
    std::array<int, 13> p { 0, 1000, 1000, 0, 0, 1000, 1115, 0, 2, 5000, 3, 2882, 0 };
    std::optional<Law> law; // none = the identity (no compression)
};
struct MaximusDesign
{
    // low / high band frequency and slope, lookahead, band mix, low cut: the reset values
    std::array<int, 7> global { 19800, 1, 48065, 1, 1115, 1000, 32768 };
    std::array<MaximusBand, 4> band; // low, mid, high, master
};
std::vector<std::uint8_t> maximusState (const MaximusDesign& design);
MaximusDesign defaultMaximus();
} // namespace lynx::nativeslots
