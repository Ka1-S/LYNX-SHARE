#pragma once

// Round 197d (in-app AI assistant): one conversation with the AI service the person chose, with their own key.
// The assistant reaches the project ONLY through the MCP server's tool layer (engine/McpServer.h, round 196m), run in
// this process over RemoteControl::LocalMcp: the same allowlist, the same argument checks and rate limits, one undo step
// per change. Nothing is sent until the person sends a message; what is sent is their messages and what the tools read.
// Safety: destructive tools wait for the person's Allow; Stop ends a request at once; a token limit per session; at most
// 25 model requests per message and 20 per minute. The conversation lives in memory only (never saved).

#include "engine/AiProvider.h"
#include "engine/AiSettings.h"

#include <deque>
#include <mutex>
#include <optional>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

namespace lynx
{
class AudioEngine;
}

namespace lynx::ai
{
// The tools the assistant may use (implemented over the MCP tool layer; tests use a stand-in)
class ToolsBridge
{
public:
    virtual ~ToolsBridge() = default;
    struct Tool
    {
        ToolSpec spec;
        juce::String title;
        bool readOnly = false, destructive = false;
    };
    struct CallResult
    {
        juce::String text;          // what goes back to the model
        bool isError = false;
        juce::StringArray actions;  // LYNX's wording of what changed ("Tempo set to 128 BPM")
        juce::var revision;         // the change's revision (one undo step), void when nothing changed
    };
    virtual juce::String instructions() = 0;          // message thread
    virtual std::vector<Tool> tools() = 0;            // message thread
    virtual CallResult call (const juce::String& name, const juce::var& args) = 0; // message thread
    virtual juce::var currentRevision() = 0;          // message thread
    // what a call would do, in words for the person ("Remove 1 note from pattern Drums (note 1)"); message thread
    virtual juce::String describe (const juce::String& name, const juce::var& args) = 0;
};

class Session final : private juce::Thread
{
public:
    using ProviderFactory = std::function<std::unique_ptr<Provider> (const ProviderConfig&)>;
    Session (std::unique_ptr<ToolsBridge> tools, ProviderFactory factory = {});
    ~Session() override;

    struct Entry
    {
        enum class Kind { user, assistant, action, read, notice, error, confirm, divider };
        Kind kind = Kind::notice;
        int id = 0;
        juce::String text;
        juce::var revision;            // action: its undo step
        bool undone = false;
        enum class Decision { pending, allowed, denied };
        Decision decision = Decision::pending; // confirm
        bool stopped = false;          // user: not answered (Stop or an error before the reply)
        juce::String details;          // confirm: the call's raw arguments (behind the card's Details)
    };

    // message thread. False + why when it can't start (busy, no key, offline, limit)
    bool send (const juce::String& text, juce::String& whyNot);
    void stop();
    // the end (message thread): stops everything and waits up to `ms` for the worker; false: it still runs (then the
    // Session must not be destroyed: the caller leaves it to the process's end). The thread is never killed.
    bool finishWithin (int ms);
    void clear();                      // a new conversation; the token count starts again
    bool busy() const noexcept { return running.load(); }
    bool thinking() const noexcept { return isThinking.load(); }
    std::vector<Entry> entries() const;
    std::uint64_t version() const noexcept { return changes.load(); }
    // the person's answer to a confirm card
    void decide (int entryId, bool allow, bool forThisSession);
    // Undo of an action row (message thread): only while its change is still the newest step
    bool canUndo (int entryId);
    bool undo (int entryId, juce::String& message);

    juce::int64 tokensUsed() const noexcept { return tokens.load(); }
    double dollarsEstimate() const noexcept { return dollars.load(); } // -1: a model without a known price was used
    juce::String modelInUse() const;

    // tests
    juce::String lastRequestBody() const;
    juce::var transcript() const;

private:
    void run() override;
    void turnLoop (const juce::String& text);
    int add (Entry::Kind kind, const juce::String& text, const juce::var& revision = {});
    void appendToAssistant (const juce::String& piece);
    void setEntry (int id, const std::function<void (Entry&)>& change);
    template <typename T> std::optional<T> onMessageThread (std::function<T()> fn);
    bool askPermission (const juce::String& question, const juce::String& details);
    void newConversation (const juce::String& why);
    void account (const std::vector<Usage>& usage);
    juce::var undoTarget (int entryId, const juce::var& current) const;
    juce::String describeCall (const ToolsBridge::Tool& tool, const ToolCall& call);

    std::unique_ptr<ToolsBridge> bridge;
    ProviderFactory factory;
    std::unique_ptr<Provider> provider;
    ProviderConfig activeConfig;
    bool started = false;
    std::vector<ToolsBridge::Tool> toolList;
    juce::String system;

    mutable std::mutex lock;
    std::vector<Entry> list;
    int nextId = 1, streamingEntry = 0, pendingConfirm = 0;
    juce::String pendingText;
    std::atomic<std::uint64_t> changes { 0 };
    std::atomic<bool> running { false }, cancel { false }, isThinking { false }, allowAllDestructive { false };
    juce::WaitableEvent work, decided;
    std::atomic<juce::int64> tokens { 0 };
    std::atomic<double> dollars { 0.0 };
    std::deque<double> requestTimes;
    Settings settingsAtSend;
    juce::var afterPanelUndo; // the revision the panel's last Undo left
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};

std::unique_ptr<ToolsBridge> makeMcpTools (lynx::AudioEngine& engine, std::function<juce::String()> projectName);
} // namespace lynx::ai
