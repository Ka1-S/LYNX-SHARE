#pragma once

// Issue #385 (round 190ur): LYNX's helper processes stay out of macOS's Dock and App Switcher (core/HelperDock.h says
// which command lines are helpers and why). macOS only (platform/HelperDockMac.mm); nothing elsewhere.

#include <functional>
#include <juce_core/juce_core.h>

namespace lynx::platform
{
#if JUCE_MAC
// Called first in initialise(): a helper's command line sets NSApp's activation policy (accessory / prohibited) before any
// window or event loop, and once more from the event loop's first message (NSApplication's finishLaunching, run by the
// loop, could put the bundle's regular policy back). Returns the policy's name, or "regular" when nothing was changed.
const char* applyHelperDockPolicy (const juce::String& commandLine);

// The activation policy macOS has for process `pid` (NSRunningApplication): 0 regular (Dock + ⌘Tab), 1 accessory,
// 2 prohibited; -1 when it is no running application of LaunchServices (no Dock entry either).
int activationPolicyOf (int pid);

// Round 192a: LYNX has been closed and only its end still waits for something (an export that a plugin holds up): it leaves the Dock and
// the App Switcher (false), or is an open program there again (true). While it is out, macOS takes a click on its icon for this LYNX and
// starts no other: `openedAgain` hears of it (message thread).
void shownInDock (bool shown, std::function<void()> openedAgain = {});
#else
inline void shownInDock (bool, std::function<void()> = {}) {}
inline const char* applyHelperDockPolicy (const juce::String&) { return "regular"; }
inline int activationPolicyOf (int) { return -1; }
#endif
} // namespace lynx::platform
