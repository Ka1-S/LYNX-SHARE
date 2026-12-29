#include "ui/AiAssistantUi.h"
#include "engine/SafeText.h"

#include "core/Offline.h"
#include "engine/AiHttp.h"
#include "engine/AiSession.h"
#include "engine/AiSettings.h"
#include "engine/AudioEngine.h"
#include "engine/SafeJson.h"
#include "platform/CrashGuard.h"
#include "platform/Paths.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

#include <map>
#include <set>
#include <thread>

namespace lynx::aiui
{
namespace
{
using Session = ai::Session;
using Entry = ai::Session::Entry;

std::unique_ptr<Session> session;
AudioEngine* sessionEngine = nullptr;
const char* const panelKey = "aiassistant";
const char* const setupKey = "aiassistantsetup";

// LYNX_TEST_MODE: where a control is on the screen, so the user-like tests click it with the real mouse
void logPlace (const juce::String& name, juce::Component& c)
{
    if (! platform::testMode() || ! c.isShowing())
        return;
    const auto r = c.getScreenBounds();
    platform::testModeLog ("aiui " + name + " " + juce::String (r.getX()) + " " + juce::String (r.getY()) + " " + juce::String (r.getWidth()) + " "
                           + juce::String (r.getHeight()));
}

juce::String providerName (const juce::String& provider) { return provider == "openai" ? tr ("your OpenAI-compatible endpoint") : juce::String ("Anthropic"); }

juce::String groupedNumber (juce::int64 n)
{
    auto s = juce::String (n);
    for (int i = s.length() - 3; i > 0; i -= 3)
        s = s.substring (0, i) + "," + s.substring (i);
    return s;
}

// ------------------------------------------------------------------------------------------------------------------ rows
class Row final : public juce::Component
{
public:
    Row (int id, std::function<void (int, int)> onButton) : entryId (id), clicked (std::move (onButton))
    {
        for (auto* b : { &first, &second, &more })
        {
            addChildComponent (*b);
            b->onClick = [this, b] { clicked (entryId, b == &first ? 0 : b == &second ? 1 : 2); };
        }
        more.setButtonText (tr ("Details"));
        addChildComponent (forSession);
    }

    void set (const Entry& e, bool undoable, bool expanded)
    {
        kind = e.kind;
        text = e.text;
        if (e.kind == Entry::Kind::confirm && expanded && e.details.isNotEmpty())
            text << "\n" << e.details;
        if (e.kind == Entry::Kind::user && e.stopped)
            text << "  " << tr ("(not sent)");
        if (e.kind == Entry::Kind::action && e.undone)
            text = tr ("Undone: {0}", { e.text });
        first.setVisible (false);
        second.setVisible (false);
        more.setVisible (false);
        forSession.setVisible (false);
        if (e.kind == Entry::Kind::action && ! e.undone && ! e.revision.isVoid())
        {
            first.setButtonText (tr ("Undo"));
            first.setVisible (true);
            first.setEnabled (undoable);
            first.setTooltip (undoable ? tr ("Takes back this change (one undo step)")
                                       : tr ("Only the newest change can be undone here: undo the newer ones first, or use Edit > Undo"));
        }
        if (e.kind == Entry::Kind::confirm)
        {
            const auto pending = e.decision == Entry::Decision::pending;
            if (! pending)
                text << "\n" << (e.decision == Entry::Decision::allowed ? tr ("Allowed.") : tr ("Declined."));
            first.setButtonText (tr ("Allow"));
            second.setButtonText (tr ("Deny"));
            forSession.setButtonText (tr ("Allow for this session"));
            first.setVisible (pending);
            second.setVisible (pending);
            forSession.setVisible (pending);
            more.setVisible (pending && e.details.isNotEmpty());
            more.setButtonText (expanded ? tr ("Hide details") : tr ("Details"));
            ui::dialog::styleButton (first, true);
        }
        resized();
        if (text != shownText) // (a streamed answer grows inside the same row: paint it again, its size may not change)
        {
            shownText = text;
            repaint();
        }
    }

    int heightFor (int width)
    {
        layoutText (textArea (width).getWidth()); // (the width the text is drawn at, so no line is cut off)
        auto h = (int) std::ceil (layout.getHeight()) + 12;
        if (kind == Entry::Kind::action)
            h = juce::jmax (h, 32);
        if (kind == Entry::Kind::confirm && first.isVisible())
            h += 34;
        return h;
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        if (kind == Entry::Kind::user)
        {
            g.setColour (bg4);
            g.fillRoundedRectangle (textArea().toFloat().expanded (6.0f, 3.0f), 6.0f);
        }
        else if (kind == Entry::Kind::confirm)
        {
            g.setColour (accentMuted);
            g.fillRoundedRectangle (r, 6.0f);
        }
        else if (kind == Entry::Kind::action)
        {
            g.setColour (bg3);
            g.fillRoundedRectangle (r, 4.0f);
        }
        else if (kind == Entry::Kind::divider)
        {
            g.setColour (borderStrong);
            g.drawHorizontalLine (getHeight() / 2, 4.0f, (float) getWidth() - 4.0f);
        }
        layoutText (textArea().getWidth());
        layout.draw (g, textArea().toFloat());
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (6, 4);
        if (kind == Entry::Kind::action && first.isVisible())
            first.setBounds (b.removeFromRight (70).withSizeKeepingCentre (70, 24));
        if (kind == Entry::Kind::confirm && first.isVisible())
        {
            auto row = b.removeFromBottom (28);
            first.setBounds (row.removeFromLeft (90));
            row.removeFromLeft (8);
            second.setBounds (row.removeFromLeft (90));
            row.removeFromLeft (12);
            more.setBounds (row.removeFromRight (juce::jmin (110, juce::jmax (0, row.getWidth() / 3))));
            forSession.setBounds (row);
        }
    }

    void logPlaces()
    {
        if (first.isVisible())
            logPlace ((kind == Entry::Kind::confirm ? "allow " : "undo ") + juce::String (entryId), first);
        if (second.isVisible())
            logPlace ("deny " + juce::String (entryId), second);
        if (forSession.isVisible())
            logPlace ("forsession " + juce::String (entryId), forSession);
        if (more.isVisible())
            logPlace ("details " + juce::String (entryId), more);
    }

    bool allowForSession() const { return forSession.getToggleState(); }
    const int entryId;

private:
    juce::Rectangle<int> textArea() const { return textArea (getWidth(), getHeight()); }
    juce::Rectangle<int> textArea (int width, int height = 1000) const
    {
        auto b = juce::Rectangle<int> (0, 0, width, height).reduced (8, 6);
        if (kind == Entry::Kind::action && first.isVisible())
            b.removeFromRight (78);
        if (kind == Entry::Kind::confirm && first.isVisible())
            b.removeFromBottom (34);
        if (kind == Entry::Kind::user)
            b.removeFromLeft (juce::jmin (60, b.getWidth() / 5));
        return b;
    }
    void layoutText (int width)
    {
        if (width == laidWidth && text == laidText)
            return;
        using namespace theme::colour;
        juce::AttributedString s;
        auto colour = textPrimary;
        auto size = theme::type::body;
        juce::String shown = text;
        switch (kind)
        {
            case Entry::Kind::read: colour = textSecondary; size = theme::type::small; shown = tr ("Read: {0}", { text }); break;
            case Entry::Kind::notice: colour = textSecondary; size = theme::type::small; break;
            case Entry::Kind::error: colour = warning; break;
            case Entry::Kind::divider: colour = textSecondary; size = theme::type::small; break;
            default: break;
        }
        s.append (shown, theme::font (size, kind == Entry::Kind::action), colour);
        s.setJustification (kind == Entry::Kind::divider ? juce::Justification::centred : juce::Justification::topLeft);
        s.setWordWrap (juce::AttributedString::byWord);
        layout.createLayout (s, (float) juce::jmax (40, width));
        laidWidth = width;
        laidText = text;
    }

    Entry::Kind kind = Entry::Kind::notice;
    juce::String text, laidText, shownText;
    int laidWidth = -1;
    juce::TextLayout layout;
    juce::TextButton first, second, more;
    juce::ToggleButton forSession;
    std::function<void (int, int)> clicked;
};

// ----------------------------------------------------------------------------------------------------------------- panel
class Panel final : public juce::Component, private juce::Timer
{
public:
    Panel (AudioEngine& e, std::function<juce::String()> name) : engine (e), projectName (std::move (name))
    {
        addAndMakeVisible (title);
        addAndMakeVisible (modelLabel);
        addAndMakeVisible (newConversation);
        addAndMakeVisible (setup);
        addAndMakeVisible (viewport);
        addAndMakeVisible (status);
        addAndMakeVisible (input);
        addAndMakeVisible (sendStop);
        addAndMakeVisible (sentLine);
        addAndMakeVisible (counter);
        addChildComponent (setupBig);
        title.setText (tr ("AI assistant"), juce::dontSendNotification);
        title.setFont (theme::font (theme::type::title, true));
        modelLabel.setFont (theme::font (theme::type::small));
        modelLabel.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        newConversation.setButtonText (tr ("New conversation"));
        newConversation.setTooltip (tr ("Starts again: the assistant forgets this conversation, and the session's token count starts at 0"));
        newConversation.onClick = [this] {
            if (session != nullptr)
                session->clear();
            seen = 0;
        };
        setup.setButtonText (tr ("Settings..."));
        setup.onClick = [] { openSetup(); };
        setupBig.setButtonText (tr ("Set up the AI assistant..."));
        ui::dialog::styleButton (setupBig, true);
        setupBig.onClick = [] { openSetup(); };
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        input.setMultiLine (true, true);
        input.setReturnKeyStartsNewLine (false);
        input.setTextToShowWhenEmpty (tr ("Ask the assistant, e.g. \"Add a 4-bar bass line to pattern 1\""), theme::colour::textDisabled);
        input.onReturnKey = [this] { sendOrStop (false); };
        sendStop.onClick = [this] { sendOrStop (true); };
        ui::dialog::styleButton (sendStop, true);
        for (auto* l : { &sentLine, &counter, &status })
        {
            l->setFont (theme::font (theme::type::small));
            l->setColour (juce::Label::textColourId, theme::colour::textSecondary);
            l->setJustificationType (juce::Justification::topLeft);
        }
        setSize (460, 640);
        refresh (true);
        startTimerHz (20);
        focusOnOpen (input);
    }

    ~Panel() override
    {
        // closing the window stops a running request (the conversation stays for the next time)
        if (session != nullptr && session->busy())
            session->stop();
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (10);
        auto top = b.removeFromTop (28);
        setup.setBounds (top.removeFromRight (96));
        top.removeFromRight (6);
        newConversation.setBounds (top.removeFromRight (140));
        title.setBounds (top);
        modelLabel.setBounds (b.removeFromTop (18)); // (the model on a line of its own: "Claude Opus 5.6" never wraps)
        b.removeFromTop (4);
        counter.setBounds (b.removeFromBottom (32)); // (two lines when the window is narrow)
        sentLine.setBounds (b.removeFromBottom (disclosureHeight (b.getWidth()))); // (all of it at every width, the smallest too)
        auto bottom = b.removeFromBottom (64);
        sendStop.setBounds (bottom.removeFromRight (80).withSizeKeepingCentre (80, 30));
        bottom.removeFromRight (6);
        input.setBounds (bottom);
        b.removeFromBottom (4);
        status.setBounds (b.removeFromBottom (18));
        viewport.setBounds (b);
        setupBig.setBounds (b.withSizeKeepingCentre (juce::jmin (260, b.getWidth()), 36));
        layoutRows();
        placesLogged = false;
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

private:
    int disclosureHeight (int width) const
    {
        juce::AttributedString text;
        text.append (sentLine.getText(), sentLine.getFont(), theme::colour::textSecondary);
        text.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout layout;
        layout.createLayout (text, (float) juce::jmax (40, width - sentLine.getBorderSize().getLeftAndRight()));
        return (int) std::ceil (layout.getHeight()) + sentLine.getBorderSize().getTopAndBottom() + 2;
    }

    void timerCallback() override { refresh (false); }

    void sendOrStop (bool button)
    {
        if (session != nullptr && session->busy())
        {
            if (button)
                session->stop();
            return;
        }
        const auto text = input.getText().trim();
        if (text.isEmpty())
            return;
        if (session == nullptr)
        {
            sessionEngine = &engine;
            session = std::make_unique<Session> (ai::makeMcpTools (engine, projectName));
        }
        juce::String why;
        if (session->send (text, why))
        {
            input.clear();
            statusText = {};
        }
        else
            statusText = why;
        refresh (true);
    }

    void refresh (bool force)
    {
        const auto settings = ai::loadSettings();
        const auto keyed = settings.provider == "openai" ? settings.openAiEndpoint.isNotEmpty() : ai::hasKeyCached (settings.provider);
        const auto busy = session != nullptr && session->busy();
        const auto version = session != nullptr ? session->version() : 0;
        if (! force && version == seen && keyed == lastKeyed && busy == lastBusy && ! (busy && session->thinking() != lastThinking))
        {
            if (! placesLogged)
                logPlaces();
            return;
        }
        seen = version;
        lastKeyed = keyed;
        lastBusy = busy;
        lastThinking = session != nullptr && session->thinking();
        const auto off = offline::enabled();
        setupBig.setVisible (! keyed);
        viewport.setVisible (keyed);
        input.setEnabled (keyed && ! off);
        sendStop.setEnabled (keyed && ! off);
        sendStop.setButtonText (busy ? tr ("Stop") : tr ("Send"));
        newConversation.setEnabled (! busy && session != nullptr);
        modelLabel.setText (settings.provider == "openai" ? settings.openAiModel : modelTitle (settings.model), juce::dontSendNotification);
        const auto disclosure = tr ("Sent to {0} with your key: your messages and the project details the assistant reads (names, tempo, notes, mixer, plugin names). No audio, no files, no file paths.",
                                    { providerName (settings.provider) });
        if (sentLine.getText() != disclosure)
        {
            sentLine.setText (disclosure, juce::dontSendNotification);
            resized();
        }
        if (off)
            status.setText (tr ("Offline mode is on: the assistant sends nothing."), juce::dontSendNotification);
        else if (! keyed)
            status.setText (tr ("Off: no API key yet. Nothing is sent anywhere."), juce::dontSendNotification);
        else if (busy)
            status.setText (lastThinking ? tr ("Thinking...") : tr ("Answering..."), juce::dontSendNotification);
        else
            status.setText (statusText, juce::dontSendNotification);
        if (session != nullptr)
        {
            const auto tokens = session->tokensUsed();
            const auto dollars = session->dollarsEstimate();
            auto line = tr ("This session: {0} tokens", { groupedNumber (tokens) });
            if (settings.capOn)
                line << " " << tr ("of {0}", { groupedNumber (settings.tokenCap) });
            if (dollars >= 0 && tokens > 0)
                line << "  ·  " << tr ("about ${0} (estimate, Anthropic prices of {1})", { juce::String (dollars, 2), juce::String (ai::pricesDate) });
            counter.setText (line, juce::dontSendNotification);
        }
        else
            counter.setText ({}, juce::dontSendNotification);
        rebuildRows();
        placesLogged = false;
        logPlaces();
    }

    static juce::String modelTitle (const juce::String& id)
    {
        for (const auto& m : ai::anthropicModels())
            if (id == m.id)
                return m.label;
        return id;
    }

    void rebuildRows()
    {
        const auto list = session != nullptr ? session->entries() : std::vector<Entry>();
        std::vector<std::unique_ptr<Row>> next;
        for (const auto& e : list)
        {
            std::unique_ptr<Row> row;
            for (auto& old : rows)
                if (old != nullptr && old->entryId == e.id)
                    row = std::move (old);
            if (row == nullptr)
            {
                row = std::make_unique<Row> (e.id, [this] (int id, int which) { rowButton (id, which); });
                content.addAndMakeVisible (*row);
            }
            row->set (e, e.kind == Entry::Kind::action && session->canUndo (e.id), expanded.count (e.id) > 0);
            next.push_back (std::move (row));
            if (platform::testMode()) // (what the panel shows, for the user-like tests)
            {
                static const char* const kinds[] = { "user", "assistant", "action", "read", "notice", "error", "confirm", "divider" };
                auto line = juce::String (kinds[(int) e.kind]) + (e.undone ? " undone" : "") + (e.stopped ? " stopped" : "")
                            + (e.kind == Entry::Kind::confirm ? (e.decision == Entry::Decision::pending ? " pending" : e.decision == Entry::Decision::allowed ? " allowed" : " denied") : "")
                            + " " + e.text.replaceCharacters ("\r\n", "  ").substring (0, 240);
                if (loggedEntries[e.id] != line)
                {
                    loggedEntries[e.id] = line;
                    platform::testModeLog ("aiui entry " + juce::String (e.id) + " " + line);
                }
            }
        }
        rows = std::move (next); // (rows no longer listed are deleted here)
        layoutRows();
    }

    void layoutRows()
    {
        const auto width = juce::jmax (100, viewport.getWidth() - viewport.getScrollBarThickness() - 2);
        const auto atEnd = viewport.getViewPositionY() + viewport.getHeight() >= content.getHeight() - 8;
        int y = 0;
        for (auto& r : rows)
        {
            const auto h = r->heightFor (width);
            r->setBounds (0, y, width, h);
            y += h + 4;
        }
        content.setSize (width, juce::jmax (y, viewport.getHeight()));
        if (atEnd)
            viewport.setViewPosition (0, juce::jmax (0, content.getHeight() - viewport.getHeight()));
    }

    void rowButton (int id, int which)
    {
        if (session == nullptr)
            return;
        if (which == 2) // (a card's Details: its raw arguments shown or hidden)
        {
            if (expanded.count (id) > 0)
                expanded.erase (id);
            else
                expanded.insert (id);
            refresh (true);
            return;
        }
        for (const auto& e : session->entries())
            if (e.id == id)
            {
                if (e.kind == Entry::Kind::confirm)
                {
                    bool forAll = false;
                    for (auto& r : rows)
                        if (r->entryId == id)
                            forAll = r->allowForSession();
                    session->decide (id, which == 0, forAll);
                }
                else if (e.kind == Entry::Kind::action)
                {
                    juce::String message;
                    if (! session->undo (id, message))
                        statusText = message;
                    else
                        statusText = {};
                }
            }
        refresh (true);
    }

    void logPlaces()
    {
        if (! platform::testMode() || ! isShowing())
            return;
        placesLogged = true;
        logPlace ("input", input);
        logPlace (sendStop.getButtonText() == tr ("Stop") ? "stop" : "send", sendStop);
        logPlace ("new", newConversation);
        logPlace ("settings", setup);
        if (setupBig.isVisible())
            logPlace ("setup", setupBig);
        for (auto& r : rows)
            r->logPlaces();
        platform::testModeLog ("aiui status " + status.getText() + " | " + counter.getText());
    }

    AudioEngine& engine;
    std::function<juce::String()> projectName;
    juce::Label title, modelLabel, status, sentLine, counter;
    juce::TextButton newConversation, setup, sendStop, setupBig;
    juce::Viewport viewport;
    juce::Component content;
    juce::TextEditor input;
    std::vector<std::unique_ptr<Row>> rows;
    std::map<int, juce::String> loggedEntries;
    std::set<int> expanded;
    std::uint64_t seen = ~0ull;
    bool lastKeyed = false, lastBusy = false, lastThinking = false, placesLogged = false;
    juce::String statusText;
};

// ----------------------------------------------------------------------------------------------------------------- setup
class Setup final : public juce::Component, private juce::Timer
{
public:
    Setup()
    {
        settings = ai::loadSettings();
        for (auto* c : std::initializer_list<juce::Component*> { &providerLabel, &provider, &keyLabel, &key, &saveKey, &removeKey, &testKey, &keyStatus,
                                                                 &modelLabel, &model, &modelNote, &endpointLabel, &endpoint, &openModelLabel, &openModel,
                                                                 &capOn, &cap, &capUnit, &fallbacks, &privacy })
            addAndMakeVisible (*c);
        providerLabel.setText (tr ("Service"), juce::dontSendNotification);
        provider.addItem ("Anthropic (Claude)", 1);
        provider.addItem (tr ("OpenAI-compatible endpoint"), 2);
        provider.setSelectedId (settings.provider == "openai" ? 2 : 1, juce::dontSendNotification);
        provider.onChange = [this] {
            settings.provider = provider.getSelectedId() == 2 ? "openai" : "anthropic";
            save();
            update();
        };
        keyLabel.setText (tr ("Your API key"), juce::dontSendNotification);
        key.setPasswordCharacter ((juce::juce_wchar) 0x2022);
        saveKey.setButtonText (tr ("Save key"));
        ui::dialog::styleButton (saveKey, true);
        saveKey.onClick = [this] {
            juce::String error;
            if (ai::storeKey (settings.provider, key.getText(), error))
            {
                key.clear();
                ai::forgetKeyCache();
                keyStatus.setText (tr ("Key saved on this computer."), juce::dontSendNotification);
            }
            else
                keyStatus.setText (tr ("The key could not be saved: {0}", { error }), juce::dontSendNotification);
            update();
        };
        removeKey.setButtonText (tr ("Remove key"));
        removeKey.onClick = [this] {
            juce::String error;
            ai::storeKey (settings.provider, {}, error);
            ai::forgetKeyCache();
            keyStatus.setText (error.isEmpty() ? tr ("Key removed.") : error, juce::dontSendNotification);
            update();
        };
        testKey.setButtonText (tr ("Test key"));
        testKey.setTooltip (tr ("Asks the service for its list of models with your key (no charge)"));
        testKey.onClick = [this] { runTest(); };
        modelLabel.setText (tr ("Model"), juce::dontSendNotification);
        int id = 1;
        for (const auto& m : ai::anthropicModels())
            model.addItem (m.label, id++);
        id = 1;
        for (const auto& m : ai::anthropicModels())
        {
            if (settings.model == m.id)
                model.setSelectedId (id, juce::dontSendNotification);
            ++id;
        }
        if (model.getSelectedId() == 0)
            model.setSelectedId (1, juce::dontSendNotification);
        model.onChange = [this] {
            const auto i = model.getSelectedId() - 1;
            if (i >= 0 && i < (int) ai::anthropicModels().size())
                settings.model = ai::anthropicModels()[(size_t) i].id;
            save();
            update();
        };
        endpointLabel.setText (tr ("Endpoint (base URL)"), juce::dontSendNotification);
        endpoint.setText (settings.openAiEndpoint, juce::dontSendNotification);
        endpoint.setTextToShowWhenEmpty ("https://.../v1", theme::colour::textDisabled);
        endpoint.onTextChange = [this] {
            settings.openAiEndpoint = endpoint.getText().trim();
            save();
            update();
        };
        openModelLabel.setText (tr ("Model name"), juce::dontSendNotification);
        openModel.setText (settings.openAiModel, juce::dontSendNotification);
        openModel.onTextChange = [this] {
            settings.openAiModel = openModel.getText().trim();
            save();
        };
        capOn.setButtonText (tr ("Stop a session after"));
        capOn.setToggleState (settings.capOn, juce::dontSendNotification);
        capOn.onClick = [this] {
            settings.capOn = capOn.getToggleState();
            save();
        };
        cap.setText (juce::String (settings.tokenCap), juce::dontSendNotification);
        cap.setInputRestrictions (10, "0123456789");
        cap.onTextChange = [this] {
            const auto v = cap.getText().getLargeIntValue();
            if (v >= 10000)
            {
                settings.tokenCap = v;
                save();
            }
        };
        capUnit.setText (tr ("tokens (input, cache and output together)"), juce::dontSendNotification);
        fallbacks.setButtonText (tr ("If the model declines a request, Anthropic may retry it on another Claude model (Opus 5.6 and Sonnet 5.6 only)"));
        fallbacks.setToggleState (settings.fallbacks, juce::dontSendNotification);
        fallbacks.onClick = [this] {
            settings.fallbacks = fallbacks.getToggleState();
            save();
        };
        for (auto* l : { &keyStatus, &modelNote, &privacy })
        {
            l->setFont (theme::font (theme::type::small));
            l->setColour (juce::Label::textColourId, theme::colour::textSecondary);
            l->setJustificationType (juce::Justification::topLeft);
        }
        setSize (560, 520);
        update();
        if (platform::testMode())
            startTimer (500); // (LYNX_TEST_MODE: where the controls are, once the window shows)
    }

    ~Setup() override
    {
        if (tester != nullptr)
        {
            cancelTest = true;
            tester->join();
        }
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (14);
        const auto line = [&b] (int h) { auto r = b.removeFromTop (h); b.removeFromTop (6); return r; };
        auto r = line (26);
        providerLabel.setBounds (r.removeFromLeft (150));
        provider.setBounds (r);
        r = line (26);
        keyLabel.setBounds (r.removeFromLeft (150));
        key.setBounds (r);
        r = line (28);
        r.removeFromLeft (150);
        saveKey.setBounds (r.removeFromLeft (100));
        r.removeFromLeft (6);
        removeKey.setBounds (r.removeFromLeft (110));
        r.removeFromLeft (6);
        testKey.setBounds (r.removeFromLeft (100));
        keyStatus.setBounds (line (34).withTrimmedLeft (150));
        const auto anthropic = settings.provider != "openai";
        if (anthropic)
        {
            r = line (26);
            modelLabel.setBounds (r.removeFromLeft (150));
            model.setBounds (r);
            modelNote.setBounds (line (34).withTrimmedLeft (150));
        }
        else
        {
            r = line (26);
            endpointLabel.setBounds (r.removeFromLeft (150));
            endpoint.setBounds (r);
            r = line (26);
            openModelLabel.setBounds (r.removeFromLeft (150));
            openModel.setBounds (r);
        }
        r = line (26);
        capOn.setBounds (r.removeFromLeft (180));
        cap.setBounds (r.removeFromLeft (110));
        r.removeFromLeft (6);
        capUnit.setBounds (r);
        if (anthropic)
            fallbacks.setBounds (line (40));
        privacy.setBounds (b);
        placesLogged.clear();
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

private:
    void timerCallback() override
    {
        if (! isShowing())
            return;
        juce::String now;
        for (auto* c : { (juce::Component*) &key, (juce::Component*) &saveKey, (juce::Component*) &removeKey, (juce::Component*) &testKey,
                         (juce::Component*) &provider, (juce::Component*) &model })
            now << c->getScreenBounds().toString() << ";";
        if (now == placesLogged)
            return;
        placesLogged = now;
        logPlace ("setup-key", key);
        logPlace ("setup-save", saveKey);
        logPlace ("setup-remove", removeKey);
        logPlace ("setup-test", testKey);
        logPlace ("setup-provider", provider);
        logPlace ("setup-model", model);
    }

    void save() { ai::saveSettings (settings); }

    void update()
    {
        const auto anthropic = settings.provider != "openai";
        for (auto* c : std::initializer_list<juce::Component*> { &modelLabel, &model, &modelNote, &fallbacks })
            c->setVisible (anthropic);
        for (auto* c : std::initializer_list<juce::Component*> { &endpointLabel, &endpoint, &openModelLabel, &openModel })
            c->setVisible (! anthropic);
        const auto has = ai::hasKey (settings.provider);
        removeKey.setEnabled (has);
        testKey.setEnabled (has || ! anthropic);
        key.setTextToShowWhenEmpty (has ? tr ("A key is saved. Type a new one to replace it.") : (anthropic ? juce::String ("sk-ant-...") : tr ("(optional for a local server)")),
                                    theme::colour::textDisabled);
        if (settings.model == "claude-opus-5-6")
            modelNote.setText (tr ("The most capable. About $4 input / $20 output per million tokens (Anthropic prices of {0}). Needs 30-day data retention on your Anthropic organization (Anthropic's rule for this model).",
                                   { juce::String (ai::pricesDate) }),
                               juce::dontSendNotification);
        else if (settings.model == "claude-sonnet-5-6")
            modelNote.setText (tr ("Faster. About $2 input / $10 output per million tokens (Anthropic prices of {0}).", { juce::String (ai::pricesDate) }),
                               juce::dontSendNotification);
        else
            modelNote.setText (tr ("The fastest and cheapest. From $0.10 input / $0.50 output per million tokens (Anthropic prices of {0}).",
                                   { juce::String (ai::pricesDate) }),
                               juce::dontSendNotification);
        privacy.setText (tr ("You pay the service directly with your own key; LYNX SHARE has no server in between. The key stays on this computer (on Windows encrypted for your account) and never goes into projects, logs, crash reports or Settings > Export. Nothing is sent until you send a message in the assistant; offline mode blocks it."),
                         juce::dontSendNotification);
        resized();
    }

    void runTest()
    {
        if (tester != nullptr)
            return;
        if (offline::enabled())
        {
            keyStatus.setText (tr ("Offline mode is on: nothing is sent."), juce::dontSendNotification);
            return;
        }
        const auto anthropic = settings.provider != "openai";
        const auto base = anthropic ? ai::anthropicBaseUrl() : settings.openAiEndpoint.trimCharactersAtEnd ("/");
        if (! anthropic && ! ai::endpointAllowed (base))
        {
            keyStatus.setText (tr ("The endpoint must be https (or http on this computer)."), juce::dontSendNotification);
            return;
        }
        const auto k = ai::loadKey (settings.provider);
        keyStatus.setText (tr ("Testing..."), juce::dontSendNotification);
        juce::StringArray headers;
        if (anthropic)
            headers = { "x-api-key: " + k, "anthropic-version: 2026-10-21" };
        else if (k.isNotEmpty())
            headers = { "Authorization: Bearer " + k };
        const auto url = base + (anthropic ? "/v1/models" : "/models");
        juce::Component::SafePointer<Setup> safe (this);
        cancelTest = false;
        tester = std::make_unique<std::thread> ([safe, url, headers, this] {
            std::string body;
            const auto r = ai::request ("GET", url, headers, {}, [&body] (int, const char* d, size_t n) {
                if (body.size() < 65536) body.append (d, n);
                return true; }, cancelTest, 15, 30);
            juce::String text;
            if (r.status == 200)
                text = tr ("The key works.");
            else if (r.status == 0)
                text = tr ("No connection ({0}).", { r.error });
            else
            {
                juce::String type;
                text = ai::describeHttpError (r.status, lynx::utf8text::toJuce (body), type);
            }
            juce::MessageManager::callAsync ([safe, text] {
                if (safe == nullptr)
                    return;
                safe->keyStatus.setText (text, juce::dontSendNotification);
                if (safe->tester != nullptr)
                {
                    safe->tester->join();
                    safe->tester.reset();
                }
                platform::testModeLog ("aiui test-key " + text);
            });
        });
    }

    ai::Settings settings;
    juce::Label providerLabel, keyLabel, keyStatus, modelLabel, modelNote, endpointLabel, openModelLabel, capUnit, privacy;
    juce::ComboBox provider, model;
    juce::TextEditor key, endpoint, openModel, cap;
    juce::TextButton saveKey, removeKey, testKey;
    juce::ToggleButton capOn, fallbacks;
    std::unique_ptr<std::thread> tester;
    std::atomic<bool> cancelTest { false };
    juce::String placesLogged;
};
} // namespace

void openPanel (AudioEngine& engine, std::function<juce::String()> projectName)
{
    if (auto* open = findToolWindow (panelKey))
    {
        open->toFront (true);
        return;
    }
    if (auto* w = openToolWindow (std::make_unique<Panel> (engine, std::move (projectName)), tr ("AI assistant"), panelKey, true))
        w->setResizeLimits (360, 420, 4096, 4096);
}

void togglePanel (AudioEngine& engine, std::function<juce::String()> projectName)
{
    if (! closeToolWindow (panelKey))
        openPanel (engine, std::move (projectName));
}

bool panelOpen() { return findToolWindow (panelKey) != nullptr; }

void openSetup()
{
    if (auto* open = findToolWindow (setupKey))
    {
        open->toFront (true);
        return;
    }
    openToolWindow (std::make_unique<Setup>(), tr ("Set up the AI assistant"), setupKey, false);
}

std::atomic<bool> leftRunning { false };

void shutdown()
{
    closeToolWindow (panelKey);
    closeToolWindow (setupKey);
    // the wait, in steps, telling the UI hang watch (platform/CrashGuard.h) that the message thread waits on purpose
    bool finished = session == nullptr;
    for (int i = 0; i < 10 && ! finished; ++i)
    {
        finished = session->finishWithin (200);
        crashguard::heartbeat();
    }
    if (! finished)
    {
        leftRunning = true;
        platform::testModeLog ("aiui quit: a request was still under way after 2 s; left to the process's end");
        session.release(); // (never destroyed: its thread may still run; the process ends through exitNow)
    }
    session.reset();
    sessionEngine = nullptr;
}

bool leftBehind() { return leftRunning.load(); }

juce::String setupSummary()
{
    const auto s = ai::loadSettings();
    if (s.provider == "openai")
        return s.openAiEndpoint.isEmpty() ? tr ("Off: no endpoint set.") : tr ("On: {0}, model {1}.", { s.openAiEndpoint, s.openAiModel });
    return ai::hasKeyCached ("anthropic") ? tr ("On: your Anthropic key is saved; model {0}.", { s.model }) : tr ("Off until you enter your own API key.");
}
} // namespace lynx::aiui
