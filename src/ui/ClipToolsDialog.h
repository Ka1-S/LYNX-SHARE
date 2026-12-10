#pragma once

// The audio clip menu's "Tame sibilance..." and "Level the clip..." (round 190xy, issue #367; the logic is
// core/ClipTools.h). A small dialog per tool: a line on what it does, a preview of the clip (its waveform as it is,
// faint, and as the tool leaves it, with the volume curve and the esses marked), three or four controls with a
// plain-language hint each, a summary line, Apply and Cancel. The analysis (filters over every sample) runs on a worker
// thread with a progress bar; Cancel stops it. The controls only re-plan from what was measured. Apply writes the
// clip's volume envelope (and, for a ride that boosts, the clip volume) in one undo step and shows the envelope.

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;
}

namespace lynx::ui::cliptoolsdlg
{
enum class Tool
{
    sibilance,
    level
};

// The Playlist clip `clipIndex` can take the tools: an audio clip whose sample is loaded and has frames, without warp
// markers (they bend its time: its frames are not a straight line over its ticks)
bool canUse (AudioEngine& engine, int clipIndex);

// Opens the tool's dialog for that clip (modal; `applied` after Apply)
void open (AudioEngine& engine, int clipIndex, Tool tool, std::function<void()> applied = {});

// ---- checks and shots ----
// The dialog's content without a window; `analyseNow` measures on this thread before it returns
std::unique_ptr<juce::Component> makePanel (AudioEngine& engine, int clipIndex, Tool tool, bool analyseNow);
// A control by name ("sensitivity", "depth", "attack", "release", "target", "range", "smoothing"), as a drag would set it
bool setControl (juce::Component& panel, const juce::String& name, double value);
double controlValue (juce::Component& panel, const juce::String& name);
juce::String summaryOf (juce::Component& panel);
// How many esses (sibilance) or ride steps over 0.5 dB (level) the plan has now
int planSize (juce::Component& panel);
// Apply, as the button does (false: nothing measured yet, or the clip is gone)
bool applyPanel (juce::Component& panel);
// Waits until the worker has measured (the message loop is not needed: the result is taken here); false on a timeout
bool waitForAnalysis (juce::Component& panel, int timeoutMs);
// Cancel while the worker measures, as the button does: the worker stops; true when it had not finished
bool cancelPanel (juce::Component& panel);
juce::String titleOf (Tool tool);
} // namespace lynx::ui::cliptoolsdlg
