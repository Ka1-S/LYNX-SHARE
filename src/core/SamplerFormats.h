#pragma once

// Round 190zb_c (audit G-samplerFormats:2.0:f75a1f): two more sampler instrument formats opened as DirectWave programs
// next to .dwp / .dwb / .gig / .nki / .sf2 (core/SamplerImport.h routes them; a double click or a drop makes a DirectWave
// channel, DirectWave's "Open program / bank..." takes them into the shown program, --samplerimport dumps them):
//
//   .dspreset  Decent Sampler presets: XML (<DecentSampler><groups><group><sample .../>), written from Decent Samples'
//              public format documentation. Read: each <sample>'s file (relative to the preset), key and velocity
//              range, root note, tuning (semitones), volume (dB or linear) and pan, sample start, loop points, the
//              amplitude envelope and trigger (release samples), with the <groups> → <group> → <sample> inheritance;
//              round robin (seqMode + seqPosition) as a DirectWave alternation group. Not carried over (listed in the
//              import report): effects, modulators, the UI, tags, sample ends, crossfades, disabled groups.
//              .dslibrary bundles (a zip of presets and samples) are not opened.
//   .exs       Logic's EXS24 / Sampler instruments (binary chunks): written from the public descriptions of the layout;
//              no code taken. Read: the zones (key and velocity range, root, coarse / fine tune, volume, pan, one-shot,
//              sample start, loop) and their sample files, found next to the instrument or below its folder (the stored
//              folder is the author's Mac path). Both byte orders. Not carried over: group and instrument parameters
//              (envelopes, filters, round robin), reversed zones.
// Both readers bound every read: a damaged or hostile file gives nullopt + report.error, never a crash. No JUCE.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/SamplerImport.h"

namespace lynx::msimport
{
namespace decent
{
// The program of a Decent Sampler preset (its text); `presetPath` places the relative sample paths
std::optional<Program> parse (const std::string& text, const std::string& presetPath, const Access& access, Report& report);
std::optional<Program> readPreset (const std::string& path, const Access& access, Report& report);
// "-3dB" → -3, "0.5" → -6.02 (linear), "" → 0
double volumeDb (const std::string& text);
} // namespace decent

namespace exs
{
// The file is an EXS instrument (its first chunk and signature)
bool isExs (const std::uint8_t* data, std::size_t size);
std::optional<Program> parse (const std::vector<std::uint8_t>& file, const std::string& path, const Access& access, Report& report);
std::optional<Program> readInstrument (const std::string& path, const Access& access, Report& report);
} // namespace exs
} // namespace lynx::msimport
