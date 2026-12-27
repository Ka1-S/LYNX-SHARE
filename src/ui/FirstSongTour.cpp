#include "ui/FirstSongTour.h"
#include "engine/SafeWrite.h"

#include "engine/AudioEngine.h"
#include "platform/Paths.h"
#include "ui/CoachFind.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Motion.h"
#include "ui/NativeChild.h"
#include "ui/Theme.h"

namespace lynx
{
namespace
{
constexpr const char* layerId = "tour.layer";
constexpr const char* cardId = "tour.card";

// The first component with this ID that is on screen in the window or in its attached native panels (the tour's own
// parts left out); round 190vg: ui/CoachFind.h has the search, shared with the Tools guide's Show me
juce::Component* findShowing (juce::Component& window, const juce::String& id)
{
    return coach::findShowing (window, [&id] (juce::Component& c) { return c.getComponentID() == id; }, { layerId, cardId });
}

juce::Rectangle<int> areaIn (juce::Component& window, juce::Component& c) { return coach::areaIn (window, c); }

bool tourAsNativeWindows (const juce::Component& window) { return coach::asNativeWindows (window); }

void styleButton (juce::TextButton& b, bool primary)
{
    b.setColour (juce::TextButton::buttonColourId, primary ? theme::colour::accent : theme::colour::bg4);
    b.setColour (juce::TextButton::buttonOnColourId, primary ? theme::colour::accentPressed : theme::colour::bg6);
    b.setColour (juce::TextButton::textColourOffId, primary ? theme::colour::onAccent : theme::colour::textPrimary);
    b.setWantsKeyboardFocus (false);
}
} // namespace

// --- the dimmed window with a ring around the control to use -------------------------------------------------------------
class FirstSongTour::Layer final : public juce::Component,
                                   private juce::Timer
{
public:
    Layer()
    {
        setComponentID (layerId);
        setInterceptsMouseClicks (false, false); // (never in the way: every click reaches the window)
        setWantsKeyboardFocus (false);
        setAlwaysOnTop (true);
    }

    void setRing (juce::Rectangle<int> r)
    {
        if (r == ring)
            return;
        ring = r;
        repaint();
    }
    juce::Rectangle<int> getRing() const noexcept { return ring; }

    // round 190jc (design190ia SG-18): the card beside the ring, and the notch from the card's edge towards the ring
    void setCard (juce::Rectangle<int> c, tour::Side s)
    {
        if (c == cardBox && s == side)
            return;
        cardBox = c;
        side = s;
        repaint();
    }

    // BandLab's beacon: after a step change the ring and a 12 px beacon at its corner pulse three times (1.2 s each), then
    // stay still. Only while the tour shows and Settings › General › Animations is on: no timer otherwise, none when idle.
    void pulse()
    {
        stopTimer();
        phase = 0.0f;
        if (! ui::motion::enabled() || ring.isEmpty() || ! isVisible())
            return;
        started = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (30);
    }
    bool pulsing() const noexcept { return isTimerRunning(); }
    void setPhaseForSnapshot (float p)
    {
        phase = p;
        repaint();
    }
    void stopPulse()
    {
        stopTimer();
        phase = 0.0f;
    }

    void paint (juce::Graphics& g) override
    {
        juce::Path dim;
        dim.addRectangle (getLocalBounds().toFloat());
        if (! ring.isEmpty())
        {
            const auto hole = ring.toFloat().expanded (6.0f);
            dim.addRoundedRectangle (hole, theme::radius::lg + 2.0f);
            dim.setUsingNonZeroWinding (false);
        }
        g.setColour (juce::Colours::black.withAlpha (0.32f));
        g.fillPath (dim);
        if (ring.isEmpty())
            return;
        // the pulse: the ring's alpha 1 -> 0.45 -> 1 (phase 0..1 of a 1.2 s cycle; 0 = still)
        const auto level = 1.0f - 0.55f * std::sin (phase * juce::MathConstants<float>::pi);
        const auto r = ring.toFloat().expanded (6.0f);
        for (int i = 3; i >= 1; --i) // a soft glow, then the ring
        {
            g.setColour (theme::colour::accent.withAlpha (0.10f * (float) (4 - i) * level));
            g.drawRoundedRectangle (r.expanded (2.0f * (float) i), theme::radius::lg + 2.0f + 2.0f * (float) i, 2.0f);
        }
        g.setColour (theme::colour::accent.withAlpha (level));
        g.drawRoundedRectangle (r, theme::radius::lg + 2.0f, 2.5f);
        // the beacon at the ring's top-right corner: a 12 px dot, its halo growing with the pulse
        const auto beacon = juce::Point<float> (r.getRight() - 2.0f, r.getY() + 2.0f);
        if (phase > 0.0f)
        {
            const auto halo = 12.0f + 14.0f * phase;
            g.setColour (theme::colour::accent.withAlpha (0.45f * (1.0f - phase)));
            g.fillEllipse (juce::Rectangle<float> (halo, halo).withCentre (beacon));
        }
        g.setColour (theme::colour::accent);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (beacon));
        g.setColour (theme::colour::onAccent);
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (beacon));

        // the coachmark's notch: an 8 px triangle from the card's edge towards the ring
        if (side != tour::Side::none && ! cardBox.isEmpty())
        {
            const auto c = cardBox.toFloat().reduced (2.0f);
            const auto ringC = ring.toFloat().getCentre();
            juce::Path notch;
            const auto n = 8.0f;
            if (side == tour::Side::below || side == tour::Side::above)
            {
                const auto x = juce::jlimit (c.getX() + 18.0f, c.getRight() - 18.0f, ringC.x);
                const auto y = side == tour::Side::below ? c.getY() : c.getBottom();
                const auto d = side == tour::Side::below ? -n : n;
                notch.addTriangle (x - n, y, x + n, y, x, y + d);
            }
            else
            {
                const auto y = juce::jlimit (c.getY() + 18.0f, c.getBottom() - 18.0f, ringC.y);
                const auto x = side == tour::Side::right ? c.getX() : c.getRight();
                const auto d = side == tour::Side::right ? -n : n;
                notch.addTriangle (x, y - n, x, y + n, x + d, y);
            }
            g.setColour (theme::colour::bg2);
            g.fillPath (notch);
            g.setColour (theme::colour::accent.withAlpha (theme::alpha::bold));
            g.strokePath (notch, juce::PathStrokeType (1.2f));
        }
    }

private:
    void timerCallback() override
    {
        const auto elapsed = (juce::Time::getMillisecondCounterHiRes() - started) / 1200.0; // cycles
        if (elapsed >= 3.0 || ! isShowing() || ! ui::motion::enabled())
        {
            stopPulse();
        }
        else
            phase = (float) (elapsed - std::floor (elapsed));
        repaint (ring.expanded (34)); // (only the ring and its beacon)
    }

    juce::Rectangle<int> ring, cardBox;
    tour::Side side = tour::Side::none;
    float phase = 0.0f;
    double started = 0.0;
};

// --- the step card ---------------------------------------------------------------------------------------------------------
class FirstSongTour::Card final : public juce::Component,
                                  private juce::Timer,
                                  private juce::KeyListener
{
public:
    static constexpr int width = 380, height = 184;

    Card (FirstSongTour& t) : owner (t)
    {
        setComponentID (cardId);
        setAlwaysOnTop (true);
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        close.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
        close.setTooltip (tr ("Close: continue the tour later from Help"));
        skipButton.setButtonText (tr ("Skip tour"));
        skipButton.setTooltip (tr ("End the tour. Help › First-song tour shows it again."));
        backButton.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9 ") + tr ("Back"));
        nextButton.setButtonText (tr ("Next") + juce::String::fromUTF8 (" \xe2\x80\xba"));
        for (auto* b : { &close, &skipButton, &backButton, &doButton, &nextButton, &saveButton, &demoButton })
        {
            styleButton (*b, b == &nextButton || b == &saveButton);
            addChildComponent (*b);
        }
        close.setVisible (true);
        for (auto [b, id] : { std::pair<juce::Component*, const char*> { &close, "tour.close" }, { &skipButton, "tour.skip" }, { &backButton, "tour.back" },
                              { &doButton, "tour.do" }, { &nextButton, "tour.next" } })
            b->setComponentID (id); // (round 190fc: --simplekeytest clicks them)
        close.onClick = [this] { owner.clicked ("close"); };
        skipButton.onClick = [this] { owner.clicked ("skip"); };
        backButton.onClick = [this] { owner.clicked ("back"); };
        doButton.onClick = [this] { owner.clicked ("do"); };
        nextButton.onClick = [this] { owner.clicked ("next"); };
        saveButton.onClick = [this] { owner.clicked ("save"); };
        demoButton.onClick = [this] { owner.clicked ("demo"); };
    }

    void show (int stepIndex, bool done)
    {
        step = stepIndex;
        stepDone = done;
        const auto end = step >= tour::stepCount;
        skipButton.setVisible (! end);
        backButton.setVisible (true); // (the end card too: back to the last step)
        backButton.setEnabled (step > 0);
        nextButton.setVisible (! end);
        doButton.setVisible (! end && ! done && (tour::canDoForUser (step) || step == tour::loop));
        doButton.setButtonText (step == tour::loop ? tr ("Show the loops") : tr ("Do it for me"));
        doButton.setTooltip (step == tour::loop ? tr ("Opens the loops: drag one onto the timeline")
                                                : tr ("The tour does this step for you, as the control would"));
        saveButton.setVisible (end);
        saveButton.setButtonText (tr ("Save as a file..."));
        demoButton.setVisible (end);
        demoButton.setButtonText (tr ("Open a demo song"));
        close.setTooltip (end ? tr ("Close") : tr ("Close: continue the tour later from Help"));
        resized();
        repaint();
    }

    void startFollowing() { startTimer (250); }
    void stopFollowing() { stopTimer(); }

    // round 190yv (toolsGuide 7e57eb): the card's keys without its focus. It listens on the window it is shown in (the
    // main window's content), whose listeners hear a key before the window's own keys (the key map) but after the focused
    // part of the song, so a text field, the song's own keys and Space keep theirs. Plain keys only: Enter = the card's
    // main button (Next; on the end card Save as a file...), Left = Back, Esc = Close. Only while the card shows.
    void listenTo (juce::Component& window)
    {
        if (keysFrom.getComponent() == &window)
            return;
        stopListening();
        keysFrom = &window;
        window.addKeyListener (this);
    }
    void stopListening()
    {
        if (auto* w = keysFrom.getComponent())
            w->removeKeyListener (this);
        keysFrom = nullptr;
    }
    using juce::Component::keyPressed;
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        if (key.getModifiers().isAnyModifierKeyDown())
            return false;
        juce::String name;
        if (key.isKeyCode (juce::KeyPress::returnKey))
            name = step >= tour::stepCount ? "save" : "next";
        else if (key.isKeyCode (juce::KeyPress::leftKey))
            name = "back";
        else if (key.isKeyCode (juce::KeyPress::escapeKey))
            name = "close";
        if (name.isEmpty() || ! owner.keysWanted())
            return false;
        auto* b = button (name);
        if (b == nullptr || ! b->isVisible() || ! b->isEnabled())
            return false;
        owner.clicked (name);
        return true;
    }
    std::function<void()> follow; // where the ring and the card go (the window's layout may change at any time)

    juce::TextButton* button (const juce::String& name)
    {
        if (name == "next") return &nextButton;
        if (name == "back") return &backButton;
        if (name == "do") return &doButton;
        if (name == "skip") return &skipButton;
        if (name == "close") return &close;
        if (name == "save") return &saveButton;
        if (name == "demo") return &demoButton;
        return nullptr;
    }

    bool solidBackdrop = false; // an attached child window without per-pixel transparency (Linux): its corners are filled

    void paint (juce::Graphics& g) override
    {
        if (solidBackdrop)
            g.fillAll (theme::colour::bg1);
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (r.translated (0.0f, 3.0f), theme::radius::lg + 1.0f);
        g.setColour (theme::colour::bg2);
        g.fillRoundedRectangle (r, theme::radius::lg);
        g.setColour (theme::colour::accent.withAlpha (theme::alpha::bold));
        g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::lg, 1.2f);

        auto area = getLocalBounds().reduced (18, 14);
        auto top = area.removeFromTop (18);
        top.removeFromRight (26);
        const auto end = step >= tour::stepCount;
        g.setFont (theme::font (theme::type::small, true));
        g.setColour (theme::colour::accent);
        // (round 190jc: BandLab's coachmark counter, "2 of 7")
        g.drawText (end ? tr ("First song") : tr ("{0} of {1}", { juce::String (step + 1), juce::String (tour::stepCount) }), top,
                    juce::Justification::centredLeft, true);
        // progress: one segment per step
        auto bar = area.removeFromTop (10).withTrimmedTop (5).toFloat();
        const auto seg = (bar.getWidth() - 4.0f * (tour::stepCount - 1)) / (float) tour::stepCount;
        for (int i = 0; i < tour::stepCount; ++i)
        {
            const auto s = juce::Rectangle<float> (bar.getX() + (float) i * (seg + 4.0f), bar.getY(), seg, 3.0f);
            g.setColour (i < step || end ? theme::colour::accent : i == step ? theme::colour::accent.withAlpha (theme::alpha::line) : theme::colour::bg5);
            g.fillRoundedRectangle (s, 1.5f);
        }
        area.removeFromTop (8);
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::title, true));
        auto titleRow = area.removeFromTop (24);
        g.drawFittedText (tr (tour::title (step)), titleRow, juce::Justification::centredLeft, 1, 1.0f);
        if (stepDone && ! end)
        {
            g.setColour (theme::colour::ledOn);
            g.setFont (theme::font (theme::type::small, true));
            g.drawText (juce::String::fromUTF8 ("\xe2\x9c\x93 ") + tr ("Step done"), titleRow, juce::Justification::centredRight, false);
        }
        area.removeFromTop (4);
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::body));
        g.drawFittedText (tr (tour::text (step)), area.removeFromTop (58), juce::Justification::topLeft, 3, 1.0f);
    }

    void resized() override
    {
        close.setBounds (getWidth() - 34, 10, 24, 24);
        auto row = getLocalBounds().reduced (16, 14).removeFromBottom (30);
        if (step >= tour::stepCount)
        {
            backButton.setBounds (row.removeFromLeft (66));
            saveButton.setBounds (row.removeFromRight (130));
            row.removeFromRight (6);
            demoButton.setBounds (row.removeFromRight (140));
            return;
        }
        skipButton.setBounds (row.removeFromLeft (78));
        nextButton.setBounds (row.removeFromRight (74));
        row.removeFromRight (6);
        if (doButton.isVisible())
        {
            doButton.setBounds (row.removeFromRight (112));
            row.removeFromRight (6);
        }
        backButton.setBounds (row.removeFromRight (66));
    }

private:
    void timerCallback() override
    {
        if (follow)
            follow();
    }

    FirstSongTour& owner;
    int step = 0;
    bool stepDone = false;
    juce::TextButton close, skipButton, backButton, doButton, nextButton, saveButton, demoButton;
    juce::Component::SafePointer<juce::Component> keysFrom; // (round 190yv: the window listened to)

public:
    ~Card() override { stopListening(); }
    bool listeningForCheck() const noexcept { return keysFrom != nullptr; }
    bool keyForCheck (const juce::KeyPress& key) { return keyPressed (key, keysFrom.getComponent()); }
};

// --- the Welcome screen ------------------------------------------------------------------------------------------------------
class FirstSongTour::Welcome final : public juce::Component
{
public:
    struct Option final : public juce::Component
    {
        Option (juce::String n, juce::String h, bool p) : name (std::move (n)), help (std::move (h)), primary (p)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setWantsKeyboardFocus (true);
            setTitle (name);
            setDescription (help);
        }
        std::function<void()> onClick;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            const auto hover = isMouseOver (true);
            g.setColour (primary ? (hover ? theme::colour::accentHover : theme::colour::accent) : hover ? theme::colour::bg4 : theme::colour::bg3);
            g.fillRoundedRectangle (r, theme::radius::lg);
            g.setColour (primary ? theme::colour::accent : hasKeyboardFocus (false) ? theme::colour::accent : hover ? theme::colour::borderStrong : theme::colour::border);
            g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::lg, 1.0f);
            auto text = getLocalBounds().reduced (18, 10);
            g.setColour (primary ? theme::colour::onAccent : theme::colour::textPrimary);
            g.setFont (theme::font (theme::type::title, true));
            g.drawFittedText (name, text.removeFromTop (22), juce::Justification::centredLeft, 1, 1.0f);
            g.setColour (primary ? theme::colour::onAccent.withAlpha (0.85f) : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (help, text, juce::Justification::topLeft, 2, 1.0f);
        }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()) && onClick)
                onClick();
        }
        bool keyPressed (const juce::KeyPress& k) override
        {
            if ((k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) && onClick)
            {
                onClick();
                return true;
            }
            return false;
        }
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override { repaint(); }
        juce::String name, help;
        bool primary;
    };

    Welcome (FirstSongTour& t)
        : owner (t),
          tourOption (tr ("Make my first song"), tr ("A short guided tour, about five minutes: a beat, chords, a voice or a loop, an effect, done."), true),
          demoOption (tr ("Open a demo song"), tr ("Three short songs made with LYNX's own instruments: open one and take it apart."), false),
          emptyOption (tr ("Start empty"), tr ("Go straight to the tracks."), false)
    {
        setComponentID ("tour.welcome");
        setWantsKeyboardFocus (true);
        getProperties().set ("lynxKeepsKeys", true); // (round 190fc: Esc and its options' keys while it is up)
        title.setText (tr ("Welcome to LYNX"), juce::dontSendNotification);
        ui::dialog::styleTitle (title); // (round 190jp: the one dialog title, design190ia SG-20)
        // round 190hw: what this workflow is, then the question (two lines: wrapped, never squeezed)
        subtitle.setText (tr ("The Simple workflow: tracks and a timeline, loops, pads and quick recording, all in one window. What would you like to do?"), juce::dontSendNotification);
        subtitle.setMinimumHorizontalScale (1.0f);
        subtitle.setFont (theme::font (theme::type::body));
        subtitle.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        subtitle.setJustificationType (juce::Justification::centred);
        footer.setText (tr ("You can open this screen again from Help."), juce::dontSendNotification);
        footer.setFont (theme::font (theme::type::small));
        footer.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        footer.setJustificationType (juce::Justification::centred);
        close.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
        close.setTooltip (tr ("Close"));
        styleButton (close, false);
        tourOption.setComponentID ("tour.welcome.start");
        demoOption.setComponentID ("tour.welcome.demo");
        emptyOption.setComponentID ("tour.welcome.empty");
        tourOption.onClick = [this] { owner.clicked ("welcome.tour"); };
        demoOption.onClick = [this] { owner.clicked ("welcome.demo"); };
        emptyOption.onClick = [this] { owner.clicked ("welcome.empty"); };
        close.onClick = [this] { owner.clicked ("welcome.empty"); };
        for (auto* c : std::initializer_list<juce::Component*> { &title, &subtitle, &footer, &close, &tourOption, &demoOption, &emptyOption })
            addAndMakeVisible (*c);
    }

    juce::Rectangle<int> card() const
    {
        const auto w = juce::jmin (580, getWidth() - 24), h = juce::jmin (420, getHeight() - 24);
        return getLocalBounds().withSizeKeepingCentre (juce::jmax (320, w), juce::jmax (300, h));
    }

    void paint (juce::Graphics& g) override
    {
        ui::dialog::paintDim (g, getLocalBounds());
        ui::dialog::paintFrame (g, card().toFloat(), ui::dialog::Kind::overlay); // (round 190jp: the one dialog frame)
    }

    void resized() override
    {
        auto top = ui::dialog::titleRow (card()).reduced (10, 0);
        close.setBounds (top.removeFromRight (28).withSizeKeepingCentre (28, 28));
        title.setBounds (top.reduced (28, 0));
        auto c = ui::dialog::bodyOf (card()).reduced (24, 14);
        subtitle.setBounds (c.removeFromTop (44));
        c.removeFromTop (10);
        footer.setBounds (c.removeFromBottom (20));
        c.removeFromBottom (8);
        const auto gap = 10, h = juce::jlimit (56, 84, (c.getHeight() - 2 * gap) / 3);
        tourOption.setBounds (c.removeFromTop (h));
        c.removeFromTop (gap);
        demoOption.setBounds (c.removeFromTop (h));
        c.removeFromTop (gap);
        emptyOption.setBounds (c.removeFromTop (h));
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey)
        {
            owner.clicked ("welcome.empty");
            return true;
        }
        return false;
    }

private:
    FirstSongTour& owner;
    juce::Label title, subtitle, footer;
    juce::TextButton close;
    Option tourOption, demoOption, emptyOption;
};

// --- the tour ----------------------------------------------------------------------------------------------------------------
FirstSongTour::FirstSongTour (AudioEngine& e, Host h, bool p) : engine (e), host (std::move (h)), persistent (p)
{
    if (persistent)
        if (const auto f = stateFile(); safewrite::existsLatest (f))
            machine = tour::Machine (tour::parse (safewrite::loadTextLatest (f).toStdString()));
}

FirstSongTour::~FirstSongTour()
{
    hideCard();
    hideWelcome();
    if (card != nullptr)
        nativechild::removeFloater (*card);
    if (layer != nullptr)
        nativechild::removeFloater (*layer);
}

juce::File FirstSongTour::stateFile() { return platform::settingsFile ("simple-tour.txt"); }

void FirstSongTour::save()
{
    if (persistent)
        safewrite::saveSetting (stateFile(), tour::serialize (machine.state()));
}

bool FirstSongTour::shouldOfferWelcome() const { return ! machine.state().welcomeSeen && ! machine.state().done && ! machine.canContinue(); }

void FirstSongTour::showWelcome()
{
    if (welcome == nullptr)
        welcome = std::make_unique<Welcome> (*this);
    machine.welcomeShown();
    save();
    if (host.setOverlay)
        host.setOverlay (welcome.get());
    if (welcome->isShowing())
        welcome->grabKeyboardFocus();
}

void FirstSongTour::hideWelcome()
{
    if (isWelcomeShowing() && host.setOverlay)
        host.setOverlay (nullptr);
}

bool FirstSongTour::isWelcomeShowing() const noexcept { return welcome != nullptr && welcome->getParentComponent() != nullptr; }

juce::Component* FirstSongTour::welcomeForSnapshot()
{
    if (welcome == nullptr)
        welcome = std::make_unique<Welcome> (*this);
    return welcome.get();
}

void FirstSongTour::start()
{
    hideWelcome();
    machine.start (engine.getSong());
    save();
    if (host.tourStarting && machine.step() == tour::beat)
        host.tourStarting();
    showCard();
}

void FirstSongTour::startOrContinue()
{
    if (machine.canContinue())
    {
        hideWelcome();
        machine.resume (engine.getSong());
        save();
        if (host.tourStarting && machine.step() == tour::beat)
            host.tourStarting();
        showCard();
        return;
    }
    // a new tour on a project with work in it: a new project first (asked), or this one
    if (host.songIsEmpty && ! host.songIsEmpty() && host.newProjectFirst)
    {
        host.newProjectFirst ([this] { start(); });
        return;
    }
    start();
}

void FirstSongTour::pause()
{
    machine.pause();
    save();
    hideCard();
}

void FirstSongTour::skip()
{
    machine.skip();
    save();
    hideCard();
}

bool FirstSongTour::isRunning() const noexcept { return machine.running(); }
bool FirstSongTour::canContinue() const noexcept { return machine.canContinue(); }
int FirstSongTour::step() const noexcept { return machine.step(); }

void FirstSongTour::songChanged()
{
    if (! machine.running())
        return;
    if (machine.observe (engine.getSong()))
        save();
    update();
}

void FirstSongTour::showCard()
{
    auto* window = host.window ? host.window() : nullptr;
    if (window == nullptr)
        return;
    if (card == nullptr)
    {
        card = std::make_unique<Card> (*this);
        layer = std::make_unique<Layer>();
        card->follow = [this] { update(); };
    }
    shownIn = window;
    if (tourAsNativeWindows (*window))
    {
        // in front of the native panels and docked plugin windows (round 190fc): the card always; the dimmed layer with
        // the ring where child windows blend (Windows, macOS), passing every click and drop through to what is under it
        const auto attach = [window] (juce::Component& c, juce::Rectangle<int> bounds, bool passThrough) {
            return coach::attachFloater (c, *window, bounds, passThrough); // (round 190vg: ui/CoachFind.h, unchanged)
        };
        const auto blends = nativechild::supportsFloaters();
        if (! (blends && attach (*layer, window->getLocalBounds(), true)) && layer->getParentComponent() != window)
            window->addAndMakeVisible (*layer); // (Linux: dims the window's own parts; the card stays readable above the panels)
        card->solidBackdrop = ! blends;
        auto cardBounds = nativechild::boundsIn (*card, *window);
        if (cardBounds.isEmpty())
            cardBounds = { 0, 0, Card::width, Card::height }; // (update() puts it in its corner)
        if (! attach (*card, cardBounds, false) && card->getParentComponent() != window)
        {
            card->solidBackdrop = false;
            window->addAndMakeVisible (*card);
        }
        nativechild::raiseOverlays(); // (the layer first, then the card: their order in the floaters list)
    }
    else
    {
        for (auto* c : { (juce::Component*) card.get(), (juce::Component*) layer.get() })
            if (nativechild::isAttached (*c)) // (the main window lost its native window meanwhile)
            {
                nativechild::removeFloater (*c);
                nativechild::detach (*c);
            }
        card->solidBackdrop = false;
        if (layer->getParentComponent() != window)
            window->addAndMakeVisible (*layer);
        if (card->getParentComponent() != window)
            window->addAndMakeVisible (*card);
        layer->setBounds (window->getLocalBounds());
    }
    layer->toFront (false);
    card->toFront (false);
    nativechild::keepFloatersInFront();
    card->startFollowing();
    card->listenTo (*window); // round 190yv (7e57eb): Enter / Left / Esc reach the card, the focus stays with the song
    update();
}

bool FirstSongTour::cardShowing() const noexcept
{
    return card != nullptr && shownIn != nullptr
           && (card->getParentComponent() != nullptr || (nativechild::isAttached (*card) && card->isVisible()));
}

void FirstSongTour::hideCard()
{
    shownStep = -1;
    if (layer != nullptr)
        layer->stopPulse();
    if (card != nullptr)
    {
        card->stopFollowing();
        card->stopListening(); // (round 190yv)
        if (auto* p = card->getParentComponent())
            p->removeChildComponent (card.get());
    }
    if (layer != nullptr)
        if (auto* p = layer->getParentComponent())
            p->removeChildComponent (layer.get());
    for (auto* c : { (juce::Component*) card.get(), (juce::Component*) layer.get() })
        if (c != nullptr && nativechild::isAttached (*c))
        {
            nativechild::removeFloater (*c);
            nativechild::detach (*c);
            c->setVisible (false);
        }
    shownIn = nullptr;
}

void FirstSongTour::update()
{
    if (! cardShowing())
        return;
    auto* window = shownIn.getComponent();
    for (auto* c : { (juce::Component*) card.get(), (juce::Component*) layer.get() })
        nativechild::reattachIfNeeded (*c, *window); // (the main window's native window was made again)
    const auto step = machine.step();
    card->show (step, machine.shownDone (engine.getSong()));

    // the ring: the first target on screen
    juce::Rectangle<int> ring;
    for (const auto& id : tour::targets (step))
        if (auto* c = findShowing (*window, id))
        {
            ring = areaIn (*window, *c);
            break;
        }
    if (nativechild::boundsIn (*layer, *window) != window->getLocalBounds())
        nativechild::place (*layer, *window, window->getLocalBounds());
    const auto stepChanged = step != shownStep || ring.isEmpty() != layer->getRing().isEmpty();
    layer->setRing (ring);
    if (stepChanged)
    {
        shownStep = step;
        layer->pulse(); // (three pulses after each step change, then still)
    }

    // the card: in a corner the ring is not in (top right first, under the toolbar)
    const auto area = window->getLocalBounds().reduced (16);
    const auto w = Card::width, h = Card::height, top = area.getY() + 96;
    const juce::Rectangle<int> spots[] { { area.getRight() - w, top, w, h },
                                         { area.getRight() - w, area.getBottom() - h, w, h },
                                         { area.getX(), area.getBottom() - h, w, h },
                                         { area.getX(), top, w, h },
                                         { area.getCentreX() - w / 2, area.getBottom() - h, w, h } };
    // (and not over the Finish dock while it is open: the end card would hide its looks)
    juce::Rectangle<int> keepClear;
    if (auto* finishDock = findShowing (*window, "simple.finishDock"))
        keepClear = areaIn (*window, *finishDock);
    auto place = spots[0];
    for (const auto& s : spots)
        if ((ring.isEmpty() || ! s.intersects (ring.expanded (24))) && ! s.intersects (keepClear))
        {
            place = s;
            break;
        }
    // round 190jc (design190ia SG-18): beside the ring first (BandLab's coachmark, 12 px from its target with a notch); a
    // corner only when there is no room beside it
    const auto box = [] (juce::Rectangle<int> r) { return tour::Box { r.getX(), r.getY(), r.getWidth(), r.getHeight() }; };
    // (round 190jp: a ring inside the Simple dock keeps the card off the dock, so the keys it points at stay in view)
    juce::Rectangle<int> dockArea;
    if (auto* dock = findShowing (*window, "simple.dock"))
        if (const auto area = areaIn (*window, *dock); area.contains (ring))
            dockArea = area;
    const auto beside = tour::placeCard (box (ring.expanded (6)), box (window->getLocalBounds().reduced (12)), w, h, 14, box (keepClear), box (dockArea));
    if (beside.side != tour::Side::none)
        place = { beside.card.x, beside.card.y, beside.card.w, beside.card.h };
    layer->setCard (place, beside.side);
    if (nativechild::boundsIn (*card, *window) != place)
        nativechild::place (*card, *window, place);
}

void FirstSongTour::clicked (const juce::String& what)
{
    const auto& song = engine.getSong();
    if (what == "welcome.tour")
    {
        start();
        return;
    }
    if (what == "welcome.demo")
    {
        hideWelcome();
        if (host.openDemos)
            host.openDemos();
        return;
    }
    if (what == "welcome.empty")
    {
        hideWelcome();
        if (host.startEmpty)
            host.startEmpty();
        return;
    }
    if (what == "close")
    {
        if (machine.atEnd())
            skip();
        else
            pause();
        return;
    }
    if (what == "skip")
    {
        skip();
        return;
    }
    if (what == "back")
        machine.back();
    else if (what == "next")
        machine.next (song);
    else if (what == "do")
    {
        const auto step = machine.step();
        if (step == tour::loop)
        {
            if (host.showLoops)
                host.showLoops();
        }
        else if (host.doStep && tour::canDoForUser (step))
            host.doStep (step); // (the song changes: songChanged() moves the tour on)
        if (! machine.running())
            return;
        machine.observe (engine.getSong()); // (in case the edit didn't come back through the change callback yet)
    }
    else if (what == "save")
    {
        if (host.saveSong)
            host.saveSong();
        return;
    }
    else if (what == "demo")
    {
        skip();
        if (host.openDemos)
            host.openDemos();
        return;
    }
    save();
    update();
}

juce::Component* FirstSongTour::cardForSnapshot() { return card.get(); }
juce::Rectangle<int> FirstSongTour::ringForSnapshot()
{
    update();
    return layer != nullptr ? layer->getRing() : juce::Rectangle<int>();
}

void FirstSongTour::setPulseForSnapshot (float phase)
{
    if (layer != nullptr)
        layer->setPhaseForSnapshot (phase);
}

// round 190yv (7e57eb): the card's keys act only while it is on screen, and leave Esc to a MIDI learn that waits for it
bool FirstSongTour::keysWanted() const { return cardShowing() && ! engine.isLearningMidi(); }

bool FirstSongTour::keyForCheck (const juce::KeyPress& key)
{
    return card != nullptr && card->listeningForCheck() && card->keyForCheck (key);
}

bool FirstSongTour::pulsingForCheck() const { return layer != nullptr && layer->pulsing(); }

juce::Rectangle<int> FirstSongTour::cardBoundsForSnapshot() const
{
    return card != nullptr && shownIn != nullptr ? nativechild::boundsIn (*card, *shownIn.getComponent()) : juce::Rectangle<int>();
}

juce::String FirstSongTour::targetIdForSnapshot() const
{
    if (! cardShowing())
        return {};
    for (const auto& id : tour::targets (machine.step()))
        if (findShowing (*shownIn.getComponent(), id) != nullptr)
            return id;
    return {};
}

void FirstSongTour::clickForSnapshot (const juce::String& button)
{
    if (button.startsWith ("welcome."))
    {
        clicked (button);
        return;
    }
    if (card != nullptr)
        if (auto* b = card->button (button); b != nullptr && b->isVisible() && b->isEnabled())
            clicked (button);
}
} // namespace lynx
