#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;

// The Plugin manager (FL Studio's plugin manager, interpreted): every scanned VST3/CLAP plugin with its vendor,
// type, format, file and status, the plugins the scan couldn't load (retry or forget them), favourites (listed first
// in the plugin menus and the quick-add palette), a search, and scanning (new plugins / everything again).
// `onFolders` opens the folder settings (Settings › Files).
void showPluginManager (AudioEngine& engine, std::function<void()> onFolders);

// The content, for --snapshot mode (`persistent` false: sample plugins, nothing saved).
std::unique_ptr<juce::Component> makePluginManagerPanel (AudioEngine& engine, bool persistent, std::function<void()> onFolders = {});
// Round 190wx (--round190wxshot): the sample panel as the scan shows it while a plugin's licence window waits for the user
// (`file` non-empty), and the failed sample row's reason in its tooltip
// Round 190zc-W (C-pluginManager eef970), checks: the right-click menu of the first row that has (or has not) failed
// (`plugin`, round 192a: of the first such row with that name)
juce::String pluginManagerSeparateHintForShot (juce::Component& panel, const juce::String& plugin); // (round 192a)
juce::PopupMenu pluginManagerRowMenuForCheck (juce::Component& panel, bool failedRow, const juce::String& plugin = {});
std::unique_ptr<juce::Component> makePluginManagerPanelForShot (AudioEngine& engine, const juce::String& waitingFor, const juce::String& failedReason);
// Round 190zb_c (--formats190zbcshot): the sample panel with Verify plugins off and one row a fast scan found
std::unique_ptr<juce::Component> makePluginManagerPanelForFastScanShot (AudioEngine& engine);
// the Status tooltip of the panel's first failed row (for the shot's report)
juce::String pluginManagerFailedTooltip (juce::Component& panel);
} // namespace lynx
