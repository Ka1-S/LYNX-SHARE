#pragma once

// Round 190xf: headless live-session routes (the soak client, a raw peer, the live checks); see LiveSoak.cpp. Used by
// scripts/live-soak-gate.sh. Nothing runs unless one of their options is on the command line.

#include <juce_core/juce_core.h>

namespace lynx::livesoak
{
// -1 when none of --livesoak / --sessionraw / --live190xftest / --liveremotelat is on the command line, else the process exit code
int run (const juce::StringArray& args);
} // namespace lynx::livesoak
