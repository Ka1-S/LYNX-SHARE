#pragma once

// Opt-in anonymous session counter, the app side (round 190xv). What is sent and why: core/SessionCounter.h.
// Settings › General › Crash reports › "Count sessions" (off by default; saved as session-counter.txt).

#include <cstdint>

#include <juce_core/juce_core.h>

namespace lynx::sessioncounter
{
bool enabled();
// The Settings switch. Off deletes every marker at once (nothing is sent later about a session from before); on starts
// counting this session from now.
void setEnabled (bool on);

// https://api.lynx-share.com/v1/session; LYNX_SESSION_ENDPOINT overrides it (tests: a file:// URL makes the body be
// appended to that file instead of sent)
juce::String endpoint();

// Test mode, offline mode, --demo, CI (core/SessionCounter.h quietEnvironment)
bool quiet();

// Start-up (Main.cpp collectUncleanSessions): a session file of an earlier run that ended without closing. `kind` is
// crashreporter::Session::kind() ("crash" / "hang" / "unclean"), `lastWriteMs` the file's last write (ms since 1970).
void noteUncleanSession (std::uint32_t pid, const juce::String& kind, std::int64_t lastWriteMs);

// The normal start path, once the window is up: sends the counted earlier sessions that ended unclean (a background
// thread, never the message thread), then, when the switch is on, marks this session as counted.
void begin();

// A clean quit (Main.cpp shutdown): starts the "clean" send of this session on a worker at once...
void endStart();
// ...and gives it the rest of at most 2 s, later in the quit; never blocks for longer. `mostMs`: nor for longer than that from now
// (round 192a: LYNX closed beside a stuck export is gone within a second; what isn't sent by then is not sent)
void endFinish (int mostMs = 2000);

// The selftest's view: the body this session would send now, and whether it would be sent
juce::String bodyForTest (const juce::String& ended, double minutes);
// Sends `body` the way the counter does (blocking, the caller's thread); "" when sent, else why not
juce::String sendForTest (const juce::String& body);
// How long endFinish (mostMs) waits for a server that never answers, in ms (round 192a)
int endWaitForTest (int mostMs);
} // namespace lynx::sessioncounter
