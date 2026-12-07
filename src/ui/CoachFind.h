#pragma once

// Round 190vg: the coach marks' shared parts, taken out of ui/FirstSongTour.cpp (round 190dv / 190fc) so the Tools guide's
// "Show me" (ui/ToolsGuide.cpp) finds controls and floats its ring and card exactly as the first-song tour does:
//  - a control is found on screen in the main window and in the panels that are native child windows of it (issue #116:
//    the Playlist, Channel rack, Piano roll and Mixer frames are then not its child components), never by position;
//  - its bounds in the main window's coordinates;
//  - the ring's layer and the card in front of the native panels as floaters (ui/NativeChild.h), or as plain children of
//    the window where there is no native main window (--snapshot routes, tests).

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::coach
{
using Match = std::function<bool (juce::Component&)>;

// The first visible component inside `root` that `match` takes and that has a size; `skip` (component IDs): the coach
// mark's own parts, never searched
juce::Component* findShowingIn (juce::Component& root, const Match& match, const juce::StringArray& skip);
// The same in the window and in the panels attached to it as native child windows
juce::Component* findShowing (juce::Component& window, const Match& match, const juce::StringArray& skip);
// `c`'s bounds in `window`'s coordinates, also for a component inside an attached native child window
juce::Rectangle<int> areaIn (juce::Component& window, juce::Component& c);
// Whether the coach mark goes in front of the panels as native floaters (docking on and a native main window)
bool asNativeWindows (const juce::Component& window);
// `c` as a floater of `window` at `bounds` (`passThrough`: every click goes through it); false when it could not be one
bool attachFloater (juce::Component& c, juce::Component& window, juce::Rectangle<int> bounds, bool passThrough);
// `c` back to a plain component (no floater, no parent), hidden
void removeFromWindow (juce::Component& c);
} // namespace lynx::coach
