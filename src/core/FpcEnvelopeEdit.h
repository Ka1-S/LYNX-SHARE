#pragma once

// Issue #472 (round 190xm): editing a pad's volume / pan envelope in FPC's editor as FL's envelope editor does it
// (FL's shared TMEnvEditor inside FPC_x64.dll; its form: EnvEnableBtn "Enable envelope", the wheels EnvAttWheel /
// EnvDecWheel / EnvRelWheel 0…256 (128 = ×1) and EnvSusWheel −128…128 (0), the PointMenu's Delete, Mode, ADSR section
// (Decay, Loop start, Sustain / loop end), Copy / Paste value; the stored layout: docs/analise/REA_rodada190z.md §2).
// The envelope keeps FL's record (fpc::Envelope): times in FPC's units (0.5 s) after the previous point, levels 0…1,
// tension −1…1, the point's curve mode in the type's low byte, the tail's enabled / decay / loop / sustain / knobs.
// Plain functions on the record, so the editor and the tests share them. Clean-room.

#include "core/Fpc.h"

namespace lynx::fpcenv
{
enum Knob { attack = 0, decay = 1, sustain = 2, release = 3 };
enum Marker { decayPoint = 0, loopStart = 1, sustainPoint = 2 };

constexpr int knobMin (Knob k) noexcept { return k == sustain ? -128 : 0; }
constexpr int knobMax (Knob k) noexcept { return k == sustain ? 128 : 256; }
constexpr int knobDefault (Knob k) noexcept { return k == sustain ? 0 : 128; }

// FL's new envelopes (Empty.fst): the volume one (4 points, decay 1, sustain 2, off) and the pan one (one point at the
// centre)
fpc::Envelope defaultEnvelope (int index);

// the pad's envelope `index` (0 volume, 1 pan); a pad without one gets FL's defaults first (both, in FL's order)
fpc::Envelope& envelopeOf (fpc::Pad& pad, int index);
const fpc::Envelope* findEnvelope (const fpc::Pad& pad, int index) noexcept;

// a record LYNX can edit (one it read in FL's layout)
bool editable (const fpc::Envelope& e) noexcept;

bool enabled (const fpc::Envelope& e) noexcept;
void setEnabled (fpc::Envelope& e, bool on) noexcept; // FL writes −1 for on

int knob (const fpc::Envelope& e, Knob k) noexcept;
void setKnob (fpc::Envelope& e, Knob k, int value) noexcept; // (clamped to the wheel's range)

int marker (const fpc::Envelope& e, Marker m) noexcept; // −1 = none
void toggleMarker (fpc::Envelope& e, Marker m, int point) noexcept; // the point becomes it, or stops being it

// the point's time from the start (in FPC's units)
double startOf (const fpc::Envelope& e, int point) noexcept;
double length (const fpc::Envelope& e) noexcept;

// Moves point `i` to time `t` from the start and level `level` (0…1). The first point stays at 0. Slide on (FL's default,
// "Slide succeeding points"): the later points keep their distances, so they move with it; off: the point stays between
// its neighbours and the next one keeps its time.
void movePoint (fpc::Envelope& e, int i, double t, double level, bool slide) noexcept;

// A point at time `t` (from the start), level `level`, with the shape of the segment it splits; returns its index. The
// decay / loop / sustain points after it keep pointing at the same points.
int addPoint (fpc::Envelope& e, double t, double level);

// Removes point `i` (never the first: "The first point of the envelope can't be removed."); the next point takes its
// time, so the later points stay where they were. A marker on it goes away; the later ones follow their points.
bool deletePoint (fpc::Envelope& e, int i);

void setTension (fpc::Envelope& e, int i, float tension) noexcept; // −1…1, on the segment that ends at point i
int mode (const fpc::Envelope& e, int i) noexcept;                  // the segment's curve mode (0…12)
void setMode (fpc::Envelope& e, int i, int mode) noexcept;          // (the type's other bytes kept)
} // namespace lynx::fpcenv
