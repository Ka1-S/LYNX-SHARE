#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioEngine.h"

namespace lynx
{
// Quick-add palette (docs/WORKFLOW_FL.md P2, B9; F8): every instrument (built-in and scanned plugins) on
// the left, every effect on the right, filtered as you type (the Browser's search syntax). Double-click
// or Enter adds the item: an instrument as a new channel, an effect into the selected mixer insert.
struct QuickAddTargets
{
    std::function<void (ChannelDef)> addInstrument;
    std::function<void (EffectSlot)> addEffect;
    bool effectsFirst = false; // opened from the Mixer: typing and Enter go to the effects list
    // issue #206 (round 190lw): opened by a double-click on an empty mixer insert slot — the effects alone, full width,
    // under `effectsTitle` (e.g. "Effects: into slot 3"); the search box has the keyboard focus as always
    bool effectsOnly = false;
    juce::String effectsTitle;
    bool replaces = false; // issue #572 (round 193b2): the pick takes the place of the effect `effectsTitle` names
};

std::unique_ptr<juce::Component> makeQuickAddPalette (AudioEngine& engine, QuickAddTargets targets);

namespace quickadd
{
// Issue #516 (round 190zn-B): the palette's row menu (right-click: Favorite, Hide from the plugin lists, Rename..., Original
// name, Show hidden plugins). The switch shows the hidden plugins dimmed, for this session (message thread).
bool& showHiddenPlugins() noexcept;

// (checks) the rows a palette shows for `search` (the search box is set to it), and a row's menu
struct RowForTests
{
    juce::String name, detail;
    std::string key;
    bool hidden = false, recent = false;
};
std::vector<RowForTests> rowsForTests (juce::Component& palette, bool effectsList, const juce::String& search);
juce::PopupMenu rowMenuForTests (juce::Component& palette, bool effectsList, int row);
} // namespace quickadd
} // namespace lynx
