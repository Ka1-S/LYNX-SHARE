#include "ui/SupportLynx.h"
#include "ui/ButtonRow.h" // round 190zp-a (issue #518)
#include "ui/OpenLink.h" // round 190xr: links in offline mode
#include "engine/SafeWrite.h"

#include <cmath>
#include <tuple>

#include "core/Links.h"
#include "engine/PluginHost.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

namespace lynx::support
{
namespace
{
juce::File stateFile()
{
    return PluginHost::settingsFolder().getChildFile ("support-note.txt");
}

// The Support window's text: who makes LYNX SHARE, what donations pay for, and that nothing is ever locked
class SupportText final : public juce::Component
{
public:
    static constexpr int textWidth = 460;

    // round 190zz-C (audit I-support:1.0:7887d2): `thanks` = the person opened the donation page from this window before:
    // a thank-you line first; the last line says how a monthly donation is made on the Ko-fi page
    explicit SupportText (bool thanks = false)
    {
        if (thanks)
            thanksLine = tr ("Thank you for supporting LYNX SHARE!");
        paragraphs = { tr ("LYNX SHARE is free and open source, made by an independent developer."),
                       tr ("Donations keep the project going. They pay for the server (VPS) behind sharing, the relay and the tests; the AI tools "
                           "and tokens used in development; the website; later, an Apple developer account for signed Mac builds; and the reference "
                           "plugins used to check the sound quality."),
                       tr ("Donating is optional and never unlocks anything. Everything in LYNX SHARE stays free for everyone."),
                       tr ("Once or every month: \"Donate monthly\" opens the same Ko-fi page; tick \"Make this monthly\" there before you donate."),
                       tr ("\"Liberapay\" and \"GitHub Sponsors\" open LYNX SHARE's pages there instead: Liberapay for a donation every week, month or year, GitHub Sponsors once or every month.") };
        if (thanksLine.isNotEmpty())
            paragraphs.insert (0, thanksLine);
        int h = 6;
        for (int i = 0; i < paragraphs.size(); ++i)
            h += (int) std::ceil (layout (i).getHeight()) + gap;
        setSize (textWidth, h);
    }

    void paint (juce::Graphics& g) override
    {
        // a thin accent rule on the left, as LYNX's cards
        g.setColour (theme::colour::accent);
        g.fillRoundedRectangle (0.0f, 4.0f, 3.0f, (float) getHeight() - 12.0f, 1.5f);
        float y = 4.0f;
        for (int i = 0; i < paragraphs.size(); ++i)
        {
            const auto l = layout (i);
            l.draw (g, { indent, y, (float) getWidth() - indent, l.getHeight() });
            y += l.getHeight() + (float) gap;
        }
    }

private:
    static constexpr int gap = 10;
    static constexpr float indent = 14.0f;

    juce::TextLayout layout (int i) const
    {
        juce::AttributedString s;
        const auto first = thanksLine.isNotEmpty() ? 1 : 0; // (the thank-you line, in the accent, comes before the texts)
        const auto k = i - first;
        // (the list of costs and the monthly note a step quieter; "never unlocks anything" in bold)
        if (i < first)
            s.append (paragraphs[i], theme::font (theme::type::body + 1.5f, true), theme::colour::accent);
        else
            s.append (paragraphs[i], theme::font (theme::type::body + 0.5f, k == 2), k == 1 || k >= 3 ? theme::colour::textSecondary : theme::colour::textPrimary);
        s.setWordWrap (juce::AttributedString::byWord);
        s.setLineSpacing (2.0f);
        juce::TextLayout l;
        l.createLayout (s, (float) textWidth - indent);
        return l;
    }

    juce::StringArray paragraphs;
    juce::String thanksLine;
};

// round 190jp (design190ia slice 20): the one LYNX dialog frame (it was this window's look: the strip, the frame) with
// its title row; the first Donate button stays the accent default
class SupportWindow final : public ui::dialog::Dialog
{
public:
    // round 190zz-C (audit I-support:1.0:7887d2): "Donate once" (the accent default) and "Donate monthly" both open the
    // Ko-fi page (links only: LYNX handles no payment); "Close"
    explicit SupportWindow (bool thanks) : ui::dialog::Dialog (tr ("Support LYNX SHARE"), SupportText::textWidth + 2 * ui::dialog::padding), text (thanks)
    {
        setComponentID ("support.window");
        addContent (text);
        auto& donate = addDialogButton (tr ("Donate once"), 1, true);
        donate.setComponentID ("support.donate");
        donate.setTooltip (juce::String (links::donate));
        auto& monthly = addDialogButton (tr ("Donate monthly"), 2);
        monthly.setComponentID ("support.monthly");
        monthly.setTooltip (juce::String (links::donate));
        // 0.1.35 (owner): Liberapay and GitHub Sponsors, after Ko-fi's two (Ko-fi stays the accent default)
        auto& liberapay = addDialogButton (tr ("Liberapay"), 3);
        liberapay.setComponentID ("support.liberapay");
        liberapay.setTooltip (juce::String (links::liberapay));
        auto& sponsors = addDialogButton (tr ("GitHub Sponsors"), 4);
        sponsors.setComponentID ("support.sponsors");
        sponsors.setTooltip (juce::String (links::sponsors));
        addDialogButton (tr ("Close"), 0, false, true);
    }

private:
    SupportText text;
};

void styleButton (juce::TextButton& b, bool primary)
{
    b.setColour (juce::TextButton::buttonColourId, primary ? theme::colour::accent : theme::colour::bg4);
    b.setColour (juce::TextButton::textColourOffId, primary ? theme::colour::onAccent : theme::colour::textPrimary);
    b.setWantsKeyboardFocus (false);
    b.setMouseClickGrabsKeyboardFocus (false);
}
} // namespace

void openDonatePage()
{
    lynx::openWebLink (links::donate);
}

std::unique_ptr<juce::AlertWindow> makeSupportWindow()
{
    return makeSupportWindow (supportnote::thanked (loadState()));
}

std::unique_ptr<juce::AlertWindow> makeSupportWindow (bool thankYou)
{
    return std::make_unique<SupportWindow> (thankYou);
}

void showSupportWindow()
{
    auto* window = makeSupportWindow().release();
    window->enterModalState (true, juce::ModalCallbackFunction::create ([] (int result) {
                                 if (result >= 1 && result <= 4)
                                 {
                                     if (result == 3)
                                         lynx::openWebLink (links::liberapay);
                                     else if (result == 4)
                                         lynx::openWebLink (links::sponsors);
                                     else
                                         openDonatePage();
                                     auto s = loadState(); // (round 190zz-C: the window thanks them from now on)
                                     supportnote::donated (s, juce::Time::currentTimeMillis());
                                     saveState (s);
                                 }
                             }),
                             true);
    keepAboveMainWindow (*window);
}

supportnote::State loadState()
{
    return supportnote::fromText (safewrite::loadTextLatest (stateFile()).toStdString());
}

void saveState (const supportnote::State& state)
{
    safewrite::saveSetting (stateFile(), juce::String (supportnote::toText (state)));
}

bool noteEnabled()
{
    return loadState().show;
}

void setNoteEnabled (bool on)
{
    auto s = loadState();
    if (s.show == on)
        return;
    supportnote::setShow (s, on);
    saveState (s);
}

// --- the card ----------------------------------------------------------------------------------------------------------
NoteCard::NoteCard (std::function<void (supportnote::Choice)> onChoice) : choice (std::move (onChoice))
{
    setComponentID ("support.note");
    setWantsKeyboardFocus (false);
    setMouseClickGrabsKeyboardFocus (false);
    supportButton.setButtonText (tr ("Support"));
    supportButton.setTooltip (tr ("Opens the Support window: why donations help, and the Ko-fi page"));
    laterButton.setButtonText (tr ("Not now"));
    laterButton.setTooltip (tr ("Shows this note again in a while"));
    neverButton.setButtonText (tr ("Don't show again"));
    neverButton.setTooltip (tr ("Settings › General › Show the support note turns it back on"));
    for (auto [b, c, id] : { std::tuple { &supportButton, supportnote::Choice::support, "support.note.support" },
                             std::tuple { &laterButton, supportnote::Choice::notNow, "support.note.later" },
                             std::tuple { &neverButton, supportnote::Choice::never, "support.note.never" } })
    {
        styleButton (*b, b == &supportButton);
        b->setComponentID (id);
        b->onClick = [this, c = c] {
            if (choice != nullptr)
                choice (c);
        };
        addAndMakeVisible (*b);
    }
    // (round 190zp-a: wider when the buttons' texts need it, a translation or a larger Text size)
    setSize (juce::jmax (width, 28 + 8 + ui::buttonrow::needed (buttonRow())), height);
}

juce::TextButton* NoteCard::buttonForSnapshot (supportnote::Choice c)
{
    return c == supportnote::Choice::support ? &supportButton : c == supportnote::Choice::notNow ? &laterButton : &neverButton;
}

void NoteCard::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f), theme::radius::lg + 1.0f);
    g.setColour (theme::colour::bg2);
    g.fillRoundedRectangle (r, theme::radius::lg);
    g.setColour (theme::colour::borderStrong);
    g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::lg, 1.0f);
    // the accent rule on the left
    g.setColour (theme::colour::accent);
    g.fillRoundedRectangle (r.getX() + 8.0f, r.getY() + 12.0f, 3.0f, 46.0f, 1.5f);

    auto area = getLocalBounds().reduced (22, 12).withTrimmedLeft (2);
    g.setColour (theme::colour::textPrimary);
    g.setFont (theme::font (theme::type::body));
    g.drawFittedText (tr ("LYNX SHARE is free and open source. If it helps your music, you can support it on Ko-fi."),
                      area.removeFromTop (50), juce::Justification::centredLeft, 3, 1.0f);
}

std::vector<std::pair<juce::Component*, int>> NoteCard::buttonRow()
{
    // (issue #518, round 190zp-a: the three buttons one gap apart, the row at the right; on macOS "Support" touched "Not now")
    return { { &supportButton, ui::buttonrow::widthOf (supportButton, 28, 84) }, { &laterButton, ui::buttonrow::widthOf (laterButton, 28, 84) },
             { &neverButton, ui::buttonrow::widthOf (neverButton, 28, 120) } };
}

void NoteCard::resized()
{
    auto row = getLocalBounds().reduced (14, 12).removeFromBottom (28);
    row.removeFromLeft (8);
    ui::buttonrow::placeRight (row, buttonRow());
}

// --- the start-up note -------------------------------------------------------------------------------------------------
StartupNote::StartupNote (juce::Component& p, std::function<supportnote::Moment()> m, std::function<int()> inset)
    : parent (p), moment (std::move (m)), bottomInset (std::move (inset))
{
    parent.addComponentListener (this);
}

StartupNote::~StartupNote()
{
    stopTimer();
    parent.removeComponentListener (this);
    closeCard();
}

void StartupNote::begin (bool quietRun)
{
    auto s = loadState();
    const auto due = supportnote::countStart (s, quietRun);
    if (quietRun)
        return; // (nothing counted, nothing written)
    saveState (s);
    if (! due)
        return;
    // the start settles first (the project, the plugin scan's first moments); then the first quiet moment
    waiting = true;
    waitStarted = juce::Time::getMillisecondCounterHiRes();
    startTimer (4000);
}

void StartupNote::timerCallback()
{
    const auto m = moment != nullptr ? moment() : supportnote::Moment {};
    if (card != nullptr)
    {
        if (! supportnote::canShowNow (m)) // playback, recording or a dialog started: the card steps aside
            closeCard();
        return;
    }
    if (! waiting)
    {
        stopTimer();
        return;
    }
    if (supportnote::canShowNow (m))
    {
        waiting = false;
        showCard();
        auto s = loadState();
        supportnote::noteShown (s); // (left without an answer, it comes back as after "Not now")
        saveState (s);
        startTimer (500); // (watches for playback / dialogs while it shows)
        return;
    }
    if (juce::Time::getMillisecondCounterHiRes() - waitStarted > 120000.0) // no quiet moment: next start
    {
        waiting = false;
        stopTimer();
        return;
    }
    startTimer (1000);
}

void StartupNote::showCard()
{
    card = std::make_unique<NoteCard> ([this] (supportnote::Choice c) { chosen (c); });
    parent.addAndMakeVisible (*card);
    card->toFront (false);
    place();
}

void StartupNote::showCardForSnapshot()
{
    if (card == nullptr)
        showCard();
}

void StartupNote::closeCard()
{
    if (card != nullptr && card->getParentComponent() != nullptr)
        card->getParentComponent()->removeChildComponent (card.get());
    card.reset();
    if (! waiting)
        stopTimer();
}

void StartupNote::place()
{
    if (card == nullptr)
        return;
    const auto inset = bottomInset != nullptr ? bottomInset() : 0;
    card->setTopLeftPosition (parent.getWidth() - card->getWidth() - 16, parent.getHeight() - inset - NoteCard::height - 12);
}

void StartupNote::chosen (supportnote::Choice c)
{
    auto s = loadState();
    supportnote::choose (s, c);
    saveState (s);
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<juce::Component> (&parent), this, c] {
        if (safe == nullptr)
            return; // (the main window is gone, and this note with it)
        closeCard();
        if (c == supportnote::Choice::support)
            showSupportWindow();
    });
}
} // namespace lynx::support
