#pragma once

// LYNX's built-in Kick, Snare, Clap and Hat (InstrumentKind kick / snare / clap / hat; core/Instruments.cpp's
// DrumInstrument, LYNX's first drums). Round 190sy (queue 0.1.33 item 2, Discord 10.net "Some things, some thoughts"):
// the engine's fixed numbers became parameters, so the four get an editor (the channel window's plugin page, laid out
// as FL's Fruit Kick window: core/PluginLayoutDrums.inc), automation and links on every knob, and a preset bank each.
//
// The parameters live in ChannelDef::modelParams, one index space for the four (an index means the same control on
// every drum, so a channel swapped between them keeps what it can). A missing value (a project from before this round:
// modelParams empty) is the kind's default, and the defaults are exactly the numbers the engine always had: an old
// project, a BandLab .blx drum track or a Kick added from the Browser sounds bit for bit as before. Units are chosen so
// that the defaults convert exactly (Hz, milliseconds, percent; e.g. 450 ms / 1000 is the same double as 0.45).
//
//   index  name          kick   snare  clap   hat    unit
//   0      Max freq      155    240    -      -      Hz: the pitch at the hit (the sweep's start)
//   1      Min freq      45     180    -      -      Hz: the pitch the sweep falls to
//   2      Pitch decay   80     30     -      -      ms to -60 dB of the sweep (the snare's body fades with it)
//   3      Amp decay     450    220    300    60     ms to -60 dB of the level
//   4      Level         100    100    100    100    % (0-200)
//   5      Body          -      50     -      -      %: the snare's tone
//   6      Snap          -      70     -      -      %: the snare's noise
//   7      Tone          -      15     15     15     %: the noise filter's brightness (high-pass coefficient (100 - t) / 100)
//   8      Snaps         -      -      3      -      the clap's hand claps before its tail (1-8)
//   9      Spread        -      -      10     -      ms between the clap's claps

#include <optional>
#include <string>
#include <vector>

#include "core/EngineParams.h"
#include "core/Song.h"

namespace lynx
{
namespace lynxdrums
{
namespace param
{
constexpr int maxFreq = 0, minFreq = 1, pitchDecay = 2, ampDecay = 3, level = 4, body = 5, snap = 6, tone = 7, snaps = 8, spread = 9;
} // namespace param
constexpr int paramCount = 10; // the size of the index space (modelParams' length once a value is set)

bool isDrum (InstrumentKind kind) noexcept;
// The parameters a drum has (sorted by index); empty for any other kind
const std::vector<EngineParam>& params (InstrumentKind kind);
// The kind's default of parameter `index` (the engine's old constant); NaN when the drum has no such parameter
float defaultValue (InstrumentKind kind, int index) noexcept;
// The value of parameter `index` in the channel (its default when not set, or out of range / not finite)
float value (const ChannelDef& channel, int index) noexcept;
// Sets a value (clamped to the parameter's range); fills the values before it with the defaults. False when the
// channel's drum has no such parameter.
bool setValue (ChannelDef& channel, int index, float raw);

// The engine's settings from the values (what DrumInstrument reads; doubles where the engine computes in double)
struct Settings
{
    double maxHz = 155.0, minHz = 45.0;
    double pitchDecayMs = 80.0, ampDecayMs = 450.0;
    float level = 1.0f;       // output gain
    float body = 0.5f, snap = 0.7f;
    float highPass = 0.85f;   // the noise filter's coefficient
    int snaps = 3;
    double spreadMs = 10.0;
};
Settings settingsOf (InstrumentKind kind, const std::vector<float>& modelParams) noexcept;
// One value's effect on the settings (the engine's automation path; `raw` already in the parameter's range)
void applyValue (InstrumentKind kind, Settings& settings, int index, float raw) noexcept;

// The engine's name as LYNX shows it ("Kick", "Snare", "Clap", "Hat")
const char* drumName (InstrumentKind kind) noexcept;
} // namespace lynxdrums

namespace modelparams
{
struct Table;
Table kickModelTable();
Table snareModelTable();
Table clapModelTable();
Table hatModelTable();
} // namespace modelparams
} // namespace lynx
