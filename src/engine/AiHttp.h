#pragma once

// Round 197d (in-app AI assistant): the assistant's HTTP(S) requests, with the operating system's own HTTP and no new
// library: juce::WebInputStream on Windows and macOS (WinINet / NSURLSession), the system libcurl on Linux through
// engine/LiveLink.h (this build's JUCE has no TLS there). Nothing connects in offline mode (core/Offline.h).

#include <atomic>
#include <functional>
#include <juce_core/juce_core.h>

namespace lynx::ai
{
struct HttpResult
{
    int status = 0;              // 0: no connection (error says why) or stopped
    juce::String error;          // the connection's own failure, in English
    juce::StringArray headers;   // the answer's header lines ("retry-after: 3")
    bool cancelled = false;
    bool stalled = false;        // nothing arrived for the idle time: the request was ended (error: "no answer for N seconds")
    juce::String header (const juce::String& name) const; // a header's value (case ignored), empty when absent
};

// `onData` gets each piece of the answer's body as it arrives (with the HTTP status) and returns false to stop.
// `cancel` stops the request (polled while waiting). `idleSeconds`: no byte for this long ends the request.
HttpResult request (const juce::String& method, const juce::String& url, const juce::StringArray& headers, const juce::String& body,
                    const std::function<bool (int status, const char* data, size_t size)>& onData, const std::atomic<bool>& cancel,
                    int connectSeconds = 20, int idleSeconds = 120);

juce::String userAgent();

// `LYNX --aistreamtest <report>`: a throwing answer handler, a stalled stream and Stop, against a server of its own on
// 127.0.0.1 ("aistream=OK" / "aistream=FAIL" lines); the exit code
int streamSelfCheck (const juce::File& report);
} // namespace lynx::ai
