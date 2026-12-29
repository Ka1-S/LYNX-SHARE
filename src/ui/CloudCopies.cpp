#include "ui/CloudCopies.h"

#include <algorithm>
#include <cstdio>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <set>

#include "core/CloudCrypto.h"
#include "core/CloudPending.h"
#include "core/Offline.h"
#include "engine/SafeJson.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"
#include "platform/Paths.h"
#include "ui/DemoMode.h"
#include "ui/FileChoosers.h"
#include "ui/I18n.h"
#include "ui/Notices.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

#if JUCE_LINUX || JUCE_BSD || JUCE_MAC
 #include <fcntl.h>
 #include <sys/stat.h>
 #include <unistd.h>
#endif

namespace lynx::cloud
{
namespace
{
namespace cc = lynx::cloudcrypto;

constexpr const char* defaultEndpoint = "https://api.lynx-share.com/v1/cloud";
constexpr juce::int64 maxSealedBytes = 32ll << 20; // (the server's LYNX_CLOUD_MAX_COPY_BYTES)
constexpr juce::int64 maxProjectBytes = 1ll << 30; // (ProjectFile::load's own limit)

juce::File secretFile() { return platform::settingsFile ("cloud-copies-secret.txt"); }

// The quit (shutdown()): every request ends at once, and the window's background jobs are waited for
std::atomic<bool> quitting { false };
std::atomic<int> windowJobs { 0 };
std::atomic<bool> leftRunning { false }; // a request still under way after the quit's wait (Main.cpp ends through exitNow)
std::atomic<juce::uint32> quitShutdownStart { 0 }, windowsGoneAt { 0 }; // (the quit's timing, for its log line)
// the request open on Windows / macOS, so the quit can cancel it from the message thread
#if ! (JUCE_LINUX || JUCE_BSD)
cloudpending::CancelRegistry<juce::WebInputStream>& openStreams()
{
    static cloudpending::CancelRegistry<juce::WebInputStream> registry;
    return registry;
}
#endif

// ---- the switch and the code --------------------------------------------------------------------------------------

struct Store
{
    std::mutex m;
    bool loaded = false, on = false;
    std::string code;
    std::vector<juce::String> pending; // projects whose copy still waits (sent at the next start if the quit came first)
    std::shared_ptr<cc::Account> account; // derived from `code` once
};

Store& store()
{
    static Store s;
    return s;
}

void loadLocked (Store& s)
{
    if (s.loaded)
        return;
    s.loaded = true;
    const auto text = safewrite::loadTextLatest (secretFile());
    for (const auto& line : juce::StringArray::fromLines (text))
    {
        const auto key = line.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto value = line.fromFirstOccurrenceOf ("=", false, false).trim();
        if (key == "on")
            s.on = value == "1";
        else if (key == "code")
        {
            if (const auto parsed = cc::parseCode (value.toStdString()))
                s.code = *parsed;
        }
        else if (key == "pending" && juce::File::isAbsolutePath (value))
            s.pending.push_back (value);
    }
    cloudpending::cap (s.pending); // (the newest 200)
    if (s.code.empty())
        s.on = false;
}

void saveLocked (const Store& s)
{
    // (written at once and only by the owner readable: it holds the key to the copies; a click, not a hot path)
    const auto file = secretFile();
    juce::String text;
    text << "on=" << (s.on ? "1" : "0") << "\n";
    if (! s.code.empty())
        text << "code=" << juce::String (s.code) << "\n";
    for (const auto& p : s.pending)
        text << "pending=" << p << "\n";
    file.getParentDirectory().createDirectory();
   #if JUCE_LINUX || JUCE_BSD || JUCE_MAC
    // (192d: a temporary file made with the default umask, renamed and chmod-ed after, was readable by other users for a
    // moment. The temporary file is made 0600 from the start, synced, then renamed over the old one)
    const auto bytes = text.toStdString();
    const auto temp = file.getSiblingFile (file.getFileName() + ".tmp-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    const auto tempPath = temp.getFullPathName().toStdString();
    const int fd = ::open (tempPath.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
        return;
    auto ok = ::write (fd, bytes.data(), bytes.size()) == (ssize_t) bytes.size();
    ok = ::fsync (fd) == 0 && ok;
    ok = ::close (fd) == 0 && ok;
    if (! ok || ::rename (tempPath.c_str(), file.getFullPathName().toRawUTF8()) != 0)
        ::unlink (tempPath.c_str());
   #else
    juce::String error; // (Windows: %APPDATA% is the user's own; safewrite's checked swap)
    safewrite::writeText (file, text, error, false, false, "\n");
   #endif
}

std::shared_ptr<cc::Account> account()
{
    auto& s = store();
    std::string code;
    {
        const std::lock_guard<std::mutex> l (s.m);
        loadLocked (s);
        if (s.code.empty())
            return nullptr;
        if (s.account != nullptr)
            return s.account;
        code = s.code;
    }
    auto a = std::make_shared<cc::Account>();
    cc::derive (code, *a); // (~50 ms, outside the lock)
    const std::lock_guard<std::mutex> l (s.m);
    if (s.code == code && s.account == nullptr)
        s.account = a;
    return s.code == code ? a : nullptr;
}

// the projects whose copy waits, kept in the file so a quit before the upload loses nothing (sent at the next start)
void setPending (const juce::File& f, bool waiting)
{
    auto& s = store();
    const std::lock_guard<std::mutex> l (s.m);
    loadLocked (s);
    if (cloudpending::set (s.pending, f.getFullPathName(), waiting)) // (capped at 200 on every save too)
        saveLocked (s);
}

juce::String env (const char* name) { return juce::SystemStats::getEnvironmentVariable (name, {}); }

// ---- HTTP ---------------------------------------------------------------------------------------------------------

// text from the server: through utf8text (broken UTF-8 never reaches juce::String unchecked)
juce::String textOf (const juce::MemoryBlock& data)
{
    return lynx::utf8text::toJuce (std::string ((const char*) data.getData(), data.getSize()));
}

struct Response
{
    int status = 0; // 0: no answer
    juce::MemoryBlock data;
    juce::String error;

    juce::String json (const char* key) const
    {
        const auto v = safejson::parse (textOf (data));
        return v.getProperty (key, {}).toString();
    }
};

juce::String humanError (const Response& r)
{
    if (r.status == 0)
        return r.error.isNotEmpty() ? r.error : tr ("no answer from the server");
    const auto said = r.json ("error");
    return said.isNotEmpty() ? said : tr ("the server answered {0}", { juce::String (r.status) });
}

Response http (const juce::String& method, const juce::String& path, const cc::Account& a, const juce::StringPairArray& extra,
               const juce::MemoryBlock* body, int timeoutSeconds, const std::atomic<bool>* stop = nullptr)
{
    Response r;
    if (stop == nullptr)
        stop = &quitting;
    if (quitting)
        return r;
    if (offline::enabled())
    {
        r.error = tr ("Offline mode is on");
        return r;
    }
    const auto url = endpoint() + path;
    juce::StringArray headers { "X-Lynx-Account: " + juce::String (a.id), "Authorization: Bearer " + juce::String (a.token) };
    for (const auto& k : extra.getAllKeys())
        headers.add (k + ": " + extra[k]);
   #if JUCE_LINUX || JUCE_BSD
    // (LYNX is built without libcurl, JUCE_USE_CURL=0: the curl program does it, like crash reports. The token goes in a
    // file only this user can read, never on curl's command line, which other users of the computer can see)
    const auto folder = platform::cacheFolder ("cloud-copies").getChildFile (juce::Uuid().toDashedString());
    folder.createDirectory();
    ::chmod (folder.getFullPathName().toRawUTF8(), 0700);
    const auto headerFile = folder.getChildFile ("h"), bodyFile = folder.getChildFile ("b"), outFile = folder.getChildFile ("o");
    headerFile.replaceWithText (headers.joinIntoString ("\n") + "\n", false, false, "\n");
    juce::StringArray args { "curl", "-sS", "--proto", "=http,https", "--max-redirs", "0", "--connect-timeout", "15", "--speed-limit", "1024", "--speed-time", "20", "-m", juce::String (timeoutSeconds), "-X", method,
                             "-H", "@" + headerFile.getFullPathName(), "-o", outFile.getFullPathName(), "-w", "%{http_code}" };
    if (body != nullptr)
    {
        bodyFile.replaceWithData (body->getData(), body->getSize());
        args.addArray ({ "-H", "Content-Type: application/octet-stream", "--data-binary", "@" + bodyFile.getFullPathName() });
    }
    args.add (url);
    juce::ChildProcess curl;
    if (! curl.start (args, juce::ChildProcess::wantStdOut))
        r.error = tr ("the curl program is missing (install curl, then try again)");
    else
    {
        const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) (timeoutSeconds + 2) * 1000;
        while (curl.isRunning())
        {
            if (stop->load() || quitting.load() || juce::Time::getMillisecondCounter() > until)
            {
                curl.kill();
                curl.waitForProcessToFinish (2000);
                r.error = tr ("cancelled");
                break;
            }
            juce::Thread::sleep (20);
        }
        if (r.error.isEmpty())
        {
            r.status = curl.readAllProcessOutput().trim().getIntValue();
            if (r.status == 0)
                r.error = tr ("no answer from the server");
            outFile.loadFileAsData (r.data);
        }
    }
    folder.deleteRecursively();
   #else
    auto u = juce::URL (url);
    if (body != nullptr)
        u = u.withPOSTData (*body);
    juce::WebInputStream stream (u, body != nullptr);
    stream.withExtraHeaders (headers.joinIntoString ("\r\n") + (body != nullptr ? "\r\nContent-Type: application/octet-stream" : ""))
        .withCustomRequestCommand (method)
        .withConnectionTimeout (15000) // (each wait at most 15 s; the quit cancels it at once: beginShutdown)
        .withNumRedirectsToFollow (0);
    juce::ignoreUnused (timeoutSeconds);
    if (stop->load() || ! openStreams().add (&stream)) // (refused once the quit began: never a stream its cancel missed)
        return r;
    struct Clear
    {
        juce::WebInputStream* stream;
        ~Clear() { openStreams().remove (stream); }
    } clear { &stream };
    if (stream.connect (nullptr))
    {
        r.status = stream.getStatusCode();
        char buffer[65536];
        while (! stop->load() && ! stream.isExhausted())
        {
            const auto n = stream.read (buffer, (int) sizeof buffer);
            if (n <= 0)
                break;
            r.data.append (buffer, (size_t) n);
        }
    }
    if (stop->load())
    {
        r.status = 0; // (192d: the quit has begun; nothing translated or shared is touched any more)
        return r;
    }
    if (r.status == 0)
        r.error = tr ("no answer from the server");
   #endif
    return r;
}

// ---- what this run knows (for the Versions line) ------------------------------------------------------------------

struct Known
{
    juce::int64 sentMs = 0;      // this run's last good upload
    bool waiting = false;         // queued, not sent yet
    juce::String problem;         // the last upload's failure
    int copies = -1;              // from the last listing (-1: not listed)
};

std::mutex knownLock;
std::map<juce::String, Known>& known()
{
    static std::map<juce::String, Known> k;
    return k;
}

juce::String keyOf (const juce::File& f) { return f.getFullPathName(); }

void notifyLater (ui::Notice n)
{
    juce::MessageManager::callAsync ([n = std::move (n)]() mutable { ui::notify (std::move (n)); });
}

// ---- the uploads --------------------------------------------------------------------------------------------------

class Uploader final : private juce::Thread
{
public:
    Uploader() : juce::Thread ("LYNX cloud copies") {}
    ~Uploader() override { stopFor (-1); }

    void add (const juce::File& file)
    {
        const auto now = juce::Time::currentTimeMillis();
        {
            const std::lock_guard<std::mutex> l (m);
            auto& p = pending[keyOf (file)];
            p.file = file;
            const auto last = lastSent.count (keyOf (file)) != 0 ? lastSent[keyOf (file)] : 0;
            p.due = juce::jmax (now + 1500, last + minGapMs());
            p.attempts = 0;
        }
        {
            const std::lock_guard<std::mutex> l (knownLock);
            known()[keyOf (file)].waiting = true;
        }
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        notify();
    }

    // The quit (192a): the saves still waiting whose "pending" mark the thread had no time to write; marked as written now
    std::vector<juce::File> takeUnkept()
    {
        std::vector<juce::File> out;
        const std::lock_guard<std::mutex> l (m);
        for (auto& [path, p] : pending)
            if (! std::exchange (p.kept, true))
                out.push_back (p.file);
        return out;
    }

    // the quit's first step: nothing waits here
    void requestStop()
    {
        stopping = true;
        signalThreadShouldExit();
        notify();
    }

    // true once the thread has ended (within `ms`); false: it is still in a request that cannot be cut short
    bool stopFor (int ms)
    {
        stopping = true;
        signalThreadShouldExit();
        notify();
        return waitForThreadToExit (ms);
    }

private:
    struct Pending
    {
        juce::File file;
        juce::int64 due = 0;
        int attempts = 0;
        bool kept = false; // written as "pending" in the settings file (by this thread, never the message thread)
    };
    std::mutex m;
    std::map<juce::String, Pending> pending;
    std::map<juce::String, juce::int64> lastSent;
    std::atomic<bool> stopping { false };
    int failuresInARow = 0;
    // test-only (LYNX_TEST_MODE=1): the coordinator's quit row. LYNX_CLOUD_TEST_QUIT_MS: the app is asked to quit this long
    // after an upload starts; LYNX_CLOUD_TEST_STUCK_MS: after the stop, the thread stays this long in "the request" (as a
    // call stuck in the system's network code would), so the quit's "still under way after 2 s" path is the one taken
    const int testQuitMs = platform::testMode() ? juce::jmax (0, env ("LYNX_CLOUD_TEST_QUIT_MS").getIntValue()) : 0;
    const int testStuckMs = platform::testMode() ? juce::jmax (0, env ("LYNX_CLOUD_TEST_STUCK_MS").getIntValue()) : 0;
    bool testQuitAsked = false;

    static juce::int64 minGapMs()
    {
        if (platform::testMode())
            if (const auto s = env ("LYNX_CLOUD_MIN_GAP_S"); s.isNotEmpty())
                return juce::jmax (0, s.getIntValue()) * 1000ll;
        return 5 * 60 * 1000;
    }

    void run() override
    {
        while (! threadShouldExit())
        {
            // (kept until it is sent: a quit first leaves it for the next start)
            std::vector<juce::File> toKeep;
            {
                const std::lock_guard<std::mutex> l (m);
                for (auto& [path, p] : pending)
                    if (! std::exchange (p.kept, true))
                        toKeep.push_back (p.file);
            }
            for (const auto& f : toKeep)
                setPending (f, true);
            Pending next;
            bool have = false;
            juce::int64 waitMs = 60000;
            {
                const std::lock_guard<std::mutex> l (m);
                const auto now = juce::Time::currentTimeMillis();
                for (auto it = pending.begin(); it != pending.end(); ++it)
                {
                    if (it->second.due <= now)
                    {
                        next = it->second;
                        pending.erase (it);
                        have = true;
                        break;
                    }
                    waitMs = juce::jmin (waitMs, it->second.due - now);
                }
            }
            if (! have)
            {
                wait (juce::jlimit (50, 60000, (int) waitMs));
                continue;
            }
            process (next);
        }
    }

    // the copy of `f` was sent or given up: no longer "pending", unless a newer save queued it again meanwhile
    void done (const juce::File& f)
    {
        {
            const std::lock_guard<std::mutex> l (m);
            if (pending.count (keyOf (f)) != 0)
                return;
        }
        setPending (f, false);
    }

    void retryLater (Pending p, juce::int64 inMs)
    {
        p.due = juce::Time::currentTimeMillis() + inMs;
        const std::lock_guard<std::mutex> l (m);
        if (pending.count (keyOf (p.file)) == 0) // (a newer save queued meanwhile wins)
            pending[keyOf (p.file)] = p;
    }

    void setKnown (const juce::File& f, std::function<void (Known&)> change)
    {
        const std::lock_guard<std::mutex> l (knownLock);
        change (known()[keyOf (f)]);
    }

    void problem (const juce::String& id, const juce::String& text, const juce::String& detail)
    {
        ui::Notice n;
        n.kind = ui::Notice::Kind::problem;
        n.id = id;
        n.text = text;
        n.detail = detail;
        notifyLater (std::move (n));
    }

    void process (Pending p)
    {
        if (! enabled())
        {
            setKnown (p.file, [] (Known& k) { k.waiting = false; });
            done (p.file);
            return;
        }
        if (pausedReason().isNotEmpty())
        {
            retryLater (p, 60000); // (no connection at all; looked at again in a minute)
            return;
        }
        const auto a = account();
        if (a == nullptr)
        {
            done (p.file);
            return;
        }
        juce::MemoryBlock plain;
        if (! p.file.existsAsFile() || p.file.getSize() > maxProjectBytes || ! p.file.loadFileAsData (plain))
        {
            setKnown (p.file, [] (Known& k) { k.waiting = false; });
            done (p.file);
            return;
        }
        juce::MemoryOutputStream packed;
        {
            juce::GZIPCompressorOutputStream zip (packed, 6);
            zip.write (plain.getData(), plain.getSize());
        }
        if ((juce::int64) packed.getDataSize() + (juce::int64) cc::overhead > maxSealedBytes)
        {
            setKnown (p.file, [] (Known& k) { k.waiting = false; k.problem = tr ("too big for cloud copies"); });
            done (p.file);
            problem ("cloud.tooBig", tr ("This project is too big for cloud copies"),
                     tr ("{0}: at most 32 MB packed. It stays on this computer only.", { p.file.getFileName() }));
            return;
        }
        auto* meta = new juce::DynamicObject();
        meta->setProperty ("v", 1);
        meta->setProperty ("name", p.file.getFileNameWithoutExtension());
        meta->setProperty ("path", p.file.getFullPathName());
        meta->setProperty ("saved", p.file.getLastModificationTime().toMilliseconds());
        meta->setProperty ("lynx", JUCE_APPLICATION_VERSION_STRING);
        meta->setProperty ("size", (juce::int64) plain.getSize());
        meta->setProperty ("digest", juce::String (cc::digest ((const std::uint8_t*) plain.getData(), plain.getSize())));
        const auto metaText = juce::JSON::toString (juce::var (meta), true).toStdString();
        const auto project = cc::projectId (*a, p.file.getFullPathName().toStdString()), copy = cc::newId();
        const auto sealedMeta = cc::seal (*a, project, copy, "meta", std::vector<std::uint8_t> (metaText.begin(), metaText.end()));
        const auto* bytes = (const std::uint8_t*) packed.getData();
        const auto sealedBody = cc::seal (*a, project, copy, "body", std::vector<std::uint8_t> (bytes, bytes + packed.getDataSize()));
        juce::StringPairArray extra;
        extra.set ("X-Lynx-Meta", juce::Base64::toBase64 (sealedMeta.data(), sealedMeta.size()));
        const juce::MemoryBlock body (sealedBody.data(), sealedBody.size());
        if (testQuitMs > 0 && ! std::exchange (testQuitAsked, true))
            juce::MessageManager::callAsync ([ms = testQuitMs] {
                juce::Timer::callAfterDelay (ms, [] { juce::JUCEApplicationBase::quit(); });
            });
        // (the same copy id on every try: a retry after a lost answer replaces the copy instead of adding one)
        {
            const auto r = http ("POST", "/copies/" + juce::String (project) + "/" + juce::String (copy), *a, extra, &body, 1800, &stopping);
            if (stopping)
            {
                if (testStuckMs > 0)
                    juce::Thread::sleep (testStuckMs); // (touches nothing shared: the process may be ending around it)
                return;
            }
            if (r.status == 201)
            {
                failuresInARow = 0;
                const auto now = juce::Time::currentTimeMillis();
                {
                    const std::lock_guard<std::mutex> l (m);
                    lastSent[keyOf (p.file)] = now;
                }
                setKnown (p.file, [now] (Known& k) {
                    k.sentMs = now;
                    k.waiting = false;
                    k.problem = {};
                    if (k.copies >= 0)
                        k.copies += 1;
                });
                done (p.file);
                juce::MessageManager::callAsync ([] { ui::dismiss ("cloud.failed"); });
                return;
            }
            const auto code = r.json ("code");
            if (r.status == 507 && code == "quota")
            {
                setKnown (p.file, [] (Known& k) { k.waiting = false; k.problem = tr ("cloud copies full"); });
                done (p.file);
                problem ("cloud.full", tr ("Cloud copies are full"),
                         tr ("Delete older copies in File > Versions > Cloud copies. {0} was not sent.", { p.file.getFileName() }));
                return;
            }
            if (r.status == 507)
            {
                setKnown (p.file, [] (Known& k) { k.problem = tr ("the server's storage is full"); });
                problem ("cloud.serverFull", tr ("The cloud copies server is full for now"), tr ("LYNX SHARE tries again in an hour."));
                retryLater (p, 60 * 60 * 1000);
                return;
            }
            if (r.status == 413)
            {
                setKnown (p.file, [] (Known& k) { k.waiting = false; k.problem = tr ("too big for cloud copies"); });
                done (p.file);
                problem ("cloud.tooBig", tr ("This project is too big for cloud copies"),
                         tr ("{0}: at most 32 MB packed. It stays on this computer only.", { p.file.getFileName() }));
                return;
            }
            if (r.status == 401)
            {
                setKnown (p.file, [] (Known& k) { k.waiting = false; k.problem = tr ("the server refused this recovery code"); });
                done (p.file);
                problem ("cloud.refused", tr ("The server refused this recovery code"), tr ("Cloud copies are not being sent. Settings > General > Backup."));
                return;
            }
            // no answer, 429 or a server fault: later, with a growing wait (1, 2, 4 ... 60 minutes)
            ++p.attempts;
            ++failuresInARow;
            const auto why = humanError (r);
            setKnown (p.file, [why] (Known& k) { k.problem = why; });
            if (failuresInARow == 3)
                problem ("cloud.failed", tr ("Cloud copies could not be sent"), tr ("{0}. LYNX SHARE keeps trying; your projects are saved on this computer.", { why }));
            const auto minutes = r.status == 429 ? 10 : juce::jmin (60, 1 << juce::jmin (6, p.attempts - 1));
            const auto testWait = platform::testMode() && env ("LYNX_CLOUD_RETRY_S").isNotEmpty() ? env ("LYNX_CLOUD_RETRY_S").getIntValue() * 1000ll : -1ll;
            retryLater (p, testWait >= 0 ? testWait : minutes * 60 * 1000ll);
        }
    }
};

std::mutex uploaderLock;
std::unique_ptr<Uploader>& uploader()
{
    static std::unique_ptr<Uploader> u;
    return u;
}

juce::String sizeText (juce::int64 bytes)
{
    if (bytes < 1024)
        return juce::String (bytes) + " B";
    if (bytes < 1024 * 1024)
        return juce::String ((double) bytes / 1024.0, 1) + " KB";
    return juce::String ((double) bytes / (1024.0 * 1024.0), 1) + " MB";
}

juce::String agoText (juce::int64 ms, juce::int64 now)
{
    const auto minutes = juce::jmax ((juce::int64) 0, (now - ms) / 60000);
    if (minutes < 1)
        return tr ("just now");
    if (minutes < 60)
        return tr ("{0} min ago", { juce::String (minutes) });
    if (minutes < 48 * 60)
        return tr ("{0} h ago", { juce::String (minutes / 60) });
    return tr ("{0} d ago", { juce::String (minutes / (60 * 24)) });
}
} // namespace

// ---- the switch ---------------------------------------------------------------------------------------------------

bool enabled()
{
    auto& s = store();
    const std::lock_guard<std::mutex> l (s.m);
    loadLocked (s);
    return s.on && ! s.code.empty();
}

bool hasCode()
{
    auto& s = store();
    const std::lock_guard<std::mutex> l (s.m);
    loadLocked (s);
    return ! s.code.empty();
}

juce::String code()
{
    auto& s = store();
    const std::lock_guard<std::mutex> l (s.m);
    loadLocked (s);
    return juce::String (s.code);
}

void setEnabled (bool on)
{
    auto& s = store();
    const std::lock_guard<std::mutex> l (s.m);
    loadLocked (s);
    s.on = on && ! s.code.empty();
    saveLocked (s);
}

bool useCode (const juce::String& typed)
{
    const auto parsed = cc::parseCode (typed.toStdString());
    if (! parsed)
        return false;
    {
        auto& s = store();
        const std::lock_guard<std::mutex> l (s.m);
        loadLocked (s);
        if (s.code != *parsed)
            s.account = nullptr;
        s.code = *parsed;
        s.on = true;
        saveLocked (s);
    }
    const std::lock_guard<std::mutex> l (knownLock);
    for (auto& [path, k] : known())
        k.copies = -1; // (another account: nothing known about it yet)
    return true;
}

juce::String pausedReason()
{
    if (offline::enabled())
        return tr ("Offline mode is on");
    if (platform::testMode()) // (a test run connects only to the server it names)
        return env ("LYNX_CLOUD_ENDPOINT").isEmpty() ? tr ("a test run") : juce::String();
    if (demo::active())
        return tr ("a demo run");
    return {};
}

juce::String endpoint()
{
    if (platform::testMode())
        if (const auto e = env ("LYNX_CLOUD_ENDPOINT"); e.isNotEmpty())
            return e.trimCharactersAtEnd ("/");
    return defaultEndpoint;
}

void noteSaved (const juce::File& projectFile)
{
    if (! enabled() || projectFile == juce::File() || ! projectFile.hasFileExtension (".lynx"))
        return;
    const std::lock_guard<std::mutex> l (uploaderLock);
    if (quitting)
    {
        setPending (projectFile, true); // (a save answered during the quit: never sent now, so it goes at the next start; 192a)
        return;
    }
    if (uploader() == nullptr)
        uploader() = std::make_unique<Uploader>();
    uploader()->add (projectFile);
}

void begin()
{
    if (! enabled())
        return;
    std::vector<juce::String> waiting;
    {
        auto& s = store();
        const std::lock_guard<std::mutex> l (s.m);
        waiting = s.pending;
    }
    if (waiting.empty())
        return;
    juce::Timer::callAfterDelay (platform::testMode() ? 3000 : 30000, [waiting] { // (not in the start's way)
        // (192d / coordinator: asked again now; switched off or offline meanwhile: the entries stay for a later start)
        if (! cloudpending::resendNow (enabled(), hasCode(), offline::enabled()))
            return;
        for (const auto& path : waiting)
            if (const juce::File f (path); f.existsAsFile())
                noteSaved (f);
            else
                setPending (f, false);
    });
}

bool leftBehind() { return leftRunning.load(); }

void beginShutdown()
{
    // (coordinator, 0.1.36: the quit never waits for a cloud copy with a window on the screen. Here, at the quit's first
    // step: every request is cut at once — curl killed, an open juce::WebInputStream cancelled — and nothing waits)
    if (quitShutdownStart.load() == 0)
        quitShutdownStart = juce::Time::getMillisecondCounter();
    quitting = true;
    {
        const std::lock_guard<std::mutex> l (uploaderLock); // (first: a request with its own stop flag sees it at once; 192d)
        if (auto& u = uploader(); u != nullptr)
            u->requestStop();
    }
   #if ! (JUCE_LINUX || JUCE_BSD) // (Linux: curl watches `quitting` and is killed)
    openStreams().quit(); // (marks the quit and cancels under one lock: a request that registers later is refused)
   #endif
}

void windowsGone()
{
    windowsGoneAt = juce::Time::getMillisecondCounter();
}

void shutdown()
{
    // Late in the quit, after the windows are gone and the hang watch has stopped (no "not responding" file can come of
    // it): at most 50 ms for what beginShutdown cut to end. A thread still in a request after that (one stuck in the
    // system's network code) is left to the process's end: LYNX then leaves through crashguard::exitNow (Main.cpp), so no
    // static object is torn down under it; it touches nothing shared once its stop flag is set. Its copy stays
    // "pending" and goes at the next start.
    beginShutdown(); // (in case the first step did not run)
    const auto started = juce::Time::getMillisecondCounter();
    // (50 ms: a cut request ends in a few; on a Mac the hidden windows stay on the screen until the message thread is free
    // again, so every millisecond here is seen; the Mac row in run 52446330057 saw the 1 s of before)
    const auto until = started + 50;
    while (windowJobs.load() > 0 && juce::Time::getMillisecondCounter() < until)
        juce::Thread::sleep (5);
    if (windowJobs.load() > 0)
        leftRunning = true;
    bool hadUploader = false;
    {
        const std::lock_guard<std::mutex> l (uploaderLock);
        if (auto& u = uploader(); u != nullptr)
        {
            hadUploader = true;
            // (192a: project B saved while A's upload was still under way waits in the queue unmarked; the thread is stopped
            // now, so its mark is written here, after the windows are gone and before the settings are flushed)
            for (const auto& f : u->takeUnkept())
                setPending (f, true);
            const auto now = juce::Time::getMillisecondCounter();
            if (u->stopFor ((int) juce::jmax (20u, until > now ? until - now : 0u)))
                u.reset();
            else
            {
                leftRunning = true;
                u.release(); // (never destroyed: the process ends through exitNow)
            }
        }
    }
    const auto waited = (int) (juce::Time::getMillisecondCounter() - started);
    const auto gone = windowsGoneAt.load() != 0 ? (int) (windowsGoneAt.load() - quitShutdownStart.load()) : -1;
    juce::String line;
    line << "cloud copies: the quit waited " << waited << " ms (windows gone " << gone << " ms after the quit began, before this wait)";
    if (leftRunning)
        line << "; a request is still under way: left to the process's end (exitNow), its copy stays pending";
    if (leftRunning)
        std::fprintf (stderr, "%s\n", line.toRawUTF8());
    if (platform::testMode() && (hadUploader || leftRunning || env ("LYNX_CLOUD_ENDPOINT").isNotEmpty()))
        platform::testModeLog (line);
}

juce::String statusLine (const juce::File& file)
{
    if (! enabled())
        return hasCode() ? tr ("Cloud copies are off") : tr ("Cloud copies are off (Settings > General > Backup)");
    if (const auto why = pausedReason(); why.isNotEmpty())
        return tr ("Cloud copies paused: {0}", { why });
    Known k;
    {
        const std::lock_guard<std::mutex> l (knownLock);
        if (const auto it = known().find (keyOf (file)); it != known().end())
            k = it->second;
    }
    juce::String line = tr ("Cloud copies on");
    if (k.copies >= 0)
        line = k.copies == 1 ? tr ("Cloud: 1 copy of this project") : tr ("Cloud: {0} copies of this project", { juce::String (k.copies) });
    if (k.waiting)
        line << "  ·  " << tr ("a copy is waiting to be sent");
    else if (k.sentMs > 0)
        line << "  ·  " << tr ("last sent {0}", { agoText (k.sentMs, juce::Time::currentTimeMillis()) });
    if (k.problem.isNotEmpty() && ! k.waiting)
        line << "  ·  " << k.problem;
    else if (k.problem.isNotEmpty())
        line << "  ·  " << tr ("last try: {0}", { k.problem });
    return line;
}

// ---- the server's list, restore, delete ---------------------------------------------------------------------------

Listing list()
{
    Listing out;
    if (const auto why = pausedReason(); why.isNotEmpty())
    {
        out.error = why;
        return out;
    }
    const auto a = account();
    if (a == nullptr)
    {
        out.error = tr ("no recovery code on this computer");
        return out;
    }
    const auto r = http ("GET", "/copies", *a, {}, nullptr, 30);
    if (r.status != 200)
    {
        out.error = humanError (r);
        return out;
    }
    const auto v = safejson::parse (textOf (r.data));
    out.used = (juce::int64) v.getProperty ("used", 0);
    out.quota = (juce::int64) v.getProperty ("quota", 0);
    std::map<juce::String, int> perPath;
    if (const auto* copies = v.getProperty ("copies", {}).getArray())
        for (const auto& c : *copies)
        {
            Copy x;
            x.project = c.getProperty ("project", {}).toString().toStdString();
            x.copy = c.getProperty ("copy", {}).toString().toStdString();
            if (! cc::isId (x.project) || ! cc::isId (x.copy))
                continue;
            x.size = (juce::int64) c.getProperty ("size", 0);
            x.created = (juce::int64) c.getProperty ("created", 0);
            x.expires = (juce::int64) c.getProperty ("expires", 0);
            juce::MemoryOutputStream sealed;
            if (juce::Base64::convertFromBase64 (sealed, c.getProperty ("meta", {}).toString()))
            {
                const auto* b = (const std::uint8_t*) sealed.getData();
                if (const auto plain = cc::open (*a, x.project, x.copy, "meta", std::vector<std::uint8_t> (b, b + sealed.getDataSize())))
                {
                    const auto meta = safejson::parse (lynx::utf8text::toJuce (std::string (plain->begin(), plain->end())));
                    x.readable = meta.isObject();
                    x.name = meta.getProperty ("name", {}).toString();
                    x.path = meta.getProperty ("path", {}).toString();
                    x.version = meta.getProperty ("lynx", {}).toString();
                    x.savedMs = (juce::int64) meta.getProperty ("saved", 0);
                    x.plainSize = (juce::int64) meta.getProperty ("size", 0);
                    x.digest = meta.getProperty ("digest", {}).toString().toStdString();
                    if (x.readable && x.path.isNotEmpty())
                        perPath[x.path] += 1;
                }
            }
            out.copies.push_back (std::move (x));
        }
    const std::lock_guard<std::mutex> l (knownLock);
    for (auto& [path, k] : known())
        k.copies = 0;
    for (const auto& [path, n] : perPath)
        known()[path].copies = n;
    return out;
}

juce::String restore (const Copy& copy, const juce::File& target)
{
    if (const auto why = pausedReason(); why.isNotEmpty())
        return why;
    const auto a = account();
    if (a == nullptr)
        return tr ("no recovery code on this computer");
    const auto r = http ("GET", "/copies/" + juce::String (copy.project) + "/" + juce::String (copy.copy), *a, {}, nullptr, 120);
    if (r.status != 200)
        return humanError (r);
    const auto* b = (const std::uint8_t*) r.data.getData();
    const auto packed = cc::open (*a, copy.project, copy.copy, "body", std::vector<std::uint8_t> (b, b + r.data.getSize()));
    if (! packed)
        return tr ("this copy cannot be read with this recovery code");
    juce::MemoryInputStream in (packed->data(), packed->size(), false);
    juce::GZIPDecompressorInputStream unzip (in);
    juce::MemoryBlock plain;
    unzip.readIntoMemoryBlock (plain, maxProjectBytes + 1);
    if ((juce::int64) plain.getSize() > maxProjectBytes
        || (! copy.digest.empty() && cc::digest ((const std::uint8_t*) plain.getData(), plain.getSize()) != copy.digest))
        return tr ("the copy is damaged (its check failed)");
    juce::String error;
    if (! safewrite::writeData (target, plain.getData(), plain.getSize(), error))
        return error;
    return {};
}

juce::String remove (const Copy& copy)
{
    const auto a = account();
    if (a == nullptr)
        return tr ("no recovery code on this computer");
    const auto r = http ("DELETE", "/copies/" + juce::String (copy.project) + "/" + juce::String (copy.copy), *a, {}, nullptr, 30);
    return r.status == 204 || r.status == 404 ? juce::String() : humanError (r);
}

juce::String removeAll()
{
    const auto a = account();
    if (a == nullptr)
        return tr ("no recovery code on this computer");
    const auto r = http ("DELETE", "", *a, {}, nullptr, 30);
    if (r.status != 204)
        return humanError (r);
    const std::lock_guard<std::mutex> l (knownLock);
    for (auto& [path, k] : known())
        k.copies = 0;
    return {};
}

// ---- the windows --------------------------------------------------------------------------------------------------

namespace
{
juce::File restoreTarget (const Copy& c)
{
    const juce::File original (c.path);
    if (c.path.isEmpty() || ! juce::File::isAbsolutePath (c.path) || ! original.getParentDirectory().isDirectory())
        return {};
    if (! original.exists())
        return original;
    const auto when = juce::Time (c.savedMs > 0 ? c.savedMs : c.created * 1000).formatted ("%Y-%m-%d %H-%M");
    return original.getParentDirectory().getNonexistentChildFile (original.getFileNameWithoutExtension() + " (cloud copy " + when + ")",
                                                                  original.getFileExtension(), false);
}

class CloudWindow final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit CloudWindow (std::function<void (const juce::File&)> open) : openFile (std::move (open))
    {
        setComponentID ("cloud");
        status.setComponentID ("cloud.status");
        list.setComponentID ("cloud.list");
        restoreButton.setComponentID ("cloud.restore");
        deleteButton.setComponentID ("cloud.delete");
        refreshButton.setComponentID ("cloud.refresh");
        deleteAllButton.setComponentID ("cloud.deleteAll");
        codeButton.setComponentID ("cloud.code");

        status.setFont (theme::font (theme::type::small));
        status.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (status);
        list.setModel (this);
        list.setRowHeight (44);
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg1);
        addAndMakeVisible (list);
        restoreButton.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        restoreButton.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        restoreButton.setTooltip (tr ("Writes the chosen copy back as a file (where it was, or beside the file there now) and opens it"));
        deleteButton.setTooltip (tr ("Deletes the chosen copy from the server"));
        deleteAllButton.setTooltip (tr ("Deletes every cloud copy of this recovery code from the server"));
        codeButton.setTooltip (tr ("Shows the recovery code again, or uses another one"));
        for (auto* b : { &restoreButton, &deleteButton, &refreshButton, &deleteAllButton, &codeButton })
            addAndMakeVisible (b);
        restoreButton.onClick = [this] { restoreSelected(); };
        deleteButton.onClick = [this] { deleteSelected(); };
        refreshButton.onClick = [this] { reload(); };
        deleteAllButton.onClick = [this] { deleteAll(); };
        codeButton.onClick = [] { cloud::showSetup ({}); };
        setSize (640, 440);
        reload();
    }

    ~CloudWindow() override { alive->store (false); }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12, 10);
        status.setBounds (area.removeFromTop (36));
        area.removeFromTop (4);
        auto buttons = area.removeFromBottom (30);
        area.removeFromBottom (8);
        restoreButton.setBounds (buttons.removeFromLeft (110));
        buttons.removeFromLeft (8);
        deleteButton.setBounds (buttons.removeFromLeft (90));
        buttons.removeFromLeft (8);
        refreshButton.setBounds (buttons.removeFromLeft (90));
        deleteAllButton.setBounds (buttons.removeFromRight (170));
        buttons.removeFromRight (8);
        codeButton.setBounds (buttons.removeFromRight (130));
        list.setBounds (area);
    }

private:
    std::function<void (const juce::File&)> openFile;
    juce::Label status;
    juce::ListBox list;
    juce::TextButton restoreButton { tr ("Restore") }, deleteButton { tr ("Delete") }, refreshButton { tr ("Refresh") },
        deleteAllButton { tr ("Delete all my cloud copies...") }, codeButton { tr ("Recovery code...") };
    Listing shown;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    bool busy = false;

    // `work` runs on a thread of its own; `then` on the message thread, while this window is still open
    template <typename Result>
    void inBackground (std::function<Result()> work, std::function<void (CloudWindow&, Result)> then)
    {
        busy = true;
        updateButtons();
        ++windowJobs; // (shutdown() waits for it)
        juce::Thread::launch ([work = std::move (work), then = std::move (then), alive = alive, safe = juce::Component::SafePointer<CloudWindow> (this)] {
            auto result = work();
            if (quitting)
            {
                --windowJobs;
                return;
            }
            --windowJobs;
            juce::MessageManager::callAsync ([then, result = std::move (result), alive, safe]() mutable {
                if (! alive->load() || safe == nullptr)
                    return;
                safe->busy = false;
                then (*safe, std::move (result));
                safe->updateButtons();
            });
        });
    }

    void reload()
    {
        status.setText (tr ("Asking the server..."), juce::dontSendNotification);
        inBackground<Listing> ([] { return cloud::list(); }, [] (CloudWindow& w, Listing l) {
            w.shown = std::move (l);
            w.list.updateContent();
            w.list.deselectAllRows();
            w.list.repaint();
            w.showStatus();
        });
    }

    void showStatus()
    {
        if (shown.error.isNotEmpty())
        {
            status.setText (tr ("The cloud copies could not be listed: {0}", { shown.error }), juce::dontSendNotification);
            return;
        }
        juce::String line;
        if (shown.copies.empty())
            line = tr ("No cloud copies for this recovery code.") + " " + tr ("A copy is sent after each save while the switch is on (Settings > General > Backup).");
        else
            line = shown.copies.size() == 1
                       ? tr ("1 copy, {0} of {1} used. Each copy is kept 14 days; a project keeps its newest 10.", { sizeText (shown.used), sizeText (shown.quota) })
                       : tr ("{0} copies, {1} of {2} used. Each copy is kept 14 days; a project keeps its newest 10.",
                             { juce::String ((int) shown.copies.size()), sizeText (shown.used), sizeText (shown.quota) });
        if (! cloud::enabled())
            line << " " << tr ("The switch is off: no new copies are sent (this window still asks the server for the list).");
        status.setText (line, juce::dontSendNotification);
    }

    const Copy* selected() const
    {
        const auto row = list.getSelectedRow();
        return row >= 0 && row < (int) shown.copies.size() ? &shown.copies[(std::size_t) row] : nullptr;
    }

    void updateButtons()
    {
        const auto* c = selected();
        restoreButton.setEnabled (! busy && c != nullptr && c->readable);
        deleteButton.setEnabled (! busy && c != nullptr);
        refreshButton.setEnabled (! busy);
        deleteAllButton.setEnabled (! busy && ! shown.copies.empty());
    }

    void selectedRowsChanged (int) override { updateButtons(); }

    void restoreSelected()
    {
        const auto* c = selected();
        if (c == nullptr)
            return;
        const auto copy = *c;
        if (const auto target = restoreTarget (copy); target != juce::File())
        {
            restoreTo (copy, target);
            return;
        }
        // (the folder it was saved in is not on this computer: ask where)
        auto chooser = ui::makeSharedFileChooser (tr ("Restore the cloud copy as"),
                                                            platform::documentsFolder().getChildFile (copy.name.isNotEmpty() ? copy.name + ".lynx" : "Restored.lynx"),
                                                            "*.lynx");
        ui::launchChooser (chooser, juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [chooser, copy, safe = juce::Component::SafePointer<CloudWindow> (this)] (const juce::FileChooser& fc) {
                                  const auto file = fc.getResult();
                                  if (safe != nullptr && file != juce::File())
                                      safe->restoreTo (copy, file.withFileExtension (".lynx"));
                              });
    }

    void restoreTo (const Copy& copy, const juce::File& target)
    {
        status.setText (tr ("Restoring {0}...", { copy.name }), juce::dontSendNotification);
        inBackground<juce::String> ([copy, target] { return cloud::restore (copy, target); }, [target] (CloudWindow& w, juce::String error) {
            if (error.isNotEmpty())
            {
                w.status.setText (tr ("Not restored: {0}", { error }), juce::dontSendNotification);
                return;
            }
            w.status.setText (tr ("Restored as {0}", { target.getFullPathName() }), juce::dontSendNotification);
            ui::savedFile (tr ("Restored a cloud copy"), target);
            if (w.openFile)
                w.openFile (target);
        });
    }

    void deleteSelected()
    {
        const auto* c = selected();
        if (c == nullptr)
            return;
        const auto copy = *c;
        inBackground<juce::String> ([copy] { return cloud::remove (copy); }, [] (CloudWindow& w, juce::String error) {
            if (error.isNotEmpty())
                w.status.setText (tr ("Not deleted: {0}", { error }), juce::dontSendNotification);
            else
                w.reload();
        });
    }

    void deleteAll()
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (tr ("Delete all my cloud copies"))
                                          .withMessage (tr ("Every cloud copy of this recovery code is deleted from the server now. The project files on this computer stay."))
                                          .withButton (tr ("Delete all"))
                                          .withButton (tr ("Cancel")),
                                      [safe = juce::Component::SafePointer<CloudWindow> (this)] (int result) {
                                          if (result != 1 || safe == nullptr)
                                              return;
                                          safe->inBackground<juce::String> ([] { return cloud::removeAll(); }, [] (CloudWindow& w, juce::String error) {
                                              if (error.isNotEmpty())
                                                  w.status.setText (tr ("Not deleted: {0}", { error }), juce::dontSendNotification);
                                              else
                                                  w.reload();
                                          });
                                      });
    }

    int getNumRows() override { return (int) shown.copies.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected) override
    {
        if (row < 0 || row >= (int) shown.copies.size())
            return;
        const auto& c = shown.copies[(std::size_t) row];
        if (isSelected)
        {
            g.setColour (theme::colour::accentMuted);
            g.fillRect (0, 0, width, height);
        }
        g.setColour (theme::colour::border);
        g.fillRect (0, height - 1, width, 1);
        const auto now = juce::Time::currentTimeMillis();
        g.setFont (theme::font (theme::type::body, true));
        g.setColour (c.readable ? theme::colour::textPrimary : theme::colour::warning);
        g.drawText (c.readable ? c.name : tr ("Cannot be read with this recovery code"), 12, 4, width - 220, 18, juce::Justification::centredLeft, true);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textSecondary);
        const auto saved = c.savedMs > 0 ? c.savedMs : c.created * 1000;
        g.drawText (juce::Time (saved).formatted ("%Y-%m-%d %H:%M") + "  ·  " + agoText (saved, now), width - 210, 4, 200, 18,
                    juce::Justification::centredRight, true);
        const auto left = juce::jmax ((juce::int64) 0, (c.expires * 1000 - now) / (24 * 3600 * 1000));
        g.drawText ((c.path.isNotEmpty() ? c.path + "  ·  " : juce::String()) + sizeText (c.plainSize > 0 ? c.plainSize : c.size) + "  ·  "
                        + tr ("deleted in {0} d", { juce::String (left) }),
                    12, 22, width - 24, 16, juce::Justification::centredLeft, true);
    }
};

class SetupWindow final : public juce::Component
{
public:
    explicit SetupWindow (std::function<void (bool)> d) : done (std::move (d))
    {
        setComponentID ("cloudSetup");
        // (it shows the recovery code: private however it is shown — its own window, docked, re-opened; 192d)
        getProperties().set ("lynxPrivateWindow", true);
        newButton.setComponentID ("cloudSetup.new");
        haveButton.setComponentID ("cloudSetup.have");
        codeBox.setComponentID ("cloudSetup.code");
        copyButton.setComponentID ("cloudSetup.copy");
        written.setComponentID ("cloudSetup.written");
        okButton.setComponentID ("cloudSetup.ok");
        cancelButton.setComponentID ("cloudSetup.cancel");
        problem.setComponentID ("cloudSetup.problem");

        intro.setFont (theme::font (theme::type::body));
        intro.setJustificationType (juce::Justification::topLeft);
        intro.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        problem.setFont (theme::font (theme::type::small));
        problem.setColour (juce::Label::textColourId, theme::colour::warning);
        codeBox.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 18.0f, juce::Font::bold)));
        codeBox.setJustification (juce::Justification::centred);
        for (auto* c : std::initializer_list<juce::Component*> { &intro, &newButton, &haveButton, &codeBox, &copyButton, &written, &okButton, &cancelButton, &problem })
            addChildComponent (c);
        okButton.setColour (juce::TextButton::buttonColourId, theme::colour::accent);
        okButton.setColour (juce::TextButton::textColourOffId, theme::colour::onAccent);
        newButton.onClick = [this] { showNew(); };
        haveButton.onClick = [this] { showHave(); };
        copyButton.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (codeBox.getText()); };
        written.onClick = [this] { okButton.setEnabled (written.getToggleState()); };
        codeBox.onTextChange = [this] { problem.setVisible (false); };
        okButton.onClick = [this] { finish(); };
        cancelButton.onClick = [this] { close (false); };
        if (cloud::hasCode())
            showKept();
        else
            showChoice();
        setSize (560, 330);
    }

    ~SetupWindow() override
    {
        if (done && ! answered)
            done (false);
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16, 14);
        auto bottom = area.removeFromBottom (30);
        cancelButton.setBounds (bottom.removeFromRight (100));
        bottom.removeFromRight (8);
        okButton.setBounds (bottom.removeFromRight (160));
        area.removeFromBottom (10);
        intro.setBounds (area.removeFromTop (page == Page::choice ? 130 : 96));
        area.removeFromTop (8);
        if (page == Page::choice)
        {
            newButton.setBounds (area.removeFromTop (34).withSizeKeepingCentre (300, 34));
            area.removeFromTop (10);
            haveButton.setBounds (area.removeFromTop (34).withSizeKeepingCentre (300, 34));
            return;
        }
        auto row = area.removeFromTop (36);
        copyButton.setBounds (row.removeFromRight (copyButton.isVisible() ? 80 : 0));
        if (copyButton.isVisible())
            row.removeFromRight (8);
        codeBox.setBounds (row);
        area.removeFromTop (8);
        written.setBounds (area.removeFromTop (24));
        problem.setBounds (area.removeFromTop (34));
        if (page == Page::kept)
            haveButton.setBounds (area.removeFromTop (30).removeFromLeft (220));
    }

private:
    enum class Page { choice, fresh, have, kept };
    Page page = Page::choice;
    std::function<void (bool)> done;
    bool answered = false;
    juce::Label intro, problem;
    juce::TextButton newButton { tr ("Make a new recovery code") }, haveButton { tr ("I have a recovery code") }, copyButton { tr ("Copy") },
        okButton { tr ("Turn on") }, cancelButton { tr ("Cancel") };
    juce::TextEditor codeBox;
    juce::ToggleButton written { tr ("I have written down or stored this recovery code") };

    void showOnly (std::initializer_list<juce::Component*> visible)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &intro, &newButton, &haveButton, &codeBox, &copyButton, &written, &okButton, &problem })
            c->setVisible (false);
        for (auto* c : visible)
            c->setVisible (true);
        cancelButton.setVisible (true);
        resized();
    }

    void showChoice()
    {
        page = Page::choice;
        intro.setText (tr ("Cloud copies keep an encrypted copy of each saved project on LYNX SHARE's server for 14 days (the newest 10 of each project, "
                           "200 MB in all), to restore on this or another computer. They are locked on this computer with a recovery code that "
                           "only you keep: the server cannot read them. Without the code no one can open them, not even LYNX SHARE."),
                       juce::dontSendNotification);
        showOnly ({ &intro, &newButton, &haveButton });
    }

    void showNew()
    {
        page = Page::fresh;
        intro.setText (tr ("Your recovery code. Write it down or store it somewhere safe, away from this computer: you need it to restore your "
                           "copies on another computer or after this one is lost. LYNX SHARE cannot recover it or make a new one for the same "
                           "copies."),
                       juce::dontSendNotification);
        codeBox.setReadOnly (true);
        codeBox.setText (juce::String (cc::formatCode (cc::newCode())), false);
        written.setToggleState (false, juce::dontSendNotification);
        okButton.setButtonText (tr ("Turn on"));
        okButton.setEnabled (false);
        showOnly ({ &intro, &codeBox, &copyButton, &written, &okButton });
    }

    void showHave()
    {
        page = Page::have;
        intro.setText (tr ("Type or paste the recovery code you were given when cloud copies were turned on (LYNXC- and 26 letters and digits)."),
                       juce::dontSendNotification);
        codeBox.setReadOnly (false);
        codeBox.setText ({}, false);
        okButton.setButtonText (tr ("Use this code"));
        okButton.setEnabled (true);
        showOnly ({ &intro, &codeBox, &okButton });
        codeBox.grabKeyboardFocus();
    }

    void showKept()
    {
        page = Page::kept;
        intro.setText (tr ("The recovery code kept on this computer. Anyone who has it can read and delete your cloud copies."), juce::dontSendNotification);
        codeBox.setReadOnly (true);
        codeBox.setText (juce::String (cc::formatCode (cloud::code().toStdString())), false);
        okButton.setButtonText (cloud::enabled() ? tr ("Close") : tr ("Turn on"));
        okButton.setEnabled (true);
        haveButton.setButtonText (tr ("Use another recovery code..."));
        showOnly ({ &intro, &codeBox, &copyButton, &okButton, &haveButton });
    }

    void finish()
    {
        if (page == Page::kept)
        {
            cloud::setEnabled (true);
            close (true);
            return;
        }
        if (! cloud::useCode (codeBox.getText()))
        {
            problem.setText (tr ("That is not a recovery code: check it and try again."), juce::dontSendNotification);
            problem.setVisible (true);
            return;
        }
        close (true);
    }

    void close (bool on)
    {
        answered = true;
        auto d = std::move (done);
        closeToolWindowOf (*this);
        if (d)
            d (on);
    }
};
} // namespace

void showWindow (std::function<void (const juce::File&)> openFile)
{
    if (auto* open = findToolWindow ("cloudCopies"))
    {
        open->toFront (true);
        return;
    }
    if (auto* w = openToolWindow (std::make_unique<CloudWindow> (std::move (openFile)), tr ("Cloud copies"), "cloudCopies"))
        w->setResizable (true, false);
}

void showSetup (std::function<void (bool)> done)
{
    // (it shows the recovery code: marked private, so a screen timelapse or stream leaves it out; 192d)
    if (auto* w = openToolWindow (std::make_unique<SetupWindow> (std::move (done)), tr ("Cloud copies"), "cloudSetup"))
        w->getProperties().set ("lynxPrivateWindow", true);
}
} // namespace lynx::cloud
