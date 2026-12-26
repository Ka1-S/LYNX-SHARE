#pragma once

// "Align to a lead vocal..." (round 192f, issue #550; a LYNX extra: the audio clip menu, the Tools menu, the palette): lines
// up the selected audio clips with a lead vocal on another Playlist track. The logic is core/VocalAlign.h and
// core/DialogueAlign. The window picks the lead and aligns at once; a picture shows the lead and each layer, before or
// after; Tightness, the most a word may move and stretches that keep their own timing shape it; Listen plays the song with
// either version (without an undo step, taken back when the window closes); Apply writes warp markers in one undo step.

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class AudioEngine;
}

namespace lynx::ui::vocalaligndlg
{
juce::String title();
// Whether the window has anything to work on: an audio clip among `clips` (Playlist indices)
bool canUse (AudioEngine& engine, const std::vector<int>& clips);
// Opens it (modal) for these clips; `applied` after Apply
void open (AudioEngine& engine, std::vector<int> clips, std::function<void()> applied = {});

// ---- checks and shots ----
std::unique_ptr<juce::Component> makePanel (AudioEngine& engine, std::vector<int> clips);
bool waitForAnalysis (juce::Component& panel, int timeoutMs); // (the message loop is not needed)
// "tightness" (%), "most" (ms), "after" (0 / 1), "lead" (a Playlist track), "listen" (0 / 1)
bool setControl (juce::Component& panel, const juce::String& name, double value);
double controlValue (juce::Component& panel, const juce::String& name); // also "moves" (the first layer, ms), "kept" (marked parts), "cut" (rows lower than their text), "hintLines", "playhead" (song seconds); "follow": -1 not offered
int layerCount (juce::Component& panel);
juce::String statusOf (juce::Component& panel, int layer);
// Sync points: `layer` -1 is the lead's row; `seconds` as the picture shows them now. Dragging goes through the rows' mouse
// events ("lane0" ..., pictureX gives the place).
struct SyncPoint
{
    int id = 0;
    double lead = 0.0, take = 0.0, shown = 0.0, plays = 0.0; // song seconds; `plays`: what the aligned layer plays at `lead`
    bool set = false;
};
int addSyncPoint (juce::Component& panel, int layer, double seconds); // as the row's menu; 0: refused
std::vector<SyncPoint> syncPoints (juce::Component& panel, int layer);
double pictureX (juce::Component& panel, double seconds);
void keepRange (juce::Component& panel, int layer, double fromSeconds, double toSeconds); // song seconds, as a drag in the Before view
bool applyPanel (juce::Component& panel, int timeoutMs);
} // namespace lynx::ui::vocalaligndlg
