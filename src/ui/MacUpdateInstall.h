#pragma once

// Issue #441 (round 190xm): the macOS in-place update (core/MacUpdateSwap.h). Plain commands (hdiutil, ditto, codesign,
// xattr, /bin/sh), so it builds on every platform; only the macOS build calls it (ui/Updater.cpp).

#include <juce_core/juce_core.h>

#include <functional>

namespace lynx::macupdate
{
// The running app's bundle (…/LYNX.app), or {} when LYNX does not run from one
juce::File installedApp();
// Whether the app can be swapped in place: a bundle whose folder this user can write (else the dmg goes to Downloads)
bool canReplace (const juce::File& app);

struct Staged
{
    juce::File app;      // the new LYNX.app beside the installed one ("LYNX.app.update")
    juce::String error;  // empty when staged
};
// Blocking (a background thread): mounts `dmg`, copies its LYNX.app beside `installed`, checks the copy's signature,
// clears its quarantine flag, unmounts. `cancelled` is asked between the steps.
Staged stage (const juce::File& dmg, const juce::File& installed, const std::function<bool()>& cancelled);
// Writes the swap script next to the update log and starts it detached; LYNX then quits. False with `error`.
bool startSwap (const juce::File& staged, const juce::File& installed, const juce::File& project, const juce::File& logFile, juce::String& error);
// Where that script says what it could not do (core/MacUpdateSwap.h, SwapResult), beside `logFile` (round 193d)
juce::File swapResultFile (const juce::File& logFile);
// The other LYNX windows that run from `installed` (round 193d): "Restart now" swaps nothing under them. A name each: the project
// it was opened with, "" when it is not known
juce::StringArray otherWindows (const juce::File& installed);
// True for a staged app (what "Restart now" swaps in)
bool isStaged (const juce::File& f);
} // namespace lynx::macupdate
