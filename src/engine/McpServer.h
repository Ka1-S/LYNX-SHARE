#pragma once

// Round 196m (issue #465): LYNX's MCP server (Model Context Protocol, modelcontextprotocol.io).
//
// `LYNX --mcp` is what an AI client (Claude Desktop, Claude Code, Cursor, ...) starts as its MCP server: it speaks MCP as
// newline-delimited JSON-RPC on stdin/stdout (stdio transport; nothing else ever goes to stdout) and turns each tool call
// into operations of the running LYNX's MCP listener (engine/RemoteControl.h, kind mcp: authenticated IPv4 loopback, its
// own record control/mcp.json and token, the same mutual HMAC handshake as the Remote API, and only the typed operations
// of RemoteControl::mcpOperations()). It opens no listener of its own. Nothing works unless the person turned on
// Settings › General › Remote control › "Let AI assistants on this PC control LYNX (MCP)" (off by default).
//
// Protocol: dual-era. 2026-07-28 (stateless: every request carries its version in _meta; server/discover) and the
// handshake versions 2025-11-25, 2025-06-18, 2025-03-26 and 2024-11-05 (an `initialize` request picks one for the process).
// Each tool that changes the project is exactly one LYNX operation, so one undo step in LYNX. docs/MCP.md.

#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <juce_core/juce_core.h>

namespace lynx::mcp
{
// LYNX could not be reached (not running, MCP off, record refused, connection lost before the request was sent)
struct Unreachable : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

// Sends one operation to LYNX's MCP listener and returns its whole answer ({"ok":true,"result":...} or
// {"ok":false,"error":...,"code":...,"uncertain":...}); throws Unreachable when nothing was sent.
using Remote = std::function<juce::var (const juce::String& op, const juce::var& args)>;

class Server
{
public:
    // clock: milliseconds (for the rate limits); the default is juce::Time::getMillisecondCounterHiRes
    explicit Server (Remote remote, std::function<double()> clock = {});

    // One JSON-RPC message (one line, without its newline) -> the answer (one line), or empty for a notification.
    juce::String handle (const std::string& line);

    // The client's own name (from initialize or the request's _meta), cleaned; empty until one came. Thread-safe.
    juce::String clientName() const;
    juce::String clientVersion() const;

    static const juce::StringArray& modernVersions();
    static const juce::StringArray& legacyVersions();
    static juce::var toolList();  // the tool definitions (tools/list's array), in their fixed order

private:
    juce::var dispatch (const juce::String& method, const juce::var& params, const juce::String& version, bool modern);
    juce::var callTool (const juce::var& params, const juce::String& version);
    juce::var readResource (const juce::var& params, bool modern);
    void noteClient (const juce::var& info);

    Remote remote;
    std::function<double()> clock;
    juce::String legacyVersion; // set by `initialize` (the handshake versions), for the rest of the process
    mutable std::mutex nameLock;
    juce::String name, version;
    struct Bucket
    {
        double capacity, perSecond, tokens, at = -1;
        bool take (double now);
    };
    Bucket calls { 20, 10, 20 }, writes { 4, 4, 4 };
};

// The Remote that reads LYNX's MCP record (RemoteControl::mcpDiscoveryFile()) and connects to its listener.
juce::var remoteCall (const juce::String& op, const juce::var& args);

// `LYNX --mcp`: serves stdin/stdout until stdin ends. Returns the process exit code.
int runStdio();

// `LYNX --mcpstdiotest <report>` (round 196m): starts `<this executable> --mcp` with pipes for its standard streams, as an
// AI client does (on Windows: a GUI-subsystem program given pipe handles), and checks server/discover, tools/list,
// initialize and that it ends when its input closes. Writes "ok ..." / "FAIL ..." lines; returns 0 when all are ok.
int stdioSelfCheck (const juce::File& report);
} // namespace lynx::mcp
