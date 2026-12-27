#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::ui
{
// Round 192a: whether a left click ended on `button` since the last call, for a message thread that waits (a plugin that
// stands in line in its group's process) and must not dispatch anything: what a message would run is in the middle of an
// edit. Only the clicks are taken out of the window system's queue, all of them, wherever they went: one made on a window
// that did not react would otherwise do something the moment the wait ends. Nothing else is touched. Message thread.
bool takeClickOn (juce::Component& button);
// The same for Esc, typed in any of LYNX's windows. Other keys stay in the queue (macOS: a Cancel by Esc drops them).
bool takeEscape();
} // namespace lynx::ui
