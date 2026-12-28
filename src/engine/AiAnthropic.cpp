// Round 197d (in-app AI assistant): Anthropic's Messages API with the person's own key, streamed (server-sent events).
// Every request detail below was checked against platform.claude.com's docs on 28 Dec 2026 (versioning, streaming,
// effort, prompt caching, define / handle tool calls, errors, refusals and server-side fallback):
//  - POST {base}/v1/messages, headers x-api-key, anthropic-version: 2026-10-21, "stream": true;
//  - no "thinking" field (adaptive thinking is always on for Claude Opus 5.6 / Sonnet 5.6, on by default for Haiku 5.5;
//    "disabled" would be refused), output_config.effort "medium" (those models' default, set explicitly);
//  - tool_choice left at auto (any / tool are refused by the 5.6 models);
//  - prompt caching: a cache_control breakpoint on the (frozen) system block + the top-level automatic cache_control;
//  - the conversation is only ever appended to; an answer is sent back unchanged (its thinking blocks included);
//  - server-side fallback (beta server-side-fallback-2026-07-01, "fallbacks": "default") on the models that have it;
//    the turn sent back keeps the fallback block and leaves out the declined model's tool_use / thinking blocks.

#include "engine/AiProvider.h"
#include "engine/SafeText.h"

#include "engine/AiHttp.h"
#include "engine/SafeJson.h"
#include "ui/I18n.h"

#include <map>

namespace lynx::ai
{
namespace
{
constexpr int idleSeconds = 120; // (nothing from the service for this long: the request ends)
using Field = std::pair<const char*, juce::var>;
juce::var object (std::initializer_list<Field> fields)
{
    auto* o = new juce::DynamicObject();
    for (const auto& [k, v] : fields)
        o->setProperty (k, v);
    return juce::var (o);
}
void put (juce::var& o, const juce::Identifier& k, const juce::var& v)
{
    if (auto* d = o.getDynamicObject())
        d->setProperty (k, v);
}
juce::var list (const juce::Array<juce::var>& items) { return juce::var (items); }

constexpr const char* apiVersion = "2026-10-21";
constexpr const char* fallbackBeta = "server-side-fallback-2026-07-01";

// the models server-side fallback is documented for (Haiku 5.5 is not one of them)
bool hasServerFallback (const juce::String& model)
{
    for (const auto* m : { "claude-fable-5-2", "claude-mythos-5-2", "claude-fable-5-1", "claude-mythos-5-1", "claude-fable-5", "claude-opus-5-6",
                           "claude-opus-5-5", "claude-opus-5", "claude-sonnet-5-6", "claude-sonnet-5-5" })
        if (model == m)
            return true;
    return false;
}

juce::int64 num (const juce::var& v) { return v.isVoid() ? 0 : (juce::int64) v; }

class Anthropic final : public Provider
{
public:
    explicit Anthropic (const ProviderConfig& c) : config (c)
    {
        if (config.baseUrl.isEmpty())
            config.baseUrl = "https://api.anthropic.com";
    }

    void start (const juce::String& system, const std::vector<ToolSpec>& specs) override
    {
        systemBlocks = list ({ object ({ { "type", "text" }, { "text", system }, { "cache_control", object ({ { "type", "ephemeral" } }) } }) });
        juce::Array<juce::var> t;
        for (const auto& s : specs)
            t.add (object ({ { "name", s.name }, { "description", s.description }, { "input_schema", s.schema } }));
        tools = list (t);
        messages.clear();
    }

    void addUserText (const juce::String& text) override
    {
        const auto block = object ({ { "type", "text" }, { "text", text } });
        if (! messages.isEmpty() && messages.getLast()["role"].toString() == "user")
        {
            // after tool results (a stop or an error in the middle of a turn): the text goes after them, in that message
            if (auto* content = messages.getReference (messages.size() - 1)["content"].getArray())
            {
                content->add (block);
                return;
            }
        }
        messages.add (object ({ { "role", "user" }, { "content", list ({ block }) } }));
    }

    void addToolResults (const std::vector<ToolOutcome>& results) override
    {
        juce::Array<juce::var> blocks;
        for (const auto& r : results)
        {
            auto b = object ({ { "type", "tool_result" }, { "tool_use_id", r.id }, { "content", r.content } });
            if (r.isError)
                put (b, "is_error", true);
            blocks.add (b);
        }
        messages.add (object ({ { "role", "user" }, { "content", list (blocks) } }));
    }

    void dropUnansweredUserText() override
    {
        if (messages.isEmpty() || messages.getLast()["role"].toString() != "user")
            return;
        auto* content = messages.getReference (messages.size() - 1)["content"].getArray();
        if (content == nullptr)
            return;
        while (! content->isEmpty() && content->getLast()["type"].toString() == "text")
            content->removeLast();
        if (content->isEmpty())
            messages.removeLast();
    }

    void setKey (const juce::String& key) override { config.key = key; }
    juce::var transcript() const override { return list (messages); }
    juce::String lastRequestBody() const override { return lastBody; }

    TurnResult runTurn (const TurnEvents& events, const std::atomic<bool>& cancel) override
    {
        TurnResult r;
        const auto fallback = config.fallbacks && hasServerFallback (config.model);
        auto body = object ({ { "model", config.model }, { "max_tokens", config.maxTokens }, { "stream", true }, { "system", systemBlocks },
                              { "tools", tools }, { "messages", list (messages) },
                              { "output_config", object ({ { "effort", "medium" } }) },
                              { "cache_control", object ({ { "type", "ephemeral" } }) } });
        if (fallback)
            put (body, "fallbacks", "default");
        lastBody = juce::JSON::toString (body, true);
        juce::StringArray headers { "Content-Type: application/json", "Accept: text/event-stream", "x-api-key: " + config.key,
                                    juce::String ("anthropic-version: ") + apiVersion };
        if (fallback)
            headers.add (juce::String ("anthropic-beta: ") + fallbackBeta);

        juce::Array<juce::var> blocks;
        std::map<int, juce::String> rawInput;
        std::map<int, bool> inputOk;
        juce::String stopReason, streamErrorType, streamErrorMessage, model;
        juce::var stopDetails, iterations;
        Usage usage;
        std::string errorBody;
        SseParser sse;

        const auto blockAt = [&blocks] (int index) -> juce::var* {
            return index >= 0 && index < blocks.size() ? &blocks.getReference (index) : nullptr;
        };
        const auto readUsage = [&usage] (const juce::var& u) {
            if (u.hasProperty ("input_tokens")) usage.input = num (u["input_tokens"]);
            if (u.hasProperty ("cache_creation_input_tokens")) usage.cacheWrite = num (u["cache_creation_input_tokens"]);
            if (u.hasProperty ("cache_read_input_tokens")) usage.cacheRead = num (u["cache_read_input_tokens"]);
            if (u.hasProperty ("output_tokens")) usage.output = num (u["output_tokens"]); // (cumulative in message_delta)
        };
        const auto onEvent = [&] (const juce::String&, const juce::String& data) {
            const auto json = safejson::parse (data);
            const auto type = json["type"].toString();
            if (type == "message_start")
            {
                model = json["message"]["model"].toString();
                readUsage (json["message"]["usage"]);
            }
            else if (type == "content_block_start")
            {
                const auto index = (int) json["index"];
                if (index < 0 || index > 4096)
                    return;
                while (blocks.size() <= index)
                    blocks.add (juce::var());
                // a copy we can grow (the parsed event's object is ours alone)
                blocks.set (index, json["content_block"]);
                const auto blockType = json["content_block"]["type"].toString();
                if (blockType == "thinking" || blockType == "redacted_thinking")
                {
                    if (events.thinking) events.thinking (true);
                }
                else if (blockType == "fallback")
                {
                    if (events.fallback) events.fallback (json["content_block"]["to"]["model"].toString());
                }
                else if (events.thinking)
                    events.thinking (false);
            }
            else if (type == "content_block_delta")
            {
                const auto index = (int) json["index"];
                auto* block = blockAt (index);
                if (block == nullptr)
                    return;
                const auto& delta = json["delta"];
                const auto deltaType = delta["type"].toString();
                if (deltaType == "text_delta")
                {
                    const auto piece = delta["text"].toString();
                    put (*block, "text", (*block)["text"].toString() + piece);
                    r.text << piece;
                    if (events.text) events.text (piece);
                }
                else if (deltaType == "input_json_delta")
                    rawInput[index] << delta["partial_json"].toString();
                else if (deltaType == "thinking_delta")
                    put (*block, "thinking", (*block)["thinking"].toString() + delta["thinking"].toString());
                else if (deltaType == "signature_delta")
                    put (*block, "signature", delta["signature"].toString());
            }
            else if (type == "content_block_stop")
            {
                const auto index = (int) json["index"];
                auto* block = blockAt (index);
                if (block == nullptr || (*block)["type"].toString() != "tool_use")
                    return;
                const auto raw = rawInput[index].trim();
                juce::var input;
                const auto ok = raw.isEmpty() ? (input = object ({}), true) : (safejson::parse (raw, input).wasOk() && input.isObject());
                inputOk[index] = ok;
                put (*block, "input", ok ? input : object ({}));
            }
            else if (type == "message_delta")
            {
                if (json["delta"].hasProperty ("stop_reason") && ! json["delta"]["stop_reason"].isVoid())
                    stopReason = json["delta"]["stop_reason"].toString();
                if (json["delta"].hasProperty ("stop_details"))
                    stopDetails = json["delta"]["stop_details"];
                readUsage (json["usage"]);
                if (json["usage"]["iterations"].isArray())
                    iterations = json["usage"]["iterations"];
            }
            else if (type == "error")
            {
                streamErrorType = json["error"]["type"].toString();
                streamErrorMessage = json["error"]["message"].toString().substring (0, 300);
            }
            // ping, message_stop and event types added later: nothing to do
        };

        const auto http = request ("POST", config.baseUrl + "/v1/messages", headers, lastBody,
                                   [&] (int status, const char* data, size_t size) {
                                       if (status != 200)
                                       {
                                           if (errorBody.size() < 65536)
                                               errorBody.append (data, size);
                                           return true;
                                       }
                                       sse.feed (data, size, onEvent);
                                       return ! cancel.load();
                                   },
                                   cancel, 20, idleSeconds);
        r.httpStatus = http.status;
        r.servedModel = model.isNotEmpty() ? model : config.model;
        r.stopReason = stopReason;
        // usage: one entry per model that ran (usage.iterations after a fallback), else the one model
        if (iterations.isArray() && iterations.size() > 0)
        {
            for (const auto& it : *iterations.getArray())
            {
                Usage u;
                u.model = it["model"].toString();
                u.input = num (it["input_tokens"]);
                u.cacheWrite = num (it["cache_creation_input_tokens"]);
                u.cacheRead = num (it["cache_read_input_tokens"]);
                u.output = num (it["output_tokens"]);
                r.usage.push_back (u);
            }
        }
        else if (usage.total() > 0)
        {
            usage.model = r.servedModel;
            r.usage.push_back (usage);
        }
        // the model named by the last fallback block answered
        for (const auto& b : blocks)
            if (b["type"].toString() == "fallback" && b["to"]["model"].toString().isNotEmpty())
                r.servedModel = b["to"]["model"].toString();

        if (cancel.load() || http.cancelled)
        {
            r.stop = TurnResult::Stop::cancelled;
            return r;
        }
        if (http.status != 200)
        {
            r.stop = TurnResult::Stop::error;
            if (http.status == 0)
            {
                r.errorType = "connection";
                r.errorText = tr ("No connection to the AI service ({0}).", { http.error.isNotEmpty() ? http.error : juce::String ("no answer") });
            }
            else
                r.errorText = describeHttpError (http.status, lynx::utf8text::toJuce (errorBody), r.errorType);
            r.retryAfterSeconds = http.header ("retry-after").getDoubleValue();
            return r;
        }
        if (http.stalled)
        {
            r.stop = TurnResult::Stop::error;
            r.errorType = "connection";
            r.errorText = tr ("The AI service sent nothing for {0} seconds, so the request was ended. Try again.", { juce::String (idleSeconds) });
            return r;
        }
        if (streamErrorType.isNotEmpty())
        {
            r.stop = TurnResult::Stop::error;
            r.errorType = streamErrorType;
            r.errorText = tr ("The AI service stopped the answer: {0}", { streamErrorMessage.isNotEmpty() ? streamErrorMessage : streamErrorType });
            return r;
        }
        if (stopReason.isEmpty())
        {
            r.stop = TurnResult::Stop::error;
            r.errorType = "connection";
            r.errorText = tr ("The connection ended before the answer was complete.")
                          + (http.error.isNotEmpty() ? " (" + http.error + ")" : juce::String());
            return r;
        }
        if (stopReason == "refusal")
        {
            r.stop = TurnResult::Stop::refusal;
            r.refusalExplanation = stopDetails["explanation"].toString();
            return r;
        }
        if (stopReason == "max_tokens" || stopReason == "model_context_window_exceeded")
        {
            r.stop = TurnResult::Stop::maxTokens;
            return r;
        }
        if (stopReason != "end_turn" && stopReason != "tool_use")
        {
            r.stop = TurnResult::Stop::other;
            return r;
        }
        // the turn as it goes back: blocks before the last fallback block lose their tool_use / thinking blocks
        int lastFallback = -1;
        for (int i = 0; i < blocks.size(); ++i)
            if (blocks[i]["type"].toString() == "fallback")
                lastFallback = i;
        juce::Array<juce::var> content;
        for (int i = 0; i < blocks.size(); ++i)
        {
            const auto& b = blocks.getReference (i);
            if (b.isVoid())
                continue;
            const auto t = b["type"].toString();
            if (i < lastFallback && (t == "tool_use" || t == "thinking" || t == "redacted_thinking" || t == "connector_text"))
                continue;
            content.add (b);
            if (t == "tool_use" && stopReason == "tool_use")
            {
                ToolCall call;
                call.id = b["id"].toString();
                call.name = b["name"].toString();
                call.input = b["input"];
                call.inputValid = inputOk.count (i) == 0 || inputOk[i];
                call.rawInput = rawInput[i].substring (0, 2000);
                r.calls.push_back (call);
            }
        }
        if (content.isEmpty())
            content.add (object ({ { "type", "text" }, { "text", "" } }));
        messages.add (object ({ { "role", "assistant" }, { "content", list (content) } }));
        r.stop = stopReason == "tool_use" && ! r.calls.empty() ? TurnResult::Stop::toolUse : TurnResult::Stop::endTurn;
        return r;
    }

private:
    ProviderConfig config;
    juce::var systemBlocks, tools;
    juce::Array<juce::var> messages;
    juce::String lastBody;
};
} // namespace

std::unique_ptr<Provider> makeAnthropic (const ProviderConfig& c) { return std::make_unique<Anthropic> (c); }
} // namespace lynx::ai
