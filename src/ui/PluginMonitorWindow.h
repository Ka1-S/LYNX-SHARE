#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;

// Plugin performance monitor (FL's, interpreted; REA_rodada84): how much processing time each instrument and effect
// slot takes, as a share of real time (now, average, peak), with a search, Freeze, Reset and "Reset on play". The
// rack measures only while the window is open.
void showPluginMonitor (AudioEngine& engine);

// The content for --snapshot mode, filled with sample measurements.
std::unique_ptr<juce::Component> makePluginMonitorPanel (AudioEngine& engine);
// Round 190yv (C-pluginMonitor d4d7bf), checks: the table as Ctrl+C copies it (tab-separated, header line first), and the
// selected row after `key` reached the table (an invalid KeyPress: only read it; -1 none, -2 not the monitor's panel)
juce::String pluginMonitorTextForCheck (juce::Component& panel);
int pluginMonitorKeyForCheck (juce::Component& panel, const juce::KeyPress& key);
// Round 190zc-W (C-pluginMonitor fb5edd / cbbc63): a row's Open / Bypass / Show in Mixer (its right-click menu; Open is
// also a double-click) reach the main window through these hooks; the empty table's text names its case.
struct PluginMonitorHooks
{
    static inline std::function<void (int channel)> openChannel;
    static inline std::function<void (int track, int slot)> openEffect;
    static inline std::function<void (int track)> showInMixer;
};
juce::String pluginMonitorEmptyTextForCheck (juce::Component& panel, const juce::String& find, bool pluginsOnly);
bool pluginMonitorRowCommandForCheck (juce::Component& panel, int row, int command); // 0 Open, 1 Bypass, 2 Show in Mixer, 3 Freeze
// round 190zp-c (C-pluginMonitor fb5edd): a row's menu as built (checks; nothing opens)
juce::PopupMenu pluginMonitorRowMenuForCheck (juce::Component& panel, int row);
int pluginMonitorSortForCheck (juce::Component& panel, int column); // (c01379: a header click; the sort it gives)
// Round 191d (NOTES-SWEEP C35): the line under the table naming the heaviest mixer tracks in all (empty: none yet)
juce::String pluginMonitorTracksTextForCheck (juce::Component& panel);

// Round 190gg (B5): the dropouts in a sentence or two, for the CPU meter's hint and this window (empty: none yet):
// how many since the start, when the last one was, and why (the processing, naming the slowest call of that block, or
// the driver / system while the load was low, with what to try).
juce::String describeDropouts (AudioEngine& engine);
} // namespace lynx
