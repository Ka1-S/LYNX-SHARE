#pragma once

// Round 197d (in-app AI assistant): what the assistant's session (engine/AiSession.h) needs from an AI service. Each
// provider keeps the conversation in its own wire format and only ever appends to it. Providers: Anthropic's Messages
// API (engine/AiAnthropic.cpp) and an OpenAI-compatible chat-completions endpoint (engine/AiOpenAi.cpp). Each person
// uses their own key; LYNX runs no server in between.

#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include <juce_core/juce_core.h>

namespace lynx::ai
{
struct ToolSpec
{
    juce::String name, description;
    juce::var schema; // JSON Schema of the arguments (the MCP tool's inputSchema)
};

struct ToolCall
{
    juce::String id, name;
    juce::var input;        // an object when inputValid
    bool inputValid = true; // false: the model's arguments were not a JSON object
    juce::String rawInput;
};

struct ToolOutcome
{
    juce::String id, content;
    bool isError = false;
};

struct Usage
{
    juce::String model;
    juce::int64 input = 0, cacheWrite = 0, cacheRead = 0, output = 0;
    juce::int64 total() const { return input + cacheWrite + cacheRead + output; }
};

struct TurnResult
{
    enum class Stop { endTurn, toolUse, maxTokens, refusal, error, cancelled, other };
    Stop stop = Stop::other;
    std::vector<ToolCall> calls;
    std::vector<Usage> usage;        // one entry per model that ran (a fallback model adds one)
    juce::String text;               // the visible text of this turn
    juce::String servedModel;        // the model that produced the answer
    juce::String errorText;          // Stop::error: plain English for the person
    juce::String errorType;          // the API's error type ("authentication_error") or "connection"
    int httpStatus = 0;
    double retryAfterSeconds = 0;
    juce::String refusalExplanation; // Stop::refusal (may be empty)
    juce::String stopReason;         // the raw stop reason
};

struct TurnEvents
{
    std::function<void (const juce::String&)> text;     // a piece of visible text
    std::function<void (bool)> thinking;                // the model is thinking (true) / writing again (false)
    std::function<void (const juce::String&)> fallback; // another model took over (its id)
};

struct ProviderConfig
{
    juce::String kind = "anthropic"; // "anthropic" or "openai"
    juce::String baseUrl;            // https://api.anthropic.com, or the OpenAI-compatible endpoint's base URL
    juce::String model;
    juce::String key;
    bool fallbacks = true;           // Anthropic's server-side fallback after a refusal (models that have it)
    int maxTokens = 32000;
};

class Provider
{
public:
    virtual ~Provider() = default;
    // a new conversation: the frozen system prompt and tool list (sent with every request, so they stay cacheable)
    virtual void start (const juce::String& system, const std::vector<ToolSpec>& tools) = 0;
    virtual void addUserText (const juce::String& text) = 0;
    virtual void addToolResults (const std::vector<ToolOutcome>& results) = 0;
    // Takes back the person's last message when no answer to it was kept (a stop or an error before the first reply)
    virtual void dropUnansweredUserText() = 0;
    // the key for the next requests (the person saved another one; the conversation goes on)
    virtual void setKey (const juce::String& key) = 0;
    // one request: streams the answer, appends it to the conversation when it is complete (end of turn or tool calls)
    virtual TurnResult runTurn (const TurnEvents& events, const std::atomic<bool>& cancel) = 0;
    // the conversation's messages in the provider's format (tests)
    virtual juce::var transcript() const = 0;
    virtual juce::String lastRequestBody() const = 0;
};

std::unique_ptr<Provider> makeAnthropic (const ProviderConfig&);
std::unique_ptr<Provider> makeOpenAiCompatible (const ProviderConfig&);

// The server-sent-events framing (text/event-stream): feed bytes, get (event, data) pairs.
class SseParser
{
public:
    void feed (const char* data, size_t size, const std::function<void (const juce::String& event, const juce::String& data)>& onEvent);
private:
    std::string pending;
    juce::String event, dataLines;
    bool hasData = false;
};

// One HTTP error answer (JSON {"type":"error","error":{"type","message"}} or OpenAI's {"error":{"message","type"}}) in
// plain English for the person; `type` gets the error's type.
juce::String describeHttpError (int status, const juce::String& body, juce::String& type);
} // namespace lynx::ai
