#pragma once

// Round 196m (issue #465): what the main window's MCP strip shows. The MCP listener (engine/RemoteControl.cpp, kind mcp)
// writes it on the message thread when the `LYNX --mcp` bridge (engine/McpServer.h) says hello or changes something;
// the strip (ui/MainComponent.cpp) reads it on the same thread. Message thread only.

#include <juce_core/juce_core.h>

namespace lynx::mcppresence
{
struct State
{
    juce::String client;      // the AI client's own name (display only, never trusted), cleaned
    double lastSeenMs = 0;    // juce::Time::getMillisecondCounterHiRes() of the bridge's last authenticated request
    juce::String lastAction;  // e.g. "Tempo set to 128 BPM" (what LYNX did, worded by LYNX, not by the client)
    double lastActionMs = 0;
};

inline State& state()
{
    static State s;
    return s;
}

// a client counts as connected while its bridge's heartbeat (every 5 s) keeps arriving
constexpr double connectedForMs = 15000.0;
constexpr double actionShownForMs = 10000.0;

inline bool connected (double nowMs) { return state().lastSeenMs > 0 && nowMs - state().lastSeenMs < connectedForMs; }
inline void forget() { state() = {}; }

// A name for display: printable characters only, trimmed, at most 64 characters.
inline juce::String cleanName (const juce::String& raw)
{
    juce::String out;
    for (auto p = raw.getCharPointer(); ! p.isEmpty() && out.length() < 64; ++p)
    {
        const auto c = *p;
        if (c >= 0x20 && c != 0x7f && ! (c >= 0x80 && c < 0xa0) && c != 0x2028 && c != 0x2029 && ! (c >= 0x202a && c <= 0x202e)
            && ! (c >= 0x2066 && c <= 0x2069))
            out << juce::String::charToString (c);
    }
    return out.trim();
}
} // namespace lynx::mcppresence
