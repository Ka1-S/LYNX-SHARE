#include "ui/Updater.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)
#include "engine/SafeText.h"
#include "ui/MacUpdateInstall.h" // (issue #441)
#include "ui/PortableUpdateInstall.h" // (issue #441, round 193d)
#include "engine/SafeWrite.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/AppImageSwap.h" // (issue #576)
#include "core/FlatpakPlugins.h"
#include "core/Offline.h"
// the portal is the app's alone: platform/FlatpakPortal.cpp is not in the plugins' runtime (cmake/LynxPlugins.cmake)
#if JUCE_LINUX && JUCE_STANDALONE_APPLICATION
 #include "platform/FlatpakPortal.h"
#endif
#include "platform/Package.h"
#include "platform/Paths.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/LynxWindows.h"
#include "ui/SetupWizard.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <tlhelp32.h>
#else
 #include <unistd.h>
#endif

namespace lynx::updater
{
namespace
{
// the failure text of a download stopped by Cancel (never shown)
const juce::String cancelledMarker ("\x01" "cancelled");

juce::String env (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}).trim(); }
juce::String fromUtf8 (const std::string& s) { return lynx::utf8text::toJuce (s); }
std::string utf8 (const juce::String& s) { return s.toStdString(); }

// --- where things go (a test profile keeps them all inside it) --------------------------------------------------
juce::File updateFolder()
{
    const auto profile = platform::profileOverride();
    const auto base = profile != juce::File() ? profile.getChildFile ("Temp") : juce::File::getSpecialLocation (juce::File::tempDirectory);
    return base.getChildFile ("LYNX-update");
}

// round 190nx: LYNX_OFFLINE=1 / --offline: no update check, download or going back (PRIVACY.md)
juce::String offlineText() { return tr ("LYNX SHARE is in offline mode (LYNX_OFFLINE or --offline), so it does not connect to the internet: no update check and no update download."); }

juce::File downloadsFolder()
{
    const auto profile = platform::profileOverride();
    if (profile != juce::File())
        return profile.getChildFile ("Downloads");
   #if JUCE_WINDOWS
    // the Downloads known folder (it can be moved to another drive)
    const auto known = juce::WindowsRegistry::getValue (
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\User Shell Folders\\{374DE290-123F-4565-9164-39C4925E467B}");
    if (known.isNotEmpty())
    {
        wchar_t expanded[MAX_PATH * 2] {};
        if (ExpandEnvironmentStringsW (known.toWideCharPointer(), expanded, (DWORD) std::size (expanded)) > 0)
            if (const juce::File f { juce::String (expanded) }; juce::File::isAbsolutePath (f.getFullPathName()) && f.isDirectory())
                return f;
    }
   #endif
    const auto xdg = env ("XDG_DOWNLOAD_DIR");
    if (juce::File::isAbsolutePath (xdg) && juce::File (xdg).isDirectory())
        return juce::File (xdg);
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
}

juce::File settingsPath() { return platform::settingsFile ("updates.txt"); }
juce::File cachePath() { return platform::settingsFile ("update-cache.json"); }
#ifndef LYNX_RELEASE_STAGE // (CMakeLists.txt and scripts/build-windows-zig.sh define it: "beta" since 0.1.34)
 #define LYNX_RELEASE_STAGE ""
#endif
// round 190zb_b: the release list of the channel in force (the update check and the crash dialog's offer)
std::vector<update::Release> onOwnChannel (std::vector<update::Release> releases, const update::Settings& settings)
{
    return update::releasesOnChannel (std::move (releases), update::effectiveChannel (settings, LYNX_RELEASE_STAGE));
}

update::Settings loadSettings() { return update::parseSettings (utf8 (safewrite::loadTextLatest (settingsPath()))); }
void saveSettings (const update::Settings& s) { safewrite::saveSetting (settingsPath(), fromUtf8 (update::formatSettings (s))); }

update::Version runningVersion()
{
    const auto forced = env ("LYNX_UPDATE_VERSION");
    return update::parseVersion (utf8 (forced.isNotEmpty() ? forced : juce::String (JUCE_APPLICATION_VERSION_STRING)));
}

juce::String overrideUrl() { return env ("LYNX_UPDATE_URL"); }

juce::String userAgent() { return "LYNX-SHARE/" + juce::String (JUCE_APPLICATION_VERSION_STRING) + " (update check)"; }

#if JUCE_LINUX || JUCE_BSD
juce::File findInPath (const juce::String& program)
{
    for (const auto& dir : juce::StringArray::fromTokens (env ("PATH"), ":", {}))
        if (const auto f = juce::File (dir).getChildFile (program); dir.isNotEmpty() && juce::File::isAbsolutePath (dir) && f.existsAsFile())
            return f;
    return {};
}
#endif

juce::File appImageFile()
{
    const auto path = env ("APPIMAGE");
    return juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile() ? juce::File (path) : juce::File();
}

// set when this start follows an update: no automatic check this session (the "updated" bar stays)
bool& justUpdatedFlag()
{
    static bool flag = false;
    return flag;
}

void log (const juce::String& line)
{
    updateFolder().createDirectory();
    updateFolder().getChildFile ("update.log").appendText (juce::Time::getCurrentTime().toISO8601 (true) + "  " + line + "\n");
}

// ================================================================================================================
// the controller: state, the worker thread, the network
// ================================================================================================================
enum class Phase
{
    idle,
    checking,
    available,   // the bar offers the update
    downloading, // (progress, Cancel)
    working,     // appimageupdatetool runs
    ready,       // downloaded and checked: "Install and restart" / "Restart now"
    saved,       // zip / dmg saved to Downloads
    failed,
    updated      // the first start after an update by the installer
};

class Controller final : public juce::ChangeBroadcaster,
                         private juce::Thread
{
public:
    Controller() : juce::Thread ("LYNX update check") {}
    ~Controller() override { stop(); }

    // --- state (message thread) ---
    Phase phase = Phase::idle;
    bool manual = false, hidden = false;
    update::Release release;
    juce::String error;
    std::atomic<float> progress { -1.0f };
    juce::File result;     // the downloaded file / the AppImage to start
    Host host;
    // round 190gh (B2): `release` is an older version being installed (Help › Go back to...), not an update
    bool rollingBack = false;
    // round 190sr (QUEUE 0.1.33 item 42): after an AppImage update, the old copy still on disk (the bar offers to delete it)
    juce::File oldCopy;
    // issue #576 (round 193b): the updated AppImage when its file name still carries another version (the bar says so)
    juce::File oldName;
    // issue #441 (round 193d): the portable build's folder while an update is prepared in it; and why a file was saved instead
    std::unique_ptr<portable::Lock> portableLock;
    bool folderReadOnly = false;

    void stop()
    {
        cancelled = true;
        {
            const std::lock_guard<std::mutex> lock (active);
            if (stream != nullptr)
                stream->cancel();
            if (process != nullptr)
                process->kill();
        }
        stopThread (4000);
    }

    bool busy() const { return isThreadRunning(); }

    void setPhase (Phase p)
    {
        // (round 193d: failed or cancelled: nothing of the portable update stays beside the program)
        if (portableLock != nullptr && p != Phase::downloading && p != Phase::working && p != Phase::ready)
        {
            portableLock.reset();
            portable::clear (portableupdate::pathOf (juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory()));
        }
        phase = p;
        hidden = false;
        sendChangeMessage();
    }

    // runs `job` on the worker thread; false when one is already running
    bool run (std::function<void()> job)
    {
        // (a job posts its result just before it ends: give it that moment)
        if (isThreadRunning() && ! waitForThreadToExit (2000))
            return false;
        cancelled = false;
        pending = std::move (job);
        startThread (juce::Thread::Priority::low);
        return true;
    }

    // `fn` on the message thread, unless the controller is gone by then
    void post (std::function<void()> fn)
    {
        juce::MessageManager::callAsync ([token = std::weak_ptr<int> (alive), fn = std::move (fn)] {
            if (! token.expired())
                fn();
        });
    }

    bool isCancelled() const { return cancelled.load() || threadShouldExit(); }

    // GET `url` into `dest`. `expected` (bytes, 0 = unknown) for the progress; `quick` = a short overall timeout (the
    // release list). False with `error` on failure or Cancel.
    bool download (const juce::String& url, const juce::File& dest, std::int64_t expected, bool quick, juce::String& failure)
    {
        if (offline::enabled())
        {
            failure = offlineText();
            return false;
        }
        dest.getParentDirectory().createDirectory();
        dest.deleteFile();
       #if JUCE_LINUX || JUCE_BSD
        // (LYNX is built without libcurl, JUCE_USE_CURL=0: the curl program fetches it, as the crash report upload)
        juce::StringArray args { "curl", "-sS", "-L", "--connect-timeout", "8", "-A", userAgent(), "-o", dest.getFullPathName(), "-w", "%{http_code}" };
        if (quick)
            args.addArray ({ "-m", "20", "-H", "Accept: application/vnd.github+json" });
        else
            args.addArray ({ "--speed-limit", "1", "--speed-time", "30" });
        args.add (url);
        auto child = std::make_unique<juce::ChildProcess>();
        if (! child->start (args, juce::ChildProcess::wantStdOut))
        {
            failure = tr ("the curl program is missing (install curl, then try again)");
            return false;
        }
        {
            const std::lock_guard<std::mutex> lock (active);
            process = child.get();
        }
        while (child->isRunning())
        {
            if (isCancelled())
                child->kill();
            if (expected > 0)
                setProgress ((float) juce::jlimit (0.0, 1.0, (double) dest.getSize() / (double) expected));
            juce::Thread::sleep (150);
        }
        const auto code = child->readAllProcessOutput().trim().getIntValue();
        {
            const std::lock_guard<std::mutex> lock (active);
            process = nullptr;
        }
        if (isCancelled())
        {
            dest.deleteFile();
            failure = cancelledMarker;
            return false;
        }
        if (code != 200)
        {
            dest.deleteFile();
            failure = code == 0 ? tr ("no connection") : "HTTP " + juce::String (code);
            return false;
        }
        return dest.existsAsFile();
       #else
        juce::WebInputStream web (juce::URL (url), false);
        web.withExtraHeaders ("User-Agent: " + userAgent() + "\r\nAccept: " + (quick ? "application/vnd.github+json" : "application/octet-stream"))
            .withConnectionTimeout (quick ? 10000 : 20000)
            .withNumRedirectsToFollow (5);
        {
            const std::lock_guard<std::mutex> lock (active);
            stream = &web;
        }
        struct Clear
        {
            Controller& c;
            ~Clear()
            {
                const std::lock_guard<std::mutex> lock (c.active);
                c.stream = nullptr;
            }
        } clear { *this };
        if (isCancelled() || ! web.connect (nullptr))
        {
            failure = isCancelled() ? cancelledMarker : tr ("no connection");
            return false;
        }
        const auto status = web.getStatusCode();
        if (status != 200)
        {
            failure = "HTTP " + juce::String (status);
            return false;
        }
        const auto total = web.getTotalLength() > 0 ? web.getTotalLength() : expected;
        bool ok = true;
        {
            juce::FileOutputStream out (dest);
            if (! out.openedOk())
            {
                failure = tr ("can't write {0}", { dest.getFullPathName() });
                return false;
            }
            juce::HeapBlock<char> buffer (65536);
            std::int64_t got = 0;
            const auto started = juce::Time::getMillisecondCounter();
            while (! web.isExhausted())
            {
                if (isCancelled())
                {
                    failure = cancelledMarker;
                    ok = false;
                    break;
                }
                const auto n = web.read (buffer, 65536);
                if (n < 0 || (n == 0 && ! web.isExhausted() && web.isError()))
                {
                    failure = tr ("the connection was lost");
                    ok = false;
                    break;
                }
                if (n == 0)
                {
                    if (web.isExhausted())
                        break;
                    if (quick && juce::Time::getMillisecondCounter() - started > 20000)
                    {
                        failure = tr ("no connection");
                        ok = false;
                        break;
                    }
                    juce::Thread::sleep (20);
                    continue;
                }
                if (! out.write (buffer, (size_t) n))
                {
                    failure = tr ("can't write {0}", { dest.getFullPathName() });
                    ok = false;
                    break;
                }
                got += n;
                if (total > 0)
                    setProgress ((float) juce::jlimit (0.0, 1.0, (double) got / (double) total));
                if (quick && juce::Time::getMillisecondCounter() - started > 20000)
                {
                    failure = tr ("no connection");
                    ok = false;
                    break;
                }
            }
            out.flush();
            ok = ok && ! out.getStatus().failed();
        }
        if (! ok)
            dest.deleteFile();
        return ok;
       #endif
    }

    bool fetchText (const juce::String& url, juce::String& text, juce::String& failure)
    {
        const auto file = updateFolder().getChildFile ("fetch-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()) + ".tmp");
        const bool ok = download (url, file, 0, true, failure);
        if (ok)
            text = file.loadFileAsString();
        file.deleteFile();
        return ok;
    }

    // sends a change message at most ~8 times a second while downloading
    void setProgress (float p)
    {
        progress = p;
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastProgressPost < 120)
            return;
        lastProgressPost = now;
        post ([this] { sendChangeMessage(); });
    }

    juce::ChildProcess* process = nullptr;
    std::mutex active;

private:
    void run() override
    {
        if (pending)
            pending();
        pending = nullptr;
    }

    std::function<void()> pending;
    std::atomic<bool> cancelled { false };
    juce::WebInputStream* stream = nullptr;
    juce::uint32 lastProgressPost = 0;
    std::shared_ptr<int> alive = std::make_shared<int> (0);
};

std::unique_ptr<Controller>& instancePtr()
{
    static std::unique_ptr<Controller> p;
    return p;
}

Controller& controller()
{
    auto& p = instancePtr();
    if (p == nullptr)
        p = std::make_unique<Controller>();
    return *p;
}

void message (juce::MessageBoxIconType icon, const juce::String& title, const juce::String& text)
{
    if (platform::testMode())
        platform::testModeLog ("update: " + title + ": " + text);
    juce::AlertWindow::showMessageBoxAsync (icon, title, text);
}

// --- the check ----------------------------------------------------------------------------------------------------
void startUpdate();

void check (bool manual)
{
    auto& c = controller();
    if (c.busy())
        return;
    if (! manual && (c.phase == Phase::available || c.phase == Phase::ready))
        return;
    const auto url = overrideUrl();
    c.manual = manual;
    if (manual)
        c.setPhase (Phase::checking);
    c.run ([&c, manual, url] {
        juce::String text, failure;
        auto settings = loadSettings();
        const auto now = juce::Time::currentTimeMillis();
        const bool fixture = url.isNotEmpty();
        bool fetched = false;
        if (! manual && ! fixture && update::cacheFresh (settings.lastCheckMs, now) && cachePath().existsAsFile())
            text = cachePath().loadFileAsString();
        else if (c.fetchText (fixture ? url : juce::String (update::releasesUrl), text, failure))
            fetched = true;

        std::string parseError;
        auto releases = failure.isEmpty() ? update::parseReleases (utf8 (text), &parseError) : std::vector<update::Release>();
        if (failure.isEmpty() && releases.empty() && ! parseError.empty())
            failure = fromUtf8 (parseError);
        if (fetched && failure.isEmpty() && ! fixture)
        {
            safewrite::replaceWithText (cachePath(), text);
            settings.lastCheckMs = now;
            settings.lastFailMs = 0; // (round 190xr: a good check clears the last failure)
            settings.lastFailure.clear();
            saveSettings (settings);
        }
        else if (failure.isNotEmpty() && ! manual && ! fixture)
        {
            // round 190xr: an automatic check that failed is remembered, so Settings › General › Updates can say so
            settings.lastFailMs = now;
            settings.lastFailure = utf8 (failure);
            saveSettings (settings);
        }
        const auto running = runningVersion();
        releases = onOwnChannel (std::move (releases), settings); // (round 190zb_b: Stable never offers a pre-release)
        const auto best = update::newestIndex (releases, running);
        update::Release found;
        if (best >= 0)
            found = releases[(std::size_t) best];
        c.post ([&c, manual, fixture, failure, best, found, settings, running] {
            if (c.phase == Phase::checking)
                c.phase = Phase::idle;
            if (failure.isNotEmpty())
            {
                if (manual)
                    message (juce::MessageBoxIconType::WarningIcon, tr ("Check for updates"), tr ("Could not check for updates ({0}). Try again later.", { failure }));
                c.sendChangeMessage();
                return;
            }
            if (best < 0)
            {
                if (manual)
                    message (juce::MessageBoxIconType::InfoIcon, tr ("Check for updates"),
                             tr ("You're up to date: LYNX SHARE {0} is the newest version.", { fromUtf8 (running.text()) }));
                c.sendChangeMessage();
                return;
            }
            if (! update::shouldShow (found, settings, manual))
            {
                c.sendChangeMessage();
                return;
            }
            c.release = found;
            c.rollingBack = false;
            c.error.clear();
            c.setPhase (Phase::available);
            if (platform::testMode() && fixture && env ("LYNX_UPDATE_NOW") == "1") // (tests: Update and Restart now pressed)
                startUpdate();
        });
    });
}

juce::String versionText (const update::Release& r) { return fromUtf8 (r.version.text()); }

juce::String releasePage (const update::Release& r) { return r.page.empty() ? juce::String (update::releasesPage) : fromUtf8 (r.page); }

void fail (const juce::String& why)
{
    auto& c = controller();
    log ("failed: " + why);
    c.error = why;
    c.setPhase (Phase::failed);
}

// round 190zt: a small file exactly as the server sent it (SHA256SUMS.txt: its bytes are what the signature covers)
bool fetchBytes (Controller& c, const juce::String& url, std::string& bytes, juce::String& failure)
{
    const auto file = updateFolder().getChildFile ("fetch-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt()) + ".tmp");
    const bool ok = c.download (url, file, 0, true, failure);
    if (ok)
    {
        juce::MemoryBlock data;
        file.loadFileAsData (data);
        bytes.assign (static_cast<const char*> (data.getData()), data.getSize());
    }
    file.deleteFile();
    return ok;
}

// round 190zt (audit J-updater 7bb084 / I-updateCheck a271b0): the SHA-256 `asset` must have, from the release's
// SHA256SUMS.txt once SHA256SUMS.txt.minisig checks out with LYNX SHARE's public key and names `tag`
// (core/UpdateCheck.h signedChecksumFor); on the worker thread. Empty, with `failure`, when it can't be trusted: then
// nothing is installed or offered.
std::string signedChecksum (Controller& c, const std::string& tag, const std::vector<update::Asset>& assets, const update::Asset& asset,
                            juce::String& failure)
{
    const auto sumsIndex = update::checksumsAsset (assets);
    if (sumsIndex < 0)
    {
        failure = tr ("the release has no checksums (SHA256SUMS.txt)");
        return {};
    }
    std::string sums;
    if (! fetchBytes (c, fromUtf8 (assets[(std::size_t) sumsIndex].url), sums, failure))
        return {};
    std::optional<std::string> signature;
    if (const auto sigIndex = update::signatureAsset (assets); sigIndex >= 0)
    {
        std::string text;
        if (! fetchBytes (c, fromUtf8 (assets[(std::size_t) sigIndex].url), text, failure))
            return {};
        signature = std::move (text);
    }
    auto checked = update::signedChecksumFor (sums, signature ? &*signature : nullptr, asset.name, tag);
#if LYNX_UPDATER_TEST_KEY
    // Round 191h-C (audit J-updater 237afb): CI test builds only (CMake -DLYNX_UPDATER_TEST_KEY=ON, or
    // LYNX_UPDATER_TEST_KEY=1 for scripts/build-windows-zig.sh; release workflows check the marker below is absent): a
    // second trusted key, the public key in LYNX_UPDATER_TEST_PUBKEY, read in test mode only, so the install-path job
    // (.github/workflows/updater-windows.yml) can sign its fixture release with a key made for that one run. The release
    // key is tried first and the outcome is logged with the marker.
    if (checked.status == update::SumsCheck::wrongKey && platform::testMode())
        if (const auto testKey = env ("LYNX_UPDATER_TEST_PUBKEY"); testKey.isNotEmpty())
        {
            checked = update::signedChecksumFor (sums, signature ? &*signature : nullptr, asset.name, tag, utf8 (testKey));
            log (juce::String ("LYNX-UPDATER-TEST-KEY build: the CI test key checked SHA256SUMS.txt: ") + update::sumsCheckId (checked.status));
        }
#endif
    log ("SHA256SUMS.txt of " + fromUtf8 (tag) + ": signature " + update::sumsCheckId (checked.status)
         + (checked.trustedComment.empty() ? juce::String() : " (" + fromUtf8 (checked.trustedComment).replaceCharacter ('\t', ' ') + ")"));
    switch (checked.status)
    {
        case update::SumsCheck::ok: return checked.expected;
        case update::SumsCheck::noSignature:
            failure = tr ("the release is not signed (it has no SHA256SUMS.txt.minisig), and LYNX SHARE installs only signed releases: download it from lynx-share.com");
            break;
        case update::SumsCheck::badSignatureFile:
            failure = tr ("the release's signature (SHA256SUMS.txt.minisig) can't be read, so LYNX SHARE does not install it");
            break;
        case update::SumsCheck::wrongKey:
            failure = tr ("the release is not signed with LYNX SHARE's key, so LYNX SHARE does not install it");
            break;
        case update::SumsCheck::badSignature:
            failure = tr ("the release's checksums (SHA256SUMS.txt) do not match their signature, so LYNX SHARE does not install it");
            break;
        case update::SumsCheck::otherRelease:
            failure = tr ("the release's signature belongs to another release, so LYNX SHARE does not install it");
            break;
        case update::SumsCheck::noLine: failure = tr ("SHA256SUMS.txt has no line for {0}", { fromUtf8 (asset.name) }); break;
    }
    return {};
}

// SHA-256 of a file read in chunks
std::string fileSha256 (const juce::File& file, bool& readable)
{
    update::Sha256Stream hash;
    juce::FileInputStream in (file);
    readable = in.openedOk();
    if (! readable)
        return {};
    juce::HeapBlock<char> buffer (1 << 16);
    for (int n; (n = in.read (buffer, 1 << 16)) > 0;)
        hash.add (buffer, (std::size_t) n);
    return hash.finish();
}

// downloads `asset` to `dest` and checks it against `expected`, its signed SHA-256; on the worker thread
bool fetchExpected (Controller& c, const std::string& expected, const update::Asset& asset, const juce::File& dest, juce::String& failure)
{
    const auto part = dest.getSiblingFile (dest.getFileName() + ".part");
    c.progress = 0.0f;
    if (! c.download (fromUtf8 (asset.url), part, asset.size, false, failure))
        return false;
    bool readable = false;
    const auto actual = fileSha256 (part, readable);
    if (! readable)
    {
        failure = tr ("can't read {0}", { part.getFullPathName() });
        return false;
    }
    if (! update::checksumMatches (expected, actual))
    {
        part.deleteFile();
        failure = tr ("the download is damaged (its checksum does not match): try the update again");
        log ("checksum mismatch for " + fromUtf8 (asset.name) + ": expected " + fromUtf8 (expected) + ", got " + fromUtf8 (actual));
        return false;
    }
    dest.deleteFile();
    if (! part.moveFileTo (dest))
    {
        failure = tr ("can't write {0}", { dest.getFullPathName() });
        return false;
    }
    log ("downloaded and checked " + dest.getFullPathName() + " (sha256 " + fromUtf8 (actual) + ", signed)");
    return true;
}

// downloads the flavour's asset to `dest` and checks it against the release's signed SHA256SUMS.txt; on the worker thread
bool fetchVerified (Controller& c, const std::string& tag, const std::vector<update::Asset>& assets, const update::Asset& asset,
                    const juce::File& dest, juce::String& failure)
{
    const auto expected = signedChecksum (c, tag, assets, asset, failure); // (round 190zt: before the download)
    return ! expected.empty() && fetchExpected (c, expected, asset, dest, failure);
}

// starts a downloaded file's job: `onDone(file)` on the message thread when it was saved and checked
void downloadThen (const juce::File& dest, std::function<void (const juce::File&)> onDone)
{
    auto& c = controller();
    const auto& assets = c.release.assets;
    const auto index = update::assetFor (flavour(), assets);
    if (index < 0)
    {
        lynx::openLinkWithSystem (releasePage (c.release)); // (no file for this build in the release)
        return;
    }
    const auto asset = assets[(std::size_t) index];
    const auto target = dest.isDirectory() ? dest.getChildFile (fromUtf8 (asset.name)) : dest;
    c.progress = 0.0f;
    log ("downloading " + fromUtf8 (asset.url) + " to " + target.getFullPathName());
    const bool started = c.run ([&c, tag = c.release.tag, assets, asset, target, onDone] {
        juce::String failure;
        const bool ok = fetchVerified (c, tag, assets, asset, target, failure);
        c.post ([ok, failure, target, onDone] {
            if (ok)
                onDone (target);
            else if (failure != cancelledMarker)
                fail (failure);
            else
                controller().setPhase (controller().rollingBack ? Phase::idle : Phase::available); // (round 190gh)
        });
    });
    if (started) // (the result is posted to this thread: it comes after this)
        c.setPhase (Phase::downloading);
}

// round 190gh (B2): the settings once the other version's file is in place (AppImage, zip, dmg; the installer does it
// after its restart, in afterStart): after an update the running version becomes the previous one; after going back
// the version left is skipped
void recordSwitch()
{
    auto& c = controller();
    auto s = loadSettings();
    s = c.rollingBack ? update::afterRollback (s, runningVersion()) : update::afterUpdate (s, runningVersion());
    saveSettings (s);
    log (juce::String (c.rollingBack ? "going back from " : "updating from ") + fromUtf8 (runningVersion().text()) + " to " + versionText (c.release));
}

// --- applying -----------------------------------------------------------------------------------------------------
#if JUCE_WINDOWS
std::uint32_t currentPid() { return (std::uint32_t) GetCurrentProcessId(); }
#else
std::uint32_t currentPid() { return (std::uint32_t) getpid(); }
#endif

// Issue #441 (round 193d): an update never ends a recording or an export; the bar keeps its button for later
bool workRunning()
{
    auto& c = controller();
    if (! c.host.busy || ! c.host.busy())
        return false;
    log ("the restart waits: recording or exporting");
    message (juce::MessageBoxIconType::InfoIcon, tr ("Update"), tr ("LYNX SHARE is recording or exporting. Restart it when that is done; the update waits on the bar."));
    return true;
}

#if JUCE_WINDOWS
juce::String programOf (DWORD pid)
{
    juce::String path;
    if (const auto process = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid))
    {
        std::vector<wchar_t> name (32768);
        auto length = (DWORD) name.size();
        if (QueryFullProcessImageNameW (process, 0, name.data(), &length) != 0)
            path = juce::String (juce::CharPointer_UTF16 (name.data()));
        CloseHandle (process);
    }
    // (a folder with accents runs LYNX SHARE from its short path: platform::relaunchFromAsciiPath)
    std::vector<wchar_t> longName (32768);
    if (path.isNotEmpty())
        if (const auto n = GetLongPathNameW (path.toWideCharPointer(), longName.data(), (DWORD) longName.size()); n > 0 && n < longName.size())
            path = juce::String (juce::CharPointer_UTF16 (longName.data()));
    return path;
}

// The programs that run from `folder` ("LYNX.exe (process 1234)"): another window, a plug-in's own process, the 32-bit bridge
juce::StringArray runningFrom (const juce::File& folder)
{
    juce::StringArray found;
    std::vector<wchar_t> longName (32768);
    auto base = folder.getFullPathName();
    if (const auto n = GetLongPathNameW (base.toWideCharPointer(), longName.data(), (DWORD) longName.size()); n > 0 && n < longName.size())
        base = juce::String (juce::CharPointer_UTF16 (longName.data()));
    base = base.trimCharactersAtEnd ("\\") + "\\";
    const auto all = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
    if (all == INVALID_HANDLE_VALUE)
        return found;
    PROCESSENTRY32W entry {};
    entry.dwSize = sizeof (entry);
    for (auto more = Process32FirstW (all, &entry); more; more = Process32NextW (all, &entry))
        if (entry.th32ProcessID != GetCurrentProcessId() && juce::String (entry.szExeFile).startsWithIgnoreCase ("LYNX"))
            if (programOf (entry.th32ProcessID).startsWithIgnoreCase (base))
                found.add (juce::String (entry.szExeFile) + " (process " + juce::String ((juce::int64) entry.th32ProcessID) + ")");
    CloseHandle (all);
    return found;
}
#endif

// Another LYNX SHARE window of the same program would keep its files: nothing ends it, the user is asked to
bool otherWindowOpen()
{
   #if JUCE_WINDOWS
    const auto mine = programOf (GetCurrentProcessId());
    for (const auto& w : windows::others())
        if (mine.isNotEmpty() && programOf ((DWORD) w.pid).equalsIgnoreCase (mine))
        {
            log ("the restart waits: another window is open (process " + juce::String (w.pid) + ")");
            message (juce::MessageBoxIconType::InfoIcon, tr ("Update"), tr ("Another LYNX SHARE window is open. Close it, then choose \"{0}\"; the update waits on the bar.",
                         { update::methodFor (flavour()) == update::Method::runInstaller ? tr ("Install and restart") : tr ("Restart now") }));
            return true;
        }
   #endif
    return false;
}

// Windows installer build: a copy of LYNX.exe waits for this process to end, installs and restarts LYNX SHARE
// (`setup`: the installer; round 193d: or the portable build's prepared .lynx-update folder, whose files the copy swaps in)
void installAndRestart (const juce::File& setup)
{
    auto& c = controller();
    if (! c.host.confirmDiscard || workRunning() || otherWindowOpen())
        return;
    c.host.confirmDiscard ([setup] {
        if (workRunning() || otherWindowOpen()) // (the question stayed open meanwhile)
            return;
        auto& c = controller();
        updateFolder().createDirectory();
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        const auto helper = updateFolder().getChildFile ("LYNX-updater.exe");
        helper.deleteFile();
        if (! exe.copyFileTo (helper))
        {
            fail (tr ("can't write {0}", { helper.getFullPathName() }));
            return;
        }
        updateFolder().getChildFile ("result.txt").deleteFile();
        // the version being installed, for the "was updated to" bar on the next start
        // (round 190gh: the version it replaces, and whether it goes back, for the settings after the restart;
        // round 190hl: in a layout 0.1.27 and older read too, core/UpdateCheck.h formatInstalling)
        update::InstallingNote note;
        note.version = c.release.version.text();
        note.from = runningVersion().text();
        note.rollback = c.rollingBack;
        safewrite::replaceWithText (updateFolder().getChildFile ("installing.txt"), fromUtf8 (update::formatInstalling (note)));
        safewrite::replaceWithText (updateFolder().getChildFile ("installing-notes.md"), fromUtf8 (c.release.body));
        // round 190hl: going back skips the version left NOW, in the settings every older version reads; the older
        // version that starts after the installer may not know about going back (0.1.27 and older) and would offer
        // this one again at once. (The previous version is used up after the restart, by versions that know it.)
        const auto settingsBefore = loadSettings();
        if (c.rollingBack)
            saveSettings (update::skipLeft (settingsBefore, runningVersion()));
        juce::StringArray args { helper.getFullPathName(), "--apply-update", setup.getFullPathName(), exe.getParentDirectory().getFullPathName(),
                                 juce::String ((juce::int64) currentPid()) };
        if (const auto project = c.host.currentProject ? c.host.currentProject() : juce::File(); project.existsAsFile())
            args.add (project.getFullPathName());
        log ("starting " + args.joinIntoString (" "));
        juce::ChildProcess child;
        if (! child.start (args, 0))
        {
            if (c.rollingBack)
                saveSettings (settingsBefore); // (nothing was installed: the skip goes again)
            fail (tr ("can't start {0}", { helper.getFullPathName() }));
            return;
        }
        if (c.rollingBack)
            log ("skipped " + fromUtf8 (runningVersion().text()) + " before the installer of " + versionText (c.release) + " runs");
        stopProgressWindowsThen ([] { juce::JUCEApplication::quit(); }); // (round 192b)
    });
}

void restartInto (const juce::File& program)
{
    auto& c = controller();
    if (! c.host.confirmDiscard || workRunning())
        return;
    c.host.confirmDiscard ([program] {
        auto& c = controller();
        juce::StringArray args { program.getFullPathName() };
        if (const auto project = c.host.currentProject ? c.host.currentProject() : juce::File(); project.existsAsFile())
            args.add (project.getFullPathName());
        args.add ("--new-window"); // (round 190xd: its own window, never handed to this one, which is quitting)
        juce::ChildProcess child;
        if (! child.start (args, 0))
        {
            fail (tr ("can't start {0}", { program.getFullPathName() }));
            return;
        }
        stopProgressWindowsThen ([] { juce::JUCEApplication::quit(); }); // (round 192b)
    });
}

// round 190sr (QUEUE 0.1.33 item 42): the AppImage's note for the next start (core/UpdateCheck.h AppImageNote): the bar
// "was updated to" (or "went back to") and the old copy to offer for deletion. Written once the new AppImage is on disk.
juce::File appImageNotePath() { return platform::settingsFile ("appimage-update.txt"); }
juce::File appImageNotesPath() { return platform::settingsFile ("appimage-update-notes.md"); }

// `placed`: the new AppImage, `current` itself (or none given) when it took the old one's place (issue #576)
void writeAppImageNote (const juce::File& current, const juce::File& placed)
{
    auto& c = controller();
    update::AppImageNote note;
    note.version = c.release.version.text();
    note.from = runningVersion().text();
    note.rollback = c.rollingBack;
    note.inPlace = current != juce::File() && placed == current;
    note.oldCopy = update::appImageOldCopy (note.inPlace, current != juce::File() ? utf8 (current.getFullPathName()) : std::string(),
                                            placed != juce::File() ? utf8 (placed.getFullPathName()) : std::string());
    safewrite::replaceWithText (appImageNotesPath(), fromUtf8 (c.release.body));
    safewrite::replaceWithText (appImageNotePath(), fromUtf8 (update::formatAppImageNote (note)));
    log ("AppImage note: " + fromUtf8 (note.version) + " replaces " + fromUtf8 (note.from) + (note.oldCopy.empty() ? juce::String() : ", old copy " + fromUtf8 (note.oldCopy)));
}

// Issue #576: LYNX SHARE up to 0.1.35.1 left the new AppImage beside the old one, which the menu entry still starts, so the
// update came back forever. The first start of the version it fetched puts that right once: this AppImage takes the old one's
// place, as updates do since 0.1.36. Only when the file is still where that update put it, under the name it gave it, and
// nothing in the menu starts it yet. Returns the old copy.
juce::File takeOldPlace (const update::AppImageNote& note, const juce::File& old)
{
   #if JUCE_LINUX || JUCE_BSD
    const auto running = appImageFile();
    if (note.inPlace || running == juce::File() || ! old.existsAsFile() || old == running || old.hasFileExtension ("zs-old")
        || old.getParentDirectory() != running.getParentDirectory() || ! old.getParentDirectory().hasWriteAccess()
        || ! update::appImageNamed (utf8 (running.getFullPathName()), note.version) || appImageInMenuByManager())
        return old;
    const auto swapped = update::swapAppImage (utf8 (old.getFullPathName()), utf8 (running.getFullPathName()));
    if (! swapped.ok)
    {
        log ("could not take the place of " + old.getFullPathName() + " (" + fromUtf8 (swapped.error) + ")");
        return old;
    }
    setenv ("APPIMAGE", old.getFullPathName().toRawUTF8(), 1); // (the file this process was started from has this name now)
    registerFileTypes();                                      // (LYNX's own menu entry, which had followed the other name)
    log (running.getFullPathName() + " took the place of " + old.getFullPathName());
    return juce::File (fromUtf8 (update::appImageKept (utf8 (old.getFullPathName()))));
   #else
    juce::ignoreUnused (note);
    return old;
   #endif
}

// the start after an AppImage update: the bar, once the version the note names runs
void afterAppImageUpdate()
{
    const auto file = appImageNotePath();
    if (! file.existsAsFile())
        return;
    const auto note = update::parseAppImageNote (utf8 (file.loadFileAsString()));
    const auto use = update::appImageNoteUse (note, runningVersion());
    if (use == update::AppImageNoteUse::keep)
        return;
    const auto body = appImageNotesPath().loadFileAsString();
    file.deleteFile();
    appImageNotesPath().deleteFile();
    if (use != update::AppImageNoteUse::show)
    {
        log ("AppImage note of " + fromUtf8 (note.version) + " dropped: " + fromUtf8 (runningVersion().text()) + " runs");
        return;
    }
    justUpdatedFlag() = true;
    auto& c = controller();
    c.rollingBack = note.rollback;
    c.release = {};
    const auto installed = update::parseVersion (note.version);
    for (const auto& r : update::parseReleases (utf8 (cachePath().loadFileAsString())))
        if (update::compare (r.version, installed) == 0)
            c.release = r;
    if (c.release.tag.empty())
    {
        c.release.version = installed;
        c.release.body = utf8 (body);
    }
    // the old copy, when it is still there and is not the file running now
    const auto old = takeOldPlace (note, juce::File::isAbsolutePath (fromUtf8 (note.oldCopy)) ? juce::File (fromUtf8 (note.oldCopy)) : juce::File());
    c.oldCopy = old.existsAsFile() && old != appImageFile() ? old : juce::File();
    c.oldName = update::appImageNamesOther (utf8 (appImageFile().getFileName()), note.version) ? appImageFile() : juce::File();
    log ("after start: AppImage updated to " + fromUtf8 (note.version) + (c.oldCopy != juce::File() ? ", old copy " + c.oldCopy.getFullPathName() : juce::String()));
    c.setPhase (Phase::updated);
}

// the bar's "Delete the old copy...": asks first, names the file and its size
void askToDeleteOldCopy()
{
    auto& c = controller();
    const auto old = c.oldCopy;
    if (! old.existsAsFile())
    {
        c.oldCopy = juce::File();
        c.sendChangeMessage();
        return;
    }
    const auto running = appImageFile();
    // (juce::String (x, 0) writes every digit: "0.000413895")
    const auto mb = (double) old.getSize() / (1024.0 * 1024.0);
    const auto megabytes = mb >= 10.0 ? juce::String (juce::roundToInt (mb)) : juce::String (mb, 1);
    const auto text = tr ("The copy of the version before the update is still on disk:\n{0} ({1} MB)\n\nLYNX SHARE {2} runs from {3}. Delete the old copy?",
                          { old.getFullPathName(), megabytes, versionText (c.release),
                            running != juce::File() ? running.getFullPathName() : juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName() });
    // (the download path: the old AppImage itself, which a menu entry or a shortcut may still start)
    // (not the kept copy of an update in place: nothing starts it)
    const auto launcherNote = old.hasFileExtension ("zs-old;old") ? juce::String()
                                                                  : "\n\n" + tr ("A menu entry or shortcut that starts the old file stops working.");
    if (platform::testMode())
        platform::testModeLog ("update: asks to delete " + old.getFullPathName());
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Delete the old copy?"), text + launcherNote, tr ("Delete"), tr ("Cancel"), nullptr,
                                        juce::ModalCallbackFunction::create ([old] (int result) {
                                            if (result != 1)
                                                return;
                                            auto& ctl = controller();
                                            if (old.deleteFile())
                                            {
                                                log ("deleted the old copy " + old.getFullPathName());
                                                ctl.oldCopy = juce::File();
                                                ctl.sendChangeMessage();
                                            }
                                            else
                                                message (juce::MessageBoxIconType::WarningIcon, tr ("Delete the old copy?"),
                                                         tr ("{0} could not be deleted.", { old.getFullPathName() }));
                                        }));
}

// --- issue #576 (round 193b): the new AppImage takes the old one's place (core/AppImageSwap.h) -------------------------
// It is made at "<file>.new" in the old one's folder, checked against its signed SHA-256 and only then renamed over the old
// one, whose copy stays as "<file>.old". A folder that can't be written to, or a rename the system refuses, ends the way every
// AppImage update ended before: the new file under its own name (in Downloads, or beside the old one), and the bar says where.

// The new AppImage, once it is where it stays: message thread
void appImagePlaced (const juce::File& current, const juce::File& placed)
{
    controller().result = placed;
    recordSwitch();
    writeAppImageNote (current, placed); // (round 190sr: the bar after the restart, the old copy)
    controller().setPhase (Phase::ready);
}

void appImageFailed (const juce::String& failure)
{
    if (failure != cancelledMarker)
        fail (failure);
    else
        controller().setPhase (controller().rollingBack ? Phase::idle : Phase::available); // (round 190gh)
}

// The file already at `current` is the release's own: updated before, by another window or before a restart that has not come
bool alreadyPlaced (const juce::File& current, const std::string& expected)
{
    bool readable = false;
    const bool same = update::checksumMatches (expected, fileSha256 (current, readable));
    if (same)
        log (current.getFullPathName() + " is this release already: nothing to download");
    return same;
}

// The checked `staged` to `current`'s place; returns where the new AppImage is. Worker thread.
juce::File placeAppImage (const juce::File& current, const juce::File& staged, const juce::String& assetName)
{
    // (updated before and not started since: the kept copy is the version that runs now, the one at `current` never ran)
    const auto note = update::parseAppImageNote (utf8 (appImageNotePath().loadFileAsString()));
    const auto kept = juce::File (fromUtf8 (update::appImageKept (utf8 (current.getFullPathName()))));
    const bool waiting = note.inPlace && fromUtf8 (note.oldCopy) == kept.getFullPathName() && kept.existsAsFile()
                         && update::appImageNoteUse (note, runningVersion()) == update::AppImageNoteUse::keep;
    const auto swapped = update::swapAppImage (utf8 (current.getFullPathName()), utf8 (staged.getFullPathName()), ! waiting);
    if (swapped.ok)
    {
        log ("the new AppImage is " + current.getFullPathName() + ", the one before is " + kept.getFullPathName());
        return current;
    }
    log ("could not replace " + current.getFullPathName() + " (" + fromUtf8 (swapped.error) + ")");
    const auto beside = current.getSiblingFile (assetName).getNonexistentSibling();
    staged.setExecutePermission (true);
    return staged.moveFileTo (beside) ? beside : staged;
}

void appImageDownload (const juce::File& current)
{
    auto& c = controller();
    const auto& assets = c.release.assets;
    const auto index = update::assetFor (flavour(), assets);
    if (current == juce::File() || index < 0 || ! current.getParentDirectory().hasWriteAccess())
    {
        if (current != juce::File() && index >= 0)
            log (current.getParentDirectory().getFullPathName() + " can't be written to: the new AppImage goes to Downloads");
        downloadsFolder().createDirectory();
        downloadThen (downloadsFolder(), [current] (const juce::File& file) {
            file.setExecutePermission (true);
            appImagePlaced (current, file);
        });
        return;
    }
    const auto asset = assets[(std::size_t) index];
    c.progress = 0.0f;
    log ("downloading " + fromUtf8 (asset.url) + " for " + current.getFullPathName());
    const bool started = c.run ([&c, current, tag = c.release.tag, assets, asset] {
        juce::String failure;
        juce::File placed;
        if (const auto expected = signedChecksum (c, tag, assets, asset, failure); ! expected.empty())
        {
            const juce::File staged (fromUtf8 (update::appImageStaged (utf8 (current.getFullPathName()))));
            if (alreadyPlaced (current, expected))
                placed = current;
            else if (fetchExpected (c, expected, asset, staged, failure))
                placed = placeAppImage (current, staged, fromUtf8 (asset.name));
        }
        c.post ([failure, placed, current] {
            if (placed != juce::File())
                appImagePlaced (current, placed);
            else
                appImageFailed (failure);
        });
    });
    if (started)
        c.setPhase (Phase::downloading);
}

void appImageUpdate()
{
    auto& c = controller();
    const auto current = appImageFile();
   #if JUCE_LINUX || JUCE_BSD
    // AppImageUpdate's command-line tool: the zsync update information embedded by scripts/package-linux.sh
    // (zsync|https://lynx-share.com/update/...) fetches only the changed blocks
    // (going back downloads the older AppImage: the tool only knows the newest one)
    // Round 190zt: the release's signed SHA256SUMS.txt is checked first (no good signature: nothing runs), and the file
    // the tool made must have the AppImage's signed SHA-256; when it hasn't (the zsync file named another version, or
    // was changed), it goes and the release's own AppImage is downloaded and checked instead.
    // Issue #576: the tool works on a copy, "<file>.new"; the AppImage itself is only touched by the swap, after the check.
    const auto index = update::assetFor (flavour(), c.release.assets);
    if (const auto tool = findInPath ("appimageupdatetool"); current != juce::File() && tool != juce::File() && overrideUrl().isEmpty() && ! c.rollingBack
                                                             && index >= 0 && current.getParentDirectory().hasWriteAccess())
    {
        const juce::File staged (fromUtf8 (update::appImageStaged (utf8 (current.getFullPathName()))));
        c.progress = -1.0f;
        c.setPhase (Phase::working);
        log ("running " + tool.getFullPathName() + " -O " + staged.getFullPathName());
        c.run ([&c, tool, current, staged, tag = c.release.tag, assets = c.release.assets, asset = c.release.assets[(std::size_t) index]] {
            juce::String failure;
            const auto expected = signedChecksum (c, tag, assets, asset, failure);
            if (expected.empty())
            {
                c.post ([failure] { appImageFailed (failure); });
                return;
            }
            if (alreadyPlaced (current, expected))
            {
                c.post ([current] { appImagePlaced (current, current); });
                return;
            }
            bool ok = false, notSigned = false;
            juce::String output;
            staged.deleteFile();
            if (auto child = std::make_unique<juce::ChildProcess>();
                current.copyFileTo (staged) && ! c.isCancelled() && child->start (juce::StringArray { tool.getFullPathName(), "-O", staged.getFullPathName() }))
            {
                {
                    const std::lock_guard<std::mutex> lock (c.active);
                    c.process = child.get();
                }
                output = child->readAllProcessOutput();
                child->waitForProcessToFinish (600000);
                ok = ! c.isCancelled() && child->getExitCode() == 0;
                const std::lock_guard<std::mutex> lock (c.active);
                c.process = nullptr;
            }
            staged.getSiblingFile (staged.getFileName() + ".zs-old").deleteFile(); // (the tool's own copy of the copy)
            log ("appimageupdatetool: " + output.trim().getLastCharacters (2000));
            juce::File placed;
            if (ok)
            {
                bool readable = false;
                const auto actual = fileSha256 (staged, readable);
                if (update::checksumMatches (expected, actual))
                {
                    log ("checked " + staged.getFullPathName() + " (sha256 " + fromUtf8 (actual) + ", signed)");
                    placed = placeAppImage (current, staged, fromUtf8 (asset.name));
                }
                else
                {
                    notSigned = true;
                    log ("appimageupdatetool's AppImage is not the signed one (sha256 " + fromUtf8 (actual) + ", signed " + fromUtf8 (expected) + "): it is deleted");
                }
            }
            if (placed == juce::File())
                staged.deleteFile();
            const auto cancelled = c.isCancelled();
            c.post ([placed, cancelled, current, notSigned] {
                if (placed != juce::File())
                    appImagePlaced (current, placed);
                else if (cancelled)
                    controller().setPhase (Phase::available);
                else if (notSigned)
                    appImageDownload (current); // (the release's own AppImage, checked)
                else
                    fail (tr ("appimageupdatetool could not update the AppImage: download the new AppImage from lynx-share.com"));
            });
        });
        return;
    }
   #endif
    appImageDownload (current);
}

// --- issue #441 (round 190xm): the macOS app updates in place (ui/MacUpdateInstall.h, core/MacUpdateSwap.h) ------------
// The dmg (checked against SHA256SUMS.txt by downloadThen) is staged beside the installed app; "Restart now" asks to save,
// then a detached script swaps the bundles once LYNX has ended and opens the new one with the project. When the app's
// folder can't be written (an /Applications this user doesn't own) or staging fails, the dmg goes to Downloads as before.
bool stageMacUpdate (const juce::File& dmg)
{
    if (flavour() != update::Flavour::macos || platform::testMode() || ! macupdate::canReplace (macupdate::installedApp()))
        return false;
    auto& c = controller();
    c.progress = -1.0f;
    c.setPhase (Phase::working);
    log ("staging " + dmg.getFullPathName() + " beside " + macupdate::installedApp().getFullPathName());
    const auto started = c.run ([&c, dmg] {
        const auto staged = macupdate::stage (dmg, macupdate::installedApp(), [&c] { return c.isCancelled(); });
        const auto cancelled = c.isCancelled();
        c.post ([staged, dmg, cancelled] {
            auto& ctl = controller();
            if (staged.app != juce::File())
            {
                dmg.deleteFile(); // (staged: the dmg is not needed)
                ctl.result = staged.app;
                recordSwitch();
                writeAppImageNote ({}, {}); // ("was updated to" after the restart; no old copy to offer)
                ctl.setPhase (Phase::ready);
                return;
            }
            if (cancelled)
            {
                ctl.setPhase (Phase::available);
                return;
            }
            log ("staging failed (" + staged.error + "): the dmg stays in " + dmg.getParentDirectory().getFullPathName());
            ctl.result = dmg;
            recordSwitch();
            ctl.setPhase (Phase::saved);
            dmg.revealToUser();
        });
    });
    if (! started)
        c.setPhase (Phase::available);
    return started;
}

void swapMacUpdate()
{
    auto& c = controller();
    if (! c.host.confirmDiscard || workRunning())
        return;
    // round 193d: another LYNX window from the same app would go on from files that are gone; it has to be closed first
    if (const auto others = macupdate::otherWindows (macupdate::installedApp()); ! others.isEmpty())
    {
        juce::StringArray named;
        for (const auto& n : others)
            if (n.isNotEmpty())
                named.addIfNotAlreadyThere (n);
        log ("Restart now: " + juce::String (others.size()) + " other LYNX window(s) from this app: " + named.joinIntoString (", "));
        message (juce::MessageBoxIconType::WarningIcon, tr ("Update"),
                 named.isEmpty() ? tr ("Another LYNX SHARE window is still open. Close it, then click Restart now again.")
                                 : tr ("Another LYNX SHARE window is still open ({0}). Close it, then click Restart now again.", { named.joinIntoString (", ") }));
        return;
    }
    c.host.confirmDiscard ([] {
        auto& c = controller();
        const auto project = c.host.currentProject ? c.host.currentProject() : juce::File();
        juce::String error;
        const auto logFile = platform::settingsFile ("update-swap.log");
        if (! macupdate::startSwap (c.result, macupdate::installedApp(), project, logFile, error))
        {
            fail (error);
            return;
        }
        log ("swap script started (" + logFile.getFullPathName() + ")");
        stopProgressWindowsThen ([] { juce::JUCEApplication::quit(); }); // (round 192b)
    });
}

// --- the portable zip in place (issue #441, round 193d) -------------------------------------------------------------------
juce::File programFolder() { return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory(); }

// The zip (checked against the signed SHA256SUMS.txt by downloadThen) is unpacked into .lynx-update beside the program; "Restart
// now" asks to save, then the helper swaps the files once LYNX SHARE has ended (core/PortableUpdate.h).
void preparePortable (const juce::File& zip)
{
    auto& c = controller();
    c.progress = -1.0f;
    c.setPhase (Phase::working);
    log ("unpacking " + zip.getFullPathName() + " into " + programFolder().getChildFile (portable::workFolderName).getFullPathName());
    const auto started = c.run ([&c, zip, version = c.release.version.text(), from = runningVersion().text()] {
        const auto r = portableupdate::unpack (zip, programFolder(), version, from, [&c] { return c.isCancelled(); });
        zip.deleteFile();
        c.post ([r] {
            auto& ctl = controller();
            if (r.ok)
            {
                ctl.result = programFolder().getChildFile (portable::workFolderName);
                ctl.setPhase (Phase::ready);
                log ("prepared " + versionText (ctl.release));
                if (platform::testMode() && env ("LYNX_UPDATE_NOW") == "1")
                {
                   #if JUCE_WINDOWS
                    SetEnvironmentVariableW (L"LYNX_UPDATE_NOW", nullptr); // (once: the version that starts next must not begin again)
                   #endif
                    installAndRestart (ctl.result);
                }
                return;
            }
            if (r.cancelled)
            {
                ctl.setPhase (ctl.rollingBack ? Phase::idle : Phase::available);
                return;
            }
            log ("not prepared: " + r.log);
            fail (r.error);
        });
    });
    if (! started)
        c.setPhase (Phase::available);
}

// False: this folder can't be written, so the zip goes to Downloads as before
bool startPortableUpdate()
{
    auto& c = controller();
    c.folderReadOnly = false;
    if (flavour() != update::Flavour::windowsPortable)
        return false;
    const auto folder = portableupdate::pathOf (programFolder());
    if (c.portableLock == nullptr)
    {
        auto lock = std::make_unique<portable::Lock> (folder);
        if (! lock->held())
        {
            if (portable::lockedByAnother (folder))
            {
                fail (tr ("another LYNX SHARE window is installing an update"));
                return true;
            }
            log ("can't write to " + programFolder().getFullPathName() + ": the zip goes to Downloads");
            c.folderReadOnly = true;
            return false;
        }
        c.portableLock = std::move (lock);
        // left by an update before this one (its copies are kept for the first seconds of the new version): it is over now
        if (portable::stateOf (folder) == portable::State::interrupted)
            portable::putBack (folder);
        if (portable::stateOf (folder) != portable::State::interrupted)
            portable::clear (folder);
    }
    updateFolder().createDirectory();
    downloadThen (updateFolder(), [] (const juce::File& zip) { preparePortable (zip); });
    return true;
}

// At a start: what a swap that was cut off (a power failure) left. The old version's files go back, and result.txt says so
void recoverPortable()
{
    if (flavour() != update::Flavour::windowsPortable)
        return;
    const auto folder = portableupdate::pathOf (programFolder());
    const auto state = portable::stateOf (folder);
    if (state == portable::State::none || portable::lockedByAnother (folder))
        return;
    const auto resultFile = updateFolder().getChildFile ("result.txt");
    if (state == portable::State::interrupted)
    {
        const auto r = portable::putBack (folder);
        log ("a swap was cut off: " + (r.ok ? juce::String ("the previous version was put back") : "not put back: " + fromUtf8 (r.error)));
        updateFolder().createDirectory();
        safewrite::replaceWithText (resultFile, "result=failed\ndetail=" + (r.ok ? tr ("it was interrupted, and the version before was put back")
                                                                                  : tr ("it was interrupted, and {0} can't be put back yet: close other programs and start LYNX SHARE again", { fromUtf8 (r.file) }))
                                                    + "\n");
        if (! r.ok)
            return; // (its copies stay for the next start)
    }
    else if (state == portable::State::finished && ! resultFile.existsAsFile() && updateFolder().getChildFile ("installing.txt").existsAsFile())
        safewrite::replaceWithText (resultFile, "result=ok\ndetail=\n"); // (cut off between the last file and the note)
    if (state != portable::State::finished)
    {
        portable::clear (folder);
        return;
    }
    // the version before is kept until this one has run for a while (the helper looks on and puts it back after a crash)
    juce::Timer::callAfterDelay (45000, [folder] {
        if (instancePtr() != nullptr && controller().portableLock == nullptr && ! portable::lockedByAnother (folder) && portable::stateOf (folder) == portable::State::finished)
            portable::clear (folder);
    });
}

// the tar.gz build: the release page opens (the user installs by hand) only once the release's signed SHA256SUMS.txt has
// a line for the tar.gz (round 190zt: no Linux download is offered from a release whose signature does not check out)
void openPageSigned()
{
    auto& c = controller();
    auto open = [] {
        auto& ctl = controller();
        if (! platform::testMode())
            lynx::openLinkWithSystem (releasePage (ctl.release));
        else // (round 190hl: test runs never open the browser)
            platform::testModeLog ("update: open " + releasePage (ctl.release));
        // round 190hl: the tar.gz build records it like the zip and the dmg (the user installs the other version
        // by hand): going back skips the version left, so the older version doesn't offer it again at once
        recordSwitch();
    };
    const auto index = update::assetFor (flavour(), c.release.assets);
    if (index < 0) // (no tar.gz in the release: its page, as before)
    {
        open();
        return;
    }
    const auto asset = c.release.assets[(std::size_t) index];
    c.progress = -1.0f;
    const bool started = c.run ([&c, tag = c.release.tag, assets = c.release.assets, asset, open] {
        juce::String failure;
        const auto expected = signedChecksum (c, tag, assets, asset, failure);
        c.post ([expected, failure, asset, open] {
            auto& ctl = controller();
            if (expected.empty())
            {
                if (failure != cancelledMarker)
                    fail (failure);
                else
                    ctl.setPhase (ctl.rollingBack ? Phase::idle : Phase::available);
                return;
            }
            log ("signed: " + fromUtf8 (asset.name) + " sha256 " + fromUtf8 (expected));
            ctl.setPhase (ctl.rollingBack ? Phase::idle : Phase::available);
            open();
        });
    });
    if (started)
        c.setPhase (Phase::downloading);
}

void startUpdate()
{
    if (offline::enabled())
    {
        message (juce::MessageBoxIconType::InfoIcon, tr ("Update"), offlineText());
        return;
    }
    auto& c = controller();
    switch (update::methodFor (flavour()))
    {
        case update::Method::runInstaller:
            updateFolder().createDirectory();
            downloadThen (updateFolder(), [] (const juce::File& setup) {
                controller().result = setup;
                controller().setPhase (Phase::ready);
                installAndRestart (setup); // (the save prompt; Cancel leaves "Install and restart" on the bar)
            });
            break;
        case update::Method::downloadAndReveal:
            if (startPortableUpdate()) // issue #441 (round 193d): the Windows portable build updates in place
                break;
            downloadsFolder().createDirectory();
            downloadThen (downloadsFolder(), [] (const juce::File& file) {
                if (stageMacUpdate (file)) // issue #441 (round 190xm): the macOS app updates in place
                    return;
                controller().result = file;
                recordSwitch();
                controller().setPhase (Phase::saved);
                if (! platform::testMode())
                    file.revealToUser();
                else
                    platform::testModeLog ("update: saved " + file.getFullPathName());
            });
            break;
        case update::Method::appImageUpdate: appImageUpdate(); break;
        case update::Method::openPage: openPageSigned(); break;
        case update::Method::none: break;
    }
}

void readyAction()
{
    auto& c = controller();
    // issue #441 (round 190xm). By the name alone: another window may have swapped it in already, and the script then opens LYNX again
    if (c.result.getFileName().endsWith (".app.update"))
    {
        swapMacUpdate();
        return;
    }
    if (update::methodFor (flavour()) == update::Method::runInstaller || c.portableLock != nullptr)
        installAndRestart (c.result);
    else
        restartInto (c.result);
}

// Round 190xd: the bar's "Skip this version": the automatic check stays quiet about it (and older ones) for good; Help ›
// Check for updates... still offers it
void skipOfferedVersion()
{
    auto& c = controller();
    if (c.phase != Phase::available)
        return;
    auto s = loadSettings();
    s.skipped = c.release.version.text();
    saveSettings (s);
    log ("skipped " + versionText (c.release));
    c.hidden = true;
    c.sendChangeMessage();
}

// ================================================================================================================
// the Flatpak: Flatpak updates LYNX SHARE (offered() is false there); the portal's update monitor
// (platform/FlatpakPortal.h) tells the bar what Flatpak has, and only the bar's "Install update" asks it to install.
// A silent monitor means "unknown", never "up to date".
// ================================================================================================================
struct FlatpakNotice
{
    enum class State
    {
        hidden,
        available,  // Flatpak has a newer commit: "Install update"
        installing, // after "Install update", until the result
        installed,  // a newer commit is installed: restart when ready
        nothingInstalled, // "Install update" ended with nothing to install and no newer commit known: claims no change
        fallback    // the install failed or the portal went away during it: the software center or `flatpak update`
    };
    State state = State::hidden;
    int percent = -1;                   // installing: the whole transaction's percent, -1 when unknown
    std::string commit;                 // the commit the notice is about (with the state, what ✕ dismisses)
    std::string running, local, remote; // the last commits the monitor reported
    bool pending = false;               // "Install update" was pressed and its result has not come yet
    bool stopped = false;               // after updater::shutdown(), no monitor starts again
    std::set<std::pair<State, std::string>> dismissed; // ✕ for this session only: a later commit or state shows again
   #if JUCE_LINUX && JUCE_STANDALONE_APPLICATION
    std::unique_ptr<flatpak::UpdateMonitor> monitor; // one per process, whatever the number of windows
   #endif

    bool shown() const { return state != State::hidden && ! dismissed.contains ({ state, commit }); }
};

FlatpakNotice& flatpakNotice()
{
    static FlatpakNotice notice;
    return notice;
}

#if JUCE_LINUX && JUCE_STANDALONE_APPLICATION
// what the commits alone say: a newer one installed (restart) goes before a newer one to install; equal or unknown
// commits say nothing
void showCommits (FlatpakNotice& n)
{
    using State = FlatpakNotice::State;
    if (! n.local.empty() && ! n.running.empty() && n.local != n.running)
    {
        n.state = State::installed;
        n.commit = n.local;
    }
    else if (! n.remote.empty() && ! n.local.empty() && n.remote != n.local)
    {
        n.state = State::available;
        n.commit = n.remote;
    }
    else
    {
        n.state = State::hidden;
        n.commit.clear();
    }
}

// the monitor's events, on the message thread; the bars already listen to the controller
void onFlatpakEvent (const flatpak::UpdateMonitor::Event& e)
{
    using Kind = flatpak::UpdateMonitor::Event::Kind;
    using State = FlatpakNotice::State;
    auto& n = flatpakNotice();
    // the results of an install only count after "Install update" (the portal sends them to no one else)
    if (! n.pending && (e.kind == Kind::progress || e.kind == Kind::done || e.kind == Kind::empty || e.kind == Kind::failed))
        return;
    switch (e.kind)
    {
        case Kind::commits:
            n.running = e.runningCommit;
            n.local = e.localCommit;
            n.remote = e.remoteCommit;
            if (! n.pending) // (an install in flight shows its progress until its result)
                showCommits (n);
            break;
        case Kind::progress:
            n.state = State::installing;
            n.percent = e.percent < 0 ? -1 : juce::jmin (e.percent, 100);
            break;
        case Kind::done:
            n.pending = false;
            n.local = e.localCommit.empty() ? n.remote : e.localCommit;
            n.state = State::installed;
            n.commit = n.local;
            log ("flatpak: installed " + fromUtf8 (n.local));
            break;
        case Kind::empty:
            n.pending = false;
            if (! e.localCommit.empty())
                n.local = e.localCommit;
            // nothing was installed now; a restart is still due when an earlier install left a newer commit, otherwise
            // the bar says only that nothing was installed (✕ dismisses it with the update that was asked for)
            n.state = ! n.local.empty() && ! n.running.empty() && n.local != n.running ? State::installed : State::nothingInstalled;
            n.commit = n.state == State::installed ? n.local : n.remote;
            log ("flatpak: nothing to install");
            break;
        case Kind::failed:
            n.pending = false;
            n.state = State::fallback;
            n.commit = n.remote;
            log ("flatpak: the install failed");
            break;
        case Kind::unavailable:
            if (n.pending)
            {
                // the result is unknown: never claim the update
                n.pending = false;
                n.state = State::fallback;
                n.commit = n.remote;
                log ("flatpak: the portal went away during the install");
            }
            else
            {
                // no portal (or it went away while idle): what it said before may be stale
                n.state = State::hidden;
                n.commit.clear();
            }
            break;
    }
    if (n.state != State::installing)
        n.percent = -1;
    controller().sendChangeMessage();
}

void startFlatpakMonitor()
{
    auto& n = flatpakNotice();
    if (n.stopped || n.monitor != nullptr)
        return;
    n.monitor = std::make_unique<flatpak::UpdateMonitor> ([] (flatpak::UpdateMonitor::Event e) { onFlatpakEvent (e); });
}

// the portal's parent_window: "x11:<XID in hex>" of the window `c` is in (JUCE draws through X11 on Linux, XWayland
// included), else "" (the portal's documented "no parent")
std::string portalParentWindow (const juce::Component& c)
{
    if (auto* peer = c.getPeer(); peer != nullptr)
        if (const auto handle = (juce::pointer_sized_uint) peer->getNativeHandle(); handle != 0)
            return "x11:" + juce::String::toHexString ((juce::int64) handle).toStdString();
    return {};
}
#endif

// "Install update" in the bar `from` is in: once, and only from the "available" notice
void installFlatpakUpdate (const juce::Component& from)
{
   #if JUCE_LINUX && JUCE_STANDALONE_APPLICATION
    auto& n = flatpakNotice();
    if (n.monitor == nullptr || n.pending || n.state != FlatpakNotice::State::available)
        return;
    n.pending = true;
    n.state = FlatpakNotice::State::installing;
    n.percent = -1;
    log ("flatpak: installing " + fromUtf8 (n.commit));
    controller().sendChangeMessage();
    n.monitor->install (portalParentWindow (from));
   #else
    juce::ignoreUnused (from);
   #endif
}

// (closing the monitor drops its queued events; an install in flight is cancelled by the portal)
void stopFlatpakMonitor()
{
    auto& n = flatpakNotice();
    n.stopped = true;
   #if JUCE_LINUX && JUCE_STANDALONE_APPLICATION
    n.monitor.reset();
   #endif
}
} // namespace

// ================================================================================================================
// public
// ================================================================================================================
update::Flavour flavour()
{
    static const update::Flavour f = [] {
        update::Facts facts;
       #if JUCE_WINDOWS
        facts.os = "windows";
       #elif JUCE_MAC
        facts.os = "macos";
       #elif JUCE_LINUX || JUCE_BSD
        facts.os = "linux";
       #endif
        facts.packaged = platform::runningPackaged();
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        facts.uninstallerBesideExe = exe.getSiblingFile ("Uninstall.exe").existsAsFile();
        facts.appImagePath = utf8 (appImageFile().getFullPathName());
        facts.forced = utf8 (env ("LYNX_UPDATE_FLAVOUR"));
        return update::detectFlavour (facts);
    }();
    return f;
}

bool offered()
{
   #if JUCE_LINUX
    // the Flatpak ships its own updates (`flatpak update`): nowhere in the app is a check, a rollback or an offer
    if (flatpak::running())
        return false;
   #endif
    return update::checksForUpdates (flavour());
}

bool automatic() { return loadSettings().automatic; }

juce::String skippedVersion() { return fromUtf8 (loadSettings().skipped); }

update::Channel channel() { return update::effectiveChannel (loadSettings(), LYNX_RELEASE_STAGE); }

void setChannel (update::Channel chosen)
{
    const auto before = loadSettings();
    const auto after = update::withChannel (before, chosen, LYNX_RELEASE_STAGE);
    if (after.channel == before.channel)
        return;
    saveSettings (after);
    log (juce::String ("update channel: ") + update::channelId (chosen));
}

void setSkippedVersionForChecks (const juce::String& version)
{
    auto s = loadSettings();
    s.skipped = version.toStdString();
    saveSettings (s);
}

// ---------------------------------------------------------------------------------------------------------------------
// round 190xd: after a crash
// ---------------------------------------------------------------------------------------------------------------------
CrashOffer offerForCrash (const juce::String& crashText)
{
    CrashOffer offer;
    if (! offered())
        return offer;
    const auto list = onOwnChannel (update::parseReleases (utf8 (cachePath().loadFileAsString())), loadSettings());
    bool named = false;
    const auto best = update::releaseForCrash (list, runningVersion(), utf8 (crashText), named);
    if (best < 0)
        return offer;
    offer.available = true;
    offer.named = named;
    offer.version = versionText (list[(std::size_t) best]);
    return offer;
}

void updateAfterCrash()
{
    auto& c = controller();
    if (! offered() || c.busy() || c.phase == Phase::downloading || c.phase == Phase::working)
        return;
    if (c.phase == Phase::ready)
    {
        readyAction();
        return;
    }
    const auto list = onOwnChannel (update::parseReleases (utf8 (cachePath().loadFileAsString())), loadSettings());
    bool named = false;
    const auto best = update::releaseForCrash (list, runningVersion(), {}, named);
    if (best < 0)
    {
        checkNow(); // (no list yet: the manual check fetches it and shows the bar)
        return;
    }
    c.release = list[(std::size_t) best];
    c.rollingBack = false;
    c.error.clear();
    c.hidden = false; // (a skipped version too: the user asked for it now)
    c.setPhase (Phase::available);
    log ("update after a crash: " + versionText (c.release));
    startUpdate();
}

void refreshReleaseList()
{
    if (offered() && ! offline::enabled() && automatic() && ! (platform::testMode() && overrideUrl().isEmpty()))
        check (false);
}

void addListener (juce::ChangeListener* l) { controller().addChangeListener (l); }
void removeListener (juce::ChangeListener* l)
{
    if (auto& p = instancePtr(); p != nullptr)
        p->removeChangeListener (l);
}

void setAutomatic (bool on)
{
    auto s = loadSettings();
    if (s.automatic == on)
        return;
    s.automatic = on;
    saveSettings (s);
}

void setHost (Host host) { controller().host = std::move (host); }


void startAutomaticCheck()
{
    if (offline::enabled()) // no network at all, not even the quiet check
        return;
   #if JUCE_LINUX
    // in the Flatpak the notices come from Flatpak's own portal (offered() is false there, so nothing below runs): the
    // monitor says nothing when there is nothing to say, and the Settings toggle does not decide it
    if (flatpak::running())
    {
       #if JUCE_STANDALONE_APPLICATION
        if (! platform::testMode()) // (LYNX_TEST_MODE: no bus, no monitor)
            startFlatpakMonitor();
       #endif
        return;
    }
   #endif
    // round 190gh (B2), tests: LYNX_TEST_MODE + LYNX_UPDATE_URL + LYNX_UPDATE_GO_BACK=1 go back at start, without asking
    if (offered() && platform::testMode() && overrideUrl().isNotEmpty() && env ("LYNX_UPDATE_GO_BACK") == "1")
    {
        goBack();
        return;
    }
    // round 193d, tests: ... and LYNX_UPDATE_NOW=1 takes the update the list offers (Update, then Restart now), without asking
    if (offered() && platform::testMode() && overrideUrl().isNotEmpty() && env ("LYNX_UPDATE_NOW") == "1" && ! justUpdatedFlag())
    {
        check (false);
        return;
    }
    if (! offered() || ! automatic() || justUpdatedFlag())
        return;
    // issue #233 (round 190ns): never before the first start's welcome wizard was answered (it shows this choice; its
    // Finish starts the check when it is ticked)
    if (! setupWizardDone())
        return;
    // LYNX_TEST_MODE: no network, unless a test fixture is named
    if (platform::testMode() && overrideUrl().isEmpty())
        return;
    check (false);
}

void checkNow()
{
    if (! offered())
        return;
    if (offline::enabled())
    {
        message (juce::MessageBoxIconType::InfoIcon, tr ("Check for updates"), offlineText());
        return;
    }
    if (platform::testMode() && overrideUrl().isEmpty())
    {
        message (juce::MessageBoxIconType::InfoIcon, tr ("Check for updates"), "LYNX_TEST_MODE: no network (set LYNX_UPDATE_URL)");
        return;
    }
    check (true);
}

// ---------------------------------------------------------------------------------------------------------------------
// round 190gh (B2): going back to the previous version
// ---------------------------------------------------------------------------------------------------------------------
juce::String lastAutomaticFailure()
{
    if (! offered())
        return {};
    const auto settings = loadSettings();
    if (settings.lastFailMs <= 0)
        return {};
    return tr ("The last automatic check failed on {0} ({1}). Check now tries again.",
               { juce::Time (settings.lastFailMs).formatted ("%Y-%m-%d %H:%M"), fromUtf8 (settings.lastFailure) });
}

juce::String previousVersion()
{
    if (! offered())
        return {};
    const auto running = runningVersion();
    const auto settings = loadSettings();
    if (const auto p = update::parseVersion (settings.previous); p.valid && update::compare (p, running) < 0)
        return fromUtf8 (p.text());
    const auto list = update::parseReleases (utf8 (cachePath().loadFileAsString()));
    if (const auto i = update::rollbackIndex (list, running, settings.previous); i >= 0)
        return versionText (list[(std::size_t) i]);
    return {};
}

namespace
{
void startGoingBack (const update::Release& target)
{
    auto& c = controller();
    c.release = target;
    c.rollingBack = true;
    c.error.clear();
    log ("going back to " + versionText (target) + " (" + juce::String (update::flavourId (flavour())) + ")");
    startUpdate();
}
} // namespace

void goBack()
{
    if (! offered())
        return;
    const auto title = tr ("Go back to an earlier version");
    if (offline::enabled())
    {
        message (juce::MessageBoxIconType::InfoIcon, title, offlineText());
        return;
    }
    if (platform::testMode() && overrideUrl().isEmpty())
    {
        message (juce::MessageBoxIconType::InfoIcon, title, "LYNX_TEST_MODE: no network (set LYNX_UPDATE_URL)");
        return;
    }
    auto& c = controller();
    if (c.busy() || c.phase == Phase::downloading || c.phase == Phase::working)
    {
        message (juce::MessageBoxIconType::InfoIcon, title, tr ("An update is being downloaded. Wait until it is done, or cancel it on the bar."));
        return;
    }
    const auto url = overrideUrl();
    c.run ([&c, url, title] {
        juce::String text, failure;
        c.fetchText (url.isNotEmpty() ? url : juce::String (update::releasesUrl), text, failure);
        std::string parseError;
        auto releases = failure.isEmpty() ? update::parseReleases (utf8 (text), &parseError) : std::vector<update::Release>();
        if (failure.isEmpty() && releases.empty() && ! parseError.empty())
            failure = fromUtf8 (parseError);
        const auto running = runningVersion();
        const auto index = update::rollbackIndex (releases, running, loadSettings().previous);
        update::Release target;
        if (index >= 0)
            target = releases[(std::size_t) index];
        c.post ([failure, index, target, running, title] {
            if (failure.isNotEmpty())
            {
                message (juce::MessageBoxIconType::WarningIcon, title, tr ("Could not get the list of versions ({0}). Try again later.", { failure }));
                return;
            }
            if (index < 0)
            {
                message (juce::MessageBoxIconType::InfoIcon, title,
                         tr ("No version older than LYNX SHARE {0} is available to go back to.", { fromUtf8 (running.text()) }));
                return;
            }
            const auto older = versionText (target), now = fromUtf8 (running.text());
            if (platform::testMode()) // (tests: no question)
            {
                platform::testModeLog ("update: going back from " + now + " to " + older);
                startGoingBack (target);
                return;
            }
            const auto how = update::methodFor (flavour()) == update::Method::openPage
                                 ? tr ("Its download page opens in your browser.")
                                 : tr ("It is downloaded from GitHub and checked like an update; your project is saved first and opened again.");
            juce::AlertWindow::showOkCancelBox (
                juce::MessageBoxIconType::QuestionIcon, tr ("Go back to LYNX SHARE {0}?", { older }),
                tr ("LYNX SHARE {0} will be replaced by the earlier {1}. {2}\n\nProjects saved with {0} still open in {1}; LYNX SHARE says when a "
                    "project comes from a newer version. The automatic check won't offer {0} again; Help > Check for updates... still does.",
                    { now, older, how }),
                tr ("Go back"), tr ("Cancel"), nullptr, juce::ModalCallbackFunction::create ([target] (int result) {
                    if (result == 1)
                        startGoingBack (target);
                }));
        });
    });
}

void shutdown()
{
    stopFlatpakMonitor(); // (the Flatpak portal's monitor closes here, before the bars and the controller go)
    if (auto& p = instancePtr(); p != nullptr)
    {
        p->stop();
        p.reset();
    }
}

// Issue #441 (round 193d): what the Mac's swap script could not do. Not swapped: this is the version from before. Swapped but
// not opened again: somebody just opened it by hand
// Issue #441 (round 193d): 0.1.35 and 0.1.35.1 staged the new app and never swapped it in: "LYNX.app.update" stayed beside the
// app, and still does once the user has installed a version by hand. It goes at the start when it is a LYNX bundle that isn't
// newer than this one; not while a switch is pending (the note: going back stages an older version, for another window's
// "Restart now").
static void removeStagedLeftover()
{
    const auto app = macupdate::installedApp();
    if (app == juce::File() || appImageNotePath().existsAsFile())
        return;
    const auto left = app.getSiblingFile (app.getFileName() + ".update");
    if (! macupdate::isStaged (left) || left.isSymbolicLink())
        return;
    const auto version = macupdate::lynxBundleVersion (utf8 (left.getChildFile ("Contents/Info.plist").loadFileAsString()));
    const auto parsed = update::parseVersion (version);
    if (! parsed.valid || update::compare (parsed, runningVersion()) > 0)
    {
        log ("after start: " + left.getFullPathName() + " stays (" + (version.empty() ? juce::String ("not LYNX") : fromUtf8 (version)) + ")");
        return;
    }
    const auto ok = left.deleteRecursively();
    log (juce::String ("after start: ") + (ok ? "removed " : "could not remove ") + left.getFullPathName() + " (" + fromUtf8 (version) + ", never swapped in)");
}

ui::Notice macSwapNotice (const macupdate::SwapResult& r, const juce::File& logFile)
{
    ui::Notice n;
    n.id = "update.macSwap";
    n.text = tr ("Update");
    n.holdMs = 10 * 60 * 1000;
    if (r.kind == macupdate::SwapResult::Kind::notSwapped)
    {
        n.kind = ui::Notice::Kind::problem;
        n.detail = tr ("The update could not be installed ({0}). This version of LYNX SHARE is still installed; details in {1}.",
                       { fromUtf8 (r.detail), logFile.getFullPathName() });
        // (the dmg is gone once its app was staged: the page has it, to install it by hand)
        n.actionText = tr ("Open the release page");
        n.action = [] {
            if (platform::testMode())
                platform::testModeLog (juce::String ("update: open ") + update::releasesPage);
            else
                lynx::openLinkWithSystem (update::releasesPage);
        };
    }
    else if (r.kind == macupdate::SwapResult::Kind::notStarted)
        n.detail = tr ("LYNX SHARE {0} is installed, but it did not open again by itself after the update. Details in {1}.",
                       { fromUtf8 (runningVersion().text()), logFile.getFullPathName() });
    return n;
}

static void afterMacSwap()
{
    if (flavour() != update::Flavour::macos)
        return;
    removeStagedLeftover();
    const auto logFile = platform::settingsFile ("update-swap.log");
    const auto file = macupdate::swapResultFile (logFile);
    if (! file.existsAsFile())
        return;
    // A card in the main window, not a box: LYNX's first start fills the screen, on a Mac as a desktop (Space) of its own, and a
    // box that opens during that change could stay on the desktop before, unseen, while LYNX took no clicks. A second later, so
    // that it lies over the start page and at the window's final size; it stays until it is closed (10 minutes at most)
    juce::Timer::callAfterDelay (1000, [file, logFile] {
        const auto r = macupdate::parseSwapResult (utf8 (file.loadFileAsString()));
        file.deleteFile();
        log ("after start: the app swap left " + fromUtf8 (r.detail));
        if (auto n = macSwapNotice (r, logFile); n.detail.isNotEmpty())
        {
            if (platform::testMode())
                platform::testModeLog ("update: " + n.text + ": " + n.detail);
            ui::notify (std::move (n));
        }
    });
}

void afterStart()
{
    recoverPortable(); // issue #441 (round 193d)
    const auto folder = updateFolder();
    const auto resultFile = folder.getChildFile ("result.txt");
    if (resultFile.existsAsFile())
    {
        const auto values = juce::StringArray::fromLines (resultFile.loadFileAsString());
        juce::String result, detail, version, reason, what;
        for (const auto& line : values)
        {
            if (line.startsWith ("result=")) result = line.fromFirstOccurrenceOf ("=", false, false).trim();
            if (line.startsWith ("detail=")) detail = line.fromFirstOccurrenceOf ("=", false, false).trim();
            if (line.startsWith ("reason=")) reason = line.fromFirstOccurrenceOf ("=", false, false).trim();
            if (line.startsWith ("what=")) what = line.fromFirstOccurrenceOf ("=", false, false).trim();
            if (line.startsWith ("version=")) version = line.fromFirstOccurrenceOf ("=", false, false).trim();
        }
        resultFile.deleteFile();
        const auto installing = folder.getChildFile ("installing.txt");
        // round 190gh (B2): the version it replaced and whether it went back (any line order: round 190hl)
        const auto note = update::parseInstalling (utf8 (installing.loadFileAsString()));
        if (version.isEmpty())
            version = fromUtf8 (note.version);
        const auto from = fromUtf8 (note.from);
        const bool wentBack = note.rollback;
        log ("after start: update result " + result + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        // (round 193d: what the portable helper met)
        if (reason == "running") detail = tr ("{0} is still running: close it and update again", { what });
        if (reason == "held") detail = tr ("another program has {0} open: close it and update again", { what });
        if (reason == "crashed") detail = tr ("the new version did not start, and the version before was put back");
        if (result == "ok")
        {
            justUpdatedFlag() = true;
            auto& c = controller();
            if (const auto replaced = update::parseVersion (utf8 (from)); replaced.valid)
            {
                auto s = loadSettings();
                saveSettings (wentBack ? update::afterRollback (s, replaced) : update::afterUpdate (s, replaced));
            }
            c.rollingBack = wentBack;
            // the release notes come from the cached list when there is one
            const auto list = update::parseReleases (utf8 (cachePath().loadFileAsString()));
            c.release = {};
            const auto installed = version.isNotEmpty() ? update::parseVersion (utf8 (version)) : runningVersion();
            for (const auto& r : list)
                if (update::compare (r.version, installed) == 0)
                    c.release = r;
            if (c.release.tag.empty())
            {
                c.release.version = installed;
                c.release.body = utf8 (folder.getChildFile ("installing-notes.md").loadFileAsString());
            }
            c.setPhase (Phase::updated);
        }
        else
            message (juce::MessageBoxIconType::WarningIcon, tr ("Update"),
                     tr ("The update could not be installed ({0}). This version of LYNX SHARE is still installed; details in {1}.",
                         { detail, folder.getChildFile ("update.log").getFullPathName() }));
    }
    folder.getChildFile ("installing.txt").deleteFile();
    folder.getChildFile ("installing-notes.md").deleteFile();
    afterAppImageUpdate(); // (round 190sr)
    afterMacSwap();
    // the installer and the helper copy of LYNX.exe go (nothing has been downloaded yet in this session)
    for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.exe;*.part;*.tmp;*-windows-x64.zip"))
        f.deleteFile();
    // the helper may still be ending: its copy once more a little later, unless an update of this session needs the folder
    // (a new download is already there by then, and "Install and restart" copies the helper again)
    juce::Timer::callAfterDelay (15000, [folder] {
        const auto phase = controller().phase;
        if (phase == Phase::idle || phase == Phase::checking || phase == Phase::available || phase == Phase::updated
            || phase == Phase::failed || phase == Phase::saved)
            folder.getChildFile ("LYNX-updater.exe").deleteFile();
    });
}

juce::StringArray removeNewerLeftovers (const juce::File& folder, const juce::File& installingTxt)
{
    juce::StringArray removed;
    if (! installingTxt.existsAsFile() || ! folder.isDirectory())
        return removed;
    const auto note = update::parseInstalling (utf8 (installingTxt.loadFileAsString()));
    for (const auto& name : update::entriesNewerThan (update::parseVersion (note.version)))
    {
        const auto entry = folder.getChildFile (fromUtf8 (name));
        if (! entry.exists())
            continue;
        const auto ok = entry.isDirectory() ? entry.deleteRecursively() : entry.deleteFile();
        log ("helper: " + juce::String (ok ? "removed " : "could not remove ") + entry.getFullPathName() + " (newer than " + fromUtf8 (note.version) + ")");
        if (ok)
            removed.add (fromUtf8 (name));
    }
    return removed;
}

#if JUCE_WINDOWS
namespace
{
// The helper's part for the portable build (issue #441, round 193d): the prepared files in, LYNX SHARE started, and the old version
// back when a file can't be replaced or the new version doesn't start. Until it has started, the old files are kept
void swapPortable (const juce::File& folder, const juce::String& project, const juce::File& resultFile)
{
    const auto base = portableupdate::pathOf (folder);
    // (`reason` and `what`: afterStart says the usual ones in the user's language)
    const auto say = [&resultFile] (bool ok, const juce::String& detail, const juce::String& reason = {}, const juce::String& what = {}) {
        log (juce::String ("helper: ") + (ok ? "swapped" : "FAILED") + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        safewrite::replaceWithText (resultFile, "result=" + juce::String (ok ? "ok" : "failed") + "\ndetail=" + detail + "\nreason=" + reason + "\nwhat=" + what + "\n");
    };
    const auto start = [&folder, &project] {
        const auto exe = folder.getChildFile ("LYNX.exe");
        auto command = exe.getFullPathName().quoted() + (juce::File::isAbsolutePath (project) ? " " + project.quoted() + " --new-window" : juce::String());
        STARTUPINFOW si {};
        si.cb = sizeof (si);
        PROCESS_INFORMATION pi {};
        std::wstring line (command.toWideCharPointer());
        if (! CreateProcessW (nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.getFullPathName().toWideCharPointer(), &si, &pi))
            return HANDLE {};
        CloseHandle (pi.hThread);
        return pi.hProcess;
    };
    const auto startAgain = [&start] {
        if (const auto process = start(); process != nullptr)
            CloseHandle (process);
    };
    std::unique_ptr<portable::Lock> lock;
    for (int i = 0; i < 50; ++i)
    {
        lock = std::make_unique<portable::Lock> (base);
        if (lock->held())
            break;
        lock.reset();
        Sleep (200);
    }
    if (lock == nullptr)
    {
        say (false, "another LYNX SHARE window holds " + folder.getChildFile (portable::workFolderName).getFullPathName());
        startAgain();
        return;
    }
    // another window or a plug-in's own process still runs from this folder: 30 s to end by itself, never ended from here
    auto running = runningFrom (folder);
    for (int i = 0; i < 60 && ! running.isEmpty(); ++i)
    {
        Sleep (500);
        running = runningFrom (folder);
    }
    if (! running.isEmpty())
    {
        lock.reset();
        portable::clear (base);
        say (false, "still running: " + running.joinIntoString (", "), "running", running.joinIntoString (", "));
        startAgain();
        return;
    }
    portable::Step step;
   #if LYNX_UPDATER_TEST_KEY
    // (the CI test build only: ends this process after the named step, as a power failure would)
    step = [] (const std::string& what) {
        log ("helper: LYNX-UPDATER-TEST-KEY step: " + fromUtf8 (what));
        if (utf8 (env ("LYNX_UPDATE_TEST_STOP")) == what)
            TerminateProcess (GetCurrentProcess(), 9);
        return true;
    };
   #endif
    const auto r = portable::swapIn (base, step);
    lock.reset();
    if (! r.ok)
    {
        if (r.unchanged)
            portable::clear (base);
        say (false, fromUtf8 (r.error) + (r.unchanged ? "" : "; the next start tries again"),
             r.unchanged && r.error.find ("in use or protected") != std::string::npos ? "held" : "", fromUtf8 (r.file));
        startAgain();
        return;
    }
    say (true, {});
    // it has started once it took the result (afterStart; every version since 0.1.21 does) and has stayed up for 20 s after that
    const auto process = start();
    DWORD code = process == nullptr ? GetLastError() : STILL_ACTIVE;
    bool ended = process == nullptr;
    for (int i = 0, stayed = 0; i < 560 && stayed < 80 && ! ended; ++i)
    {
        ended = WaitForSingleObject (process, 250) == WAIT_OBJECT_0;
        if (! resultFile.existsAsFile())
            ++stayed;
    }
    if (process != nullptr)
    {
        if (ended)
            GetExitCodeProcess (process, &code);
        CloseHandle (process);
    }
    lock = std::make_unique<portable::Lock> (base);
    if (! lock->held() || portable::stateOf (base) != portable::State::finished)
        return; // (it cleared the copies itself, or it already prepares another update)
    if (ended && code != 0)
    {
        const auto back = portable::putBack (base);
        lock.reset();
        if (back.ok)
            portable::clear (base);
        say (false, "the new version did not start (" + juce::String::toHexString ((int) code) + ")" + (back.ok ? "; the previous version was put back" : "; not put back: " + fromUtf8 (back.error)),
             back.ok ? "crashed" : "");
        startAgain();
        return;
    }
    lock.reset();
    if (! ended)
        portable::clear (base); // (closed before the 20 s: the next start clears them)
}
} // namespace
#endif

bool runApplyHelper (const juce::StringArray& args)
{
    const auto at = args.indexOf ("--apply-update");
    if (at < 0)
        return false;
   #if JUCE_WINDOWS
    const juce::File setup (args[at + 1].unquoted()), folder (args[at + 2].unquoted());
    const auto pid = (DWORD) args[at + 3].getLargeIntValue();
    const auto project = args[at + 4].unquoted();
    const auto resultFile = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("result.txt"); // (where setup is too)
    auto finish = [&] (bool ok, const juce::String& detail) {
        log (juce::String ("helper: ") + (ok ? "installed" : "FAILED") + (detail.isNotEmpty() ? " (" + detail + ")" : juce::String()));
        safewrite::replaceWithText (resultFile, "result=" + juce::String (ok ? "ok" : "failed") + "\ndetail=" + detail + "\n");
        // LYNX SHARE starts again (the old one when the installation failed: it shows why)
        const auto exe = folder.getChildFile ("LYNX.exe");
        if (exe.existsAsFile())
            exe.startAsProcess (juce::File::isAbsolutePath (project) ? project.quoted() + " --new-window" : juce::String()); // (round 190xd: never handed over)
    };
    const bool swap = setup.getFileName() == portable::workFolderName; // issue #441 (round 193d): the portable build
    log ("helper: waiting for process " + juce::String ((int) pid) + ", then " + setup.getFullPathName() + " into " + folder.getFullPathName());
    if (! (swap ? setup.isDirectory() : setup.existsAsFile()) || ! folder.isDirectory())
    {
        finish (false, "missing " + (! setup.exists() ? setup.getFullPathName() : folder.getFullPathName()));
        return true;
    }
    if (pid != 0)
        if (auto process = OpenProcess (SYNCHRONIZE, FALSE, pid))
        {
            const auto waited = WaitForSingleObject (process, 120000);
            CloseHandle (process);
            if (waited == WAIT_TIMEOUT)
            {
                finish (false, "LYNX SHARE did not close");
                return true;
            }
        }
    // plugin sandbox / scan child processes of LYNX.exe end a moment later: wait until the exe can be replaced
    const auto exe = folder.getChildFile ("LYNX.exe");
    for (int i = 0; i < 150 && exe.existsAsFile(); ++i)
    {
        auto h = CreateFileW (exe.getFullPathName().toWideCharPointer(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE)
        {
            CloseHandle (h);
            break;
        }
        Sleep (200);
    }
    if (swap)
    {
        swapPortable (folder, project, resultFile);
        return true;
    }
    // Round 191h-C (audit J-updater bbb0dc): the installed version's own entries (installed-files.txt) are copied aside
    // first, so a failed installer (an exit code other than 0, or no end in 10 minutes) leaves the version that was
    // installed, not half of each: what it wrote goes and the copies go back (core/UpdateCheck.h ownedInstallNames).
    // Without room for them (twice their size free) it installs as before, without a way back.
    const auto keep = setup.getSiblingFile ("previous");
    juce::StringArray kept;
    {
        keep.deleteRecursively();
        juce::int64 bytes = 0;
        const auto names = update::ownedInstallNames (utf8 (folder.getChildFile ("installed-files.txt").loadFileAsString()));
        for (const auto& n : names)
        {
            const auto entry = folder.getChildFile (fromUtf8 (n));
            if (entry.isDirectory())
                for (const auto& f : entry.findChildFiles (juce::File::findFiles, true))
                    bytes += f.getSize();
            else if (entry.existsAsFile())
                bytes += entry.getSize();
        }
        if (keep.getParentDirectory().getBytesFreeOnVolume() < 2 * bytes + (64 << 20))
            log ("helper: " + juce::String (bytes >> 20) + " MB to keep aside and not enough free space: installing without a way back");
        else if (keep.createDirectory())
        {
            for (const auto& n : names)
            {
                const auto entry = folder.getChildFile (fromUtf8 (n));
                if (! entry.exists())
                    continue;
                const auto to = keep.getChildFile (fromUtf8 (n));
                if (! (entry.isDirectory() ? entry.copyDirectoryTo (to) : entry.copyFileTo (to)))
                {
                    log ("helper: could not keep " + entry.getFullPathName() + " aside: installing without a way back");
                    keep.deleteRecursively();
                    kept.clear();
                    break;
                }
                kept.add (fromUtf8 (n));
            }
            if (kept.size() > 0)
                log ("helper: kept aside in " + keep.getFullPathName() + ": " + kept.joinIntoString (", "));
        }
    }
    // the failed installer's entries (its own list's and ours) go, the kept copies come back; true when all of them did
    auto restore = [&] {
        if (kept.isEmpty())
            return false;
        juce::StringArray names (kept);
        for (const auto& n : update::ownedInstallNames (utf8 (folder.getChildFile ("installed-files.txt").loadFileAsString())))
            names.addIfNotAlreadyThere (fromUtf8 (n));
        bool ok = true;
        for (const auto& n : names)
            if (const auto entry = folder.getChildFile (n); entry.exists())
                ok = (entry.isDirectory() ? entry.deleteRecursively() : entry.deleteFile()) && ok;
        for (const auto& n : kept)
        {
            const auto from = keep.getChildFile (n), to = folder.getChildFile (n);
            ok = (from.isDirectory() ? from.copyDirectoryTo (to) : from.copyFileTo (to)) && ok;
        }
        log ("helper: " + juce::String (ok ? "put back the previous version: " : "could not put back all of the previous version: ") + kept.joinIntoString (", "));
        if (ok)
            keep.deleteRecursively();
        return ok;
    };
    // NSIS: /S silent, /D=<folder> last and unquoted (it may contain spaces)
    auto command = "\"" + setup.getFullPathName() + "\" /S /D=" + folder.getFullPathName();
    STARTUPINFOW si {};
    si.cb = sizeof (si);
    PROCESS_INFORMATION pi {};
    std::wstring line (command.toWideCharPointer());
    if (! CreateProcessW (nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
    {
        const auto error = (int) GetLastError();
        keep.deleteRecursively(); // (nothing was changed)
        finish (false, "can't start the installer (error " + juce::String (error) + ")");
        return true;
    }
    const auto waited = WaitForSingleObject (pi.hProcess, 600000);
    if (waited == WAIT_TIMEOUT) // (round 191h-C: ended before the folder is put back)
    {
        TerminateProcess (pi.hProcess, 1);
        WaitForSingleObject (pi.hProcess, 10000);
    }
    DWORD code = 1;
    GetExitCodeProcess (pi.hProcess, &code);
    CloseHandle (pi.hThread);
    CloseHandle (pi.hProcess);
    const auto back = [&] { return restore() ? juce::String ("; the previous version was put back") : juce::String(); };
    if (waited == WAIT_TIMEOUT)
        finish (false, "the installer did not finish" + back());
    else
    {
        // round 190nr: an older version's installer leaves what newer versions added (0.1.29 kept 0.1.30's licenses\)
        if (code == 0)
        {
            removeNewerLeftovers (folder, setup.getSiblingFile ("installing.txt"));
            keep.deleteRecursively();
            finish (true, {});
        }
        else
            finish (false, "installer exit code " + juce::String ((int) code) + back());
    }
   #else
    juce::ignoreUnused (at);
   #endif
    return true;
}

// ================================================================================================================
// the bar
// ================================================================================================================
UpdateBar::UpdateBar()
{
    message.setFont (theme::font (theme::type::body));
    message.setColour (juce::Label::textColourId, theme::colour::textPrimary);
    message.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (message);
    for (auto* b : { &notesButton, &updateButton, &otherButton })
        addChildComponent (*b);
    updateButton.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
    updateButton.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);

    juce::Path cross;
    cross.startNewSubPath (0, 0);
    cross.lineTo (10, 10);
    cross.startNewSubPath (10, 0);
    cross.lineTo (0, 10);
    juce::DrawablePath normal, over;
    // ✕: two strokes in the bar's text colours (normal and hover share them). JUCE's default FillType() is opaque
    // black, which fills this open path as a dark blob; the Flatpak notice keeps the strokes only, while the native
    // bar keeps the fill it has always drawn
   #if JUCE_LINUX
    const auto crossFill = flatpak::running() ? juce::FillType (juce::Colours::transparentBlack) : juce::FillType();
   #else
    const auto crossFill = juce::FillType();
   #endif
    normal.setPath (cross);
    normal.setStrokeType (juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    normal.setFill (crossFill);
    normal.setStrokeFill (theme::colour::textSecondary);
    over.setPath (cross);
    over.setStrokeType (juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    over.setFill (crossFill);
    over.setStrokeFill (theme::colour::textPrimary);
    closeButton.setImages (&normal, &over, &over);
    closeButton.setEdgeIndent (8);
    addAndMakeVisible (closeButton);

    notesButton.onClick = [] { showReleaseNotes(); };
    updateButton.onClick = [this] {
        if (flatpakNotice().shown()) // "Install update": the portal installs it and LYNX SHARE keeps running
        {
            installFlatpakUpdate (*this);
            return;
        }
        auto& c = controller();
        if (c.phase == Phase::available || c.phase == Phase::failed)
            startUpdate();
        else if (c.phase == Phase::ready)
            readyAction();
    };
    otherButton.onClick = [] {
        auto& c = controller();
        if (c.phase == Phase::downloading || c.phase == Phase::working)
            c.stop();
        else if (c.phase == Phase::saved)
            c.result.revealToUser();
        else if (c.phase == Phase::failed)
            lynx::openLinkWithSystem (releasePage (c.release));
        else if (c.phase == Phase::updated)
            askToDeleteOldCopy(); // (round 190sr)
        else if (c.phase == Phase::available) // round 190xd: "Skip this version", its own button
            skipOfferedVersion();
    };
    // Round 190xd (audit W6 J-updater: 27 machines stayed on a crashing 0.1.33 two days after 0.1.34; the ✕, whose tooltip
    // said "Hide", skipped the version for good): ✕ hides the bar until LYNX starts again; skipping a version is the bar's
    // own "Skip this version" button.
    closeButton.onClick = [] {
        if (auto& n = flatpakNotice(); n.shown())
        {
            // Flatpak's notice: ✕ hides this state and commit for this session only (a later one shows again)
            n.dismissed.insert ({ n.state, n.commit });
            controller().sendChangeMessage();
            return;
        }
        auto& c = controller();
        if (c.phase == Phase::available)
            log ("bar hidden until the next start (" + versionText (c.release) + ")");
        c.hidden = true;
        c.sendChangeMessage();
    };
    controller().addChangeListener (this);
    setVisible (false);
    refresh();
}

UpdateBar::~UpdateBar()
{
    if (auto& p = instancePtr(); p != nullptr)
        p->removeChangeListener (this);
}

void UpdateBar::changeListenerCallback (juce::ChangeBroadcaster*) { refresh(); }

void UpdateBar::refresh()
{
    auto& c = controller();
    const auto v = versionText (c.release);
    bool show = ! c.hidden;
    notesButton.setVisible (false);
    updateButton.setVisible (false);
    otherButton.setVisible (false);
    closeButton.setVisible (true);
    closeButton.setTooltip (tr ("Hide"));
    progress = -1.0f;
    message.setTooltip ({}); // (the native bar has none)
    const bool installer = update::methodFor (flavour()) == update::Method::runInstaller;
    switch (c.phase)
    {
        case Phase::available:
            text = tr ("LYNX SHARE {0} is available", { v });
            notesButton.setButtonText (tr ("What's new"));
            notesButton.setVisible (true);
            updateButton.setButtonText (update::methodFor (flavour()) == update::Method::openPage ? tr ("Download...") : tr ("Update"));
            updateButton.setVisible (true);
            otherButton.setButtonText (tr ("Skip this version"));
            otherButton.setVisible (true);
            closeButton.setTooltip (tr ("Hide until LYNX SHARE starts again"));
            break;
        case Phase::downloading:
            progress = c.progress.load();
            if (c.rollingBack) // (round 190gh)
                text = progress >= 0.0f ? tr ("Going back to LYNX SHARE {0}: downloading... {1}%", { v, juce::String (juce::roundToInt (progress * 100.0f)) })
                                        : tr ("Going back to LYNX SHARE {0}: downloading...", { v });
            else
                text = progress >= 0.0f ? tr ("Downloading LYNX SHARE {0}... {1}%", { v, juce::String (juce::roundToInt (progress * 100.0f)) })
                                        : tr ("Downloading LYNX SHARE {0}...", { v });
            otherButton.setButtonText (tr ("Cancel"));
            otherButton.setVisible (true);
            closeButton.setVisible (false);
            break;
        case Phase::working:
            text = flavour() == update::Flavour::macos || flavour() == update::Flavour::windowsPortable ? tr ("Preparing LYNX SHARE {0} to install...", { v }) // (issue #441)
                                                       : tr ("Updating the AppImage to LYNX SHARE {0}...", { v });
            otherButton.setButtonText (tr ("Cancel"));
            otherButton.setVisible (true);
            closeButton.setVisible (false);
            break;
        case Phase::ready:
            if (c.rollingBack) // (round 190gh)
                text = installer ? tr ("The earlier LYNX SHARE {0} is downloaded and ready to install", { v }) : tr ("The earlier LYNX SHARE {0} is ready", { v });
            else
                text = installer ? tr ("LYNX SHARE {0} is downloaded and ready to install", { v }) : tr ("LYNX SHARE {0} is ready", { v });
            notesButton.setButtonText (tr ("What's new"));
            notesButton.setVisible (! c.rollingBack);
            // issue #576: the AppImage could not take the old one's place, so a menu entry still starts the old version
            if (const auto current = appImageFile(); flavour() == update::Flavour::linuxAppImage && current != juce::File() && c.result != current)
            {
                text = tr ("LYNX SHARE {0} is in {1}. The old file could not be replaced.", { v, c.result.getParentDirectory().getFullPathName() });
                message.setTooltip (tr ("LYNX SHARE can't change files in {0}. Your menu entry still starts the old version: move the new file there yourself, or start it from {1}.",
                                        { current.getParentDirectory().getFullPathName(), c.result.getFullPathName() }));
            }
            updateButton.setButtonText (installer ? tr ("Install and restart") : tr ("Restart now"));
            updateButton.setVisible (true);
            break;
        case Phase::saved:
            text = c.folderReadOnly ? tr ("LYNX SHARE can't change its own folder, so {0} was saved to {1}", { v, c.result.getParentDirectory().getFullPathName() })
                                    : tr ("LYNX SHARE {0} was saved to {1}", { v, c.result.getParentDirectory().getFullPathName() });
            otherButton.setButtonText (tr ("Show in folder"));
            otherButton.setVisible (true);
            break;
        case Phase::failed:
            text = tr ("The update failed: {0}", { c.error });
            updateButton.setButtonText (tr ("Try again"));
            updateButton.setVisible (true);
            otherButton.setButtonText (tr ("Open the release page"));
            otherButton.setVisible (true);
            break;
        case Phase::updated:
            text = c.rollingBack ? tr ("LYNX SHARE went back to {0}. Help > Check for updates... offers the newer version again.", { v })
                                 : tr ("LYNX SHARE was updated to {0}", { v });
            if (c.oldName != juce::File()) // issue #576: said once, right after the update
            {
                if (! c.rollingBack)
                    text = tr ("LYNX SHARE was updated to {0}. Its file is still called {1}.", { v, c.oldName.getFileName() });
                message.setTooltip (tr ("The new version took the old file's place and name, so your menu entry and shortcuts start it. You can rename the file yourself: {0}",
                                        { c.oldName.getFullPathName() }));
            }
            notesButton.setButtonText (tr ("What's new"));
            notesButton.setVisible (! c.release.body.empty() && ! c.rollingBack);
            // round 190sr: after an AppImage update, the old copy (asks first)
            otherButton.setButtonText (tr ("Delete the old copy..."));
            otherButton.setVisible (c.oldCopy != juce::File());
            break;
        case Phase::idle:
        case Phase::checking: show = false; break;
    }
    // the Flatpak's own notice stands instead of the native one (in the Flatpak the native phases never run: no
    // check, no download, nothing that restarts or quits LYNX SHARE; ✕ only hides, and only for this session)
    if (const auto& f = flatpakNotice(); f.shown())
    {
        using State = FlatpakNotice::State;
        notesButton.setVisible (false);
        updateButton.setVisible (false);
        otherButton.setVisible (false);
        closeButton.setVisible (true);
        show = true;
        progress = -1.0f;
        switch (f.state)
        {
            case State::available:
                text = tr ("Flatpak has an update for LYNX SHARE.");
                updateButton.setButtonText (tr ("Install update"));
                updateButton.setVisible (true);
                break;
            case State::installing:
                text = f.percent >= 0 ? tr ("Installing the update: {0}%. You can keep working.", { juce::String (f.percent) })
                                      : tr ("Installing the update. You can keep working.");
                progress = f.percent >= 0 ? (float) f.percent / 100.0f : -1.0f; // (unknown: no bar)
                closeButton.setVisible (false); // (no Cancel, and no way to lose the notice mid-install)
                break;
            case State::installed:
                text = tr ("The update is installed. Restart LYNX SHARE when you're ready.");
                break;
            case State::nothingInstalled:
                text = tr ("No update was installed. If you updated LYNX SHARE separately, restart when you're ready.");
                break;
            case State::fallback:
                text = tr ("Use your software center or run flatpak update com.lynx_share.LYNX.");
                break;
            case State::hidden: break;
        }
        message.setTooltip (text); // (the bar is narrow: the whole sentence stays readable)
    }
    message.setText (text, juce::dontSendNotification);
    resized();
    repaint();
    if (show != isVisible())
    {
        setVisible (show);
        if (onVisibilityChanged)
            onVisibilityChanged();
    }
}

void UpdateBar::showForSnapshot (int state)
{
    auto& c = controller();
    c.release = {};
    c.release.version = update::parseVersion ("0.1.22-alpha");
    c.release.body = "## New\n- The Update button";
    c.result = downloadsFolder().getChildFile ("LYNX-0.1.22-alpha-windows-x64.zip");
    c.error = tr ("the download is damaged (its checksum does not match): try the update again");
    c.progress = 0.42f;
    c.rollingBack = state == 4 || state == 5; // (round 190gh: going back, downloading; went back)
    if (c.rollingBack)
        c.release.version = update::parseVersion ("0.1.27");
    // (round 190sr: 6 = updated AppImage with its old copy on disk; issue #576: 7 = its file name has the old version)
    c.oldCopy = state == 6 || state == 7 ? downloadsFolder().getChildFile ("LYNX-0.1.21-alpha-x86_64.AppImage.old") : juce::File();
    c.oldName = state == 7 ? downloadsFolder().getChildFile ("LYNX-0.1.21-alpha-x86_64.AppImage") : juce::File();
    c.phase = state == 1 || state == 4 ? Phase::downloading : state == 2 ? Phase::failed : state == 3 ? Phase::ready : state >= 5 && state <= 7 ? Phase::updated
              : state == 8 ? Phase::working : state == 9 ? Phase::saved : state == -1 ? Phase::idle : Phase::available;
    c.folderReadOnly = state == 9; // (round 193d)
    c.hidden = false;
    refresh();
}

void UpdateBar::paint (juce::Graphics& g)
{
    g.fillAll (theme::colour::bg3);
    g.setColour (theme::colour::accent);
    g.fillRect (0, 0, 3, getHeight());
    g.setColour (theme::colour::border);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
    if (progress >= 0.0f)
    {
        g.setColour (theme::colour::accent);
        g.fillRect (0.0f, (float) getHeight() - 2.0f, (float) getWidth() * progress, 2.0f);
    }
}

void UpdateBar::resized()
{
    auto r = getLocalBounds().reduced (0, 4).withTrimmedLeft (12).withTrimmedRight (4);
    if (closeButton.isVisible())
        closeButton.setBounds (r.removeFromRight (r.getHeight() + 4));
    auto place = [&r] (juce::TextButton& b) {
        if (! b.isVisible())
            return;
        const auto w = juce::jmax (70, b.getBestWidthForHeight (r.getHeight()) + 8);
        b.setBounds (r.removeFromRight (w));
        r.removeFromRight (6);
    };
    place (updateButton);
    place (otherButton);
    place (notesButton);
    message.setBounds (r);
}

// ================================================================================================================
// the release notes window
// ================================================================================================================
namespace
{
// The release notes as one laid-out AttributedString (a 45 KB release body inserted run by run into a TextEditor took
// seconds on Windows: each insert re-lays the whole text out). Laid out again only when the width changes.
class NotesText final : public juce::Component
{
public:
    explicit NotesText (const std::vector<update::NoteLine>& lines)
    {
        using K = update::NoteLine::Kind;
        text.setWordWrap (juce::AttributedString::byWord);
        text.setLineSpacing (2.0f);
        auto add = [this] (const juce::String& s, const juce::Font& font, juce::Colour colour) { text.append (s, font, colour); };
        if (lines.empty())
            add (tr ("This release has no release notes."), theme::font (theme::type::body), theme::colour::textSecondary);
        for (const auto& l : lines)
        {
            const auto t = lynx::utf8text::toJuce (l.text);
            switch (l.kind)
            {
                case K::heading:
                    add (t + "\n", theme::font (l.level <= 1 ? theme::type::title + 3.0f : l.level == 2 ? theme::type::title + 1.0f : theme::type::body + 1.0f, true),
                         l.level <= 2 ? theme::colour::accent : theme::colour::textPrimary);
                    break;
                case K::bullet:
                    add (juce::String::repeatedString ("      ", l.level) + juce::String::fromUTF8 ("\xE2\x80\xA2  ") + t + "\n", theme::font (theme::type::body),
                         theme::colour::textPrimary);
                    break;
                case K::text: add (t + "\n", theme::font (theme::type::body), theme::colour::textSecondary); break;
                case K::blank: add ("\n", theme::font (theme::type::small), theme::colour::textSecondary); break;
            }
        }
    }

    // lays the text out for `width` and takes the height it needs
    void fitWidth (int width)
    {
        if (width == laidOutWidth)
            return;
        laidOutWidth = width;
        layout.createLayout (text, (float) juce::jmax (100, width - 2 * margin));
        setSize (width, (int) std::ceil (layout.getHeight()) + 2 * margin);
    }

    void paint (juce::Graphics& g) override { layout.draw (g, getLocalBounds().reduced (margin).toFloat()); }

private:
    static constexpr int margin = 12;
    juce::AttributedString text;
    juce::TextLayout layout;
    int laidOutWidth = -1;
};

class NotesPanel final : public juce::Component
{
public:
    explicit NotesPanel (const update::Release& r) : notes (update::releaseNotes (r.body))
    {
        viewport.setViewedComponent (&notes, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (10);
        addAndMakeVisible (viewport);

        page = releasePage (r);
        githubButton.setButtonText (tr ("Open on GitHub"));
        githubButton.onClick = [this] { lynx::openLinkWithSystem (page); };
        closeButton.setButtonText (tr ("Close"));
        closeButton.onClick = [this] {
            if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                w->exitModalState (0); // (launchAsync: deleted when dismissed)
        };
        const auto canUpdate = controller().phase == Phase::available && update::methodFor (flavour()) != update::Method::none;
        updateButton.setButtonText (update::methodFor (flavour()) == update::Method::openPage ? tr ("Download...") : tr ("Update"));
        ui::dialog::styleButton (updateButton, true);
        updateButton.onClick = [this] {
            startUpdate();
            closeButton.triggerClick();
        };
        updateButton.setVisible (canUpdate);
        for (auto* b : { &githubButton, &closeButton })
            addAndMakeVisible (*b);
        addChildComponent (updateButton);
        setSize (680, 540);
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintFrameUnderBar (g, getLocalBounds()); // (round 190oo, WG-6; issue #562: named by its title bar)
        g.setColour (theme::colour::bg1);
        g.fillRect (viewport.getBounds());
        g.setColour (theme::colour::border);
        g.drawRect (viewport.getBounds().expanded (1));
    }

    void resized() override
    {
        auto r = ui::dialog::bodyUnderBar (getLocalBounds()).reduced (16);
        auto buttons = r.removeFromBottom (30);
        r.removeFromBottom (12);
        viewport.setBounds (r.reduced (1));
        notes.fitWidth (viewport.getMaximumVisibleWidth());
        // (WG-6: LYNX's one order: Open on GitHub on the left; Close, then Update in the accent at the far right)
        if (updateButton.isVisible())
        {
            updateButton.setBounds (buttons.removeFromRight (120));
            buttons.removeFromRight (8);
        }
        closeButton.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (8);
        githubButton.setBounds (buttons.removeFromLeft (150));
    }

private:
    NotesText notes;
    juce::Viewport viewport;
    juce::TextButton githubButton, closeButton, updateButton;
    juce::String page;
};
} // namespace

void showReleaseNotes()
{
    const auto& release = controller().release;
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (fitContentToScreen (std::make_unique<NotesPanel> (release)).release());
    options.dialogTitle = tr ("What's new in LYNX SHARE {0}", { versionText (release) });
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = true;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = options.launchAsync())
    {
        dialog->setResizeLimits (420, 320, 1600, 1400);
        keepAboveMainWindow (*dialog);
    }
}

std::unique_ptr<juce::Component> makeReleaseNotesForSnapshot()
{
    update::Release r;
    r.name = "LYNX SHARE 0.1.22-alpha";
    r.version = update::parseVersion ("0.1.22-alpha");
    r.body = "## New\n- **In-app updates**: a bar shows when a new version is out; *Update* installs it.\n"
             "  - Windows installer: downloads, checks and installs it, then restarts.\n- Help › Check for updates...\n\n"
             "## Fixes\n- The [Mixer](https://lynx-share.com) keeps its layout.\n\nThanks to everyone who reported a bug!";
    controller().release = r;
    controller().phase = Phase::available;
    return std::make_unique<NotesPanel> (r);
}
} // namespace lynx::updater
