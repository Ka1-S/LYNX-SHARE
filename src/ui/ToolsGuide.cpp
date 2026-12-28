#include "ui/ToolsGuide.h"
#include "ui/OpenLink.h" // round 190xr: links in offline mode
#include "engine/SafeText.h"

#include <map>

#include "engine/SafeWrite.h"
#include "platform/Paths.h"
#include "ui/CoachFind.h"
#include "ui/EditorTools.h"
#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/Icons.h"
#include "ui/RowHover.h"
#include "ui/NativeChild.h"
#include "ui/Theme.h"
#include "ui/ToolWindow.h"

#include "core/FeatureMap.h" // round 191u: the "LYNX's own" group
#include "core/FirstSongTour.h" // tour::placeCard: the card beside its ring, as the first-song tour places it

namespace lynx::toolsguide
{
namespace
{
constexpr const char* layerId = "toolsGuide.layer";
constexpr const char* cardId = "toolsGuide.card";
constexpr const char* windowKey = "toolsGuide";

juce::String str (const std::string& s) { return lynx::utf8text::toJuce (s); }
std::string utf8 (const juce::String& s) { return s.toStdString(); }

void styleButton (juce::TextButton& b, bool primary)
{
    b.setColour (juce::TextButton::buttonColourId, primary ? theme::colour::accent : theme::colour::bg4);
    b.setColour (juce::TextButton::buttonOnColourId, primary ? theme::colour::accentPressed : theme::colour::accent);
    b.setColour (juce::TextButton::textColourOffId, primary ? theme::colour::onAccent : theme::colour::textPrimary);
    b.setColour (juce::TextButton::textColourOnId, theme::colour::onAccent);
}

int buttonWidth (juce::TextButton& b, int height)
{
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (b.getLookAndFeel().getTextButtonFont (b, height), b.getButtonText())) + 26;
}

int textHeight (const juce::String& text, const juce::Font& font, float width)
{
    if (text.isEmpty())
        return 0;
    juce::GlyphArrangement glyphs;
    glyphs.addJustifiedText (font, text, 0.0f, 0.0f, width, juce::Justification::topLeft);
    return juce::jmax ((int) std::ceil (font.getHeight()), (int) std::ceil (glyphs.getBoundingBox (0, -1, true).getHeight()) + 2);
}

// The component a locator names, on screen in `window` (the main window's content), its native panels or a tool window
juce::Component* find (juce::Component& window, const Locator& l, const Host& host)
{
    const juce::StringArray skip { layerId, cardId };
    const auto shown = [] (juce::Component* c) { return c != nullptr && c->isShowing() && ! c->getLocalBounds().isEmpty() ? c : nullptr; };
    if (l.kind == "panel")
        return shown (host.panel ? host.panel (l.value) : nullptr);
    if (l.kind == "window")
    {
        auto* w = findToolWindow (str (l.value));
        return shown (w != nullptr ? w->getContentComponent() : nullptr);
    }
    juce::Component* root = &window;
    if (! l.scope.empty())
    {
        const auto scope = str (l.scope);
        root = coach::findShowing (window, [&scope] (juce::Component& c) { return c.getComponentID() == scope; }, skip);
        if (root == nullptr)
            return nullptr;
    }
    coach::Match match;
    if (l.kind == "id")
    {
        const auto id = str (l.value);
        match = [id] (juce::Component& c) { return c.getComponentID() == id; };
    }
    else
    {
        const auto name = tr (str (l.value));
        match = [name] (juce::Component& c) { return ui::quickTipOf (c).upToFirstOccurrenceOf ("\t", false, false) == name; };
    }
    if (root != &window)
        return coach::findShowingIn (*root, match, skip);
    if (auto* c = coach::findShowing (window, match, skip))
        return c;
    // the control may sit in a tool window (the palette's box, a Settings page...)
    for (int i = juce::TopLevelWindow::getNumTopLevelWindows(); --i >= 0;)
        if (auto* top = juce::TopLevelWindow::getTopLevelWindow (i); top != nullptr && top->isShowing() && top != window.getTopLevelComponent()
                                                                   && ! nativechild::isAttached (*top))
            if (auto* c = coach::findShowingIn (*top, match, skip))
                return c;
    return nullptr;
}

// The window the coach mark goes in: the main window, or a tool window's content when the control is in one
juce::Component* hostWindowOf (juce::Component& main, juce::Component& target)
{
    auto* top = target.getTopLevelComponent();
    if (top == nullptr || top == main.getTopLevelComponent() || nativechild::isAttached (*top))
        return &main;
    if (auto* rw = dynamic_cast<juce::ResizableWindow*> (top))
        if (auto* content = rw->getContentComponent())
            return content;
    return top;
}

// Round 190zc-D (audit C-toolbar e041f5, K-icons 987a9c): each row's glyph, the one its control already shows in the app
// (the toolbar's buttons, the window buttons, the Piano roll's chord box...). No new drawings: a row whose control has no
// glyph of its own keeps an empty one. The editing tools take their tool button's; the instruments and effects the
// Browser's plugin glyph.
Icon glyphFor (const std::string& id)
{
    static const std::map<std::string, Icon> glyphs {
        { "win.browser", Icon::browser }, { "win.channelRack", Icon::channelRack }, { "win.pianoRoll", Icon::pianoRoll },
        { "win.playlist", Icon::playlist }, { "win.mixer", Icon::mixer }, { "win.clipGrid", Icon::sessionView },
        { "win.liveArrangement", Icon::arrangementView }, { "win.audioEditor", Icon::scissors }, { "win.pluginPicker", Icon::pluginPicker },
        { "win.settings", Icon::settings }, { "win.automation", Icon::automate }, { "win.controlMenu", Icon::rightClick },
        { "win.pluginMonitor", Icon::graph }, { "win.pluginWindow", Icon::plugin }, { "win.slidePorta", Icon::slide },
        { "win.patterns", Icon::pattern }, { "win.newProject", Icon::newFile }, { "win.sessionMixer", Icon::mixer },
        { "simple.addTrack", Icon::plus }, { "simple.keyboard", Icon::keyboard }, { "simple.automation", Icon::automate },
        { "tb.play", Icon::play }, { "tb.record", Icon::record }, { "tb.mode", Icon::song }, { "tb.metronome", Icon::metronome },
        { "tb.typingPiano", Icon::keyboard }, { "tb.tapTempo", Icon::tapTempo }, { "tb.snap", Icon::magnet }, { "tb.pattern", Icon::pattern },
        { "tb.masterVolume", Icon::mixer }, { "tb.cpu", Icon::graph }, { "tb.output", Icon::equalizer }, { "tb.undo", Icon::undo },
        { "tb.save", Icon::save }, { "tb.export", Icon::exportAudio }, { "tb.stop", Icon::stop }, { "tb.countIn", Icon::countIn },
        { "tb.waitInput", Icon::waitInput }, { "tb.blend", Icon::blend }, { "tb.loopRecord", Icon::loopRecord },
        { "tb.stepEdit", Icon::stepEdit }, { "tb.multilink", Icon::link }, { "tb.punch", Icon::punch }, { "tb.masterPitch", Icon::tuningFork },
        { "tb.open", Icon::open }, { "tb.redo", Icon::redo }, { "tb.recordOptions", Icon::mic }, { "tb.detectedChord", Icon::pianoRoll },
        { "tool.chordStamp", Icon::chord }, { "help.palette", Icon::search },
        { "start.pattern", Icon::channelRack }, { "start.clipLaunch", Icon::sessionView }, // (round 191d, A15d: the window it starts in)
    };
    const auto it = glyphs.find (id);
    return it == glyphs.end() ? Icon::none : it->second;
}

const Row* findRow (const std::vector<Row>& rows, const std::string& id)
{
    for (const auto& r : rows)
        if (r.id == id)
            return &r;
    return nullptr;
}
} // namespace

// --- the ring (a layer over the window that never takes a click) --------------------------------------------------------
class Guide::Layer final : public juce::Component
{
public:
    Layer()
    {
        setComponentID (layerId);
        setInterceptsMouseClicks (false, false);
        setWantsKeyboardFocus (false);
        setAlwaysOnTop (true);
    }

    void set (juce::Rectangle<int> r, juce::Rectangle<int> c, tour::Side s)
    {
        if (r == ring && c == cardBox && s == side)
            return;
        ring = r;
        cardBox = c;
        side = s;
        repaint();
    }
    juce::Rectangle<int> getRing() const noexcept { return ring; }

    void paint (juce::Graphics& g) override
    {
        if (ring.isEmpty())
            return;
        const auto r = ring.toFloat().expanded (5.0f).constrainedWithin (getLocalBounds().toFloat().reduced (2.0f));
        for (int i = 3; i >= 1; --i) // a soft glow, then the ring (the first-song tour's look, without the dimming)
        {
            g.setColour (theme::colour::accent.withAlpha (0.10f * (float) (4 - i)));
            g.drawRoundedRectangle (r.expanded (2.0f * (float) i), theme::radius::lg + 2.0f + 2.0f * (float) i, 2.0f);
        }
        g.setColour (theme::colour::accent);
        g.drawRoundedRectangle (r, theme::radius::lg + 2.0f, 2.5f);
        if (side == tour::Side::none || cardBox.isEmpty())
            return;
        // the notch from the card's edge towards the ring
        const auto c = cardBox.toFloat().reduced (2.0f);
        const auto centre = ring.toFloat().getCentre();
        juce::Path notch;
        const auto n = 8.0f;
        if (side == tour::Side::below || side == tour::Side::above)
        {
            const auto x = juce::jlimit (c.getX() + 18.0f, c.getRight() - 18.0f, centre.x);
            const auto y = side == tour::Side::below ? c.getY() : c.getBottom();
            const auto d = side == tour::Side::below ? -n : n;
            notch.addTriangle (x - n, y, x + n, y, x, y + d);
        }
        else
        {
            const auto y = juce::jlimit (c.getY() + 18.0f, c.getBottom() - 18.0f, centre.y);
            const auto x = side == tour::Side::right ? c.getX() : c.getRight();
            const auto d = side == tour::Side::right ? -n : n;
            notch.addTriangle (x, y - n, x, y + n, x + d, y);
        }
        g.setColour (theme::colour::bg2);
        g.fillPath (notch);
        g.setColour (theme::colour::accent.withAlpha (theme::alpha::bold));
        g.strokePath (notch, juce::PathStrokeType (1.2f));
    }

private:
    juce::Rectangle<int> ring, cardBox;
    tour::Side side = tour::Side::none;
};

// --- the card beside the ring -------------------------------------------------------------------------------------------
class Guide::Card final : public juce::Component
{
public:
    static constexpr int width = 360;

    explicit Card (Guide& g) : owner (g)
    {
        setComponentID (cardId);
        setAlwaysOnTop (true);
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
        const std::pair<juce::TextButton*, const char*> buttons[] { { &gotIt, "gotIt" }, { &guide, "guide" }, { &next, "next" }, { &back, "back" },
                                                                    { &skip, "skip" },   { &start, "start" }, { &noThanks, "noThanks" } };
        for (auto [b, id] : buttons)
        {
            b->setComponentID (juce::String ("toolsGuide.") + id);
            b->setWantsKeyboardFocus (false);
            styleButton (*b, b == &gotIt || b == &next || b == &start);
            addChildComponent (*b);
            // (after the click: a button may move the card to another window or take it off the screen)
            b->onClick = [this, name = juce::String (id)] {
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<Card> (this), name] {
                    if (safe != nullptr)
                        safe->owner.clickForCheck (name);
                });
            };
        }
    }

    bool solidBackdrop = false;

    void setContent (Mode m, const Row* row, int stopIndex, int stops, bool offerGuide, bool found, bool inOverflow)
    {
        mode = m;
        stop = stopIndex;
        stopCount = stops;
        if (m == Mode::offer)
        {
            heading = tr ("Tour");
            title = tr ("A quick look around");
            body = tr ("Six stops: where each main window is and what it does. About a minute.");
            extra = {};
            keys = {};
        }
        else if (row != nullptr)
        {
            heading = m == Mode::tour ? tr ("{0} of {1}", { juce::String (stop + 1), juce::String (stopCount) }) : tr (groupName (row->group));
            title = str (row->name);
            keys = str (row->keys);
            body = str (row->what);
            extra = str (row->when);
            if (row->group == Group::instruments || row->group == Group::effects)
                extra = tr ("Add it from here.");
            if (m == Mode::tour && stop + 1 == stopCount)
                extra = tr ("Help › Tools guide lists every tool, instrument and effect, with Show me.");
            if (inOverflow) // (the toolbar's "»": the window has no room for it)
                extra = tr ("It is in the » menu: the toolbar has no room for it at this window size.");
            if (! found)
                extra = tr ("Not on screen in this layout.");
        }
        gotIt.setVisible (m == Mode::showMe);
        gotIt.setButtonText (tr ("Got it"));
        guide.setVisible (m == Mode::showMe && offerGuide);
        guide.setButtonText (tr ("Back to the guide"));
        next.setVisible (m == Mode::tour);
        next.setButtonText (stop + 1 >= stopCount ? tr ("Done") : tr ("Next") + juce::String::fromUTF8 (" \xe2\x80\xba"));
        back.setVisible (m == Mode::tour);
        back.setEnabled (stop > 0);
        back.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9 ") + tr ("Back"));
        skip.setVisible (m == Mode::tour && stop + 1 < stopCount);
        skip.setButtonText (tr ("Skip tour"));
        skip.setTooltip (tr ("End the tour. Help › Tour of the main windows shows it again."));
        start.setVisible (m == Mode::offer);
        start.setButtonText (tr ("Start the tour"));
        noThanks.setVisible (m == Mode::offer);
        noThanks.setButtonText (tr ("No thanks"));
        setSize (width, idealHeight());
        resized();
        repaint();
    }

    int idealHeight() const
    {
        const auto w = (float) (width - 36);
        return 14 + 16 + 6 + 22 + 4 + textHeight (body, theme::font (theme::type::body), w)
               + (extra.isNotEmpty() ? 6 + textHeight (extra, theme::font (theme::type::small), w) : 0) + 8 + 28 + 12;
    }

    juce::TextButton* button (const juce::String& name)
    {
        for (auto* b : { &gotIt, &guide, &next, &back, &skip, &start, &noThanks })
            if (b->getComponentID() == "toolsGuide." + name)
                return b;
        return nullptr;
    }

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
        auto top = area.removeFromTop (16);
        g.setFont (theme::font (theme::type::small, true));
        g.setColour (theme::colour::accent);
        g.drawText (heading, top, juce::Justification::centredLeft, true);
        if (mode == Mode::tour && stopCount > 0) // progress: one segment per stop
        {
            auto bar = top.removeFromRight (juce::jmin (150, top.getWidth() / 2)).toFloat().withSizeKeepingCentre ((float) juce::jmin (150, top.getWidth() / 2), 3.0f);
            const auto seg = (bar.getWidth() - 4.0f * (float) (stopCount - 1)) / (float) stopCount;
            for (int i = 0; i < stopCount; ++i)
            {
                g.setColour (i < stop ? theme::colour::accent : i == stop ? theme::colour::accent.withAlpha (theme::alpha::line) : theme::colour::bg5);
                g.fillRoundedRectangle ({ bar.getX() + (float) i * (seg + 4.0f), bar.getY(), seg, 3.0f }, 1.5f);
            }
        }
        area.removeFromTop (6);
        auto titleRow = area.removeFromTop (22);
        if (keys.isNotEmpty())
        {
            const auto font = theme::font (theme::type::small, true);
            const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, keys)) + 14;
            auto chip = titleRow.removeFromRight (w).withSizeKeepingCentre (w, 18).toFloat();
            g.setColour (theme::colour::bg4);
            g.fillRoundedRectangle (chip, theme::radius::md);
            g.setColour (theme::colour::textPrimary);
            g.setFont (font);
            g.drawText (keys, chip, juce::Justification::centred, false);
            titleRow.removeFromRight (8);
        }
        g.setColour (theme::colour::textPrimary);
        g.setFont (theme::font (theme::type::title, true));
        g.drawText (title, titleRow, juce::Justification::centredLeft, true);
        area.removeFromTop (4);
        const auto w = (float) area.getWidth();
        g.setColour (theme::colour::textPrimary.interpolatedWith (theme::colour::textSecondary, 0.35f));
        g.setFont (theme::font (theme::type::body));
        const auto bodyH = textHeight (body, theme::font (theme::type::body), w);
        g.drawFittedText (body, area.removeFromTop (bodyH), juce::Justification::topLeft, 6, 1.0f);
        if (extra.isNotEmpty())
        {
            area.removeFromTop (6);
            g.setColour (theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (extra, area.removeFromTop (textHeight (extra, theme::font (theme::type::small), w)), juce::Justification::topLeft, 4, 1.0f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (18, 14).removeFromBottom (28);
        const auto put = [&r] (juce::TextButton& b, bool right) {
            if (! b.isVisible())
                return;
            const auto w = buttonWidth (b, 28);
            b.setBounds (right ? r.removeFromRight (w) : r.removeFromLeft (w));
            if (right)
                r.removeFromRight (8);
            else
                r.removeFromLeft (8);
        };
        put (gotIt, true);
        put (guide, true);
        put (next, true);
        put (back, true);
        put (skip, false);
        put (start, true);
        put (noThanks, true);
    }

private:
    Guide& owner;
    Mode mode = Mode::none;
    int stop = 0, stopCount = 0;
    juce::String heading, title, keys, body, extra;
    juce::TextButton gotIt, guide, next, back, skip, start, noThanks;
};

// --- keeps the ring on its control while the window changes; a click elsewhere closes a Show me ------------------------
class Guide::Follow final : public juce::ComponentListener,
                            public juce::MouseListener
{
public:
    explicit Follow (Guide& g) : owner (g) {}
    ~Follow() override { unwatch(); }

    void watch (juce::Component* window, juce::Component* control, bool closeOnClick)
    {
        unwatch();
        for (auto* c : { window, control })
            if (c != nullptr)
            {
                c->addComponentListener (this);
                watched.emplace_back (c);
            }
        if (closeOnClick)
        {
            juce::Desktop::getInstance().addGlobalMouseListener (this);
            listening = true;
        }
    }

    void unwatch()
    {
        for (auto& c : watched)
            if (c != nullptr)
                c->removeComponentListener (this);
        watched.clear();
        if (listening)
            juce::Desktop::getInstance().removeGlobalMouseListener (this);
        listening = false;
    }

    void componentMovedOrResized (juce::Component&, bool, bool) override { owner.place(); }
    void componentVisibilityChanged (juce::Component&) override { owner.place(); }
    void componentBeingDeleted (juce::Component& c) override
    {
        c.removeComponentListener (this);
        watched.erase (std::remove_if (watched.begin(), watched.end(), [&c] (const auto& w) { return w.getComponent() == &c || w == nullptr; }), watched.end());
        owner.target = nullptr;
        owner.place();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* card = owner.card.get();
        if (card != nullptr && e.eventComponent != nullptr && (e.eventComponent == card || card->isParentOf (e.eventComponent)))
            return;
        juce::MessageManager::callAsync ([safe = juce::WeakReference<Follow> (this)] { // (the click is still being delivered)
            if (safe != nullptr && safe->owner.mode == Mode::showMe)
                safe->owner.closeCoach();
        });
    }

private:
    Guide& owner;
    std::vector<juce::Component::SafePointer<juce::Component>> watched;
    bool listening = false;
    JUCE_DECLARE_WEAK_REFERENCEABLE (Follow)
};

// --- a Show me whose window is still opening (a tool window, a panel shown asynchronously): at most ~1 s ----------------
class Guide::Retry final : public juce::Timer
{
public:
    explicit Retry (Guide& g) : owner (g) {}
    void begin()
    {
        tries = 0;
        startTimer (60);
    }
    void timerCallback() override
    {
        if (++tries >= 16)
            stopTimer();
        owner.retry();
        if (tries >= 16 || owner.pendingRow.empty())
            stopTimer();
    }
    int tries = 0;

private:
    Guide& owner;
};

// --- the selected row's whole text, under the list --------------------------------------------------------------------
// Round 190zc-D (audit C-toolsGuide 9df309, UX-toolsGuide-D02): a row shows one line of each text, cut at the list's width;
// the selected row's full text (what it is, when to use it, where it is) is shown here, wrapped, so it is not only in the
// tooltip. Painted only when the selection changes (no timer).
class DetailText final : public juce::Component
{
public:
    DetailText()
    {
        setComponentID ("toolsGuide.details");
        setInterceptsMouseClicks (false, false);
    }

    void set (const juce::String& newWhat, const juce::String& newWhen, const juce::String& newWhere)
    {
        if (newWhat == what && newWhen == when && newWhere == where)
            return;
        what = newWhat;
        when = newWhen;
        where = newWhere;
        repaint();
    }
    const juce::String& whatText() const noexcept { return what; }
    const juce::String& whenText() const noexcept { return when; }
    const juce::String& whereText() const noexcept { return where; }

    // the height the three texts need at `width` (at most `maxHeight`)
    int heightFor (int width, int maxHeight) const
    {
        const auto w = (float) juce::jmax (40, width - 2 * pad);
        auto h = 2 * pad;
        if (what.isNotEmpty())
            h += textHeight (what, theme::font (theme::type::small), w);
        for (const auto* t : { &when, &where })
            if (t->isNotEmpty())
                h += gap + textHeight (*t, theme::font (theme::type::caption), w);
        return juce::jlimit (0, maxHeight, h);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (theme::colour::bg1);
        g.fillRoundedRectangle (r, theme::radius::md);
        g.setColour (theme::colour::border);
        g.drawRoundedRectangle (r.reduced (0.5f), theme::radius::md, 1.0f);
        auto area = getLocalBounds().reduced (pad);
        const auto w = (float) area.getWidth();
        const auto block = [&] (const juce::String& text, const juce::Font& font, juce::Colour colour) {
            if (text.isEmpty() || area.getHeight() <= 0)
                return;
            const auto h = juce::jmin (area.getHeight(), textHeight (text, font, w));
            g.setColour (colour);
            g.setFont (font);
            g.drawFittedText (text, area.removeFromTop (h), juce::Justification::topLeft, juce::jmax (1, (int) ((float) h / font.getHeight())), 1.0f);
            area.removeFromTop (gap);
        };
        block (what, theme::font (theme::type::small), theme::colour::textPrimary);
        block (when, theme::font (theme::type::caption), theme::colour::textSecondary);
        block (where, theme::font (theme::type::caption), theme::colour::textSecondary.interpolatedWith (theme::colour::textPrimary, 0.3f));
    }

private:
    static constexpr int pad = 8, gap = 3;
    juce::String what, when, where;
};

// --- the guide's window -------------------------------------------------------------------------------------------------
class Guide::Window final : public juce::Component,
                            private juce::ListBoxModel,
                            private juce::KeyListener
{
public:
    static constexpr int rowHeight = 62;
    static constexpr int glyphSize = 16, glyphColumn = glyphSize + 8; // (round 190zc-D)

    Window (Guide& g, std::vector<Row> all, const juce::String& query, int group, const std::string& selectedId)
        : owner (g), rows (std::move (all))
    {
        setComponentID ("toolsGuide.window");
        intro.setText (tr ("Every window and tool in LYNX: what it is, when to use it and where it is."), juce::dontSendNotification);
        intro.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        intro.setFont (theme::font (theme::type::body));
        addAndMakeVisible (intro);
        tourButton.setButtonText (tr ("Take the tour"));
        tourButton.setComponentID ("toolsGuide.tour");
        styleButton (tourButton, false);
        tourButton.onClick = [this] {
            auto& o = owner;
            juce::MessageManager::callAsync ([&o] { o.closeWindow(); o.startTour(); });
        };
        addAndMakeVisible (tourButton);

        search.setComponentID ("toolsGuide.search");
        search.setColour (juce::TextEditor::backgroundColourId, theme::colour::bg1);
        search.setColour (juce::TextEditor::outlineColourId, theme::colour::border);
        search.setColour (juce::TextEditor::focusedOutlineColourId, theme::colour::accent);
        search.setFont (theme::font (theme::type::body));
        search.setIndents (8, 6);
        search.setText (query, false);
        search.onTextChange = [this] { refilter (true); };
        search.onReturnKey = [this] { showSelected(); };
        search.addKeyListener (this);
        addAndMakeVisible (search);
        focusOnOpen (search);

        for (int i = -1; i < groupCount; ++i)
        {
            auto* chip = chips.add (new juce::TextButton());
            chip->setClickingTogglesState (false);
            chip->setComponentID ("toolsGuide.group." + juce::String (i + 1));
            styleButton (*chip, false);
            chip->onClick = [this, i] {
                groupShown = i;
                refilter (true);
            };
            addAndMakeVisible (chip);
        }
        groupShown = group;

        list.setModel (this);
        list.setRowHeight (rowHeight);
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg1);
        list.setColour (juce::ListBox::outlineColourId, theme::colour::border);
        list.setOutlineThickness (1);
        list.setComponentID ("toolsGuide.list");
        list.addKeyListener (this);
        addAndMakeVisible (list);
        rowHover.attach (list); // (round 190yq, audit K-feedback 2456cc: the row under the mouse)
        addChildComponent (details); // (round 190zc-D, 9df309: the selected row's whole text)

        for (auto* b : { &showButton, &howtoButton, &wikiButton })
        {
            styleButton (*b, b == &showButton);
            addAndMakeVisible (*b);
        }
        showButton.setButtonText (tr ("Show me"));
        showButton.setComponentID ("toolsGuide.showMe");
        showButton.onClick = [this] { showSelected(); };
        howtoButton.setButtonText (tr ("How to use..."));
        howtoButton.setComponentID ("toolsGuide.howto");
        howtoButton.onClick = [this] {
            if (const auto* r = selected(); r != nullptr && r->howto >= 0 && owner.host.howto)
                owner.host.howto (r->howto);
        };
        wikiButton.setButtonText (tr ("Wiki page"));
        wikiButton.setComponentID ("toolsGuide.wiki");
        wikiButton.onClick = [this] {
            if (const auto* r = selected(); r != nullptr && ! r->wiki.empty())
                lynx::openWebLink (str (r->wiki));
        };
        footerHint.setText (tr ("Enter or a double-click: Show me"), juce::dontSendNotification);
        footerHint.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        footerHint.setFont (theme::font (theme::type::small));
        addAndMakeVisible (footerHint);

        refilter (false);
        for (int i = 0; i < (int) shown.size(); ++i)
            if (rows[(std::size_t) shown[(std::size_t) i]].id == selectedId)
                list.selectRow (i);
        setSize (820, 620);
    }

    ~Window() override
    {
        owner.lastQuery = search.getText();
        owner.lastGroup = groupShown;
        if (const auto* r = selected())
            owner.lastSelected = r->id;
        list.setModel (nullptr);
    }

    void paint (juce::Graphics& g) override { g.fillAll (theme::colour::bg2); }

    // the search box's hint, also while it has the focus (it opens with it: JUCE's own hint shows only without the focus)
    void paintOverChildren (juce::Graphics& g) override
    {
        if (! search.isEmpty())
            return;
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::body));
        g.drawText (tr ("Search tools, instruments and effects"), search.getBounds().withTrimmedLeft (14), juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 12);
        auto top = r.removeFromTop (30);
        tourButton.setBounds (top.removeFromRight (buttonWidth (tourButton, 28)).withSizeKeepingCentre (buttonWidth (tourButton, 28), 28));
        intro.setBounds (top);
        r.removeFromTop (8);
        search.setBounds (r.removeFromTop (32));
        r.removeFromTop (8);
        // the chips flow onto a second row when the language's names don't fit on one (pt-BR, de at the default width)
        {
            const auto width = r.getWidth();
            int x = 0, y = 0;
            std::vector<juce::TextButton*> ordered { chips[0] }; // (round 191u: All, then chipOrder: LYNX's own first)
            for (const auto g : chipOrder)
                ordered.push_back (chips[(int) g + 1]);
            for (auto* chip : ordered)
            {
                const auto w = juce::jmin (width, buttonWidth (*chip, 26));
                if (x > 0 && x + w > width)
                {
                    x = 0;
                    y += 26 + 6;
                }
                chip->setBounds (r.getX() + x, r.getY() + y, w, 26);
                x += w + 6;
            }
            r.removeFromTop (y + 26);
        }
        r.removeFromTop (10);
        auto footer = r.removeFromBottom (32);
        r.removeFromBottom (10);
        // round 190zc-D (9df309): the selected row's whole text under the list, as tall as it needs (at most a quarter of
        // the list's room, so the list keeps its rows)
        if (const auto h = details.isVisible() ? details.heightFor (r.getWidth(), juce::jmax (48, r.getHeight() / 4)) : 0; h > 0)
        {
            details.setBounds (r.removeFromBottom (h));
            r.removeFromBottom (8);
        }
        list.setBounds (r);
        for (auto* b : { &showButton, &howtoButton, &wikiButton })
            if (b->isVisible())
            {
                b->setBounds (footer.removeFromRight (buttonWidth (*b, 30)).withSizeKeepingCentre (buttonWidth (*b, 30), 30));
                footer.removeFromRight (8);
            }
        footerHint.setBounds (footer);
    }

    // --- the list
    int getNumRows() override { return (int) shown.size(); }

    void paintListBoxItem (int index, juce::Graphics& g, int width, int height, bool isSelected) override
    {
        if (! juce::isPositiveAndBelow (index, (int) shown.size()))
            return;
        const auto& row = rows[(std::size_t) shown[(std::size_t) index]];
        if (isSelected)
        {
            g.fillAll (theme::colour::bg3);
            g.setColour (theme::colour::accent);
            g.fillRect (0, 0, 3, height);
        }
        else if (index == rowHover.row()) // (round 190yq, 2456cc: bg3 is the selected row's here, so one step under it)
            ui::RowHover::fill (g, { width, height }, theme::colour::bg2);
        g.setColour (theme::colour::border.withAlpha (0.6f));
        g.fillRect (12, height - 1, width - 24, 1);
        auto r = juce::Rectangle<int> (0, 0, width, height).reduced (14, 6);
        // round 190zc-D (e041f5, 987a9c): the control's own glyph in a column of its own; every row keeps the column, so
        // the names line up whether a row has a glyph or not
        {
            auto column = r.removeFromLeft (glyphColumn);
            if (row.glyph > 0 && row.glyph < iconCount)
                icons::draw (g, (Icon) row.glyph, column.removeFromTop (20).withSizeKeepingCentre (glyphSize, glyphSize).toFloat(),
                             isSelected ? theme::colour::textPrimary : theme::colour::textSecondary);
        }
        auto line1 = r.removeFromTop (20);
        const auto small = theme::font (theme::type::small, true);
        if (! row.keys.empty())
        {
            const auto keys = str (row.keys);
            const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (small, keys)) + 14;
            auto chip = line1.removeFromRight (w).withSizeKeepingCentre (w, 18).toFloat();
            g.setColour (theme::colour::bg4);
            g.fillRoundedRectangle (chip, theme::radius::md);
            g.setColour (theme::colour::textPrimary);
            g.setFont (small);
            g.drawText (keys, chip, juce::Justification::centred, false);
            line1.removeFromRight (8);
        }
        const auto nameFont = theme::font (theme::type::body, true);
        const auto name = str (row.name);
        const auto nameW = juce::jmin (line1.getWidth(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (nameFont, name)) + 2);
        g.setColour (theme::colour::textPrimary);
        g.setFont (nameFont);
        g.drawText (name, line1.removeFromLeft (nameW), juce::Justification::centredLeft, true);
        if (row.own && line1.getWidth() > 48) // round 191u (b1): the LYNX mark on LYNX's own features and plugins
        {
            line1.removeFromLeft (8);
            const auto markFont = theme::font (theme::type::caption, true);
            const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (markFont, "LYNX")) + 10;
            const auto mark = line1.removeFromLeft (w).withSizeKeepingCentre (w, 15).toFloat();
            g.setColour (theme::colour::accent);
            g.fillRoundedRectangle (mark, theme::radius::md);
            g.setColour (juce::Colours::white);
            g.setFont (markFont);
            g.drawText ("LYNX", mark, juce::Justification::centred, false);
        }
        const auto tag = ! row.category.empty() ? str (row.category) : groupShown < 0 ? tr (groupName (row.group)) : juce::String();
        if (tag.isNotEmpty() && line1.getWidth() > 40)
        {
            line1.removeFromLeft (8);
            const auto tagFont = theme::font (theme::type::caption);
            const auto w = juce::jmin (line1.getWidth(), juce::roundToInt (juce::GlyphArrangement::getStringWidth (tagFont, tag)) + 12);
            auto chip = line1.removeFromLeft (w).withSizeKeepingCentre (w, 16).toFloat();
            g.setColour (theme::colour::accent.withAlpha (theme::alpha::wash));
            g.fillRoundedRectangle (chip, theme::radius::md);
            g.setColour (theme::colour::textSecondary.interpolatedWith (theme::colour::textPrimary, 0.4f));
            g.setFont (tagFont);
            g.drawText (tag, chip, juce::Justification::centred, true);
        }
        r.removeFromTop (2);
        g.setColour (theme::colour::textPrimary.interpolatedWith (theme::colour::textSecondary, 0.4f));
        g.setFont (theme::font (theme::type::small));
        g.drawText (str (row.what), r.removeFromTop (16), juce::Justification::centredLeft, true);
        if (! row.when.empty())
        {
            g.setColour (theme::colour::textSecondary.withAlpha (0.8f));
            g.setFont (theme::font (theme::type::caption));
            g.drawText (str (row.when), r.removeFromTop (14), juce::Justification::centredLeft, true);
        }
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { showSelected(); }
    void returnKeyPressed (int) override { showSelected(); }

    // round 190yv (toolsGuide cc2a29): a right-click on a row selects it and offers the bar's own actions: Show me, How to
    // use... (a window's card) and the wiki page (only rows that have one)
    void listBoxItemClicked (int index, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            showRowMenu (index, true);
    }

    void showRowMenu (int index, bool atMouse)
    {
        if (! juce::isPositiveAndBelow (index, (int) shown.size()))
            return;
        if (list.getSelectedRow() != index)
            list.selectRow (index);
        const auto& row = rows[(std::size_t) shown[(std::size_t) index]];
        juce::PopupMenu menu;
        juce::Component::SafePointer<Window> safe (this);
        menu.addItem (tr ("Show me"), [safe] {
            if (safe != nullptr)
                safe->showSelected();
        });
        if (row.howto >= 0 && owner.host.howto)
            menu.addItem (tr ("How to use..."), [safe, howto = row.howto] {
                if (safe != nullptr && safe->owner.host.howto)
                    safe->owner.host.howto (howto);
            });
        if (! row.wiki.empty())
            menu.addItem (tr ("Open the wiki page"), [link = str (row.wiki)] { lynx::openWebLink (link); });
        auto options = juce::PopupMenu::Options().withTargetComponent (list.getComponentForRowNumber (index));
        menu.showMenuAsync (atMouse ? options.withMousePosition() : options);
    }
    // (round 190yv: checks) the menu's items for a row, as showRowMenu builds them
    juce::StringArray rowMenuForCheck (int index) const
    {
        juce::StringArray items;
        if (! juce::isPositiveAndBelow (index, (int) shown.size()))
            return items;
        const auto& row = rows[(std::size_t) shown[(std::size_t) index]];
        items.add (tr ("Show me"));
        if (row.howto >= 0 && owner.host.howto)
            items.add (tr ("How to use..."));
        if (! row.wiki.empty())
            items.add (tr ("Open the wiki page"));
        return items;
    }

    void selectedRowsChanged (int) override { updateButtons(); }

    juce::String getTooltipForRow (int index) override
    {
        if (! juce::isPositiveAndBelow (index, (int) shown.size()))
            return {};
        const auto& row = rows[(std::size_t) shown[(std::size_t) index]];
        return str (row.what) + (row.when.empty() ? juce::String() : "\n" + str (row.when));
    }

    bool keyPressed (const juce::KeyPress& key, juce::Component* from) override
    {
        if (from == &search && (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey))
        {
            const auto n = (int) shown.size();
            if (n > 0)
            {
                const auto now = list.getSelectedRow();
                const auto to = juce::jlimit (0, n - 1, now + (key == juce::KeyPress::downKey ? 1 : -1));
                list.selectRow (to);
            }
            return true;
        }
        return false;
    }
    using juce::Component::keyPressed;

    void setQuery (const juce::String& q, int group)
    {
        groupShown = group;
        search.setText (q, false);
        refilter (true);
    }
    int listed() const { return (int) shown.size(); }
    juce::Component& listBox() { return list; }

private:
    const Row* selected() const
    {
        const auto i = list.getSelectedRow();
        return juce::isPositiveAndBelow (i, (int) shown.size()) ? &rows[(std::size_t) shown[(std::size_t) i]] : nullptr;
    }

    void showSelected()
    {
        if (const auto* r = selected())
        {
            const auto id = r->id;
            auto& o = owner;
            juce::MessageManager::callAsync ([&o, id] { o.showMe (id, true); }); // (closes this window: not from inside its own click)
        }
    }

    void refilter (bool selectFirst)
    {
        shown = filter (rows, utf8 (search.getText()), groupShown);
        // the chips: "All 312", "Windows 12"... (counts for what the search finds)
        const auto matches = filter (rows, utf8 (search.getText()), -1);
        for (int i = -1; i < groupCount; ++i)
        {
            int n = 0;
            for (const auto m : matches)
                n += i < 0 || (int) rows[(std::size_t) m].group == i ? 1 : 0;
            auto* chip = chips[i + 1];
            chip->setButtonText ((i < 0 ? tr ("All") : tr (groupName ((Group) i))) + "  " + juce::String (n));
            chip->setToggleState (groupShown == i, juce::dontSendNotification);
            // round 190zc-D (audit C-toolsGuide f8d158): a group with nothing to list can't be picked (dimmed); the group
            // shown stays live, so it can be left
            chip->setEnabled (n > 0 || groupShown == i);
        }
        rowHover.reset(); // (round 190yq: the rows moved under the mouse)
        list.updateContent();
        list.repaint();
        repaint (search.getBounds()); // (the hint)
        if (selectFirst || list.getSelectedRow() < 0)
            list.selectRow (shown.empty() ? -1 : 0);
        updateButtons();
        resized();
    }

    void updateButtons()
    {
        const auto* r = selected();
        // round 190zc-D (9df309, e03a99): the selected row's whole text: what it is, when to use it, where it is
        if (r != nullptr)
            details.set (str (r->what), str (r->when), str (r->where));
        details.setVisible (r != nullptr);
        showButton.setEnabled (r != nullptr);
        howtoButton.setVisible (r != nullptr && r->howto >= 0);
        wikiButton.setVisible (r != nullptr && ! r->wiki.empty());
        footerHint.setText (shown.empty() ? tr ("No tool matches \"{0}\"", { search.getText() }) : tr ("Enter or a double-click: Show me"),
                            juce::dontSendNotification);
        resized();
    }

    Guide& owner;
    std::vector<Row> rows;
    std::vector<int> shown;
    int groupShown = -1;
    juce::Label intro, footerHint;
    juce::TextButton tourButton, showButton, howtoButton, wikiButton;
    juce::TextEditor search;
    juce::OwnedArray<juce::TextButton> chips;
    juce::ListBox list;
    DetailText details; // (round 190zc-D)
    ui::RowHover rowHover; // (round 190yq; after the list: detached first)

public:
    // (round 190zc-D: checks) the detail pane and the group chips
    const DetailText& detailsForCheck() const noexcept { return details; }
    juce::TextButton* chipForCheck (int group) const { return chips[group + 1]; }
};

// --- Guide ---------------------------------------------------------------------------------------------------------------
Guide::Guide (Host h, bool p) : host (std::move (h)), persistent (p)
{
    if (persistent)
        saved = parse (safewrite::loadTextLatest (stateFile()).toStdString());
    follow = std::make_unique<Follow> (*this);
    retryTimer = std::make_unique<Retry> (*this);
}

Guide::~Guide()
{
    retryTimer->stopTimer();
    follow->unwatch();
    closeWindow();
    for (auto* c : { (juce::Component*) card.get(), (juce::Component*) layer.get() })
        if (c != nullptr)
            coach::removeFromWindow (*c);
}

juce::File Guide::stateFile() { return platform::settingsFile ("tools-guide.txt"); }

void Guide::save()
{
    if (persistent)
        safewrite::saveSetting (stateFile(), str (serialize (saved)));
}

std::vector<Row> Guide::rows (bool withPlugins) const
{
    const auto layout = host.layout ? host.layout() : layoutstyle::Style::pattern;
    const auto bit = layoutBit (layout);
    const auto keysOf = [this] (const std::string& action) { return action.empty() || ! host.keys ? std::string() : utf8 (host.keys (action)); };
    std::vector<Row> out;
    for (const auto& i : items())
        if ((i.layouts & bit) != 0 && (trackerview::shown || i.howto != howtowin::tracker)) // (#486: a hidden Tracker)
        {
            Row r;
            r.id = i.id;
            r.group = i.group;
            // (round 190zp: a context key "@context: text" names the row through trc; its English is the text after ": ")
            r.name = utf8 (trc (i.name));
            r.english = *i.name == '@' ? juce::String (i.name).fromFirstOccurrenceOf (": ", false, false).toStdString() : std::string (i.name);
            r.what = utf8 (tr (i.what));
            r.whatEnglish = i.what;
            r.when = *i.when != 0 ? utf8 (tr (i.when)) : std::string();
            r.action = i.action;
            r.keys = keysOf (i.action);
            r.open = i.open;
            r.target = i.target;
            r.howto = i.howto;
            r.keywords = i.keywords;
            r.glyph = (int) glyphFor (r.id);
            out.push_back (std::move (r));
        }
    // the editing tools of the Piano roll (the Playlist's own Slip): editTools(), their keys from the key map. Round 190xj (K-docs):
    // Clip-launch and Simple show the Playlist's tool strip too, so they list the tools too (Show me points at the Playlist's strip)
    for (const auto& t : editTools())
    {
        const auto inPlaylist = t.tool == EditTool::slip || (bit & pattern) == 0;
        const std::string id = editToolId (t.tool);
        Row r;
        r.id = "tool." + id;
        r.group = Group::editing;
        r.name = utf8 (tr (t.name));
        r.english = t.name;
        r.what = utf8 (tr (t.description));
        r.whatEnglish = t.description;
        r.action = (inPlaylist ? "playlist.tool." : "pianoRoll.tool.") + id;
        r.keys = keysOf (r.action);
        r.open = inPlaylist ? "panel:playlist" : "panel:pianoRoll";
        r.target = (inPlaylist ? "in:playlist/tip:" : "in:pianoRoll/tip:") + std::string (t.name);
        // rollup 190yj (190xj's rows x 190xw's short tool sets): a tool the Simple / Clip-launch strip keeps in its
        // "More tools" menu is shown there
        if ((bit & pattern) == 0 && layoutstyle::shortToolSets && ! inShortToolSet ((bit & simple) != 0, t.tool))
            r.target += "|in:playlist/id:moreTools";
        r.howto = inPlaylist ? howtowin::playlist : howtowin::pianoRoll;
        r.glyph = (int) t.icon;
        out.push_back (std::move (r));
    }
    // round 191u (round 2, item b1): "LYNX's own", the FeatureMap's features of this layout; Show me runs their Try it
    for (const auto& f : featuremap::features())
        if (f.own && featuremap::fits (f, bit) && featuremap::available (f))
        {
            Row r;
            r.id = std::string ("lynx.") + f.id;
            r.group = Group::lynxOwn;
            r.name = utf8 (tr (f.title));
            r.english = f.title;
            r.what = utf8 (tr (f.line));
            r.whatEnglish = f.line;
            r.open = *f.tryIt != 0 ? std::string ("feature:") + f.id : std::string();
            r.keywords = f.keywords;
            r.own = true;
            r.glyph = (int) Icon::help; // (the LYNX mark beside the name says whose it is)
            out.push_back (std::move (r));
        }
    if (host.pluginRows && withPlugins)
        for (auto& r : host.pluginRows())
        {
            // round 190zc-D (audit C-toolsGuide e03a99): the instruments' and effects' "when" (by their category) and "where"
            const auto generator = r.group == Group::instruments;
            if (r.when.empty())
                r.when = utf8 (tr (pluginWhen (r.categoryId, generator)));
            if (r.where.empty())
                r.where = utf8 (tr (pluginWhere (generator, layout)));
            if (r.glyph == 0)
                r.glyph = (int) Icon::plugin;
            out.push_back (std::move (r));
        }
    return out;
}

// A main window is always shown and raised first (as its F-key would: it may be on screen but under another panel); a tool
// window ("action:", which toggles) is opened only when its control isn't on screen yet
juce::Component* Guide::openAndLocate (const Row& row)
{
    const auto panel = row.open.rfind ("panel:", 0) == 0;
    if (panel && host.open)
        host.open (row.open);
    auto* found = locate (row);
    if (found == nullptr && ! panel && ! row.open.empty() && host.open)
    {
        host.open (row.open);
        found = locate (row);
    }
    return found;
}

juce::Component* Guide::locate (const Row& row) const
{
    auto* window = host.window ? host.window() : nullptr;
    if (window == nullptr)
        return nullptr;
    for (const auto& l : parseTarget (row.target))
        if (auto* c = find (*window, l, host))
            return c;
    return nullptr;
}

// --- the window
void Guide::showWindow()
{
    closeCoach();
    auto content = std::make_unique<Window> (*this, rows(), lastQuery, lastGroup, lastSelected);
    windowContentPtr = content.get();
    openToolWindow (std::move (content), tr ("Tools guide"), windowKey, true);
}

void Guide::showWindowOn (int group)
{
    lastGroup = juce::jlimit (-1, groupCount - 1, group);
    lastQuery.clear();
    lastSelected.clear();
    if (windowContent() != nullptr)
        closeWindow();
    showWindow();
}

void Guide::closeWindow()
{
    if (auto* c = windowContentPtr.getComponent())
        closeToolWindowOf (*c);
    windowContentPtr = nullptr;
}

juce::Component* Guide::windowContent() const { return windowContentPtr.getComponent(); }

// --- Show me and the tour
bool Guide::showMe (const std::string& rowId, bool fromGuide)
{
    const auto all = rows();
    const auto* row = findRow (all, rowId);
    if (row == nullptr)
        return false;
    // round 191u (b1): a LYNX feature's row runs its Try it (core/FeatureMap.h), with no coach mark
    if (row->open.rfind ("feature:", 0) == 0)
    {
        const auto* f = featuremap::find (row->open.substr (8));
        if (fromGuide)
            closeWindow();
        if (f != nullptr && host.tryIt)
            host.tryIt (f->tryIt);
        return f != nullptr;
    }
    if (mode == Mode::tour || mode == Mode::offer)
        stop = -1;
    closeCoach();
    if (fromGuide)
        closeWindow();
    backToGuide = fromGuide;
    auto* found = openAndLocate (*row);
    shownRow = *row;
    if (found != nullptr)
        showCoach (Mode::showMe, row, found);
    else
    {
        pendingRow = row->id;
        pendingTour = false;
        retryTimer->begin();
    }
    return true;
}

void Guide::retry()
{
    if (pendingRow.empty())
        return;
    if (auto* found = locate (shownRow))
    {
        pendingRow.clear();
        showCoach (pendingTour ? Mode::tour : Mode::showMe, &shownRow, found);
    }
    else if (retryTimer->tries >= 16)
    {
        pendingRow.clear();
        showCoach (pendingTour ? Mode::tour : Mode::showMe, &shownRow, nullptr); // (the card alone: not on screen here)
    }
}

void Guide::settleForCheck()
{
    while (! pendingRow.empty())
    {
        retryTimer->tries = juce::jmax (retryTimer->tries + 1, 16);
        retry();
    }
    retryTimer->stopTimer();
}

int Guide::tourStopCount() const { return (int) tourStops (host.layout ? host.layout() : layoutstyle::Style::pattern).size(); }

void Guide::offerTour()
{
    if (! shouldOffer (saved))
        return;
    stop = -1;
    showCoach (Mode::offer, nullptr, nullptr);
}

void Guide::startTour()
{
    saved.tourOffered = true;
    save();
    closeWindow();
    tourGo (0);
}

void Guide::skipTour()
{
    saved.tourOffered = true;
    saved.tourDone = true;
    save();
    stop = -1;
    closeCoach();
}

void Guide::tourGo (int index)
{
    const auto stops = tourStops (host.layout ? host.layout() : layoutstyle::Style::pattern);
    if (! juce::isPositiveAndBelow (index, (int) stops.size()))
        return;
    const auto all = rows();
    const auto* row = findRow (all, stops[(std::size_t) index]);
    if (row == nullptr)
        return;
    closeCoach();
    stop = index;
    backToGuide = false;
    auto* found = openAndLocate (*row);
    shownRow = *row;
    if (found != nullptr)
        showCoach (Mode::tour, row, found);
    else
    {
        pendingRow = row->id;
        pendingTour = true;
        retryTimer->begin();
        showCoach (Mode::tour, row, nullptr); // (the card at once; the ring follows when the window is there)
        pendingRow = row->id;
    }
}

void Guide::showCoach (Mode m, const Row* row, juce::Component* control)
{
    auto* main = host.window ? host.window() : nullptr;
    if (main == nullptr)
        return;
    if (card == nullptr)
    {
        card = std::make_unique<Card> (*this);
        layer = std::make_unique<Layer>();
    }
    follow->unwatch();
    mode = m;
    target = control;
    auto* window = control != nullptr ? hostWindowOf (*main, *control) : main;
    if (shownIn.getComponent() != window)
        for (auto* c : { (juce::Component*) card.get(), (juce::Component*) layer.get() })
            coach::removeFromWindow (*c);
    shownIn = window;
    // ("not on screen" only once the retries gave up: a window still opening gets its ring a moment later)
    const auto inOverflow = control != nullptr && host.panel && control == host.panel ("toolbarOverflow");
    card->setContent (m, row, stop, tourStopCount(), backToGuide, control != nullptr || m == Mode::offer || ! pendingRow.empty(), inOverflow);
    if (window == main && coach::asNativeWindows (*main))
    {
        const auto blends = nativechild::supportsFloaters();
        if (! (blends && coach::attachFloater (*layer, *main, main->getLocalBounds(), true)) && layer->getParentComponent() != main)
            main->addAndMakeVisible (*layer);
        card->solidBackdrop = ! blends;
        if (! coach::attachFloater (*card, *main, card->getBounds(), false) && card->getParentComponent() != main)
        {
            card->solidBackdrop = false;
            main->addAndMakeVisible (*card);
        }
        nativechild::raiseOverlays();
    }
    else
    {
        card->solidBackdrop = false;
        if (layer->getParentComponent() != window)
            window->addAndMakeVisible (*layer);
        if (card->getParentComponent() != window)
            window->addAndMakeVisible (*card);
        layer->setBounds (window->getLocalBounds());
    }
    layer->setVisible (true);
    card->setVisible (true);
    layer->toFront (false);
    card->toFront (false);
    nativechild::keepFloatersInFront();
    follow->watch (window, control, m == Mode::showMe);
    place();
}

void Guide::place()
{
    auto* window = shownIn.getComponent();
    if (window == nullptr || card == nullptr || mode == Mode::none)
        return;
    auto* control = target.getComponent();
    const auto ring = control != nullptr && control->isShowing() ? coach::areaIn (*window, *control).getIntersection (window->getLocalBounds())
                                                                 : juce::Rectangle<int>();
    if (nativechild::boundsIn (*layer, *window) != window->getLocalBounds())
        nativechild::place (*layer, *window, window->getLocalBounds());
    const auto w = Card::width, h = card->getHeight();
    const auto area = window->getLocalBounds().reduced (16);
    juce::Rectangle<int> spot;
    auto side = tour::Side::none;
    if (mode == Mode::offer || ring.isEmpty())
        spot = { area.getCentreX() - w / 2, area.getBottom() - h - 24, w, h };
    else
    {
        const auto box = [] (juce::Rectangle<int> r) { return tour::Box { r.getX(), r.getY(), r.getWidth(), r.getHeight() }; };
        const auto beside = tour::placeCard (box (ring.expanded (6)), box (window->getLocalBounds().reduced (12)), w, h, 14);
        if (beside.side != tour::Side::none)
        {
            spot = { beside.card.x, beside.card.y, beside.card.w, beside.card.h };
            side = beside.side;
        }
        else if (ring.getWidth() > w + 40 && ring.getHeight() > h + 40)
            spot = { ring.getRight() - w - 20, ring.getY() + 20, w, h }; // (a whole window ringed: inside its top-right corner)
        else
            spot = { area.getRight() - w, area.getBottom() - h, w, h };
    }
    spot = spot.constrainedWithin (window->getLocalBounds());
    layer->set (ring, spot, side);
    if (nativechild::boundsIn (*card, *window) != spot)
        nativechild::place (*card, *window, spot);
}

void Guide::closeCoach()
{
    retryTimer->stopTimer();
    pendingRow.clear();
    follow->unwatch();
    mode = Mode::none;
    target = nullptr;
    for (auto* c : { (juce::Component*) card.get(), (juce::Component*) layer.get() })
        if (c != nullptr)
            coach::removeFromWindow (*c);
    shownIn = nullptr;
}

bool Guide::coachShowing() const
{
    return mode != Mode::none && card != nullptr && (card->getParentComponent() != nullptr || nativechild::isAttached (*card)) && card->isVisible();
}

// --- buttons (the card's own and the checks')
void Guide::clickForCheck (const juce::String& button)
{
    if (button == "gotIt")
        closeCoach();
    else if (button == "guide")
    {
        closeCoach();
        showWindow();
    }
    else if (button == "next")
    {
        if (stop + 1 < tourStopCount())
            tourGo (stop + 1);
        else
            skipTour(); // (the last stop's Done: the tour is over, as after Skip)
    }
    else if (button == "back")
        tourGo (juce::jmax (0, stop - 1));
    else if (button == "skip")
        skipTour();
    else if (button == "start")
        startTour();
    else if (button == "noThanks")
    {
        saved.tourOffered = true;
        save();
        closeCoach();
    }
}

void Guide::setQueryForCheck (const juce::String& query, int group)
{
    if (auto* w = dynamic_cast<Window*> (windowContentPtr.getComponent()))
        w->setQuery (query, group);
}

int Guide::listedForCheck() const
{
    if (auto* w = dynamic_cast<Window*> (windowContentPtr.getComponent()))
        return w->listed();
    return -1;
}

// round 190zc-D: the detail pane's three texts (none while it is hidden) and whether a group's chip can be clicked
juce::StringArray Guide::detailsForCheck() const
{
    juce::StringArray out;
    if (auto* w = dynamic_cast<Window*> (windowContentPtr.getComponent()))
        if (const auto& d = w->detailsForCheck(); d.isVisible())
            out.addArray ({ d.whatText(), d.whenText(), d.whereText() });
    return out;
}

bool Guide::chipEnabledForCheck (int group) const
{
    if (auto* w = dynamic_cast<Window*> (windowContentPtr.getComponent()))
        if (auto* chip = w->chipForCheck (group))
            return chip->isEnabled();
    return false;
}

juce::StringArray Guide::rowMenuForCheck (int row) const
{
    if (auto* w = dynamic_cast<Window*> (windowContentPtr.getComponent()))
        return w->rowMenuForCheck (row);
    return {};
}

juce::Component* Guide::coachTargetForCheck() const { return coachShowing() ? target.getComponent() : nullptr; }
juce::Rectangle<int> Guide::ringForCheck() const { return layer != nullptr && coachShowing() ? layer->getRing() : juce::Rectangle<int>(); }
juce::Component* Guide::cardForCheck() const { return coachShowing() ? card.get() : nullptr; }
juce::Component* Guide::layerForCheck() const { return coachShowing() ? layer.get() : nullptr; }

int glyphOf (const std::string& rowId) { return (int) glyphFor (rowId); } // (round 190zp-a)
} // namespace lynx::toolsguide
