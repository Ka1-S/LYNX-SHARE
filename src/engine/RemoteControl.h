#pragma once

#include <functional>
#include <memory>
#include <juce_core/juce_core.h>

namespace lynx
{
class AudioEngine;
struct Song;

// Round 196m: the MCP strip's wording of what an MCP operation did ("Tempo set to 128 BPM"), from the operation, its
// arguments and its result; empty for reads. Public for the in-app assistant (round 197d). Message thread.
juce::String mcpActionText (const Song& song, const juce::String& op, const juce::var& args, const juce::var& result);

// Opt-in, vendor-neutral local control. Disabled means no listener or discovery
// file. The engine and callbacks must outlive this object.
class RemoteControl final
{
public:
    // Round 196m (issue #465): `mcp` is the listener of the `LYNX --mcp` bridge (engine/McpServer.h): its own record
    // (control/mcp.json) and token, the same handshake, and only the operations of mcpOperations() (no project.read /
    // project.edit / device.state / changes, never the --demo view operations); it fills engine/McpPresence.h.
    enum class Kind { remoteApi, mcp };
    static std::unique_ptr<RemoteControl> create (AudioEngine&, bool enabled, std::function<juce::String()> projectName,
                                                 std::function<juce::String()> projectPath = {}, Kind kind = Kind::remoteApi);
    // the operations the MCP listener accepts (all other operations answer "Unsupported operation")
    static const juce::StringArray& mcpOperations();
    // where the MCP listener's record is (the bridge reads it): control/mcp.json in the settings folder
    static juce::File mcpDiscoveryFile();

    // Round 196m (for round 197d, the in-app assistant): the MCP listener's dispatch without a listener, a record or the MCP
    // switch: call() runs one operation at once with the same allowlist (mcpOperations()), the same guards and the same
    // answer as the listener ({"ok":true,"result":...} with revision / projectId / controlEpoch, or {"ok":false,"error",
    // "code","uncertain"}), so it is an mcp::Server Remote (engine/McpServer.h). It does not touch the MCP strip.
    // Message thread only; the engine must outlive it.
    class LocalMcp final
    {
    public:
        ~LocalMcp();
        juce::var call (const juce::String& op, const juce::var& args);
        // mcpActionText of each successful operation since the last take (empty texts left out)
        juce::StringArray takeActions();

    private:
        friend class RemoteControl;
        struct Impl;
        explicit LocalMcp (std::unique_ptr<Impl>);
        std::unique_ptr<Impl> impl;
    };
    static std::unique_ptr<LocalMcp> localMcp (AudioEngine&, std::function<juce::String()> projectName,
                                               std::function<juce::String()> projectPath = {});
    ~RemoteControl();
    bool active() const noexcept;
    juce::File discoveryFile() const;

    // Round 190np (LYNX --demo, ui/DemoMode.h): more operations, run by `handler` on the message thread like the others
    // (view operations of the window: they take no project guards). Listed by api.describe while set. Message thread.
    using Extension = std::function<juce::var (const juce::String& op, const juce::var& args)>;
    static void setExtension (juce::StringArray operations, Extension handler);

private:
    struct Impl;
    explicit RemoteControl (std::unique_ptr<Impl>);
    std::unique_ptr<Impl> impl;
};
} // namespace lynx
