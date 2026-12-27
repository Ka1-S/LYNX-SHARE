#pragma once

// In-app update check + Update button (round 166b), the app side of core/UpdateCheck.h:
// - a background check at start-up (Settings › General › "Check for updates automatically", on by default; never
//   blocks the start, short timeouts, silent when offline) and Help › "Check for updates..." (says when LYNX SHARE is
//   up to date). One version query to the GitHub API, nothing about the user (PRIVACY.md). The list is cached for a
//   few hours. The Microsoft Store build never checks (the Store updates it), and neither do LYNX_TEST_MODE runs,
//   unless LYNX_UPDATE_URL points them at a test fixture; command-line modes (--selftest, --scantest...) never start one;
// - a slim bar under the toolbar: "LYNX SHARE x.y.z is available · What's new · Skip this version · Update · ✕" (round
//   190xd: ✕ hides it until the next start; "Skip this version" keeps the automatic check quiet about that version);
// - Update, by build: the Windows installer build downloads the new setup.exe, checks it against the release's
//   SHA256SUMS.txt, asks to save the project (as on quit), closes, installs it silently over itself (a copy of
//   LYNX.exe runs `--apply-update` and waits for this process to end) and starts again; the portable zip and macOS
//   download the new zip / dmg to Downloads (checked) and show it; the AppImage is replaced by the new
//   one (made with appimageupdatetool, zsync, when it is installed, else downloaded) under the same path, and the old one
//   stays as "<file>.old" (core/AppImageSwap.h, issue #576); the tar.gz opens the release page.
//   Round 190zt (audit J-updater 7bb084 / I-updateCheck a271b0): before any of that, the release's SHA256SUMS.txt must
//   check out against SHA256SUMS.txt.minisig with LYNX SHARE's public key (core/UpdateCheck.h signedChecksumFor) and
//   name the release's tag; else nothing is downloaded, installed or offered and the bar says why. The AppImage updated
//   by appimageupdatetool must then have the signed SHA-256 (else it is deleted and the release's own AppImage is
//   downloaded and checked). Going back to a release without a signature is refused the same way.
// Test hooks: LYNX_UPDATE_URL (the release list; also enables the check under LYNX_TEST_MODE),
// LYNX_UPDATE_FLAVOUR (installer, portable, macos, appimage, tarball, store), LYNX_UPDATE_VERSION (the running version).

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/MacUpdateSwap.h" // (issue #441)
#include "core/UpdateCheck.h"
#include "ui/Notices.h" // (issue #441)

namespace lynx::updater
{
update::Flavour flavour();
bool offered(); // this build handles its own updates (false when Flatpak or the Store manages them)

bool automatic();
void setAutomatic (bool on);
// Round 190zb_b (audit I-updateCheck 5f5fb5): the update channel, Settings › General › Updates. Stable offers only
// releases GitHub does not mark as pre-releases; Beta offers every release (what LYNX SHARE did before). Never chosen:
// the build's own (a build with a release stage, "-beta", follows Beta; a final release follows Stable). Saved in
// updates.txt only when the user changes it.
update::Channel channel();
void setChannel (update::Channel chosen);
juce::String skippedVersion(); // the version the bar's "Skip this version" skipped ("" none); for crash reports
void setSkippedVersionForChecks (const juce::String& version); // (round 190xd's check puts the user's value back)

// Round 190xd (audit W6 J-updater): after a crash, the start-up dialog offers the update. From the cached release list
// (update-cache.json, no network): the release to offer, and whether it names this crash ("fixes-crash:" lines in its
// notes, core/UpdateCheck.h fixesCrash). `available` false: no newer release known (or the Store build).
struct CrashOffer
{
    bool available = false, named = false;
    juce::String version;
};
CrashOffer offerForCrash (const juce::String& crashText);
// The dialog's "Update now": installs the newest release as the bar's Update does (asks to save first), skipped or not.
void updateAfterCrash();
// A quiet check when the cached list is old (no-op offline, in test mode without a fixture, with automatic checks off);
// listeners hear when it is done.
void refreshReleaseList();
void addListener (juce::ChangeListener*);
void removeListener (juce::ChangeListener*);

// What the main window lends the updater: "save the project, then go on" (the quit prompt) and the project to reopen.
struct Host
{
    std::function<void (std::function<void()> then)> confirmDiscard;
    std::function<juce::File()> currentProject;
    std::function<bool()> busy; // recording or exporting: the restart waits (round 193d)
};
void setHost (Host host);

void startAutomaticCheck(); // start-up (normal UI runs only); in the Flatpak, starts the portal's update monitor once
                            // (never in --offline, LYNX_OFFLINE=1 or LYNX_TEST_MODE: no bus)
void checkNow();            // Help › Check for updates...

// Round 190gh (B2, complaint #2 "regressions after an update; users downgrade by hand"): going back to the version
// before. The updater records the version an update replaced (core/UpdateCheck.h Settings::previous);
// Help › "Go back to <version>..." and Settings › General › Updates install that release the way an update installs
// a new one (the same flavour's file from GitHub, checked against its SHA256SUMS.txt, the project saved and
// reopened), and skip the version left so the bar does not offer it again at once. The Store build never does.
// The version it would install as far as known without the network (the recorded one, else from the cached release
// list); empty when none is known yet.
juce::String previousVersion();
// Round 190xr: a sentence when the last automatic check failed ("The last automatic check failed on <date> (<why>).
// Check now tries again."), else empty. Cleared by the next good check.
juce::String lastAutomaticFailure();
// Asks first, then fetches the release list, downloads, checks and installs the older version. LYNX_UPDATE_URL /
// LYNX_UPDATE_VERSION / LYNX_UPDATE_FLAVOUR apply as for an update (test fixtures).
void goBack();
void shutdown();            // stops a check or download in flight, closes the Flatpak portal's monitor (app shutdown)

// After an update by the installer: the helper's result (a notice when it failed) and the temporary files go.
void afterStart();
// Issue #441 (round 193d): the card a start shows after a macOS update that went wrong (no detail: nothing to say)
ui::Notice macSwapNotice (const macupdate::SwapResult& result, const juce::File& logFile);

// `LYNX.exe --apply-update <setup.exe> <install folder> <pid> [project]` (Windows; a copy of LYNX.exe in the temp
// folder): waits for process <pid> to end, runs the installer silently into the folder, starts LYNX again. True when
// the arguments asked for it (the caller quits).
bool runApplyHelper (const juce::StringArray& args);

// Round 190nr: after an installer run into `folder`, removes the top-level entries that versions newer than the one
// installed added (core/UpdateCheck.h entriesNewerThan; the version from the update folder's installing.txt). The
// --apply-update helper calls it when the installer succeeded; returns the names removed.
juce::StringArray removeNewerLeftovers (const juce::File& folder, const juce::File& installingTxt);

// The bar under the toolbar. Hidden while there is nothing to say; `onVisibilityChanged` lets the window lay out.
// Inside the Flatpak it shows Flatpak's own notice instead (platform/FlatpakPortal.h): an update its portal reports,
// "Install update" (the only thing that installs, and LYNX SHARE keeps running), its progress, the restart the user
// makes when ready, or where to update by hand when the portal cannot; a portal that says nothing shows nothing.
class UpdateBar final : public juce::Component,
                        private juce::ChangeListener
{
public:
    UpdateBar();
    ~UpdateBar() override;
    std::function<void()> onVisibilityChanged;
    static constexpr int height = 30;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showForSnapshot (int state); // --snapshot: 0 available, 1 downloading, 2 failed, 3 ready, 4 going back, 5 went back, 6 AppImage updated (old copy), 7 the same under its old file name, 8 preparing, 9 saved because the program's folder is read-only, -1 nothing
    juce::Button& closeButtonForChecks() { return closeButton; } // (round 190xd: --selftest "stab190xd")
    juce::Button& otherButtonForChecks() { return otherButton; }
    juce::Button& updateButtonForChecks() { return updateButton; } // (round 193d)

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refresh();
    juce::Label message;
    juce::TextButton notesButton, updateButton, otherButton;
    juce::DrawableButton closeButton { "skip", juce::DrawableButton::ImageFitted };
    juce::String text;
    float progress = -1.0f;
};

// The release notes window (also for --snapshot).
void showReleaseNotes();
std::unique_ptr<juce::Component> makeReleaseNotesForSnapshot();
} // namespace lynx::updater
