#pragma once

// Round 197a (research row 15; LYNX's own, Linux only): the Plugin manager's "yabridge..." window. It shows `yabridgectl status`
// and the plug-ins of LYNX's list that yabridge made, and runs `yabridgectl sync` only after the user said OK to the exact
// command; then "Find new plugins" lists what the sync added. core/Yabridge.h has the rules.

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
// Linux: yabridgectl's path when it is installed (PATH, then ~/.local/share/yabridge), else empty. Elsewhere always empty.
juce::String findYabridgectl();

struct BridgedPlugin
{
    juce::String name, format, file;
};

// The window (one at a time). `findNew` starts the Plugin manager's "Find new plugins".
void showYabridgeWindow (const juce::String& yabridgectl, std::vector<BridgedPlugin> bridged, std::function<void()> findNew);
} // namespace lynx
