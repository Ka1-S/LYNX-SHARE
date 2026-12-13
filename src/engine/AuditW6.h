#pragma once

// Round 190wy (audit 0.1.35 Wave 6: F recording / I collaboration / J lifecycle / L stability): the wave's headless
// measuring routes. Nothing here runs unless one of its options is on the command line. Each lane owns one file:
// AuditW6F.cpp (recording, MIDI in, Link), AuditW6I.cpp (session soak, session fuzz), AuditW6J.cpp (save faults,
// undo fuzz, relink, profiles), AuditW6L.cpp (stability helpers). A lane's function returns -1 when none of its options
// is on the command line, else the process exit code. Routes run on the message thread with no window and no message
// loop (like --livepeer), so a route pumps what it needs itself.

#include <juce_core/juce_core.h>

namespace lynx::auditw6
{
int dispatch (const juce::StringArray& args); // -1 = no W6 route on the command line
int runF (const juce::StringArray& args);
int runI (const juce::StringArray& args);
int runJ (const juce::StringArray& args);
int runL (const juce::StringArray& args);
} // namespace lynx::auditw6
