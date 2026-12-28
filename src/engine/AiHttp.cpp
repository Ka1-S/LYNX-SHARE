#include "engine/AiHttp.h"
#include "engine/SafeText.h"

#include "core/Offline.h"
#include "engine/LiveLink.h"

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
    result.status = livelink::httpStream (method.toStdString(), url.toStdString(), lines, body.toStdString(), userAgent().toStdString(),
                                          connectSeconds, idleSeconds, onData, [&cancel] { return cancel.load(); }, error, answerHeaders);
    result.error = lynx::utf8text::toJuce (error);
    for (const auto& h : answerHeaders)
        result.headers.add (lynx::utf8text::toJuce (h));
    result.cancelled = cancel.load();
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
    // Stop: a watcher thread cancels the stream (its read blocks until data arrives)
    std::atomic<bool> finished { false };
    std::thread watcher ([&] {
        while (! finished.load())
        {
            if (cancel.load())
            {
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
    juce::HeapBlock<char> buffer (16384);
    auto last = juce::Time::getMillisecondCounterHiRes();
    while (! cancel.load() && ! web.isExhausted())
    {
        const auto got = web.read (buffer.get(), 16384);
        if (got < 0 || web.isError())
        {
            result.error = "the connection ended";
            break;
        }
        if (got == 0)
        {
            if (juce::Time::getMillisecondCounterHiRes() - last > idleSeconds * 1000.0)
            {
                result.error = "no answer for " + juce::String (idleSeconds) + " seconds";
                break;
            }
            juce::Thread::sleep (10);
            continue;
        }
        last = juce::Time::getMillisecondCounterHiRes();
        if (! onData (result.status, buffer.get(), (size_t) got))
            break;
    }
    result.cancelled = cancel.load();
    if (result.cancelled)
        result.status = 0;
    return result;
#endif
}
} // namespace lynx::ai
