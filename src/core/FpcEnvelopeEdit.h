#pragma once

// Issue #472 (round 190xm): editing a pad's volume / pan envelope in FPC's editor as FL's envelope editor does it
// (FL's shared TMEnvEditor inside FPC_x64.dll; its form: EnvEnableBtn "Enable envelope", the wheels EnvAttWheel /
// EnvDecWheel / EnvRelWheel 0…256 (128 = ×1) and EnvSusWheel −128…128 (0), the PointMenu's Delete, Mode, ADSR section
// (Decay, Loop start, Sustain / loop end), Copy / Paste value; the stored layout: docs/analise/REA_rodada190z.md §2).
// The envelope keeps FL's record (fpc::Envelope): times in FPC's units (0.5 s) after the previous point, levels 0…1,
// tension −1…1, the point's curve mode in the type's low byte, the tail's enabled / decay / loop / sustain / knobs.
// Plain functions on the record, so the editor and the tests share them. Clean-room.

#include "core/Fpc.h"

#include <cstdint>
#include <optional>
#include <vector>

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

// ---- round 191s (issue #472's rest): FPC's ▾ Options menu (the TMEnvEditor form's EnvOptionsMenu), several points at
// once and Type in value. A selection is a list of point indices (any order, repeats and out-of-range ones ignored).

// The selected points as a clip: the first copied at time 0, each later one after the previous copied one (FPC's units)
struct PointClip
{
    std::vector<fpc::EnvelopePoint> points;
    double length() const noexcept;
};
PointClip copyPoints (const fpc::Envelope& e, const std::vector<int>& selected);
// Points selection › Delete: the selected points go (never the first); the others keep their times. A marker on a
// removed point goes away, the others follow their points.
void deletePoints (fpc::Envelope& e, const std::vector<int>& selected);
// Cut: the selected points go and the later points close the gap (they move back by the time from the point
// before the first selected one to the point after the last)
void cutPoints (fpc::Envelope& e, const std::vector<int>& selected);
// Paste (insert): the clip goes after the last selected point (none selected: at time `at`) and every later point
// moves on by the clip's length. Returns the pasted points' indices (the new selection).
std::vector<int> pasteInsert (fpc::Envelope& e, const std::vector<int>& selected, const PointClip& clip, double at);
// Paste (replace): the selected points go, the clip starts where they started, the later points move by the
// difference of the lengths. Nothing selected: nothing changes.
std::vector<int> pasteReplace (fpc::Envelope& e, const std::vector<int>& selected, const PointClip& clip);
// Duplicate: an insert of the selection itself after it; the copy is the new selection
std::vector<int> duplicatePoints (fpc::Envelope& e, const std::vector<int>& selected);
// Several selected points dragged together from where they were (`original`): every one by `dt` in time and `dLevel` in
// level, the move held so that none passes a point that is not moved and every level stays in 0…1 (the shape kept).
// Slide on: the points after the last selected one move with them; off: they keep their times. The first point keeps
// time 0 (it moves in level only).
void moveGroup (fpc::Envelope& e, const fpc::Envelope& original, const std::vector<int>& selected, double dt, double dLevel, bool slide);
// Type in value / Paste value: these points' level (clamped to 0…1)
void setLevels (fpc::Envelope& e, const std::vector<int>& points, double level);

// State › Copy state / Paste state: the points and the ADSR markers (the switch and the wheels stay)
void pasteState (fpc::Envelope& e, const fpc::Envelope& copied);
// State › Presets / Open state file... / Save state file... (FL's "Envelope state file (*.fnv)"; FPC's presets are FL's
// Plugins\Fruity\Generators\FPC\Data\Envelopes\*.fnv). The file is the envelope's own stream as in FPC's state: kind 1,
// a version, the point count, the points (version 0-1: float time and level; 2-3: doubles; then the tension, and from
// version 1 the point's type), then the nine tail integers (switch, ADSR markers, wheels). FL 2026 saves version 3 and
// gives the points of a version-0 file its own types (0 for the first, 0x01000000 for the rest; capture 191s, FL's save
// after a preset). Read: nullopt when it is not such a stream; `into` keeps its index.
std::optional<fpc::Envelope> readStateFile (const std::uint8_t* data, std::size_t size, const fpc::Envelope& into);
std::vector<std::uint8_t> writeStateFile (const fpc::Envelope& e);
// Tools › Make all loop (capture 191s, FL's saved state after it): a point at the end (no time after the last one) back at
// the first point's level (mode 2), the loop from the first point to it (Loop start 0, Sustain / loop end the new point)
void makeAllLoop (fpc::Envelope& e);
// Tools › Flip vertically / Normalize levels / Turn all points smooth
void flipLevels (fpc::Envelope& e) noexcept;
void normalizeLevels (fpc::Envelope& e) noexcept;
void makePointsSmooth (fpc::Envelope& e) noexcept;
// The level the curve has at time t (the shapes the engine plays)
double levelAt (const fpc::Envelope& e, double t);
// Tools › Analyze audio file...: the file's peak levels (equal slices) over `span` units, loud = 1, as single-curve points
void fromLevels (fpc::Envelope& e, const std::vector<float>& peaks, double span);
} // namespace lynx::fpcenv
