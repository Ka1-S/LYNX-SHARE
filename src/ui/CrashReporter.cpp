#include "core/ReportFacts.h"
#include "core/Offline.h"
#include "platform/FileTypes.h" // (round 191t: openWithSystem)
#include "engine/SafeJson.h" // round 190wx: depth-checked JSON (G-1)
#include "engine/SafeWrite.h"
#include "engine/FileSort.h"
#include "ui/CrashReporter.h"

#include <atomic>
#include <cmath>
#include <mutex>
#include <optional>

#include "core/SandboxOffer.h"
#include "platform/CrashGuard.h"
#include "platform/Paths.h"
#include "engine/PluginHost.h"
#include "engine/PluginSandbox.h"
#include "ui/DialogFrame.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/ImageReadback.h"
#include "ui/SettingsPages.h"
#include "ui/Theme.h"
#include "ui/Updater.h"
#include "ui/WindowOwner.h"

#if __has_include("lynx_build.h")
 #include "lynx_build.h" // LYNX_GIT_COMMIT (written by the build)
#endif
#ifndef LYNX_GIT_COMMIT
 #define LYNX_GIT_COMMIT ""
#endif

namespace lynx::crashreporter
{
namespace cr = crashreport;

namespace
{
juce::File reportsFolder() { return platform::settingsFile ("crash-reports"); }
juce::File pendingFolder() { return reportsFolder().getChildFile ("pending"); }
juce::File consentFile() { return platform::settingsFile ("crash-reports.txt"); }

std::string utf8 (const juce::String& s) { return s.toStdString(); }
juce::String fromUtf8 (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }
} // namespace

cr::Consent consent()
{
    return cr::parseConsent (utf8 (safewrite::loadTextLatest (consentFile())));
}

void setConsent (cr::Consent c)
{
    safewrite::saveSetting (consentFile(), cr::consentName (c), true);
}

// ================================================================================================================
// the session file
// ================================================================================================================
juce::String Session::kind() const
{
    if (crashFile.existsAsFile())
        return "crash";
    if (hangFile != juce::File())
        // (issue #32, round 174a: the UI thread was inside Windows' fatal-error report — the process was dying)
        return crashreport::hangIsFatalReport (hangFile.loadFileAsString().toStdString()) ? "crash" : "hang";
    return "unclean";
}

Session parseSession (const juce::String& text)
{
    Session s;
    const auto autosave = platform::settingsFile ("autosave");
    for (const auto& line : juce::StringArray::fromLines (text))
    {
        if (line.startsWith ("step="))
            s.steps.add (line.fromFirstOccurrenceOf ("=", false, false));
        else if (line.startsWith ("plugin="))
            s.plugins.add (line.fromFirstOccurrenceOf ("=", false, false));
        else if (line.startsWith ("info."))
            s.info.set (line.fromFirstOccurrenceOf (".", false, false).upToFirstOccurrenceOf ("=", false, false),
                        line.fromFirstOccurrenceOf ("=", false, false));
        else if (line.startsWith ("version="))
            s.version = line.fromFirstOccurrenceOf ("=", false, false);
    }
    // the crash / hang file the steps name ("crashed: backtrace in autosave\crash ….txt", "UI not responding: stack in
    // autosave\hang ….txt"); the newest counts
    for (const auto& step : s.steps)
    {
        const auto body = step.fromFirstOccurrenceOf (" ", false, false);
        const auto text = utf8 (body);
        for (const auto* marker : { "backtrace in ", "stack in " })
            if (const auto [at, length] = crashreport::findInAutosave (text, marker); at != std::string::npos)
            {
                const auto file = autosave.getChildFile (fromUtf8 (text.substr (at + length)).trim());
                (juce::String (marker).startsWith ("backtrace") ? s.crashFile : s.hangFile) = file;
            }
        if (const auto editor = crashreport::parseEditorCrashStep (utf8 (body)); ! editor.plugin.empty())
        {
            s.editorCrashPlugin = fromUtf8 (editor.plugin);
            s.editorCrashFile = editor.traceFile.empty() ? juce::File() : autosave.getChildFile (fromUtf8 (editor.traceFile));
        }
        if (body.startsWith ("UI responding again"))
            s.hangFile = juce::File(); // the freeze ended by itself: not what closed LYNX
    }
    return s;
}

// ================================================================================================================
// this computer's facts
// ================================================================================================================
namespace
{
juce::String osVersion()
{
   #if JUCE_WINDOWS
    const juce::String key = "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\";
    const auto display = juce::WindowsRegistry::getValue (key + "DisplayVersion");
    const auto build = juce::WindowsRegistry::getValue (key + "CurrentBuild");
    const auto ubr = juce::WindowsRegistry::getValue (key + "UBR");
    return (display.isNotEmpty() ? display + " " : juce::String()) + "(build " + build + (ubr.isNotEmpty() ? "." + ubr : juce::String()) + ")";
   #elif JUCE_LINUX || JUCE_BSD
    juce::String pretty;
    for (const auto& line : juce::StringArray::fromLines (juce::File ("/etc/os-release").loadFileAsString()))
        if (line.startsWith ("PRETTY_NAME="))
            pretty = line.fromFirstOccurrenceOf ("=", false, false).unquoted();
    const auto kernel = juce::File ("/proc/sys/kernel/osrelease").loadFileAsString().trim();
    const auto session = juce::SystemStats::getEnvironmentVariable ("XDG_SESSION_TYPE", {});
    return pretty + (kernel.isNotEmpty() ? ", kernel " + kernel : juce::String()) + (session.isNotEmpty() ? ", " + session : juce::String())
         + (juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {}).isNotEmpty() ? ", AppImage" : juce::String());
   #else
    return {};
   #endif
}

std::vector<cr::Gpu> gpus()
{
    std::vector<cr::Gpu> list;
   #if JUCE_WINDOWS
    // the display adapters' class key: name and driver version of each (no extra API, readable by every user)
    const juce::String base = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}\\";
    for (int i = 0; i < 16; ++i)
    {
        const auto key = base + juce::String (i).paddedLeft ('0', 4) + "\\";
        const auto name = juce::WindowsRegistry::getValue (key + "DriverDesc");
        if (name.isEmpty())
            continue;
        list.push_back ({ utf8 (name), utf8 (juce::WindowsRegistry::getValue (key + "DriverVersion")) });
    }
   #elif JUCE_LINUX || JUCE_BSD
    for (const auto& card : juce::File ("/sys/class/drm").findChildFiles (juce::File::findDirectories, false, "card?"))
    {
        const auto device = card.getChildFile ("device");
        const auto ids = device.getChildFile ("vendor").loadFileAsString().trim() + ":" + device.getChildFile ("device").loadFileAsString().trim();
        const auto driver = device.getChildFile ("driver").getLinkedTarget().getFileName();
        list.push_back ({ utf8 ("PCI " + ids), utf8 (driver) });
    }
    if (const auto nv = juce::File ("/proc/driver/nvidia/version").loadFileAsString(); nv.isNotEmpty())
        list.push_back ({ "NVIDIA", utf8 (juce::StringArray::fromLines (nv)[0].trim()) });
   #endif
    return list;
}

juce::String describeDevice (juce::AudioDeviceManager& devices)
{
    if (auto* device = devices.getCurrentAudioDevice())
        return device->getTypeName() + " | " + device->getName() + " | " + juce::String ((int) device->getCurrentSampleRate()) + " | "
             + juce::String (device->getCurrentBufferSizeSamples());
    return "none";
}

juce::String nowIso() { return juce::Time::getCurrentTime().toISO8601 (true); }

juce::String newId()
{
    juce::Random random; // (seeded from the system's entropy)
    std::uint8_t bytes[16];
    for (auto& b : bytes)
        b = (std::uint8_t) random.nextInt (256);
    const juce::Uuid uuid;
    for (int i = 0; i < 16; ++i)
        bytes[i] ^= uuid.getRawData()[i]; // two sources: nothing predictable even if one is weak
    return fromUtf8 (cr::formatUuid (bytes));
}
} // namespace

cr::Anonymiser makeAnonymiser (bool keepFileNames)
{
    cr::Anonymiser a;
    for (const auto& n : { juce::SystemStats::getLogonName(), juce::SystemStats::getFullUserName(),
                           juce::SystemStats::getEnvironmentVariable ("USERNAME", {}), juce::SystemStats::getEnvironmentVariable ("USER", {}) })
        if (n.trim().isNotEmpty())
            a.userNames.push_back (utf8 (n.trim()));
    for (const auto& h : { juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName(),
                           juce::SystemStats::getEnvironmentVariable ("USERPROFILE", {}), juce::SystemStats::getEnvironmentVariable ("HOME", {}) })
        if (h.isNotEmpty())
            a.homeDirs.push_back (utf8 (h));
    for (const auto& m : { juce::SystemStats::getComputerName(), juce::SystemStats::getEnvironmentVariable ("COMPUTERNAME", {}) })
        if (m.trim().isNotEmpty())
            a.machineNames.push_back (utf8 (m.trim()));
    a.keepFileNames = keepFileNames;
    return a;
}

cr::ReportInput makeInput (const Session& session, const juce::String& kind, juce::AudioDeviceManager* devices)
{
    cr::ReportInput in;
    in.id = utf8 (newId());
    in.kind = utf8 (kind);
    in.created = utf8 (nowIso());
    in.version = utf8 (session.version.isNotEmpty() && kind != "manual" ? session.version : juce::String (JUCE_APPLICATION_VERSION_STRING));
   #if JUCE_DEBUG
    in.build = "debug";
   #else
    in.build = "release";
   #endif
   #if JUCE_WINDOWS
    in.build += " windows-x64";
   #elif JUCE_MAC && JUCE_ARM
    in.build += " macos-arm64";
   #elif JUCE_MAC
    in.build += " macos-x64";
   #elif JUCE_ARM
    in.build += " linux-arm64";
   #else
    in.build += " linux-x64";
   #endif
    in.commit = LYNX_GIT_COMMIT;
    in.language = utf8 (i18n::current());
    // round 190xd: how this install is updated (the reports could not tell a Store install from a portable zip, nor
    // whether the user had skipped the version that fixed the crash)
    in.flavour = update::flavourId (updater::flavour());
    in.updateCheck = ! updater::offered() ? "store" : updater::automatic() ? "auto" : "off";
    in.updateSkipped = utf8 (updater::skippedVersion());
    in.startMode = utf8 (session.info["startMode"]); // (round 190yi, S9; empty for an older LYNX's session)
    in.os = utf8 (juce::SystemStats::getOperatingSystemName());
    in.osVersion = utf8 (osVersion());
    in.cpu = utf8 (juce::SystemStats::getCpuModel().trim());
    in.cpuCores = juce::SystemStats::getNumCpus();
    in.memoryMb = juce::SystemStats::getMemorySizeInMegabytes();
    in.gpus = gpus();
    if (juce::MessageManager::existsAndIsCurrentThread())
        for (const auto& d : juce::Desktop::getInstance().getDisplays().displays)
            in.screens.push_back ({ d.totalArea.getWidth(), d.totalArea.getHeight(), d.scale });

    // the audio device of that session (as its file recorded it), else the one open now
    auto audio = session.info["audio"];
    if (audio.isEmpty() && devices != nullptr)
        audio = describeDevice (*devices);
    if (const auto parts = juce::StringArray::fromTokens (audio, "|", ""); parts.size() >= 4)
    {
        in.audioDriver = utf8 (parts[0].trim());
        in.audioDevice = utf8 (parts[1].trim());
        in.sampleRate = parts[2].trim().getDoubleValue();
        in.bufferSize = parts[3].trim().getIntValue();
    }

    if (session.crashFile.existsAsFile())
    {
        in.crashFile = utf8 (session.crashFile.getFileName());
        in.crashText = utf8 (session.crashFile.loadFileAsString());
    }
    else if (session.editorCrashFile.existsAsFile())
    {
        // (issue #32: no crash file, but a plugin editor's fault was caught earlier in the session: its trace)
        in.crashFile = utf8 (session.editorCrashFile.getFileName());
        in.crashText = utf8 (session.editorCrashFile.loadFileAsString());
    }
    if (session.hangFile.existsAsFile())
    {
        in.hangFile = utf8 (session.hangFile.getFileName());
        in.hangText = utf8 (session.hangFile.loadFileAsString());
    }
    for (const auto& step : session.steps)
        if (! reportfacts::leaveOut (utf8 (step))) // (round 192a: core/ReportFacts.h)
            in.steps.push_back (utf8 (step));
    for (const auto& p : session.plugins)
    {
        const auto f = juce::StringArray::fromTokens (p, "|", "");
        in.plugins.push_back ({ utf8 (f[0]), utf8 (f[1]), utf8 (f[2] + (f.size() > 4 && f[4].isNotEmpty() ? " (" + f[4] + ")" : juce::String())), utf8 (f[3]) });
    }
    in.settings = { { "gpuRendering", gpuRenderingEnabled() }, { "pluginSandbox", pluginSandboxEnabled() }, { "pluginSubstitutes", pluginSubstitutesEnabled() } };
    // (round 190bm: what really draws the main window now, and whether the Playlist's / Mixer's cached pictures are on)
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        auto byCpu = false; // (plugin windows are always drawn by the CPU: not counted)
        for (int i = juce::TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
            if (auto* window = juce::TopLevelWindow::getTopLevelWindow (i); window != nullptr && ! window->getProperties()["lynxGdi"])
                byCpu = byCpu || ui::windowDrawnByCpu (*window);
        in.settings.push_back ({ "windowDrawnByCpu", byCpu });
    }
    for (const auto& [name, variable] : { std::pair<const char*, const char*> { "playlistPicture", "LYNX_PLAYLIST_CACHE" }, { "mixerPicture", "LYNX_MIXER_CACHE" } })
    {
        const auto* v = std::getenv (variable);
        in.settings.push_back ({ name, v == nullptr || juce::String (v) != "0" });
    }
    return in;
}

juce::String buildJson (const cr::ReportInput& input, bool keepFileNames)
{
    return fromUtf8 (cr::buildJson (input, makeAnonymiser (keepFileNames)));
}

juce::String githubUrl (const cr::ReportInput& in)
{
    const auto an = makeAnonymiser (false);
    const auto a = [&] (const std::string& s) { return an.apply (s); };
    cr::IssueFields f;
    f.version = in.version;
    f.os = cr::githubOsOption (in.os, in.build.find ("arm64") != std::string::npos ? "arm64" : "x64",
                               juce::SystemStats::getEnvironmentVariable ("APPIMAGE", {}).isNotEmpty());
    std::string details = in.os + " " + in.osVersion + ", " + in.cpu;
    for (const auto& g : in.gpus)
        details += ", " + g.name + (g.driver.empty() ? "" : " (" + g.driver + ")");
    for (const auto& s : in.screens)
        details += ", " + std::to_string ((int) std::lround (s.scale * 100.0)) + " %";
    f.osDetails = a (details);
    if (! in.audioDriver.empty())
        f.audio = a (in.audioDriver + " / " + in.audioDevice + ", " + std::to_string ((int) in.sampleRate) + " Hz, " + std::to_string (in.bufferSize) + " samples");
    f.kind = cr::githubKindOption (in.kind);
    const auto last = in.steps.empty() ? std::string() : cr::shownStep (a (in.steps.back().substr (std::min<std::size_t> (in.steps.back().find (' ') + 1, in.steps.back().size()))));
    f.title = cr::githubTitle (in.kind, last);
    if (! in.steps.empty())
    {
        std::string steps = "LYNX SHARE's last steps before it closed:\n";
        for (auto i = in.steps.size() > 15 ? in.steps.size() - 15 : 0; i < in.steps.size(); ++i)
            steps += cr::shownStep (a (in.steps[i])) + "\n"; // (the user sees it on the page)
        f.steps = steps;
    }
    for (const auto& p : in.plugins)
        f.plugins += a (p.name + " (" + p.format + ", " + p.vendor + (p.version.empty() ? "" : ", " + p.version) + ")") + "\n";
    std::string logs;
    for (const auto& [file, text] : { std::pair (in.crashFile, in.crashText), std::pair (in.hangFile, in.hangText) })
        if (! text.empty())
        {
            logs += "Please attach " + a (file) + " (LYNX SHARE: \"Open the folder with the report\"). Its first lines:\n```\n";
            std::string head;
            int lines = 0;
            for (std::size_t at = 0; at < text.size() && lines < 40; ++lines)
            {
                auto end = text.find ('\n', at);
                if (end == std::string::npos)
                    end = text.size();
                head += text.substr (at, end - at) + "\n";
                at = end + 1;
            }
            logs += a (head) + "```\n";
        }
    f.logs = logs;
    return fromUtf8 (cr::githubIssueUrl (f));
}

// ================================================================================================================
// sending
// ================================================================================================================
juce::String& endpointForCheck() // (round 191m: --selftest's endpoint that never answers; empty = none)
{
    static juce::String url;
    return url;
}

// offline mode (nothing leaves this computer); the check's endpoint on 127.0.0.1 is not the network
bool offlineNow() { return offline::enabled() && endpointForCheck().isEmpty(); }

juce::String endpoint()
{
    if (endpointForCheck().isNotEmpty())
        return endpointForCheck();
    const auto custom = juce::SystemStats::getEnvironmentVariable ("LYNX_CRASH_ENDPOINT", {});
    return custom.isNotEmpty() ? custom : juce::String ("https://lynx-share.com/api/crash.php");
}

namespace
{
juce::MemoryBlock gzip (const juce::String& json)
{
    juce::MemoryOutputStream out;
    {
        juce::GZIPCompressorOutputStream z (out, 9, juce::GZIPCompressorOutputStream::windowBitsGZIP);
        z.write (json.toRawUTF8(), json.getNumBytesAsUTF8());
        z.flush();
    }
    return out.getMemoryBlock();
}

enum class Outcome
{
    sent,
    retry,   // offline, timeout, server busy: try again later
    reject,  // the server refused it (4xx): never again
    stopped  // issue #517 (round 191m): LYNX is closing: left as it was, for the next start (no try counted)
};

// Issue #517 (round 191m): the upload in flight can be stopped from another thread. yannikthegenius's crash file of
// 12-15 20:51 was LYNX closing while a report was being sent: shutdown() waited 3 s, then left the thread blocked in
// curl's output, and the static uploader's destructor at exit killed it (JUCE's stopThread (1000) -> pthread_cancel);
// the forced unwind went through a noexcept frame and std::terminate aborted LYNX (which is also why that report never
// arrived). Now the wait for the server polls `stop` (Linux: curl is killed; elsewhere the request is cancelled), the
// thread ends by itself, and nothing is ever killed.
std::mutex inFlightLock;
juce::WebInputStream* inFlight = nullptr; // (not Linux: the request being sent, for cancelRequest)

void cancelRequest()
{
    const std::lock_guard<std::mutex> lock (inFlightLock);
    if (inFlight != nullptr)
        inFlight->cancel();
}

Outcome post (const juce::MemoryBlock& body, juce::String& message, const std::function<bool()>& stop = {})
{
    if (offlineNow()) // (the uploader never gets here in offline mode: the last line)
    {
        message = "offline mode";
        return Outcome::retry;
    }
    const auto stopping = [&stop] { return stop != nullptr && stop(); };
   #if JUCE_LINUX || JUCE_BSD
    // (LYNX is built without libcurl, JUCE_USE_CURL=0: the curl program sends it; the reply goes to a file, so curl never
    // waits on a full pipe while LYNX polls it)
    const auto file = juce::File::createTempFile (".json.gz");
    const auto reply = juce::File::createTempFile (".reply");
    safewrite::replaceWithData (file, body.getData(), body.getSize());
    juce::ChildProcess curl;
    juce::StringArray args { "curl", "-sS", "-m", "20", "-X", "POST", "-H", "Content-Type: application/json", "-H", "Content-Encoding: gzip",
                             "--data-binary", "@" + file.getFullPathName(), "-o", reply.getFullPathName(), "-w", "%{http_code}", endpoint() };
    if (! curl.start (args, juce::ChildProcess::wantStdOut))
    {
        file.deleteFile();
        message = "curl not found";
        return Outcome::retry;
    }
    const auto started = juce::Time::getMillisecondCounter();
    while (curl.isRunning())
    {
        if (stopping() || juce::Time::getMillisecondCounter() - started > 25000)
        {
            curl.kill();
            curl.waitForProcessToFinish (2000);
            file.deleteFile();
            reply.deleteFile();
            message = stopping() ? juce::String ("stopped: LYNX is closing") : juce::String ("no connection");
            return stopping() ? Outcome::stopped : Outcome::retry;
        }
        juce::Thread::sleep (30);
    }
    const auto status = curl.readAllProcessOutput().trim().getIntValue();
    const auto text = reply.loadFileAsString();
    file.deleteFile();
    reply.deleteFile();
   #else
    int status = 0;
    juce::String text;
    {
        juce::WebInputStream stream (juce::URL (endpoint()).withPOSTData (body), true);
        stream.withExtraHeaders ("Content-Type: application/json\r\nContent-Encoding: gzip").withConnectionTimeout (20000).withNumRedirectsToFollow (2);
        {
            const std::lock_guard<std::mutex> lock (inFlightLock);
            inFlight = &stream;
        }
        if (! stopping() && stream.connect (nullptr))
            text = stream.readEntireStreamAsString();
        status = stream.getStatusCode();
        const std::lock_guard<std::mutex> lock (inFlightLock);
        inFlight = nullptr;
    }
    if (stopping())
    {
        message = "stopped: LYNX is closing";
        return Outcome::stopped;
    }
   #endif
    const auto parsed = lynx::safejson::parse (text);
    if (status == 200 && (bool) parsed.getProperty ("ok", false))
    {
        message = parsed.getProperty ("id", {}).toString();
        return Outcome::sent;
    }
    message = status == 0 ? juce::String ("no connection") : "HTTP " + juce::String (status) + " " + parsed.getProperty ("error", {}).toString();
    return status == 0 || status == 408 || status == 429 || status >= 500 ? Outcome::retry : Outcome::reject;
}

void logSent (const juce::String& id, const juce::String& what)
{
    reportsFolder().createDirectory();
    reportsFolder().getChildFile ("sent.log").appendText (nowIso() + "  " + id + "  " + what + "\n");
}

// One background thread sends the pending folder's reports, oldest first; never on the message thread.
class Uploader final : private juce::Thread
{
public:
    Uploader() : juce::Thread ("LYNX crash report upload") {}
    // (issue #517: made and deleted by shutdown() only, once the thread has ended: never a stopThread that kills it)
    ~Uploader() override { jassert (! isThreadRunning()); }

    void wake (std::function<void (bool, const juce::String&)> done, const juce::String& id)
    {
        {
            const std::lock_guard<std::mutex> lock (mutex);
            if (done)
                callbacks.emplace_back (id, std::move (done));
        }
        if (! isThreadRunning() && ! threadShouldExit())
            startThread (juce::Thread::Priority::low);
        notify();
    }

    bool busy() const { return isThreadRunning() && working.load(); }
    bool running() const { return isThreadRunning(); }
    // the thread is asked to end and the request in flight is stopped (issue #517); true once it has ended
    bool finish (int waitMs)
    {
        signalThreadShouldExit();
        notify();
        cancelRequest();
        return waitForThreadToExit (waitMs);
    }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            working = true;
            auto files = pendingFolder().findChildFiles (juce::File::findFiles, false, "*.json.gz");
            filesort::byTime (files, filesort::By::modificationTime);
            for (const auto& file : files)
            {
                if (threadShouldExit())
                    break;
                const auto id = file.getFileName().upToFirstOccurrenceOf (".", false, false);
                if (handled.contains (id))
                    continue; // tried in this run already: the next start retries it
                handled.add (id);
                if (offlineNow())
                {
                    // LYNX_OFFLINE=1 / --offline: nothing leaves this computer. The report stays in the pending folder
                    // (no "tries" mark: it is sent once the mode is off and the person agrees)
                    callBack (id, false, "offline mode (LYNX_OFFLINE or --offline): the report stays on this computer");
                    continue;
                }
                juce::MemoryBlock body;
                file.loadFileAsData (body);
                juce::String message;
                const auto outcome = post (body, message, [this] { return threadShouldExit(); });
                if (outcome == Outcome::stopped)
                    break; // (issue #517: closing; the report is sent at the next start, no try counted)
                const auto tries = file.withFileExtension ("").withFileExtension ("tries");
                if (outcome == Outcome::sent)
                {
                    logSent (id, "sent");
                    file.deleteFile();
                    tries.deleteFile();
                }
                else if (outcome == Outcome::reject || tries.loadFileAsString().getIntValue() >= 1)
                {
                    logSent (id, "dropped (" + message + ")");
                    file.deleteFile();
                    tries.deleteFile();
                }
                else
                    safewrite::replaceWithText (tries, "1"); // once more at the next start
                callBack (id, outcome == Outcome::sent, outcome == Outcome::sent ? id : message);
            }
            working = false;
            wait (-1);
        }
    }

    void callBack (const juce::String& id, bool ok, const juce::String& message)
    {
        std::function<void (bool, const juce::String&)> fn;
        {
            const std::lock_guard<std::mutex> lock (mutex);
            for (auto it = callbacks.begin(); it != callbacks.end(); ++it)
                if (it->first == id)
                {
                    fn = std::move (it->second);
                    callbacks.erase (it);
                    break;
                }
        }
        if (fn)
            juce::MessageManager::callAsync ([fn, ok, message] { fn (ok, message); });
    }

    std::mutex mutex;
    std::vector<std::pair<juce::String, std::function<void (bool, const juce::String&)>>> callbacks;
    juce::StringArray handled;
    std::atomic<bool> working { false };
};

// Issue #517 (round 191m): no static Uploader (its destructor ran at exit and killed a thread still sending). Made when
// first needed; shutdown() deletes it once its thread has ended. A thread that has not ended in time (a system call that
// ignores the stop) is left to the process's end, never killed: the pointer is trivially destructible.
Uploader*& uploaderSlot()
{
    static Uploader* instance = nullptr;
    return instance;
}

Uploader& uploader()
{
    auto& slot = uploaderSlot();
    if (slot == nullptr)
        slot = new Uploader();
    return *slot;
}
} // namespace

void send (const juce::String& json, const juce::String& id, std::function<void (bool, const juce::String&)> done)
{
    pendingFolder().createDirectory();
    const auto body = gzip (json);
    safewrite::replaceWithData (pendingFolder().getChildFile (id + ".json.gz"), body.getData(), body.getSize());
    uploader().wake (std::move (done), id);
}

void retryPending()
{
    if (pendingFolder().findChildFiles (juce::File::findFiles, false, "*.json.gz").isEmpty())
        return;
    if (consent() == cr::Consent::never)
        return; // (the user changed their mind: nothing leaves)
    uploader().wake ({}, {});
}

void shutdown()
{
    auto& slot = uploaderSlot();
    if (slot == nullptr)
        return;
    for (int i = 0; i < 30 && slot->busy(); ++i) // up to 3 s for an upload in flight
        juce::Thread::sleep (100);
    if (slot->finish (3000)) // (issue #517: the upload stops; the thread ends by itself)
    {
        delete slot;
        slot = nullptr;
    }
}

bool uploadThreadRunning()
{
    return uploaderSlot() != nullptr && uploaderSlot()->running();
}

juce::String shutdownCheck191m()
{
    // a local endpoint that takes the connection and never answers (a server that hangs, a captive portal)
    struct Silent final : juce::Thread
    {
        Silent() : juce::Thread ("LYNX 191m silent endpoint") {}
        ~Silent() override
        {
            stopThread (4000);
            listener.close(); // (after the thread: closing a listener wakes a blocked accept with a connection JUCE never closes)
        }
        void run() override
        {
            std::vector<std::unique_ptr<juce::StreamingSocket>> held;
            while (! threadShouldExit())
                if (listener.waitUntilReady (true, 50) == 1) // (polled: accept never blocks, the thread ends on its own)
                    if (auto* c = listener.waitForNextConnection())
                        held.emplace_back (c); // (kept open, never read or answered; closed when the thread ends)
        }
        juce::StreamingSocket listener;
    };
    // (Linux: the process's open sockets, before and after: the check leaves none behind for a child to inherit)
    auto openSockets = []
    {
        int n = 0;
       #if JUCE_LINUX
        for (const auto& f : juce::File ("/proc/self/fd").findChildFiles (juce::File::findFilesAndDirectories, false))
            n += f.getNativeLinkedTarget().startsWith ("socket:") ? 1 : 0;
       #endif
        return n;
    };
    const auto socketsBefore = openSockets();
    auto server = std::make_unique<Silent>();
    int port = 0;
    for (int p = 47191; p < 47291 && port == 0; ++p)
        if (server->listener.createListener (p, "127.0.0.1"))
            port = p;
    if (port == 0)
        return "SKIPPED no local port to listen on";
    server->startThread();
    endpointForCheck() = "http://127.0.0.1:" + juce::String (port) + "/api/crash.php";
    shutdown(); // (an uploader of an earlier part: ended first)
    const auto id = "check191m-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64());
    send ("{\"kind\":\"check\"}", id);
    const auto report = pendingFolder().getChildFile (id + ".json.gz");
    const auto since = juce::Time::getMillisecondCounter();
    while (! uploader().busy() && juce::Time::getMillisecondCounter() - since < 3000)
        juce::Thread::sleep (10);
    juce::Thread::sleep (400); // (the request is out, waiting for the answer)
    const auto wasBusy = uploaderSlot() != nullptr && uploaderSlot()->busy();
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    shutdown();
    const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
    const auto ended = ! uploadThreadRunning() && uploaderSlot() == nullptr;
    const auto kept = report.existsAsFile() && ! report.withFileExtension ("").withFileExtension ("tries").existsAsFile();
    report.deleteFile();
    report.withFileExtension ("").withFileExtension ("tries").deleteFile();
    endpointForCheck() = {};
    server.reset();
    const auto socketsAfter = openSockets();
    juce::StringArray errors;
    if (socketsAfter > socketsBefore)
        errors.add (juce::String (socketsAfter - socketsBefore) + " socket(s) left open");
    if (! wasBusy)
        errors.add ("the upload was not in flight");
    if (! ended)
        errors.add ("the upload thread still runs after shutdown");
    if (took > 3000.0 + 3000.0 + 500.0)
        errors.add ("shutdown took " + juce::String (took, 0) + " ms");
    if (! kept)
        errors.add ("the report was not kept for the next start (or a try was counted)");
    return errors.isEmpty() ? juce::String ("OK") : errors.joinIntoString ("; ") + " (shutdown " + juce::String (took, 0) + " ms)";
}

juce::String sendNow (const juce::String& json)
{
    juce::String message;
    const auto outcome = post (gzip (json), message);
    if (outcome == Outcome::sent)
    {
        logSent (message, "sent (test)");
        return {};
    }
    return message.isNotEmpty() ? message : juce::String ("failed");
}

void watchAudioDevice (juce::AudioDeviceManager& devices)
{
    struct Watch final : juce::ChangeListener
    {
        void changeListenerCallback (juce::ChangeBroadcaster* source) override
        {
            if (auto* d = dynamic_cast<juce::AudioDeviceManager*> (source))
                crashguard::setSessionInfo ("audio", utf8 (describeDevice (*d)));
        }
    };
    static Watch watch;
    devices.addChangeListener (&watch);
    watch.changeListenerCallback (&devices);
}

// ================================================================================================================
// the dialog
// ================================================================================================================
namespace
{
class ReportPanel final : public juce::Component,
                          private juce::ChangeListener
{
public:
    ReportPanel (Session s, juce::String notice, juce::String plugin, std::function<void()> separateFn, juce::AudioDeviceManager* d, bool isManual,
                 std::optional<updater::CrashOffer> offerForShot = std::nullopt)
        : session (std::move (s)), separatePlugin (std::move (plugin)), onSeparate (std::move (separateFn)), devices (d), manual (isManual)
    {
        input = makeInput (session, manual ? juce::String ("manual") : session.kind(), devices);
        settingsui::styleLabel (message, manual ? tr ("Describe what happened. LYNX SHARE adds its version, your system (operating system, CPU, graphics "
                                                     "card, audio device) and, if you want, the newest crash / freeze files and this session's last "
                                                     "steps. Nothing is sent before you click Send.")
                                                : tr ("LYNX SHARE closed unexpectedly last time. Send the report to help fix it?") + "\n\n" + notice,
                                false);
        message.setJustificationType (juce::Justification::topLeft);
        message.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (message);

        auto toggle = [this] (juce::ToggleButton& t, const juce::String& text, bool on) {
            t.setButtonText (text);
            t.setToggleState (on, juce::dontSendNotification);
            t.setColour (juce::ToggleButton::textColourId, theme::colour::textPrimary);
            t.setColour (juce::ToggleButton::tickColourId, theme::colour::accent);
            addAndMakeVisible (t);
        };
        if (separatePlugin.isNotEmpty())
            toggle (separate, tr ("Run {0} in a separate process from now on (if it crashes again, only the plugin stops)", { separatePlugin }), true);
        toggle (fileNames, tr ("Include file names (projects, samples); otherwise only their extension is sent"), false);
        fileNames.onClick = [this] { refreshPreview(); };
        if (manual)
        {
            toggle (attach, tr ("Attach the newest crash / freeze files and this session's steps"), true);
            attach.onClick = [this] { refreshInput(); };
            settingsui::styleLabel (descriptionLabel, tr ("What happened?"));
            settingsui::styleLabel (emailLabel, tr ("E-mail (optional, only if you want an answer)"));
            for (auto* e : { &description, &email })
            {
                settingsui::styleEditor (*e);
                addAndMakeVisible (*e);
            }
            description.setMultiLine (true, true);
            description.setReturnKeyStartsNewLine (true);
            description.onTextChange = [this] { refreshInput(); };
            email.onTextChange = [this] { refreshInput(); };
            addAndMakeVisible (descriptionLabel);
            addAndMakeVisible (emailLabel);
            refreshInput();
        }
        else
            toggle (always, tr ("Always send without asking"), false);

        sendButton.setButtonText (tr ("Send"));
        ui::dialog::styleButton (sendButton, true);
        showButton.setButtonText (tr ("Show what will be sent"));
        cancelButton.setButtonText (manual ? tr ("Cancel") : tr ("Don't send"));
        githubButton.setButtonText (tr ("Report on GitHub instead"));
        folderButton.setButtonText (tr ("Open the folder with the report"));
        for (auto* b : { &sendButton, &showButton, &cancelButton, &githubButton, &folderButton })
            addAndMakeVisible (*b);

        sendButton.onClick = [this] { finish (true); };
        cancelButton.onClick = [this] { finish (false); };
        showButton.onClick = [this] {
            previewShown = ! previewShown;
            showButton.setButtonText (previewShown ? tr ("Hide the report") : tr ("Show what will be sent"));
            refreshPreview();
            resizeToFit();
        };
        githubButton.onClick = [this] {
            lynx::openAddressWithSystem (githubUrl (input));
            reveal();
            applyLocalChoices();
            if (! manual)
                close();
        };
        folderButton.onClick = [this] { reveal(); };

        preview.setMultiLine (true, false);
        preview.setReadOnly (true);
        preview.setScrollbarsShown (true);
        preview.setFont (juce::Font (theme::monoFont (theme::type::small)));
        preview.setColour (juce::TextEditor::backgroundColourId, theme::colour::bg0);
        addChildComponent (preview);

        // round 190xd (audit W6: 27 machines still ran a crashing 0.1.33 two days after 0.1.34): after a crash, the update
        // when a newer version is known, and "Fixed in ..." when that release names this crash (UpdateCheck.h fixesCrash)
        updateText.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        updateText.setFont (theme::font (theme::type::body));
        updateText.setMinimumHorizontalScale (1.0f);
        addChildComponent (updateText);
        updateNow.setButtonText (tr ("Update now"));
        ui::dialog::styleButton (updateNow, true);
        addChildComponent (updateNow);
        updateNow.onClick = [this] {
            updater::updateAfterCrash();
            updateNow.setEnabled (false);
            updateNow.setButtonText (tr ("Updating..."));
        };
        if (! manual)
        {
            if (offerForShot.has_value())
                showOffer (*offerForShot);
            else
            {
                refreshOffer();
                updater::addListener (this);
                updater::refreshReleaseList(); // (an old cached list: a quiet check, heard in changeListenerCallback)
            }
        }
        setSize (640, 10);
        resizeToFit();
    }

    ~ReportPanel() override { updater::removeListener (this); }

    void resized() override
    {
        auto r = ui::dialog::bodyUnderBar (getLocalBounds()).reduced (16);
        message.setBounds (r.removeFromTop (messageHeight()));
        r.removeFromTop (8);
        if (offerShown)
        {
            updateStrip = r.removeFromTop (updateStripHeight);
            auto inner = updateStrip.reduced (0, 5).withTrimmedLeft (12).withTrimmedRight (5);
            updateNow.setBounds (inner.removeFromRight (juce::jmax (110, updateNow.getBestWidthForHeight (inner.getHeight()) + 16)));
            inner.removeFromRight (8);
            updateText.setBounds (inner);
            r.removeFromTop (8);
        }
        if (manual)
        {
            descriptionLabel.setBounds (r.removeFromTop (20));
            description.setBounds (r.removeFromTop (90));
            r.removeFromTop (6);
            emailLabel.setBounds (r.removeFromTop (20));
            email.setBounds (r.removeFromTop (26));
            r.removeFromTop (8);
            attach.setBounds (r.removeFromTop (24));
        }
        if (separatePlugin.isNotEmpty())
            separate.setBounds (r.removeFromTop (24));
        if (everyShown) // (round 190zb_b)
            every.setBounds (r.removeFromTop (24));
        fileNames.setBounds (r.removeFromTop (24));
        if (! manual)
            always.setBounds (r.removeFromTop (24));
        r.removeFromTop (10);
        // (WG-6: LYNX's one order, right-aligned: Show what will be sent | Don't send | Send, the accent at the far right)
        auto buttons = r.removeFromTop (30);
        sendButton.setBounds (buttons.removeFromRight (110));
        buttons.removeFromRight (8);
        cancelButton.setBounds (buttons.removeFromRight (110));
        buttons.removeFromRight (8);
        showButton.setBounds (buttons.removeFromRight (200));
        r.removeFromTop (8);
        auto links = r.removeFromTop (26);
        githubButton.setBounds (links.removeFromLeft (220));
        links.removeFromLeft (8);
        folderButton.setBounds (links.removeFromLeft (240));
        if (previewShown)
        {
            r.removeFromTop (10);
            preview.setBounds (r);
        }
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintFrameUnderBar (g, getLocalBounds()); // (issue #562: named by its title bar)
        if (offerShown) // (the update bar's look: a bg3 strip with the accent edge)
        {
            theme::fillRoundRect (g, updateStrip.toFloat(), 4.0f, theme::colour::bg3);
            g.setColour (theme::colour::accent);
            g.fillRect (updateStrip.withWidth (3).reduced (0, 3));
        }
    }

    // round 192a (issue #556): the plugin's window was only open: the choice is there, not ticked
    void untickPlugin() { separate.setToggleState (false, juce::dontSendNotification); }

    // round 190zb_b: the one-time "every plugin in a separate process" choice (not ticked)
    void offerEvery (std::function<void()> apply)
    {
        onEvery = std::move (apply);
        everyShown = onEvery != nullptr;
        every.setButtonText (tr ("Run every plugin in a separate process from now on (safest; uses more memory)"));
        every.setToggleState (false, juce::dontSendNotification);
        every.setColour (juce::ToggleButton::textColourId, theme::colour::textPrimary);
        every.setColour (juce::ToggleButton::tickColourId, theme::colour::accent);
        addChildComponent (every);
        every.setVisible (everyShown);
        if (getWidth() > 0)
            resizeToFit();
        resized();
    }

    // round 190zb_b (tests, shots): "plugin", "every", "plugin+every" or ""
    juce::String separateChoicesForTest() const
    {
        juce::StringArray out;
        if (separatePlugin.isNotEmpty())
            out.add ("plugin");
        if (everyShown)
            out.add ("every");
        return out.joinIntoString ("+");
    }

    // round 190xd (tests): what the update strip says now ("" when it is hidden)
    juce::String offerTextForTest() const { return offerShown ? updateText.getText() : juce::String(); }

private:
    static constexpr int updateStripHeight = 40;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshOffer(); }

    void refreshOffer()
    {
        const auto text = input.crashText.empty() ? input.hangText : input.crashText;
        showOffer (updater::offerForCrash (fromUtf8 (text)));
    }

    void showOffer (const updater::CrashOffer& offer)
    {
        const auto was = offerShown;
        offerShown = offer.available;
        updateText.setText (! offer.available ? juce::String()
                            : offer.named     ? tr ("Fixed in LYNX SHARE {0}. Update now to get the fix.", { offer.version })
                                              : tr ("LYNX SHARE {0} is available. Updating may fix this crash.", { offer.version }),
                            juce::dontSendNotification);
        updateText.setVisible (offerShown);
        updateNow.setVisible (offerShown);
        if (was != offerShown && getWidth() > 0)
            resizeToFit();
        resized();
        repaint();
    }

    int messageHeight() const
    {
        juce::AttributedString text;
        text.append (message.getText(), message.getFont(), theme::colour::textPrimary);
        juce::TextLayout layout;
        // the label draws inside its border (left + right), so measure at that width: otherwise a text just
        // under one more line (German, after the v0.1.20 rename) was measured a line short and cut with "..."
        const auto border = message.getBorderSize();
        layout.createLayout (text, (float) (getWidth() - 32 - border.getLeftAndRight()));
        return (int) std::ceil (layout.getHeight()) + border.getTopAndBottom() + 4;
    }

    void resizeToFit()
    {
        const int rows = (manual ? 20 + 90 + 6 + 20 + 26 + 8 + 24 : 0) + (separatePlugin.isNotEmpty() ? 24 : 0) + (everyShown ? 24 : 0) + 24 + (manual ? 0 : 24);
        const int height = ui::dialog::underBarTop + 16 + messageHeight() + 8 + (offerShown ? updateStripHeight + 8 : 0) + rows + 10 + 30 + 8 + 26
                           + (previewShown ? 10 + 320 : 0) + 16;
        setSize (getWidth(), height);
        preview.setVisible (previewShown);
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->setContentComponentSize (getWidth(), height);
    }

    void refreshInput()
    {
        Session s;
        if (attach.getToggleState())
        {
            // this session's steps and plugins, and the newest crash / freeze files of the last 7 days
            const auto own = platform::settingsFile ("sessions").getChildFile ("session-" + juce::String (crashguard::processId()) + ".txt");
            s = parseSession (own.loadFileAsString());
            const auto week = juce::Time::getCurrentTime() - juce::RelativeTime::days (7);
            for (const auto* pattern : { "crash *.txt", "hang *.txt" })
            {
                auto files = platform::settingsFile ("autosave").findChildFiles (juce::File::findFiles, false, pattern);
                filesort::byTime (files, filesort::By::modificationTime, true);
                if (! files.isEmpty() && files[0].getLastModificationTime() > week)
                    (juce::String (pattern).startsWith ("crash") ? s.crashFile : s.hangFile) = files[0];
            }
        }
        const auto id = input.id, created = input.created;
        input = makeInput (s, "manual", devices);
        input.id = id;
        input.created = created;
        input.userText = utf8 (description.getText());
        input.email = utf8 (email.getText().trim());
        session = s;
        refreshPreview();
    }

    void refreshPreview()
    {
        json = buildJson (input, fileNames.getToggleState());
        if (previewShown)
            preview.setText (fromUtf8 (crashreport::shownReport (utf8 (json))), false); // (`json` is what is sent)
    }

    void reveal()
    {
        const auto file = session.crashFile.existsAsFile() ? session.crashFile : session.hangFile.existsAsFile() ? session.hangFile : juce::File();
        if (file.existsAsFile())
            file.revealToUser();
        else
            lynx::openWithSystem (platform::settingsFile ("autosave"));
    }

    // what the dialog decides besides sending (the separate-process offer, "always send")
    void applyLocalChoices()
    {
        if (separatePlugin.isNotEmpty() && separate.getToggleState() && onSeparate)
            onSeparate();
        separatePlugin.clear();
        if (everyShown && every.getToggleState() && onEvery) // (round 190zb_b)
            onEvery();
        onEvery = nullptr;
    }

    void finish (bool sendIt)
    {
        applyLocalChoices();
        if (sendIt)
        {
            if (always.getToggleState())
                setConsent (cr::Consent::always);
            if (json.isEmpty())
                refreshPreview();
            const auto id = fromUtf8 (input.id);
            send (json, id, [] (bool ok, const juce::String& what) {
                ui::postHint ({ ok ? tr ("Crash report sent, thank you (id {0})", { what })
                                   : tr ("The report could not be sent ({0}); LYNX SHARE tries again at the next start", { what }),
                                {}, false, false },
                              8000);
            });
        }
        close();
    }

    void close()
    {
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }

    Session session;
    juce::String separatePlugin;
    std::function<void()> onSeparate, onEvery;
    juce::AudioDeviceManager* devices;
    bool manual, previewShown = false, offerShown = false, everyShown = false;
    juce::Rectangle<int> updateStrip;
    juce::Label updateText;
    juce::TextButton updateNow;
    cr::ReportInput input;
    juce::String json;
    juce::Label message, descriptionLabel, emailLabel;
    juce::TextEditor description, email, preview;
    juce::ToggleButton separate, every, fileNames, always, attach;
    juce::TextButton sendButton, showButton, cancelButton, githubButton, folderButton;
};

void launch (std::unique_ptr<ReportPanel> panel, const juce::String& title)
{
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (fitContentToScreen (std::move (panel)).release());
    options.dialogTitle = title;
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = options.launchAsync())
        keepAboveMainWindow (*dialog);
}
} // namespace

void showStartupDialog (const Session& session, const juce::String& notice, const juce::String& separatePlugin, std::function<void()> onSeparate,
                        juce::AudioDeviceManager* devices)
{
    launch (std::make_unique<ReportPanel> (session, notice, separatePlugin, std::move (onSeparate), devices, false), tr ("LYNX SHARE closed unexpectedly"));
}

// ================================================================================================================
// round 190zb_b: the separate-process offer after a crash in a plugin
// ================================================================================================================
namespace
{
juce::File offerMadeFile() { return PluginHost::settingsFolder().getChildFile (sandboxoffer::offerMadeFile); }
} // namespace

SeparateOffer separateOfferAfterCrash (const Session& session, const juce::String& editorPlugin, const juce::String& crashedPlugin, bool onlyOpen, bool openLastTime)
{
    sandboxoffer::Facts facts;
    facts.editorPlugin = utf8 (editorPlugin.trim());
    facts.crashedPlugin = utf8 (crashedPlugin.trim());
    const auto name = editorPlugin.trim().isNotEmpty() ? editorPlugin.trim() : crashedPlugin.trim();
    std::vector<std::string> lines;
    for (const auto& line : session.plugins)
        lines.push_back (utf8 (line));
    facts.format = sandboxoffer::formatOf (lines, utf8 (name));
    facts.sandboxOn = pluginSandboxEnabled();
    facts.crashProneOn = crashProneSeparate();
    facts.alwaysSeparate = pluginAlwaysSeparate (name);
    facts.everyOfferMade = offerMadeFile().exists();
    facts.onlyOpen = onlyOpen;
    facts.openLastTime = openLastTime;
    const auto decided = sandboxoffer::decide (facts);
    SeparateOffer offer;
    offer.plugin = fromUtf8 (decided.plugin);
    offer.offerPlugin = decided.offerPlugin;
    offer.ticked = decided.ticked;
    offer.offerEvery = decided.offerEvery;
    offer.vst2 = decided.vst2;
    offer.separateAnyway = decided.separateAnyway;
    if (offer.offerEvery) // (once per profile: made now, whatever the answer)
        safewrite::replaceWithText (offerMadeFile(), "offered " + juce::Time::getCurrentTime().toISO8601 (true) + " after a crash in " + offer.plugin + "\n");
    return offer;
}

juce::String separateOfferNote (const SeparateOffer& offer)
{
    if (! offer.vst2 || offer.plugin.isEmpty())
        return {};
    return tr ("{0} is a VST2 plugin: the format has no safe way for a plugin to fail, so it may crash again. In a separate process "
               "only the plugin stops.",
               { offer.plugin });
}

void applySeparateOffer (const SeparateOffer& offer, bool plugin, bool every)
{
    if (plugin && offer.offerPlugin && offer.plugin.isNotEmpty())
        setPluginAlwaysSeparate (offer.plugin, true);
    if (every && offer.offerEvery && ! pluginSandboxEnabled())
        setPluginSandboxMode (SandboxMode::perPluginType);
}

void showStartupDialog (const Session& session, const juce::String& notice, const SeparateOffer& offer, juce::AudioDeviceManager* devices)
{
    auto panel = std::make_unique<ReportPanel> (session, notice, offer.offerPlugin ? offer.plugin : juce::String(),
                                                [offer] { applySeparateOffer (offer, true, false); }, devices, false);
    if (! offer.ticked)
        panel->untickPlugin();
    if (offer.offerEvery)
        panel->offerEvery ([offer] { applySeparateOffer (offer, false, true); });
    launch (std::move (panel), tr ("LYNX SHARE closed unexpectedly"));
}

void showSeparateOfferBox (const juce::String& notice, const SeparateOffer& offer)
{
    auto* box = new ui::dialog::Dialog (tr ("LYNX SHARE closed unexpectedly"), 480, juce::MessageBoxIconType::WarningIcon);
    box->setSentence (notice + "\n\n"
                                     + (offer.offerPlugin ? tr ("Run {0} in a separate process from now on? If it crashes again, only the plugin "
                                                                "stops and LYNX SHARE keeps running.",
                                                                { offer.plugin })
                                                          : tr ("Run every plugin in a separate process from now on? A crash then stops only "
                                                                "the plugin; it uses more memory.")));
    enum { closed = 0, separately, everyOne, no };
    const auto expected = offer.offerPlugin && offer.ticked; // (something speaks against the plugin)
    if (offer.offerPlugin)
        box->addDialogButton (tr ("Run separately"), separately, expected);
    if (offer.offerEvery)
        box->addDialogButton (tr ("Every plugin separately"), everyOne);
    box->addDialogButton (tr ("No"), no, ! expected);
    box->enterModalState (true, juce::ModalCallbackFunction::create ([offer, expected] (int result) {
                              // Round 192a (192d's reading): closed without an answer is no "No": a plugin that is suspected goes on the list of
                              // crash-prone ones as in 0.1.35.1 (one whose window was merely open does not)
                              if (result == separately || result == everyOne)
                                  applySeparateOffer (offer, result == separately, result == everyOne);
                              else if (result == closed && expected)
                                  rememberPluginCrash (offer.plugin);
                          }),
                          true);
}

juce::String separateChoicesOf (juce::Component& dialog)
{
    if (auto* panel = dynamic_cast<ReportPanel*> (&dialog))
        return panel->separateChoicesForTest();
    for (auto* child : dialog.getChildren())
        if (auto text = separateChoicesOf (*child); text.isNotEmpty())
            return text;
    return {};
}

std::unique_ptr<juce::Component> makeSeparateOfferDialogForSnapshot()
{
    Session s;
    s.version = JUCE_APPLICATION_VERSION_STRING;
    s.steps = { "00:05:37 loaded plugin Example", fromUtf8 ("00:08:00 crashed: backtrace in " + crashreport::inAutosave ("crash example.txt")) };
    s.plugins = { "Example|Example Audio|VST|1.0" };
    SeparateOffer offer;
    offer.plugin = "Example";
    offer.offerPlugin = offer.offerEvery = offer.vst2 = true;
    auto notice = tr ("The last session ended without closing normally. Last step: {0}. Backup copies of your project are in "
                      "LYNX SHARE's autosave folder; details in crash-history.log.",
                      { "loaded plugin Example" })
                  + "\n\n" + tr ("The crash was inside the plugin {0}.", { offer.plugin }) + " " + separateOfferNote (offer);
    auto panel = std::make_unique<ReportPanel> (s, notice, offer.plugin, nullptr, nullptr, false, updater::CrashOffer {});
    panel->offerEvery ([] {});
    return panel;
}

void showManualReport (juce::AudioDeviceManager* devices)
{
    launch (std::make_unique<ReportPanel> (Session {}, juce::String(), juce::String(), nullptr, devices, true), tr ("Report a problem"));
}

std::unique_ptr<juce::Component> makeDialogForSnapshot (bool manual, int updateOffer)
{
    Session s;
    s.version = JUCE_APPLICATION_VERSION_STRING;
    s.steps = { "00:05:37 loaded plugin Example", "00:07:59 opening the editor of Example", fromUtf8 ("00:08:00 crashed: backtrace in " + crashreport::inAutosave ("crash example.txt")) };
    if (manual)
        return std::make_unique<ReportPanel> (s, juce::String(), juce::String(), nullptr, nullptr, true);
    return std::make_unique<ReportPanel> (s, tr ("The last session ended without closing normally. Last step: {0}. Backup copies of your project are in "
                                                 "LYNX SHARE's autosave folder; details in crash-history.log.",
                                                 { "opening the editor of Example" }),
                                          "Example", nullptr, nullptr, false,
                                          // (0: no newer release; a shot never reads the cached list or starts a check)
                                          updater::CrashOffer { updateOffer != 0, updateOffer == 2, updateOffer != 0 ? "0.1.35" : "" });
}

juce::String updateOfferTextOf (juce::Component& dialog)
{
    if (auto* panel = dynamic_cast<ReportPanel*> (&dialog))
        return panel->offerTextForTest();
    for (auto* child : dialog.getChildren())
        if (auto text = updateOfferTextOf (*child); text.isNotEmpty())
            return text;
    return {};
}
} // namespace lynx::crashreporter
