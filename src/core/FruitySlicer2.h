#pragma once

// Round 190zk-C (ledger A-FLFruitySlicer2:0.5:1142e0, D-slicing:3.0:558ffe): FL Studio 2025's Fruity Slicer 2 in an .flp.
// LYNX has no Slicer 2 engine; before this round a project using it played silence there. The import reads Slicer 2's
// saved state (FL's 0xD5 plugin data: the "slc1" block, REA /mnt/e/lynx-work/dsp035_190zk/c/rea/slicer2-spec.md, read in
// FL 2026's engine_x64.dll: writer FUN_1801505c0, reader FUN_180150340) and maps it onto LYNX's Fruity Slicer engine
// (core/FruitySlicer.h): the sample (from its path, or the audio the state embeds), the slices' starts, their keys
// (Slicer 2's law: a slice's own key, else the root note + its index; core/FruitySlicer plays explicit keys the same
// way), reversed slices, the global semitones / cents and the fade-out. What LYNX's Fruity Slicer has no place for is
// approximated and named in the import report (approximations()): per-slice gain, pan, transpose, detune, filter and
// envelope, one-shot slices, outputs, chromatic mode, the time mode, the track filter, monophonic, slice ends that are
// not the next slice's start. Clean-room: a layout described in our own words, no Image-Line code or data.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "core/FruitySlicer.h"

namespace lynx
{
struct ChannelDef;
}

namespace lynx::fslicer2
{
struct Slice
{
    int output = -1, key = -1;
    std::int32_t start = 0, end = 0; // frames; end exclusive
    float gain = 0.7694f, pan = 0.5f;
    int transpose = 0;
    float detune = 0.5f;
    std::uint8_t playMode = 0;       // bit 0 one-shot, bit 1 play past the end to the sample's edge, bit 2 reverse
    float fadeOutSeconds = 0.0f;
    int filterType = 0;
    float cutoff = 1.0f, resonance = 0.0f;
    float attack = 0.0f, hold = 0.0f, decay = 0.5f, sustain = 1.0f, release = 0.1f;
    std::string name;
};

struct State
{
    int version = 4;
    int trackCount = 1;
    int embedAudio = 0;
    int rootNote = 60;
    // the first track (FL keeps only the first)
    int output = 0;
    float volume = 0.7694f, pan = 0.5f;
    int semitones = 0;
    float cents = 0.5f;               // 0.5 = 0, ±100 cents
    int timeMode = 0;                 // 0 resample, 1 resample with the host's tempo, 2 stretch
    bool monophonic = false;
    int filterType = 0;
    float cutoff = 1.0f, resonance = 0.0f;
    std::string path;
    float sampleBpm = 120.0f;
    int chromaticSlice = -1;
    // embedded audio (audio flag 1): planar float channels
    int embeddedRate = 0;
    std::vector<std::vector<float>> embedded;
    std::vector<Slice> slices;
};

// The plugin's 0xD5 data (FL's wrapper header, the plugin's own header, then "slc1"). nullopt when it is not a Fruity
// Slicer 2 state LYNX can read (versions 1 to 4).
std::optional<State> parse (const std::vector<std::uint8_t>& bytes);

// The key that triggers slice i: its own key, else the root note + i
int sliceKey (const State& s, int index);

// The state as LYNX's Fruity Slicer plays it: the path given (the file found or the embedded audio saved), each slice at
// its start with its own key (so a root other than FL Fruity Slicer's 60 keeps its keys), reversed slices, pitch, fade
// out, the sample's tempo. `frames` / `sampleRate`: the sample's (0: unknown, the tempo then gives no length).
fslicer::State toFruitySlicer (const State& s, const std::string& path, std::int64_t frames, int sampleRate);

// What the mapping approximates or drops for this state, one short English phrase each (empty: nothing)
std::vector<std::string> approximations (const State& s);

// The embedded audio as a 32-bit float WAV file (empty when there is none)
std::vector<std::uint8_t> embeddedWav (const State& s);

// The import (FlpImport's one call): the channel becomes LYNX's Fruity Slicer playing the state's sample. `existing`
// finds an .flp's sample path on this computer ("" = not found); `saveEmbedded` keeps audio that only the project holds.
// False (the channel left as it was) when the state can't be read or there is no sample.
bool importChannel (ChannelDef& def, const std::vector<std::uint8_t>& bytes, const std::function<std::string (const std::string&)>& existing,
                    const std::function<std::string (const std::vector<std::uint8_t>&, const std::string&)>& saveEmbedded,
                    const std::function<std::int64_t (const std::string&)>& sampleFrames = {}, std::vector<std::string>* notes = nullptr);
} // namespace lynx::fslicer2
