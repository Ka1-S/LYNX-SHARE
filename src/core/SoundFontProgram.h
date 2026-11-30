#pragma once

// SoundFont 2 / 3 presets (.sf2 / .sf3) as LYNX DirectWave programs (round 190sx, issue #149).
//
// FL's DirectWave opens .sf2 files as programs (its disk menu's "Open program / bank...", DirectWave_x64.dll 0x180021d60;
// docs/analise/REA_rodada190sx.md §1): every chosen preset becomes a program, each instrument zone with a sample a
// zone. LYNX reads the file with its own SoundFont loader (core/SoundFont.h: the SoundFont 2.04 merge of preset and
// instrument generators, global zones included) and maps each merged region onto DirectWave's controls:
//   key / velocity range, root key (overriding root key or the sample's original pitch), coarse / fine tune (the
//   sample's pitch correction included), scale tuning → key tracking, attenuation (EMU's 0.4 factor, as LYNX's
//   SoundFont player) → gain, pan, exclusive class → exclusive group, loops (continuous → Forward, until release →
//   Sustained, none → Disabled), the volume envelope's attack / decay / sustain / release on DirectWave's laws, the
//   initial filter (a low-pass under 13 500 cents, its Q as resonance), the modulation envelope onto filter 1's cutoff
//   and the pitch, the vibrato LFO onto the pitch.
// Not carried over (listed in the import report): the envelopes' delay and hold, key-number-to-hold / decay, the
// modulation LFO, the reverb and chorus sends, custom modulators, 24-bit sample data (sm24: the 16-bit part is used).
// Each sample is written out as a 16-bit mono WAV (the stereo halves of a sample pair are two panned zones, as the
// file stores them).

#include <optional>
#include <string>
#include <vector>

#include "core/SamplerImport.h"

namespace lynx::msimport::sf2
{
// The presets as "bank:program name", in the file's order; empty = not a SoundFont
std::vector<std::string> presetNames (const std::string& path, const Access& access);
// Preset `index` (in presetNames' order) as a program, its samples stored through access.saveWav (nullopt + report.error)
std::optional<Program> readPreset (const std::string& path, const Access& access, int index, Report& report);

// The laws used (exposed for the tests)
double secondsOfTimecents (double timecents);
// SF2 cut-off (absolute cents, 8.176 Hz · 2^(c / 1200)) in Hz
double hertzOfCents (double cents);
// SF2 filter Q (centibels of resonance peak) → DirectWave's resonance value (its two cascaded biquads at
// Q = 0.7071 / (1.01 − v) peak about twice the dB of one)
double resonanceValue (double centibels);
} // namespace lynx::msimport::sf2
