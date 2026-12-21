#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioEngine.h"

namespace lynx
{
// The plugin picker (REA round 151): FL Studio's "More plugins..." list and Plugin picker categories, in LYNX's
// look, for the scanned plugins (VST3 / VST / CLAP). Instruments and effects are two tabs; categories down the left
// (All, Favourites, the categories of core/PluginCatalog.h, then the vendors) with their counts; the list shows the
// favourite star (click it), name, vendor, format and category; typing filters (every word must match). Double-click
// or Enter adds the highlighted plugin; "Manage plugins..." opens the Plugin manager, "Scan" looks for new ones.
// One picker at a time (a tool window); `onChosen` runs once, then the picker closes.
// `onBuiltIn` (instruments only): LYNX's built-in note effects (FL's VFX, round 164b) are listed too, as "LYNX"
// entries; choosing one hands over a new channel of it.
void showPluginPicker (AudioEngine& engine, bool instruments, std::function<void (PluginRef)> onChosen,
                       std::function<void (ChannelDef)> onBuiltIn = nullptr);
// --pickertime (issue #209): the time each plugin list takes to open (first / second), report lines "name=ms"
juce::String pluginPickerTimings (AudioEngine& engine);
// Round 190zc-W (C-pluginPicker 899b2a), checks: the empty list's text after `query` was typed (empty: the list has rows)
juce::String pluginPickerEmptyTextForCheck (AudioEngine& engine, bool instruments, const juce::String& query);
// Round 191u (round 2, item b1), checks and shots: an instrument picker (with built-ins) on its "LYNX SHARE" group;
// `rows` gets the names it lists (empty: no such group). The picker is returned for a picture.
std::unique_ptr<juce::Component> pluginPickerOnLynxForCheck (AudioEngine& engine, juce::StringArray& rows);
} // namespace lynx
