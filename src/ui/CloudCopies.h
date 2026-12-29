#pragma once

// Cloud copies (round 197c; owner approval 12-28), the app side. Off by default.
//
// When it is on, every save of a .lynx project that worked is sent, a moment later and on a worker thread, as an
// encrypted copy to LYNX SHARE's server (api.lynx-share.com/v1/cloud, server/app/lynx_cloud.py): at most one upload per
// project every 5 minutes (a newer save replaces one still waiting), autosaves never. The server keeps the newest 10
// copies of a project for 14 days, 200 MB per user. The encryption (core/CloudCrypto.h) happens here with a key made from
// the user's recovery code, which never leaves this computer except in the user's own hands; without it no one can read
// the copies.
//
// Settings › General › [Backup] › "Cloud copies of projects" switches it; File › Versions... shows a line about it and
// opens the Cloud copies window (restore, delete). Offline mode, a --demo run and a test run without LYNX_CLOUD_ENDPOINT
// never connect. Kept in cloud-copies-secret.txt in the settings folder ("on=", "code="): left out of Settings › Export
// by its name (REVISIONS-0.1.36.md, "Settings-folder files").

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::cloud
{
bool enabled();         // the switch is on and a recovery code is kept
bool hasCode();
juce::String code();    // the kept recovery code, "" when none
// Off: no more uploads (copies already sent stay until they expire or are deleted). On needs a code.
void setEnabled (bool on);
// Keeps a new or typed recovery code (it must parse: core/CloudCrypto.h parseCode) and turns the switch on. False if not a code.
bool useCode (const juce::String& typed);
// Why nothing connects now, or "" (offline mode, --demo, a test run without an endpoint)
juce::String pausedReason();

// https://api.lynx-share.com/v1/cloud; a test run (LYNX_TEST_MODE=1) may name another one in LYNX_CLOUD_ENDPOINT
juce::String endpoint();

// MainComponent::finishSave: a project file was saved (not an autosave). Queues its upload when the switch is on.
void noteSaved (const juce::File& projectFile);
// The start, once the window is up: the copies a quit left unsent are queued again (about 30 s later)
void begin();
// The quit, in three steps (Main.cpp): beginShutdown() first (cuts every request at once, never waits);
// windowsGone() once the windows are off the screen (for the log line's timing); shutdown() late, after the hang watch has
// stopped: at most 50 ms for the cut requests to end. One still under way then is left behind (sent again at the next
// start); leftBehind() is true and the process must end through crashguard::exitNow, before static destructors run
void beginShutdown();
void windowsGone();
void shutdown();
bool leftBehind();

// File › Versions... status line for the project at `file` ("" when the switch is off and never was used)
juce::String statusLine (const juce::File& file);

struct Copy
{
    std::string project, copy;
    juce::int64 size = 0, created = 0, expires = 0; // sealed bytes; seconds since 1970 (the server's clock)
    bool readable = false;                           // its description opened with this code
    juce::String name, path, version;                // the project's name, its file's path when it was saved, LYNX version
    juce::int64 savedMs = 0, plainSize = 0;
    std::string digest;                              // BLAKE2b of the plain file
};
struct Listing
{
    juce::String error; // "" when the server answered
    juce::int64 used = 0, quota = 0;
    std::vector<Copy> copies; // newest first
};
// The account's copies (blocking: call it off the message thread)
Listing list();
// Fetches, opens and checks a copy, then writes the exact original bytes to `target` (blocking). "" or what went wrong.
juce::String restore (const Copy& copy, const juce::File& target);
juce::String remove (const Copy& copy);
juce::String removeAll();

// The window behind File › Versions › "Cloud copies..." and the Settings button. `openFile` opens a restored project.
void showWindow (std::function<void (const juce::File&)> openFile);
// The first switch-on: make a new recovery code or type one. `done (true)` once the switch is on.
void showSetup (std::function<void (bool)> done);
} // namespace lynx::cloud
