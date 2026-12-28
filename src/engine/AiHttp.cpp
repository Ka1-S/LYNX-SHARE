#include "engine/AiHttp.h"
#include "engine/SafeText.h"

#include "core/Offline.h"
#include "engine/LiveLink.h"
#include "engine/AiProvider.h"

#include <memory>
#include <thread>

namespace lynx::ai
{
juce::String HttpResult::header (const juce::String& name) const
{
    for (const auto& line : headers)
        if (line.upToFirstOccurrenceOf (":", false, false).trim().equalsIgnoreCase (name))
            return line.fromFirstOccurrenceOf (":", false, false).trim();
    return {};
}

juce::String userAgent() { return "LYNX-SHARE/" + juce::String (JUCE_APPLICATION_VERSION_STRING) + " (AI assistant)"; }

namespace
{
double now() { return juce::Time::getMillisecondCounterHiRes(); }
juce::String stallText (int seconds) { return "no answer for " + juce::String (seconds) + " seconds"; }
} // namespace

HttpResult request (const juce::String& method, const juce::String& url, const juce::StringArray& headers, const juce::String& body,
                    const std::function<bool (int, const char*, size_t)>& onData, const std::atomic<bool>& cancel, int connectSeconds,
                    int idleSeconds)
{
    HttpResult result;
    if (offline::enabled())
    {
        result.error = offline::whyShort;
        return result;
    }
#if JUCE_LINUX || JUCE_BSD
    std::vector<std::string> lines, answerHeaders;
    for (const auto& h : headers)
        lines.push_back (h.toStdString());
    std::string error;
    std::atomic<double> lastData { now() };
    const auto counted = [&onData, &lastData] (int status, const char* data, size_t size) {
        lastData = now();
        return onData (status, data, size);
    };
    // the idle limit, as on Windows and macOS: nothing for idleSeconds ends the request (libcurl's low-speed limit stays as
    // a second guard), checked with Stop in libcurl's progress callback
    std::atomic<bool> idle { false };
    const auto stop = [&cancel, &lastData, &idle, idleSeconds] {
        if (cancel.load())
            return true;
        if (now() - lastData.load() > idleSeconds * 1000.0)
        {
            idle = true;
            return true;
        }
        return false;
    };
    result.status = livelink::httpStream (method.toStdString(), url.toStdString(), lines, body.toStdString(), userAgent().toStdString(),
                                          connectSeconds, idleSeconds + 5, counted, stop, error, answerHeaders);
    result.error = lynx::utf8text::toJuce (error);
    for (const auto& h : answerHeaders)
        result.headers.add (lynx::utf8text::toJuce (h));
    result.cancelled = cancel.load();
    // libcurl's low-speed limit ended it: the same words as on Windows and macOS
    if (! result.cancelled && (idle.load() || (result.error.isNotEmpty() && now() - lastData.load() >= idleSeconds * 1000.0 - 500.0)))
    {
        result.stalled = true;
        result.error = stallText (idleSeconds);
    }
    if (result.cancelled)
        result.status = 0;
    return result;
#else
    auto target = juce::URL (url);
    if (method == "POST")
        target = target.withPOSTData (body);
    juce::WebInputStream web (target, method == "POST");
    web.withExtraHeaders ("User-Agent: " + userAgent() + "\r\n" + headers.joinIntoString ("\r\n"))
        .withConnectionTimeout (connectSeconds * 1000)
        .withNumRedirectsToFollow (0);
    if (method != "GET" && method != "POST")
        web.withCustomRequestCommand (method);
    // a watcher thread ends the stream (its read blocks until data arrives): on Stop, and when nothing came for idleSeconds
    // (the same idle limit libcurl applies on Linux)
    std::atomic<bool> finished { false }, stalled { false }, reading { false };
    std::atomic<double> lastData { now() };
    std::thread watcher ([&] {
        while (! finished.load())
        {
            if (cancel.load())
            {
                web.cancel();
                return;
            }
            if (reading.load() && now() - lastData.load() > idleSeconds * 1000.0)
            {
                stalled = true;
                web.cancel();
                return;
            }
            juce::Thread::sleep (50);
        }
    });
    struct Join
    {
        std::atomic<bool>& done;
        std::thread& t;
        ~Join()
        {
            done = true;
            if (t.joinable())
                t.join();
        }
    } join { finished, watcher };
    if (! web.connect (nullptr))
    {
        result.cancelled = cancel.load();
        result.status = 0;
        result.error = result.cancelled ? juce::String ("stopped") : juce::String ("no connection");
        return result;
    }
    result.status = web.getStatusCode();
    const auto responseHeaders = web.getResponseHeaders();
    for (const auto& key : responseHeaders.getAllKeys())
        result.headers.add (key + ": " + responseHeaders[key]);
    // WinINet's read waits until the whole requested size has come (or the answer ends), so a stream read in big
    // pieces arrives in bursts, long after it was sent: it is read a byte at a time (from WinINet's own buffer: cheap)
    // and handed on at each line's end, so every server-sent event shows as soon as it is complete
    std::string pending;
    lastData = now();
    reading = true;
    bool ended = false;
    while (! cancel.load() && ! stalled.load() && ! web.isExhausted())
    {
        char byte = 0;
        const auto got = web.read (&byte, 1);
        if (got < 0 || web.isError())
        {
            if (! stalled.load())
                result.error = "the connection ended";
            break;
        }
        if (got == 0)
        {
            if (web.isExhausted())
                break;
            juce::Thread::sleep (5);
            continue;
        }
        lastData = now();
        pending.push_back (byte);
        if (byte != '\n' && pending.size() < 8192)
            continue;
        try
        {
            if (! onData (result.status, pending.data(), pending.size()))
                ended = true;
        }
        catch (...)
        {
            result.error = "the answer could not be read";
            ended = true;
        }
        pending.clear();
        if (ended)
            break;
    }
    if (! ended && ! pending.empty() && ! cancel.load())
    {
        try
        {
            onData (result.status, pending.data(), pending.size());
        }
        catch (...)
        {
            result.error = "the answer could not be read";
        }
    }
    result.cancelled = cancel.load();
    if (stalled.load() && ! result.cancelled)
    {
        result.stalled = true;
        result.error = stallText (idleSeconds);
    }
    if (result.cancelled)
        result.status = 0;
    return result;
#endif
}

// ---------------------------------------------------------------------------------------------------------------------------
// `LYNX --aistreamtest <report>` (round 197d, 192d's notes): the request code against a small server on 127.0.0.1 that this
// check runs itself: (1) an answer handler that throws ends the request cleanly; (2) a stream that stops sending ends on its
// own after the idle time, with the same words on every system; (3) Stop ends a stalled stream at once.
namespace
{
struct TinyServer final : juce::Thread
{
    juce::StreamingSocket listener;
    std::atomic<int> port { 0 };
    TinyServer() : juce::Thread ("LYNX AI stream test server")
    {
        if (listener.createListener (0, "127.0.0.1"))
            port = listener.getBoundPort();
        startThread();
    }
    ~TinyServer() override
    {
        signalThreadShouldExit();
        listener.close();
        stopThread (4000);
    }
    void run() override
    {
        while (! threadShouldExit())
        {
            std::unique_ptr<juce::StreamingSocket> s (listener.waitForNextConnection());
            if (s == nullptr)
                continue;
            char buffer[4096];
            s->waitUntilReady (true, 2000);
            s->read (buffer, sizeof (buffer), false); // (the request; its contents don't matter here)
            const juce::String head = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n"
                                      "event: ping\ndata: {\"type\": \"ping\"}\n\n";
            s->write (head.toRawUTF8(), (int) head.getNumBytesAsUTF8());
            // then silence: a stalled stream (closed when the client gives up, or after 20 s)
            for (int i = 0; i < 400 && ! threadShouldExit() && s->isConnected(); ++i)
            {
                if (s->waitUntilReady (true, 50) == 1)
                {
                    char probe[64];
                    if (s->read (probe, sizeof (probe), false) <= 0)
                        break;
                }
            }
        }
    }
};
} // namespace

int streamSelfCheck (const juce::File& report)
{
    juce::String out;
    bool ok = true;
    const auto check = [&] (bool good, const juce::String& what) {
        out << (good ? "ok " : "FAIL ") << what << "\n";
        ok = ok && good;
    };
    TinyServer server;
    check (server.port > 0, "a server on 127.0.0.1");
    const auto url = "http://127.0.0.1:" + juce::String (server.port.load()) + "/v1/messages";
    std::atomic<bool> never { false };
    {
        const auto t0 = now();
        const auto r = request ("POST", url, { "Content-Type: application/json" }, "{}",
                                [] (int, const char*, size_t) -> bool { throw std::runtime_error ("a handler that throws"); }, never, 5, 10);
        check (r.status == 200 && r.error == "the answer could not be read" && ! r.cancelled,
               "a throwing answer handler ends the request: status " + juce::String (r.status) + ", '" + r.error + "', "
                   + juce::String ((now() - t0) / 1000.0, 1) + " s");
    }
    {
        const auto t0 = now();
        const auto r = request ("POST", url, { "Content-Type: application/json" }, "{}", [] (int, const char*, size_t) { return true; }, never, 5, 2);
        const auto took = (now() - t0) / 1000.0;
        check (r.stalled && r.error == "no answer for 2 seconds" && took >= 1.5 && took < 6.0,
               "a stalled stream ends on its own after the idle time: '" + r.error + "' after " + juce::String (took, 1) + " s");
    }
    {
        std::atomic<bool> stop { false };
        std::thread presser ([&stop] { juce::Thread::sleep (1000); stop = true; });
        const auto t0 = now();
        const auto r = request ("POST", url, { "Content-Type: application/json" }, "{}", [] (int, const char*, size_t) { return true; }, stop, 5, 30);
        presser.join();
        const auto took = (now() - t0) / 1000.0;
        check (r.cancelled && ! r.stalled && took < 3.0, "Stop ends a stalled stream: after " + juce::String (took, 1) + " s");
    }
    {
        // the quit's path: a request of the assistant (the Anthropic provider, as the session runs it) on a stalled stream,
        // ended by the flag the quit sets; the quit waits ~2 s at most, so this must end well within that
        ProviderConfig config;
        config.baseUrl = "http://127.0.0.1:" + juce::String (server.port.load());
        config.model = "claude-opus-5-6";
        config.key = "test";
        auto provider = makeAnthropic (config);
        provider->start ("system", {});
        provider->addUserText ("hello");
        std::atomic<bool> quit { false };
        std::thread quitter ([&quit] { juce::Thread::sleep (1000); quit = true; });
        const auto t0 = now();
        const auto r = provider->runTurn ({}, quit);
        quitter.join();
        const auto took = (now() - t0) / 1000.0;
        check (r.stop == TurnResult::Stop::cancelled && took < 2.5,
               "the assistant's request on a stalled stream ends when the quit asks: after " + juce::String (took, 1) + " s");
    }
    out << (ok ? "aistream=OK" : "aistream=FAIL") << "\n";
    report.replaceWithText (out);
    return ok ? 0 : 1;
}
} // namespace lynx::ai
