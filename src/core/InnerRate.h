#pragma once

// Round 192f (discussion #577): effects that run at an inner rate when the project's is above 192 kHz.
//
// FL Studio ends at 192 kHz, and so do the programs some of LYNX's effects are modelled on: above it their delays came out
// shorter and their filters higher (Low Lifter, Transmitter, Transporter, the Spreaders), a line of a fixed length was too
// short (Fruity Chorus), or their filters had no values for the rate (LuxeVerb, Pitch Shifter). Such an effect works at half
// the rate instead, between two half-band filters: at 384 kHz it sounds as at 192. Up to and including 192 kHz nothing of
// this is made: make() returns the effect itself.
//
// Everything that reaches the effect comes through the same way: both side inputs, what it sends, the song position (earlier
// by the filter's delay), the tempo and blocks of any length. The slot's Mix is applied inside, where dry and wet are in line.
// What it costs: a delay of latencyOf() samples, reported to the latency compensation, and nothing above about 0.22 x the
// outer rate passes, the effect's own dry part included. A slot that is off is not run at all: the untouched signal.

#include <memory>

#include "core/Effects.h"

namespace lynx::innerrate
{
constexpr double limit = 192000.0;

// How often the rate is halved for this slot's effect (0 = it runs at `rate`)
int halvings (const EffectSlot& slot, double rate) noexcept;
// The effect of `slot` for `rate`, prepared: makeEffect (slot), above 192 kHz inside the converter when it needs one
std::shared_ptr<Effect> make (const EffectSlot& slot, double rate);
// Whether a running effect of this slot can stay at `rate` (its memory, and the converter it needs or has not)
bool fits (const EffectSlot& slot, const Effect& effect, double rate) noexcept;
// `effect` with `halvings` converters around it, not prepared (make()'s own step; the tests put their own effect in)
std::shared_ptr<Effect> around (std::shared_ptr<Effect> effect, int halvings);
// The converter's own delay in samples of `rate`, without the effect's
int latencyOf (int halvings) noexcept;
} // namespace lynx::innerrate
