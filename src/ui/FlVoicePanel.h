#pragma once

// FL's "Envelope / instrument settings" page for a generator that runs Image-Line's plugin voice processor
// (core/FlVoiceSettings.h; rounds 190f / 190m, issue #129), laid out as FL's: the target tabs (Panning, Volume, Mod X,
// Mod Y, Pitch) over three boxes — Envelope (switch, graph, delay, attack, hold, decay, sustain, release, amount, the
// three tensions, Tempo), LFO (shape buttons, graph, delay, attack, amount, speed, Tempo, Global) and Filter (Mod X,
// Mod Y, type). It edits FL's own values, so what is set here is what FL reads from an exported project.

#include <functional>
#include <memory>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/FlVoiceSettings.h"

namespace lynx
{
class AudioEngine;

// `read`: the generator's voice settings (nullopt = no such channel any more); `write`: stores edited ones; samplerPage:
// the Sampler's page (FL's channel colours for the targets) instead of a plugin's "Plugin options" page
std::unique_ptr<juce::Component> makeFlVoicePanel (AudioEngine& engine, std::function<std::optional<flvoice::Settings>()> read,
                                                   std::function<void (const flvoice::Settings&)> write, bool samplerPage = false);
// Shows a target's tab (flvoice::Target) of the page inside `root`, if it holds one (for the --snapshot pictures)
void showFlVoiceTarget (juce::Component& root, int target);
// Round 191v: a vertical drag of `up` pixels over the shown target's envelope graph, on its stretch `segment` (0 delay,
// 1 attack, 2 hold, 3 decay, 4 release; `tension`: with the right button), or over its LFO graph (segment < 0), through
// the mouse's handlers; the hint the drag shows (nullopt: no page in `root`)
std::optional<juce::String> flVoiceDragGraph (juce::Component& root, int segment, bool tension, float up);
// Round 190df: FL's channel envelope presets of that page (ChanEnvPresetBtn): its menu (nullopt: no page in `root`),
// "Save as..." with a name (the shown target's record as <folder>/<name>.CHENV) and loading a file into the shown target
std::optional<juce::PopupMenu> flVoicePresetsMenu (juce::Component& root);
bool flVoiceSavePreset (juce::Component& root, const juce::String& name);
bool flVoiceLoadPreset (juce::Component& root, const juce::File& file);
juce::File flVoicePresetFolder();
} // namespace lynx
