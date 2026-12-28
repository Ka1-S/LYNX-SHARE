// Round 197d (in-app AI assistant): the assistant's tools are exactly the MCP server's (round 196m), run in this process:
// an mcp::Server (its tool table, argument checks, rate limits, undo_change rules) over RemoteControl::LocalMcp (the MCP
// listener's dispatch: the same allowlist and guards; one LYNX operation = one undo step per change). No new powers.

#include "engine/AiSession.h"

#include "engine/McpServer.h"
#include "engine/RemoteControl.h"
#include "engine/SafeJson.h"

namespace lynx::ai
{
namespace
{
class McpTools final : public ToolsBridge
{
public:
    McpTools (AudioEngine& engine, std::function<juce::String()> projectName)
        : local (RemoteControl::localMcp (engine, std::move (projectName))),
          server (std::make_unique<mcp::Server> ([this] (const juce::String& op, const juce::var& args) { return local->call (op, args); }))
    {
        // the handshake version gives tool results their structuredContent (the change's revision)
        const auto answer = rpc ("initialize", object ({ { "protocolVersion", "2025-06-18" }, { "capabilities", object ({}) },
                                                         { "clientInfo", object ({ { "name", "LYNX SHARE AI assistant" }, { "version", "1" } }) } }));
        serverInstructions = answer["result"]["instructions"].toString();
    }

    juce::String instructions() override { return serverInstructions; }

    std::vector<Tool> tools() override
    {
        std::vector<Tool> out;
        const auto all = mcp::Server::toolList();
        if (const auto* items = all.getArray())
            for (const auto& t : *items)
            {
                Tool tool;
                tool.spec.name = t["name"].toString();
                tool.spec.description = t["description"].toString();
                tool.spec.schema = t["inputSchema"];
                tool.title = t["annotations"]["title"].toString();
                if (tool.title.isEmpty())
                    tool.title = tool.spec.name;
                tool.readOnly = (bool) t["annotations"]["readOnlyHint"];
                tool.destructive = (bool) t["annotations"]["destructiveHint"];
                out.push_back (tool);
            }
        return out;
    }

    CallResult call (const juce::String& name, const juce::var& args) override
    {
        CallResult r;
        local->takeActions(); // (only this call's changes)
        const auto answer = rpc ("tools/call", object ({ { "name", name }, { "arguments", args.isObject() ? args : object ({}) } }));
        if (answer.hasProperty ("error"))
        {
            r.isError = true;
            r.text = answer["error"]["message"].toString().substring (0, 2000);
            return r;
        }
        const auto& result = answer["result"];
        r.isError = (bool) result["isError"];
        if (const auto* content = result["content"].getArray())
            for (const auto& c : *content)
                if (c["type"].toString() == "text")
                    r.text << c["text"].toString();
        if (! r.isError && result["structuredContent"].hasProperty ("revision"))
            r.revision = result["structuredContent"]["revision"];
        r.actions = local->takeActions();
        return r;
    }

    juce::var currentRevision() override
    {
        const auto env = local->call ("status", object ({}));
        return (bool) env["ok"] ? env["result"]["revision"] : juce::var();
    }

private:
    using Field = std::pair<const char*, juce::var>;
    static juce::var object (std::initializer_list<Field> fields)
    {
        auto* o = new juce::DynamicObject();
        for (const auto& [k, v] : fields)
            o->setProperty (k, v);
        return juce::var (o);
    }
    juce::var rpc (const juce::String& method, const juce::var& params)
    {
        const auto line = juce::JSON::toString (object ({ { "jsonrpc", "2.0" }, { "id", nextId++ }, { "method", method }, { "params", params } }), true);
        return safejson::parse (server->handle (line.toStdString()));
    }

    std::unique_ptr<RemoteControl::LocalMcp> local;
    std::unique_ptr<mcp::Server> server;
    juce::String serverInstructions;
    int nextId = 1;
};
} // namespace

std::unique_ptr<ToolsBridge> makeMcpTools (AudioEngine& engine, std::function<juce::String()> projectName)
{
    return std::make_unique<McpTools> (engine, std::move (projectName));
}
} // namespace lynx::ai
