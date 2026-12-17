#pragma once

// Event editor (round 83, FL's event editor): edits the current pattern's events of one target (channel volume,
// pan, a plugin or mixer parameter) as a bar graph. Tools: draw, line, select; on the selection (or the whole
// pattern): scale/offset, randomise, FL's LFO, clear. Each gesture is one undo step. While the pattern plays, its
// events drive the target (core/RackRenderer).

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "engine/AudioEngine.h"

namespace lynx
{
// Opens (or brings to front) the event editor of the current pattern, showing `target`.
// newWindow (round 190zp-c, FL's control menu "Edit events in new window", Param_EditNewMenu): another window, even when
// one for this control is open
void openEventEditor (AudioEngine& engine, const AutomationTarget& target, bool newWindow = false);
namespace EventEditorHooks
{
// File › Browse automations: opens the Browser at the automation scores (set by the main window)
extern std::function<void()> onBrowseAutomations;
// Round 190zc-W: the Edit menu's Relocate events / Auto smoothing changed (the main window saves ui-options.txt)
extern std::function<void()> onOptionsChanged;
}

// FL's events-to-automation tool ("Convert to automation"), also opened by the Playlist's lossy automation merge:
// `pointsFor` says how many points a sensitivity gives (0..1), `onAccept` runs on Accept; Cancel does nothing.
void openConvertToAutomationPanel (int events, double initialPercent, std::function<int (float)> pointsFor, std::function<void (float)> onAccept);

// Round 190zc-W (the check): the Edit menu of an editor made by makeEventEditor, running one of its items by index
// (0 Cut, 1 Copy, 2 Paste, 3 Delete, 4 Select all, 5 Insert space, 6 Delete space), its selection and its lane.
juce::PopupMenu eventEditorFileMenuForCheck (juce::Component& editor); // (round 190zc-W: its File menu)
juce::PopupMenu eventEditorEditMenuForCheck (juce::Component& editor);
bool eventEditorCommandForCheck (juce::Component& editor, int command);
void eventEditorSelectForCheck (juce::Component& editor, std::int64_t from, std::int64_t to);
std::vector<PatternEvent> eventEditorLaneForCheck (juce::Component& editor);

// Just the editor (for --snapshot mode).
std::unique_ptr<juce::Component> makeEventEditor (AudioEngine& engine, const AutomationTarget& target);
} // namespace lynx
