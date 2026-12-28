#pragma once

// Crash / freeze reports (round 159), the app side of core/CrashReport.h:
// - after LYNX closed unexpectedly, the next start asks once (Send / Show what will be sent / Don't send, "Always send
//   without asking", "Report on GitHub instead", "Open the folder with the report") — or sends unasked / never,
//   as Settings › General › "Crash reports" says (default: ask);
// - Help › "Report a problem…" sends a manual report (a description, an optional e-mail, the newest crash / freeze
//   files and this session's steps);
// - reports go by HTTPS POST (gzip JSON) to lynx-share.com/api/crash.php on a background thread; a report that could
//   not be sent (offline) is tried once more at the next start, then dropped. Sent ids are listed in
//   %APPDATA%\LYNX\crash-reports\sent.log (to ask for a report's deletion).

#include <functional>

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "core/CrashReport.h"

namespace lynx::crashreporter
{
crashreport::Consent consent();
void setConsent (crashreport::Consent);

// What an earlier session's breadcrumb file (sessions\session-<pid>.txt, round 111) holds.
struct Session
{
    juce::String version;
    juce::StringArray steps;   // "HH:MM:SS step", oldest first
    juce::StringArray plugins; // "name|vendor|format|version[|separate process]"
    juce::StringPairArray info; // info.<key> lines (audio)
    juce::File crashFile, hangFile;
    // the newest fault in a plugin's editor window that LYNX caught and went on (issue #32, round 174a)
    juce::String editorCrashPlugin;
    juce::File editorCrashFile;
    // "crash" (crash file, or a hang file sampled inside Windows' fatal-error report), "hang" (ended while frozen),
    // else "unclean"
    juce::String kind() const;
};
Session parseSession (const juce::String& sessionFileText);

// The report of `session` (`kind` "manual" for Help › Report a problem), with this computer's facts.
crashreport::ReportInput makeInput (const Session& session, const juce::String& kind, juce::AudioDeviceManager* devices);
crashreport::Anonymiser makeAnonymiser (bool keepFileNames);
juce::String buildJson (const crashreport::ReportInput& input, bool keepFileNames);
// The GitHub form prefilled from the same facts (anonymised, never file names)
juce::String githubUrl (const crashreport::ReportInput& input);

// Queues the JSON (gzip) and sends it on the background thread; `done` (message thread) gets the result.
void send (const juce::String& json, const juce::String& id, std::function<void (bool sent, const juce::String& message)> done = {});
// The reports an earlier run could not send: one more try each (start-up)
void retryPending();
// Shutdown: give an upload in flight a moment (3 s), then stop it; the upload thread ends by itself (issue #517, round
// 191m: it used to be killed at exit, which aborted LYNX), never block for long
void shutdown();
bool uploadThreadRunning(); // (after shutdown: false)
// --selftest "round191m" C (issue #517): an upload to a local endpoint that never answers, then shutdown(): "OK" when it
// returned in time, the thread ended and the report stayed for the next start (no try counted)
juce::String shutdownCheck191m();
// Synchronous upload, for `LYNX.exe --send-test-report` (returns "" on success, else the error)
juce::String sendNow (const juce::String& json);
juce::String endpoint(); // https://lynx-share.com/api/crash.php (LYNX_CRASH_ENDPOINT overrides, for tests)

// Keeps the session file's "info.audio" line up to date with the open audio device.
void watchAudioDevice (juce::AudioDeviceManager& devices);

// The start-up question after an unclean end. `notice` is the "closed unexpectedly" text (with what LYNX did about
// it); when `separatePlugin` is not empty the dialog also offers to run that plugin in its own process
// (`onSeparate` applies it).
void showStartupDialog (const Session& session, const juce::String& notice, const juce::String& separatePlugin,
                        std::function<void()> onSeparate, juce::AudioDeviceManager* devices);
// Round 190zb_b (audit H-sandbox fbd1aa, H-vst3 bd1ba2, H-vst2 750417; core/SandboxOffer.h): after a crash pinned on a
// plugin, the dialog offers to run that plugin in a separate process and, once per profile, every plugin.
struct SeparateOffer
{
    juce::String plugin;
    bool offerPlugin = false, offerEvery = false, vst2 = false, separateAnyway = false;
    bool ticked = true; // (round 192a: offerPlugin's tick when the dialog opens)
    bool any() const noexcept { return offerPlugin || offerEvery; } // (round 190zb: Main.cpp's box without the report question)
};
// What to offer for the newest unclean session (`editorPlugin` / `crashedPlugin`: what Main's uncleanCause found). When
// the result offers "every plugin", the offer counts as made (sandbox-offer.txt) and is not made again.
// `onlyOpen` (round 192a): nothing speaks against the editor's plugin but its open window; `openLastTime`: that for the second time
SeparateOffer separateOfferAfterCrash (const Session& session, const juce::String& editorPlugin, const juce::String& crashedPlugin,
                                       bool onlyOpen = false, bool openLastTime = false);
// The VST2 line of the notice ("" when the plugin is no VST2)
juce::String separateOfferNote (const SeparateOffer& offer);
// Applies the user's answer: the plugin on the "always separate" list, every plugin in a process of its own
// (Settings › General › Plugin processes: "One process per plugin (all its instances)")
void applySeparateOffer (const SeparateOffer& offer, bool plugin, bool every);
// The start-up dialog with the offer (the plugin's choice as offer.ticked says, "every plugin" not ticked)
void showStartupDialog (const Session& session, const juce::String& notice, const SeparateOffer& offer, juce::AudioDeviceManager* devices);
// Without the report question (Crash reports: always send / never): a box with the notice and the offer's buttons
void showSeparateOfferBox (const juce::String& notice, const SeparateOffer& offer);
// (tests, shots: the separate-process choices a dialog shows, "plugin", "every" or "plugin+every"; "" none)
juce::String separateChoicesOf (juce::Component& dialog);

// Help › Report a problem…
void showManualReport (juce::AudioDeviceManager* devices);
// For --snapshot: the two dialogs' contents. `updateOffer` (round 190xd, the start-up dialog only): 0 as the cached
// release list says, 1 "LYNX SHARE 0.1.35 is available", 2 "Fixed in LYNX SHARE 0.1.35"
std::unique_ptr<juce::Component> makeDialogForSnapshot (bool manual, int updateOffer = 0);
// Round 190zb_b (shots): the start-up dialog after a crash inside a VST2 plugin, with the one-time "every plugin" choice
std::unique_ptr<juce::Component> makeSeparateOfferDialogForSnapshot();
// (tests: the update line of a crash dialog's content, "" when none shows)
juce::String updateOfferTextOf (juce::Component& dialog);
} // namespace lynx::crashreporter
