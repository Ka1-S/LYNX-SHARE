#pragma once

// FL Keys without FL Studio (round 190sn, QUEUE-0.1.33 item 78 step 6): wavetables for three of the plugin's four, none
// of them from FL's files. A channel plays them when its path is LYNX's set (core/NativeData.h, "lynxdata:flkeys/<revision>"),
// by the wavetable name its state holds:
//   "Rhodes"      the mda ePiano's samples and keygroups by Paul Kellett, MIT licence (third_party/mda-epiano): the data FL's
//                 own "Rhodes" wavetable is made of, taken from the mda source release;
//   "Grand Piano" an upright piano: VCSL's "Upright Piano, Yamaha" (VSCO 2 CE's "Upright Nr1"), CC0 1.0
//                 (third_party/vcsl-upright), 13 notes in two velocity layers — not FL's grand, the docs say so;
//   "Roto Organ"  LYNX's own tonewheel organ: additive drawbar partials (16' … 1', the footage ratios), a key click, one
//                 exact loop per zone, 15 zones (the rotary effect is FL Keys' own Pan/Trem LFO).
// "mda Piano" has none.

#include <string>
#include <vector>

#include "core/FlKeys.h"

namespace lynx::nativekeys
{
constexpr int revision = 1;
bool hasOwn (const std::string& wavetable);
// the wavetable FL Keys builds (core/FlKeys.h buildWavetable); false for a name without a set here
bool build (const std::string& wavetable, flkeys::FlKeysTable& table, std::vector<flkeys::FileSamples>& files);
// the organ's and the piano's level (1 = the samples' own), placed so rendered audio is as loud as the plugin's (a phrase over
// the keyboard at three velocities and a chord, FL's wavetable vs this one on the same engine); FL Keys' voices start there
constexpr double organLevel = 1.121, pianoLevel = 2.30;
} // namespace lynx::nativekeys
