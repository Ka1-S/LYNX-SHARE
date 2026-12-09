#pragma once

// Round 190xa (0.1.35 "Get from a link", part C; the owner's 12-08 approval): the user's own downloader, the app side of
// core/Downloader.h. Compiled only where LYNX_DOWNLOADER is on (GitHub and site builds); the Microsoft Store package is
// built without this file and without every line that calls it.
//
// - Which downloader runs: the custom path (Settings › Downloader), else LYNX's own copy (the tools folder: Windows
//   %LOCALAPPDATA%\LYNX\tools, macOS ~/Library/Application Support/LYNX/tools, Linux ~/.local/share/LYNX/tools), else
//   one already installed (PATH and the usual install folders).
// - First use (a link the direct fetcher can't take): the consent window, "Install the downloader?" (Install / Open
//   official page / Cancel), or "Use the downloader?" when one was found. Install fetches the newest release file for
//   this computer from the official GitHub release, checks it against the release's SHA2-256SUMS, and keeps it in the
//   tools folder; progress and Cancel; a checksum that doesn't match keeps nothing.
// - Updates: at start, at most once a day, in the background, never while playing or recording (it waits), LYNX's own
//   copy is checked and replaced the same way. Never the user's own copy.
// - A download: the program with an argument list (never a shell), the link checked first (http / https only), its run
//   capped (30 minutes, its output kept to 64 KB, the file to 1 GB), Cancel ends only the process tree it started
//   (Windows: a job object; macOS / Linux: its own process group). Audio only, in a format LYNX opens; anything else is
//   converted with the user's ffmpeg when there is one.
//
// Network: github.com only, only after the user installed the downloader or chose Install (PRIVACY.md). Offline mode
// (LYNX_OFFLINE, --offline) stops all of it. Message thread unless noted.

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/Downloader.h"

namespace lynx
{
class AudioEngine;
}

namespace lynx::downloader
{
// The downloader's texts: tr() with its own tables (resources/i18n/downloader/<lang>.txt), so a build without the
// downloader carries none of its words (tests/tests.cpp checks both sets of tables)
juce::String trd (const char* englishUtf8);
juce::String trd (const char* englishUtf8, std::initializer_list<juce::String> args);

// --- where it is ------------------------------------------------------------------------------------------------------
enum class Source
{
    none,
    custom, // the path chosen in Settings › Downloader
    own,    // LYNX's copy in the tools folder
    found   // already installed (PATH, the usual folders)
};
struct Tool
{
    juce::File program;
    Source source = Source::none;
    bool ready() const { return source != Source::none && program.existsAsFile(); }
};
juce::File toolsFolder();
juce::File ownProgram();
// One already installed: PATH, then the usual folders (Homebrew, WinGet / Scoop / Chocolatey, ~/.local/bin, Snap)
juce::File findInstalled();
Tool currentTool();
Settings loadSettings();
void saveSettings (const Settings& s);

// --- first use, install, update, remove ----------------------------------------------------------------------------
// Ready to download: the consent (once) and, when no downloader is there, the install. `then(true)` on the message
// thread when it is ready; `then(false)` when the user cancelled or the install failed (its reason shown).
void ensureReady (std::function<void (bool ready)> then);
// Installs or updates LYNX's copy now with a progress window (Cancel). `done(ok)` afterwards.
void installWithProgress (std::function<void (bool ok)> done = {});
// Removes LYNX's copy (the tools folder's program). False when there was none or it could not be removed.
bool removeOwnCopy();
// At start (the main window, a few seconds in): the once-a-day update of LYNX's copy, in the background. `busy` says
// whether the song is playing or recording; the update waits for it to be false.
void startAutomaticUpdate (std::function<bool()> busy);
void stopAutomaticUpdate(); // (app shutdown)

// The downloader's version ("2026.12.06"), or "" (it doesn't start). Blocking (up to 60 s): a worker thread's call.
juce::String queryVersion (const juce::File& program);

// --- the JavaScript runtime (round 190xc; core/Downloader.h) ---------------------------------------------------------------
// LYNX's copy (the tools folder) first, else one found on the computer (PATH, ~/.deno/bin). Only LYNX's copy is handed to
// the downloader by path; one found in PATH the downloader finds itself.
struct JsRuntime
{
    juce::File program;
    Source source = Source::none; // own or found
    bool ready() const { return source != Source::none && program.existsAsFile(); }
};
juce::File ownJsRuntime();
JsRuntime currentJsRuntime();
// Installs or updates LYNX's copy from Deno's official GitHub release: the zip for this computer, checked against the
// release's "<zip>.sha256sum" and GitHub's own digest of it (both when there are both; one of them at least), the program
// taken out of it into the tools folder. Blocking. "" or the reason.
juce::String installJsRuntimeBlocking (const std::function<bool()>& cancelled = {}, const std::function<void (double)>& progress = {}, bool onlyIfNewer = false);
// The same with a progress window (Cancel)
void installJsRuntimeWithProgress (std::function<void (bool ok)> done = {});
bool removeOwnJsRuntime();
// "2.9.8", or "" (it doesn't start). Blocking (up to 60 s).
juce::String queryJsRuntimeVersion (const juce::File& program);
// The offer when the downloader said a site needs a JavaScript runtime: "Install a JavaScript runtime?" (Install / Open
// official page / Cancel); `then(true)` once it is installed
void offerJsRuntime (std::function<void (bool installed)> then);

// --- a download (blocking: a worker thread's job) -----------------------------------------------------------------------
struct Result
{
    juce::String error;              // "" = saved
    ErrorKind kind = ErrorKind::none;
    juce::File saved;
};
// Gets the audio of `url` with `tool` into `folder` (a private subfolder while it runs; the file then moves into `folder`).
// `cancelled` is asked every 50 ms; `progress(fraction, bytes)` (fraction < 0: unknown).
Result download (const Tool& tool, const juce::String& url, const juce::File& folder, const std::function<bool()>& cancelled,
                 const std::function<void (double, double)>& progress);
// The message for a result's error kind (translated), with the downloader's own line where it helps
juce::String messageFor (ErrorKind kind, const juce::String& line);

// --- Settings › Downloader ----------------------------------------------------------------------------------------------
std::unique_ptr<juce::Component> makeSettingsPage();

// --- tests / shots -----------------------------------------------------------------------------------------------------
// The release list's address (a local server in the check; "" = GitHub's)
void setReleaseUrlForCheck (const juce::String& url);
// The tools folder, downloader.txt and downloader.log inside `base` instead of the user's ("" = the user's)
void setFoldersForCheck (const juce::File& base);
// Sets (or with "" removes) an environment variable of this process (the check's LYNX_FAKE_DOWNLOADER, whose children inherit it)
void setEnvForCheck (const char* name, const juce::String& value);
// Installs or updates LYNX's copy without a window (blocking; the check, the automatic update). "" or the reason.
juce::String installBlocking (const std::function<bool()>& cancelled = {}, const std::function<void (double)>& progress = {}, bool onlyIfNewer = false);
// The consent window as it shows (`found`: one already installed), for the shots; `answer` answers ensureReady's next
// consent at once instead of showing it (1 Install / Use it, 2 Open official page, 0 Cancel); -1 = show it
std::unique_ptr<juce::Component> makeConsentForShot (bool found, const juce::String& foundPath = {});
std::unique_ptr<juce::Component> makeProgressForShot (double fraction);
void answerConsentForCheck (int answer);
// The JavaScript runtime's offer, answered at once the same way (1 Install, 2 Open official page, 0 Cancel; -1 = show it)
void answerJsConsentForCheck (int answer);
// Deno's release list's address (a local server in the check; "" = GitHub's)
void setJsReleaseUrlForCheck (const juce::String& url);
std::unique_ptr<juce::Component> makeJsConsentForShot();
// LYNX itself as a stand-in downloader (the check: no network, no third-party program): when LYNX_FAKE_DOWNLOADER is
// set ("ok", "extractor", "hang", "flood", "webm"; "jsruntime": needs --js-runtimes with a program
// that exists, else says a JavaScript runtime is missing; "oldjs": refuses --js-runtimes as an old downloader does; round
// 190xc), the process acts as the downloader would for the arguments above
// and returns true with the exit code. Called first thing at start.
bool runFakeIfAsked (const juce::String& commandLine, int& exitCode);
// The process runner's own count of started and still-running processes (the check: Cancel left none)
int runningProcessesForCheck();
} // namespace lynx::downloader
