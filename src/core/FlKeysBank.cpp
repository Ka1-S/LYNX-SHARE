// LYNX's own FL Keys bank (round 190sn). Designed for LYNX on the plugin's documented state (the wavetable's name and
// 15 knobs, REA_rodada69 §8.1); no FL preset was read for it. The wavetables are the ones of core/NativeKeys.h (the mda
// ePiano, VCSL's upright piano, LYNX's organ); a channel on a computer with FL keeps them (its path says LYNX's set).

#include <initializer_list>
#include <utility>

#include "core/FlKeys.h"
#include "core/LynxBanks.h"
#include "core/NativeData.h"

namespace lynx::banks
{
namespace
{
enum Knob
{
    decay, release, hardness, velHard, muffle, velMuffle, velSens, stereo, tune, detune, stretch, treble, panTrem, lfoRate, overdrive
};

Preset make (const char* name, const char* category, const char* wavetable, std::initializer_list<std::pair<Knob, int>> values,
             std::vector<std::string> tags = {})
{
    flkeys::State s;
    s.wavetable = wavetable;
    // the knobs' middle (a centred knob at 0), the muffle half open, the stereo spread at its middle, a slow LFO
    s.knobs = { 0, 0, 0, 0, 500, 1000, 0, 1000, 0, 0, 0, 0, 0, 20000, 0 };
    for (const auto& [k, v] : values)
        s.knobs[(std::size_t) k] = v;
    Preset out;
    out.name = name;
    out.category = category;
    out.tags = std::move (tags);
    out.apply = [state = flkeys::writeState (s)] (ChannelDef& c) {
        c.pluginState = state;
        c.zones.clear();
        c.modelParams.clear();
        c.samplePath = nativedata::ownPath (InstrumentKind::flkeys);
    };
    return out;
}
} // namespace

std::vector<Preset> flKeysBank()
{
    return {
        make ("Tine Piano", "Electric piano", "Rhodes", {}),
        make ("Soft Tines", "Electric piano", "Rhodes", { { hardness, -400 }, { muffle, 300 }, { treble, -300 } }, { "mellow" }),
        make ("Bark Piano", "Electric piano", "Rhodes", { { hardness, 500 }, { velHard, 400 }, { overdrive, 350 } }, { "driven" }),
        make ("Tremolo Keys", "Electric piano", "Rhodes", { { panTrem, -600 }, { lfoRate, 30000 } }, { "tremolo" }),
        make ("Auto-pan Keys", "Electric piano", "Rhodes", { { panTrem, 600 }, { lfoRate, 26000 }, { stereo, 1500 } }, { "pan" }),
        make ("Bright Ballad", "Electric piano", "Rhodes", { { muffle, 800 }, { treble, 300 }, { decay, 300 } }),
        make ("Upright", "Piano", "Grand Piano", {}),
        make ("Soft Upright", "Piano", "Grand Piano", { { hardness, -300 }, { muffle, 350 }, { treble, -250 } }, { "mellow" }),
        make ("Bright Upright", "Piano", "Grand Piano", { { muffle, 850 }, { treble, 350 }, { stereo, 1400 } }),
        make ("Full Organ", "Organ", "Roto Organ", {}),
        make ("Slow Rotor", "Organ", "Roto Organ", { { panTrem, 500 }, { lfoRate, 16000 } }, { "rotary" }),
        make ("Fast Rotor", "Organ", "Roto Organ", { { panTrem, 700 }, { lfoRate, 42000 } }, { "rotary" }),
        make ("Dark Organ", "Organ", "Roto Organ", { { muffle, 250 }, { treble, -500 } }),
        make ("Dirty Organ", "Organ", "Roto Organ", { { overdrive, 500 }, { panTrem, 500 }, { lfoRate, 36000 } }, { "driven" }),
    };
}
} // namespace lynx::banks
