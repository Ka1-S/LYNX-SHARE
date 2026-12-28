#include "engine/AiSession.h"

#include "core/Offline.h"
#include "platform/Paths.h"
#include "ui/I18n.h"

namespace lynx::ai
{
namespace
{
constexpr int maxRequestsPerMessage = 25;
constexpr int maxRequestsPerMinute = 20;
constexpr int maxToolResultChars = 32768;

juce::String assistantRules()
{
    return "\n\nYou are the AI assistant inside LYNX SHARE, a music production app; the person talks to you in a panel inside the app. "
           "You can change the open project only with the tools given here, nothing else. Read the project with get_project_info "
           "before changing it. Each change is one undo step, and the person sees each change in the panel with an Undo button. "
           "Never say you changed something unless a tool call did it. Some tools that remove or replace things ask the person "
           "first; if they decline, accept it and do not try another way. Keep your answers short and plain, and answer in the "
           "language the person writes in.";
}

juce::String summary (const juce::var& args)
{
    auto text = juce::JSON::toString (args, true);
    if (text.length() > 200)
        text = text.substring (0, 200) + "...";
    return text;
}
} // namespace

Session::Session (std::unique_ptr<ToolsBridge> tools, ProviderFactory f)
    : juce::Thread ("LYNX AI assistant"), bridge (std::move (tools)), factory (std::move (f))
{
    if (! factory)
        factory = [] (const ProviderConfig& c) { return c.kind == "openai" ? makeOpenAiCompatible (c) : makeAnthropic (c); };
}

Session::~Session()
{
    // never JUCE's kill after a timeout (a killed thread is the crash class 192b's fix 682 removed): the owner called
    // finishWithin first, so the worker has ended; otherwise this waits for it
    finishWithin (0);
    waitForThreadToExit (-1);
}

bool Session::finishWithin (int ms)
{
    *alive = false;
    cancel = true;
    decided.signal();
    signalThreadShouldExit();
    work.signal();
    return waitForThreadToExit (ms);
}

int Session::add (Entry::Kind kind, const juce::String& text, const juce::var& revision)
{
    const std::lock_guard<std::mutex> g (lock);
    Entry e;
    e.kind = kind;
    e.id = nextId++;
    e.text = text;
    e.revision = revision;
    list.push_back (e);
    ++changes;
    return e.id;
}

void Session::setEntry (int id, const std::function<void (Entry&)>& change)
{
    const std::lock_guard<std::mutex> g (lock);
    for (auto& e : list)
        if (e.id == id)
        {
            change (e);
            ++changes;
            return;
        }
}

void Session::appendToAssistant (const juce::String& piece)
{
    const std::lock_guard<std::mutex> g (lock);
    if (streamingEntry == 0)
    {
        Entry e;
        e.kind = Entry::Kind::assistant;
        e.id = nextId++;
        streamingEntry = e.id;
        list.push_back (e);
    }
    for (auto& e : list)
        if (e.id == streamingEntry)
            e.text << piece;
    ++changes;
}

std::vector<Session::Entry> Session::entries() const
{
    const std::lock_guard<std::mutex> g (lock);
    return list;
}

juce::String Session::modelInUse() const
{
    const std::lock_guard<std::mutex> g (lock);
    return activeConfig.model;
}

juce::String Session::lastRequestBody() const { return provider != nullptr ? provider->lastRequestBody() : juce::String(); }
juce::var Session::transcript() const { return provider != nullptr ? provider->transcript() : juce::var(); }

bool Session::send (const juce::String& raw, juce::String& whyNot)
{
    const auto text = raw.trim();
    if (text.isEmpty())
        return false;
    if (running.load())
    {
        whyNot = tr ("The assistant is still answering. Press Stop first.");
        return false;
    }
    if (offline::enabled())
    {
        whyNot = tr ("LYNX SHARE is in offline mode, so the assistant sends nothing.");
        return false;
    }
    const auto s = loadSettings();
    ProviderConfig config;
    config.kind = s.provider;
    config.fallbacks = s.fallbacks;
    if (s.provider == "openai")
    {
        config.baseUrl = s.openAiEndpoint.trimCharactersAtEnd ("/");
        config.model = s.openAiModel;
        if (! endpointAllowed (config.baseUrl) || config.model.isEmpty())
        {
            whyNot = tr ("Set the endpoint (https, or http on this computer) and the model in Settings > AI assistant.");
            return false;
        }
    }
    else
    {
        config.baseUrl = anthropicBaseUrl();
        config.model = s.model;
    }
    config.key = loadKey (s.provider);
    if (config.key.isEmpty() && s.provider == "anthropic")
    {
        whyNot = tr ("Enter your API key in Settings > AI assistant first.");
        return false;
    }
    if (s.capOn && tokens.load() >= s.tokenCap)
    {
        whyNot = tr ("This session reached its token limit ({0}). Press New conversation, or raise the limit in Settings > AI assistant.",
                     { juce::String (s.tokenCap) });
        return false;
    }
    {
        const std::lock_guard<std::mutex> g (lock);
        // another model or provider: a new conversation (thinking blocks belong to the model that wrote them)
        const auto changedModel = started && (config.kind != activeConfig.kind || config.model != activeConfig.model || config.baseUrl != activeConfig.baseUrl);
        if (changedModel)
            started = false;
        activeConfig = config;
        settingsAtSend = s;
        pendingText = text;
        if (changedModel)
        {
            Entry d;
            d.kind = Entry::Kind::divider;
            d.id = nextId++;
            d.text = tr ("New conversation ({0})", { config.model });
            list.push_back (d);
        }
        Entry u;
        u.kind = Entry::Kind::user;
        u.id = nextId++;
        u.text = text;
        list.push_back (u);
        streamingEntry = 0;
        ++changes;
    }
    if (! started)
    {
        toolList = bridge->tools();
        system = bridge->instructions() + assistantRules();
    }
    cancel = false;
    running = true;
    if (! isThreadRunning())
        startThread();
    work.signal();
    return true;
}

void Session::stop()
{
    cancel = true;
    decided.signal();
}

void Session::clear()
{
    if (running.load())
        return; // (the panel offers it only while nothing runs)
    const std::lock_guard<std::mutex> g (lock);
    list.clear();
    started = false;
    provider.reset();
    tokens = 0;
    dollars = 0.0;
    allowAllDestructive = false;
    requestTimes.clear();
    ++changes;
}

void Session::newConversation (const juce::String& why)
{
    add (Entry::Kind::divider, why);
    const std::lock_guard<std::mutex> g (lock);
    started = false;
}

void Session::decide (int entryId, bool allow, bool forThisSession)
{
    setEntry (entryId, [allow] (Entry& e) {
        if (e.decision == Entry::Decision::pending)
            e.decision = allow ? Entry::Decision::allowed : Entry::Decision::denied;
    });
    if (allow && forThisSession)
        allowAllDestructive = true;
    decided.signal();
}

template <typename T>
std::optional<T> Session::onMessageThread (std::function<T()> fn)
{
    struct Shared
    {
        std::optional<T> value;
        juce::WaitableEvent done;
    };
    auto shared = std::make_shared<Shared>();
    juce::MessageManager::callAsync ([shared, fn, alive = alive] {
        if (alive->load())
            shared->value = fn();
        shared->done.signal();
    });
    while (! shared->done.wait (100))
        if (threadShouldExit())
            return std::nullopt;
    return shared->value;
}

juce::String Session::describeCall (const ToolsBridge::Tool& tool, const ToolCall& call)
{
    if (call.name == "undo_change")
    {
        const std::lock_guard<std::mutex> g (lock);
        for (const auto& e : list)
            if (e.kind == Entry::Kind::action && ! e.revision.isVoid() && e.revision == call.input["revision"])
                return tr ("undo \"{0}\"", { e.text });
    }
    const auto name = call.name;
    const auto input = call.input;
    const auto words = onMessageThread<juce::String> ([this, name, input] { return bridge->describe (name, input); });
    return words && words->isNotEmpty() ? *words : tool.title;
}

bool Session::askPermission (const juce::String& question, const juce::String& details)
{
    if (allowAllDestructive.load())
        return true;
    const auto id = add (Entry::Kind::confirm, question);
    setEntry (id, [&details] (Entry& e) { e.details = details; });
    for (;;)
    {
        decided.wait (100);
        Entry::Decision d = Entry::Decision::pending;
        {
            const std::lock_guard<std::mutex> g (lock);
            for (const auto& e : list)
                if (e.id == id)
                    d = e.decision;
        }
        if (d != Entry::Decision::pending)
            return d == Entry::Decision::allowed;
        if (cancel.load() || threadShouldExit())
        {
            setEntry (id, [] (Entry& e) { e.decision = Entry::Decision::denied; });
            return false;
        }
    }
}

void Session::account (const std::vector<Usage>& usage)
{
    for (const auto& u : usage)
    {
        tokens += u.total();
        const auto d = estimateDollars (u.model, u.input, u.cacheWrite, u.cacheRead, u.output);
        if (d < 0 || dollars.load() < 0)
            dollars = -1.0;
        else
            dollars = dollars.load() + d;
    }
    ++changes;
}

void Session::run()
{
    while (! threadShouldExit())
    {
        work.wait (-1);
        if (threadShouldExit())
            break;
        if (! running.load())
            continue;
        juce::String text;
        {
            const std::lock_guard<std::mutex> g (lock);
            text = pendingText;
        }
        try
        {
            turnLoop (text);
        }
        catch (...) // (nothing may leave the worker: the person sees an error, the conversation starts again)
        {
            add (Entry::Kind::error, tr ("The assistant stopped because of an internal error."));
            const std::lock_guard<std::mutex> g (lock);
            started = false;
        }
        // LYNX_TEST_MODE only (192d's row): LYNX_AI_TEST_STUCK_MS keeps the worker busy that long after a Stop or the quit,
        // deaf to both, as a request stuck where cancel can't reach would (a blocking DNS lookup): the quit's 2 s then run out
        if (cancel.load() && platform::testMode())
            if (const auto stuck = juce::SystemStats::getEnvironmentVariable ("LYNX_AI_TEST_STUCK_MS", {}).getIntValue(); stuck > 0)
                juce::Thread::sleep (juce::jmin (stuck, 60000));
        isThinking = false;
        {
            const std::lock_guard<std::mutex> g (lock);
            streamingEntry = 0;
        }
        running = false;
        ++changes;
    }
}

void Session::turnLoop (const juce::String& text)
{
    bool fresh = false;
    {
        const std::lock_guard<std::mutex> g (lock);
        if (! started || provider == nullptr)
        {
            provider = factory (activeConfig);
            fresh = true;
        }
    }
    if (fresh)
    {
        std::vector<ToolSpec> specs;
        for (const auto& t : toolList)
            specs.push_back (t.spec);
        provider->start (system, specs);
        const std::lock_guard<std::mutex> g (lock);
        started = true;
    }
    {
        const std::lock_guard<std::mutex> g (lock);
        provider->setKey (activeConfig.key); // (a key saved since the conversation began is used from now on)
    }
    provider->addUserText (text);
    const auto userEntry = [this] {
        const std::lock_guard<std::mutex> g (lock);
        for (auto it = list.rbegin(); it != list.rend(); ++it)
            if (it->kind == Entry::Kind::user)
                return it->id;
        return 0;
    }();
    bool anyAnswer = false;
    TurnEvents events;
    events.text = [this, &anyAnswer] (const juce::String& piece) {
        anyAnswer = true;
        isThinking = false;
        appendToAssistant (piece);
    };
    events.thinking = [this] (bool on) { isThinking = on; ++changes; };
    events.fallback = [this] (const juce::String& model) {
        add (Entry::Kind::notice, tr ("The first model declined; {0} continues.", { model }));
    };

    for (int request = 0; request < maxRequestsPerMessage; ++request)
    {
        if (cancel.load() || threadShouldExit())
            break;
        if (settingsAtSend.capOn && tokens.load() >= settingsAtSend.tokenCap)
        {
            add (Entry::Kind::error, tr ("Stopped: this session reached its token limit ({0}).", { juce::String (settingsAtSend.tokenCap) }));
            return;
        }
        const auto now = juce::Time::getMillisecondCounterHiRes();
        while (! requestTimes.empty() && now - requestTimes.front() > 60000.0)
            requestTimes.pop_front();
        if ((int) requestTimes.size() >= maxRequestsPerMinute)
        {
            add (Entry::Kind::error, tr ("Stopped: more than {0} requests in a minute.", { juce::String (maxRequestsPerMinute) }));
            return;
        }
        requestTimes.push_back (now);

        TurnResult r;
        for (int attempt = 0;; ++attempt)
        {
            isThinking = true;
            ++changes;
            {
                const std::lock_guard<std::mutex> g (lock);
                streamingEntry = 0;
            }
            r = provider->runTurn (events, cancel);
            account (r.usage);
            // busy or a dropped connection before any answer: two more tries (nothing ran, nothing was shown)
            const auto retryable = r.stop == TurnResult::Stop::error && r.text.isEmpty()
                                   && (r.httpStatus == 0 || r.httpStatus == 500 || r.httpStatus == 529 || r.errorType == "overloaded_error"
                                       || (r.httpStatus == 429 && r.retryAfterSeconds > 0 && r.retryAfterSeconds <= 20));
            if (! retryable || attempt >= 2 || cancel.load())
                break;
            const auto waitMs = (int) juce::jlimit (500.0, 20000.0, r.retryAfterSeconds > 0 ? r.retryAfterSeconds * 1000.0 : 1000.0 * (attempt + 1));
            for (int t = 0; t < waitMs / 50 && ! cancel.load(); ++t)
                juce::Thread::sleep (50);
        }
        isThinking = false;
        ++changes;

        using Stop = TurnResult::Stop;
        if (r.stop == Stop::cancelled)
        {
            if (! anyAnswer && request == 0)
            {
                provider->dropUnansweredUserText();
                setEntry (userEntry, [] (Entry& e) { e.stopped = true; });
            }
            add (Entry::Kind::notice, tr ("Stopped."));
            return;
        }
        if (r.stop == Stop::error)
        {
            if (request == 0)
            {
                provider->dropUnansweredUserText();
                setEntry (userEntry, [] (Entry& e) { e.stopped = true; });
            }
            add (Entry::Kind::error, r.errorText);
            return;
        }
        if (r.stop == Stop::refusal)
        {
            add (Entry::Kind::error, r.refusalExplanation.isNotEmpty() ? tr ("The model declined this request: {0}", { r.refusalExplanation })
                                                                        : tr ("The model declined this request."));
            newConversation (tr ("New conversation (after the model declined)"));
            return;
        }
        if (r.stop == Stop::maxTokens)
        {
            add (Entry::Kind::notice, tr ("The answer reached its length limit."));
            newConversation (tr ("New conversation (the last answer was cut off)"));
            return;
        }
        if (r.stop == Stop::other)
        {
            add (Entry::Kind::notice, tr ("The answer ended early ({0}).", { r.stopReason }));
            newConversation (tr ("New conversation"));
            return;
        }
        if (r.stop == Stop::endTurn)
            return;

        // tool calls: run each (destructive ones after the person's Allow), all results back in one message
        std::vector<ToolOutcome> outcomes;
        for (const auto& call : r.calls)
        {
            ToolOutcome out;
            out.id = call.id;
            const ToolsBridge::Tool* tool = nullptr;
            for (const auto& t : toolList)
                if (t.spec.name == call.name)
                    tool = &t;
            if (cancel.load() || threadShouldExit())
            {
                out.content = "Not run: the person pressed Stop.";
                out.isError = true;
            }
            else if (tool == nullptr)
            {
                out.content = "Unknown tool: " + call.name.substring (0, 128);
                out.isError = true;
            }
            else if (! call.inputValid)
            {
                out.content = "{\"INVALID_JSON\": " + juce::JSON::toString (call.rawInput) + "}";
                out.isError = true;
            }
            else if (tool->destructive && ! askPermission (tr ("The assistant wants to: {0}", { describeCall (*tool, call) }), summary (call.input)))
            {
                out.content = cancel.load() ? "Not run: the person pressed Stop." : "The person declined this action. Do not try it another way.";
                out.isError = true;
                if (! cancel.load())
                    add (Entry::Kind::notice, tr ("Declined: {0}", { tool->title }));
            }
            else
            {
                const auto name = call.name;
                const auto input = call.input;
                auto result = onMessageThread<ToolsBridge::CallResult> ([this, name, input] { return bridge->call (name, input); });
                if (! result)
                {
                    out.content = "Not run: LYNX SHARE is closing.";
                    out.isError = true;
                }
                else
                {
                    out.content = result->text.length() > maxToolResultChars
                                      ? result->text.substring (0, maxToolResultChars) + "\n[cut: the result was longer]"
                                      : result->text;
                    out.isError = result->isError;
                    if (result->isError)
                        add (Entry::Kind::notice, tr ("{0}: refused. {1}", { tool->title, result->text.substring (0, 300) }));
                    else if (tool->readOnly)
                        add (Entry::Kind::read, tool->title);
                    else
                    {
                        const auto label = result->actions.isEmpty() ? tool->title : result->actions.joinIntoString ("; ");
                        add (Entry::Kind::action, label, result->revision);
                    }
                }
            }
            outcomes.push_back (out);
        }
        provider->addToolResults (outcomes);
        if (cancel.load())
        {
            add (Entry::Kind::notice, tr ("Stopped."));
            return;
        }
    }
    if (! cancel.load())
        add (Entry::Kind::notice, tr ("Stopped after {0} requests for one message.", { juce::String (maxRequestsPerMessage) }));
}

// The revision an action row's Undo would name: its own while its change is the newest step; or, when every later action
// row was undone from this panel and nothing happened since, the revision the last of those undos left (its change is then
// the newest step again). Void: no Undo here (the person uses Edit > Undo).
juce::var Session::undoTarget (int entryId, const juce::var& current) const
{
    const std::lock_guard<std::mutex> g (lock);
    int at = -1;
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].id == entryId)
            at = i;
    if (at < 0 || list[(size_t) at].kind != Entry::Kind::action || list[(size_t) at].undone || list[(size_t) at].revision.isVoid())
        return {};
    if (current == list[(size_t) at].revision)
        return current;
    bool laterUndone = false;
    for (int i = at + 1; i < (int) list.size(); ++i)
        if (list[(size_t) i].kind == Entry::Kind::action && ! list[(size_t) i].revision.isVoid())
        {
            if (! list[(size_t) i].undone)
                return {};
            laterUndone = true;
        }
    if (laterUndone && ! afterPanelUndo.isVoid() && current == afterPanelUndo)
        return current;
    return {};
}

bool Session::canUndo (int entryId)
{
    if (running.load())
        return false;
    return ! undoTarget (entryId, bridge->currentRevision()).isVoid();
}

bool Session::undo (int entryId, juce::String& message)
{
    if (running.load())
    {
        message = tr ("Wait until the assistant has finished, or press Stop.");
        return false;
    }
    const auto target = undoTarget (entryId, bridge->currentRevision());
    if (target.isVoid())
    {
        message = tr ("Can't undo it here: something changed after it. Use Edit > Undo.");
        return false;
    }
    auto args = juce::var (new juce::DynamicObject());
    args.getDynamicObject()->setProperty ("revision", target);
    const auto r = bridge->call ("undo_change", args);
    if (r.isError)
    {
        message = tr ("Can't undo it here: something changed after it. Use Edit > Undo.");
        return false;
    }
    {
        const std::lock_guard<std::mutex> g (lock);
        afterPanelUndo = r.revision;
    }
    setEntry (entryId, [] (Entry& e) { e.undone = true; });
    return true;
}
} // namespace lynx::ai
