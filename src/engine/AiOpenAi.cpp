// Round 197d step 2 (in-app AI assistant): an OpenAI-compatible chat-completions endpoint (many services and local
// model servers speak it), with the person's own key and their own base URL: POST {base}/chat/completions, streamed
// ("data:" lines, "[DONE]"), function tools, "tool" messages for the results. LYNX's tools are the same as with
// Anthropic (the MCP tool layer); only the wire format differs. Prices are not known here: tokens only.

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

class OpenAiCompatible final : public Provider
{
public:
    explicit OpenAiCompatible (const ProviderConfig& c) : config (c) {}

    void start (const juce::String& system, const std::vector<ToolSpec>& specs) override
    {
        messages.clear();
        messages.add (object ({ { "role", "system" }, { "content", system } }));
        juce::Array<juce::var> t;
        for (const auto& s : specs)
            t.add (object ({ { "type", "function" },
                             { "function", object ({ { "name", s.name }, { "description", s.description }, { "parameters", s.schema } }) } }));
        tools = juce::var (t);
    }
    void addUserText (const juce::String& text) override { messages.add (object ({ { "role", "user" }, { "content", text } })); }
    void addToolResults (const std::vector<ToolOutcome>& results) override
    {
        for (const auto& r : results)
            messages.add (object ({ { "role", "tool" }, { "tool_call_id", r.id }, { "content", (r.isError ? "Error: " : "") + r.content } }));
    }
    void dropUnansweredUserText() override
    {
        if (! messages.isEmpty() && messages.getLast()["role"].toString() == "user")
            messages.removeLast();
    }
    void setKey (const juce::String& key) override { config.key = key; }
    juce::var transcript() const override { return juce::var (messages); }
    juce::String lastRequestBody() const override { return lastBody; }

    TurnResult runTurn (const TurnEvents& events, const std::atomic<bool>& cancel) override
    {
        TurnResult r;
        auto body = object ({ { "model", config.model }, { "stream", true }, { "messages", juce::var (messages) }, { "tools", tools },
                              { "stream_options", object ({ { "include_usage", true } }) } });
        lastBody = juce::JSON::toString (body, true);
        juce::StringArray headers { "Content-Type: application/json", "Accept: text/event-stream" };
        if (config.key.isNotEmpty())
            headers.add ("Authorization: Bearer " + config.key);
        struct Call { juce::String id, name, args; };
        std::map<int, Call> calls;
        juce::String finish, model;
        Usage usage;
        std::string errorBody;
        bool done = false;
        SseParser sse;
        const auto onEvent = [&] (const juce::String&, const juce::String& data) {
            if (data.trim() == "[DONE]")
            {
                done = true;
                return;
            }
            const auto json = safejson::parse (data);
            if (json["model"].isString())
                model = json["model"].toString();
            if (json["usage"].isObject())
            {
                const auto cached = (juce::int64) json["usage"]["prompt_tokens_details"]["cached_tokens"];
                usage.input = juce::jmax<juce::int64> (0, (juce::int64) json["usage"]["prompt_tokens"] - cached);
                usage.cacheRead = cached;
                usage.output = (juce::int64) json["usage"]["completion_tokens"];
            }
            if (json["error"].isObject())
            {
                r.errorType = json["error"]["type"].toString();
                r.errorText = json["error"]["message"].toString().substring (0, 300);
            }
            if (json["choices"].getArray() == nullptr || json["choices"].size() == 0)
                return;
            const auto choice = json["choices"][0];
            const auto& delta = choice["delta"];
            const auto text = delta["content"].isString() ? delta["content"].toString()
                                                          : (delta["refusal"].isString() ? delta["refusal"].toString() : juce::String());
            if (text.isNotEmpty())
            {
                r.text << text;
                if (events.text) events.text (text);
            }
            if (const auto* tc = delta["tool_calls"].getArray())
                for (const auto& c : *tc)
                {
                    auto& call = calls[(int) c["index"]];
                    if (c["id"].isString()) call.id = c["id"].toString();
                    if (c["function"]["name"].isString()) call.name << c["function"]["name"].toString();
                    if (c["function"]["arguments"].isString()) call.args << c["function"]["arguments"].toString();
                }
            if (choice["finish_reason"].isString())
                finish = choice["finish_reason"].toString();
        };
        if (events.thinking) events.thinking (true);
        const auto http = request ("POST", config.baseUrl + "/chat/completions", headers, lastBody,
                                   [&] (int status, const char* data, size_t size) {
                                       if (status != 200)
                                       {
                                           if (errorBody.size() < 65536) errorBody.append (data, size);
                                           return true;
                                       }
                                       sse.feed (data, size, onEvent);
                                       return ! cancel.load();
                                   },
                                   cancel, 20, idleSeconds);
        r.httpStatus = http.status;
        r.servedModel = model.isNotEmpty() ? model : config.model;
        r.stopReason = finish;
        if (usage.total() > 0)
        {
            usage.model = r.servedModel;
            r.usage.push_back (usage);
        }
        using Stop = TurnResult::Stop;
        if (cancel.load() || http.cancelled) { r.stop = Stop::cancelled; return r; }
        if (http.status != 200)
        {
            r.stop = Stop::error;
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
        if (r.errorText.isNotEmpty()) { r.stop = Stop::error; r.errorText = tr ("The AI service stopped the answer: {0}", { r.errorText }); return r; }
        if (finish.isEmpty() && ! done)
        {
            r.stop = Stop::error;
            r.errorType = "connection";
            r.errorText = tr ("The connection ended before the answer was complete.");
            return r;
        }
        if (finish == "content_filter") { r.stop = Stop::refusal; return r; }
        if (finish == "length") { r.stop = Stop::maxTokens; return r; }
        auto assistant = object ({ { "role", "assistant" }, { "content", r.text } });
        if (! calls.empty())
        {
            juce::Array<juce::var> list;
            for (auto& [index, c] : calls)
            {
                if (c.id.isEmpty()) c.id = "call_" + juce::String (index);
                list.add (object ({ { "id", c.id }, { "type", "function" }, { "function", object ({ { "name", c.name }, { "arguments", c.args } }) } }));
                ToolCall call;
                call.id = c.id;
                call.name = c.name;
                call.rawInput = c.args.substring (0, 2000);
                juce::var input;
                call.inputValid = c.args.trim().isEmpty() ? (input = object ({}), true) : (safejson::parse (c.args, input).wasOk() && input.isObject());
                call.input = call.inputValid ? input : object ({});
                r.calls.push_back (call);
            }
            assistant.getDynamicObject()->setProperty ("tool_calls", juce::var (list));
        }
        messages.add (assistant);
        r.stop = r.calls.empty() ? Stop::endTurn : Stop::toolUse;
        return r;
    }

private:
    ProviderConfig config;
    juce::Array<juce::var> messages;
    juce::var tools;
    juce::String lastBody;
};
} // namespace

std::unique_ptr<Provider> makeOpenAiCompatible (const ProviderConfig& c) { return std::make_unique<OpenAiCompatible> (c); }
} // namespace lynx::ai
