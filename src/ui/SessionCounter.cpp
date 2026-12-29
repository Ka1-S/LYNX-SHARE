#include "ui/SessionCounter.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "core/Offline.h"
#include "core/SessionCounter.h"
#include "engine/SafeWrite.h"
#include "platform/CrashGuard.h"
#include "platform/Paths.h"
#include "ui/DemoMode.h"

// Round 190xv: the opt-in session counter (core/SessionCounter.h says what is sent and why)
namespace lynx::sessioncounter
{
namespace
{
juce::File switchFile() { return platform::settingsFile ("session-counter.txt"); }
juce::File markerFolder() { return platform::settingsFile ("session-counter"); }
juce::File ownMarker() { return markerFolder().getChildFile ("open-" + juce::String (crashguard::processId()) + ".txt"); }

struct Noted
{
    std::uint32_t pid = 0;
    juce::String kind;
    std::int64_t lastWriteMs = 0;
};

std::mutex& lock()
{
    static std::mutex m;
    return m;
}

std::vector<Noted>& noted()
{
    static std::vector<Noted> list;
    return list;
}

std::int64_t& sessionBeganMs()
{
    static std::int64_t began = 0; // 0 = this session is not counted
    return began;
}

std::string env (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}).toStdString(); }

// One POST; true when the server took it (2xx). Never retried: a body that could not go is dropped.
bool post (const juce::String& body, int timeoutSeconds)
{
    if (offline::enabled())
        return false;
    const auto url = endpoint();
    if (url.startsWithIgnoreCase ("file:"))
        return juce::URL (url).getLocalFile().appendText (body + "\n");
   #if JUCE_LINUX || JUCE_BSD
    // (LYNX is built without libcurl, JUCE_USE_CURL=0: the curl program sends it, like crash reports)
    juce::ChildProcess curl;
    const juce::StringArray args { "curl", "-sS", "-o", "/dev/null", "-m", juce::String (timeoutSeconds), "-X", "POST",
                                   "-H", "Content-Type: application/json", "--data-raw", body, "-w", "%{http_code}", url };
    if (! curl.start (args, juce::ChildProcess::wantStdOut))
        return false;
    const auto output = curl.readAllProcessOutput();
    curl.waitForProcessToFinish ((timeoutSeconds + 1) * 1000);
    const auto status = output.trim().getIntValue();
   #else
    int status = 0;
    auto stream = juce::URL (url).withPOSTData (body).createInputStream (
        juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
            .withExtraHeaders ("Content-Type: application/json")
            .withConnectionTimeoutMs (timeoutSeconds * 1000)
            .withNumRedirectsToFollow (0)
            .withStatusCode (&status));
    if (stream != nullptr)
        stream->readEntireStreamAsString();
   #endif
    return status >= 200 && status < 300;
}

// The bodies go on a thread of their own; the quit waits for it at most until its deadline
struct Job
{
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
};

std::vector<std::shared_ptr<Job>>& jobs()
{
    static std::vector<std::shared_ptr<Job>> list;
    return list;
}

void startJob (juce::StringArray bodies, int timeoutSeconds)
{
    if (bodies.isEmpty())
        return;
    auto job = std::make_shared<Job>();
    {
        const std::lock_guard<std::mutex> l (lock());
        jobs().push_back (job);
    }
    std::thread ([job, bodies, timeoutSeconds] {
        for (const auto& b : bodies)
            post (b, timeoutSeconds);
        {
            const std::lock_guard<std::mutex> l (job->m);
            job->done = true;
        }
        job->cv.notify_all();
    }).detach();
}

std::int64_t nowMs() { return juce::Time::currentTimeMillis(); }

juce::String body (const juce::String& ended, double minutes)
{
    return juce::String (buildBody (JUCE_APPLICATION_VERSION_STRING, ended.toStdString(), minutes));
}

void writeOwnMarker()
{
    markerFolder().createDirectory();
    Marker m;
    m.pid = crashguard::processId();
    m.processStart = crashguard::processStartTime();
    m.beganMs = nowMs();
    if (safewrite::replaceWithText (ownMarker(), juce::String (formatMarker (m))))
        sessionBeganMs() = m.beganMs;
}

void deleteMarkers()
{
    for (const auto& f : markerFolder().findChildFiles (juce::File::findFiles, false, "open-*.txt"))
        f.deleteFile();
    sessionBeganMs() = 0;
}

std::int64_t endStartedMs = 0;
} // namespace

bool enabled()
{
    return safewrite::loadTextLatest (switchFile()).trim() == "1";
}

void setEnabled (bool on)
{
    safewrite::saveSetting (switchFile(), on ? "1\n" : "0\n");
    if (! on)
    {
        deleteMarkers(); // (nothing is sent later about a session from before the switch went off)
        const std::lock_guard<std::mutex> l (lock());
        noted().clear();
    }
    else if (sessionBeganMs() == 0 && ! quiet())
        writeOwnMarker(); // (this session counts from now)
}

juce::String endpoint()
{
    const auto custom = juce::SystemStats::getEnvironmentVariable ("LYNX_SESSION_ENDPOINT", {});
    return custom.isNotEmpty() ? custom : juce::String (defaultEndpoint);
}

bool quiet()
{
    return quietEnvironment (platform::testMode(), offline::enabled(), demo::active(), env ("CI"), env ("GITHUB_ACTIONS"), env ("LYNX_NO_SESSION_COUNTER"));
}

void noteUncleanSession (std::uint32_t pid, const juce::String& kind, std::int64_t lastWriteMs)
{
    const std::lock_guard<std::mutex> l (lock());
    if (noted().size() < 64)
        noted().push_back ({ pid, kind, lastWriteMs });
}

void begin()
{
    std::vector<Noted> ended;
    {
        const std::lock_guard<std::mutex> l (lock());
        ended.swap (noted());
    }
    if (quiet())
    {
        if (platform::testMode())
            platform::testModeLog ("session counter: quiet (test mode), nothing counted or sent");
        return; // (a test or CI run leaves the markers of a real profile alone)
    }
    if (! enabled())
    {
        deleteMarkers();
        return;
    }
    // the counted sessions of earlier runs that are over: each sends once, then its marker goes
    juce::StringArray bodies;
    for (const auto& f : markerFolder().findChildFiles (juce::File::findFiles, false, "open-*.txt"))
    {
        Marker m;
        if (! parseMarker (f.loadFileAsString().toStdString(), m))
        {
            f.deleteFile();
            continue;
        }
        if (m.pid == crashguard::processId() || crashguard::processRunning (m.pid, m.processStart))
            continue; // (this run, or another LYNX window still open)
        for (const auto& n : ended)
            if (n.pid == m.pid && bodies.size() < 8)
            {
                bodies.add (body (n.kind, minutesBetween (m.beganMs, n.lastWriteMs)));
                break;
            }
        // (a marker without its session file: that session was read by another window, or ended cleanly without
        // the counter's own goodbye. Not counted: no guess is sent.)
        f.deleteFile();
    }
    writeOwnMarker();
    startJob (bodies, 10);
}

void endStart()
{
    if (endStartedMs != 0)
        return;
    endStartedMs = juce::Time::currentTimeMillis();
    const auto began = sessionBeganMs();
    if (began == 0)
        return; // (not counted: the switch was off, or a quiet run)
    ownMarker().deleteFile();
    sessionBeganMs() = 0;
    if (! enabled() || quiet())
        return;
    startJob ({ body ("clean", minutesBetween (began, nowMs())) }, 2);
}

void endFinish (int mostMs)
{
    const auto deadline = std::chrono::steady_clock::now()
                        + std::chrono::milliseconds (std::clamp<std::int64_t> (2000 - (endStartedMs != 0 ? nowMs() - endStartedMs : 0), 0, std::max (0, mostMs)));
    std::vector<std::shared_ptr<Job>> all;
    {
        const std::lock_guard<std::mutex> l (lock());
        all = jobs();
    }
    for (auto& job : all)
    {
        std::unique_lock<std::mutex> l (job->m);
        job->cv.wait_until (l, deadline, [&job] { return job->done; });
    }
}

juce::String bodyForTest (const juce::String& ended, double minutes) { return body (ended, minutes); }

juce::String sendForTest (const juce::String& b)
{
    if (! enabled())
        return "off";
    if (quiet())
        return "quiet";
    return post (b, 10) ? juce::String() : juce::String ("not sent");
}

int endWaitForTest (int mostMs)
{
    const auto job = std::make_shared<Job>(); // (never done)
    {
        const std::lock_guard<std::mutex> l (lock());
        jobs().push_back (job);
    }
    const auto before = std::exchange (endStartedMs, nowMs());
    const auto began = juce::Time::getMillisecondCounterHiRes();
    endFinish (mostMs);
    const auto took = juce::roundToInt (juce::Time::getMillisecondCounterHiRes() - began);
    endStartedMs = before;
    const std::lock_guard<std::mutex> l (lock());
    std::erase (jobs(), job);
    return took;
}
} // namespace lynx::sessioncounter
