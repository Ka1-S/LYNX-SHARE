#pragma once

// FL's in-place type-in (TNameEditForm): a text box with a hint row "✓ ✕ <caption>" under it, over the window it was
// asked in. Round 174d made it for the video player's times; round 190ri shares it for the values asked from a menu
// (Transpose...).

#include <functional>
#include <memory>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/Theme.h"

namespace lynx::ui
{
// ---------------------------------------------------------------------------------------------------------------
// FL's in-place type-in (round 174d, FL 2026 on screen): a right click on a time opens a text box over the panel's
// left edge, prefilled with the label's text (selected), and under it a hint row "✓ ✕ <caption>". Enter or ✓ accepts;
// Esc, ✕ or a click elsewhere cancels.
class InlineTypeIn final : public juce::Component, private juce::FocusChangeListener, private juce::Timer
{
public:
    InlineTypeIn (const juce::String& text, const juce::String& caption) : hint (caption)
    {
        editor.setFont (theme::font (theme::type::display));
        editor.setText (text, false);
        editor.setColour (juce::TextEditor::backgroundColourId, theme::colour::bg0);
        editor.setColour (juce::TextEditor::textColourId, theme::colour::textPrimary);
        editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        editor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        editor.setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff1e6fd9));
        editor.setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
        editor.setIndents (4, 2);
        editor.onReturnKey = [this] { finish (true); };
        editor.onEscapeKey = [this] { finish (false); };
        addAndMakeVisible (editor);
        setMouseClickGrabsKeyboardFocus (false); // (a click on ✓ / ✕ must not take the focus from the box first)
        juce::Desktop::getInstance().addFocusChangeListener (this);
        juce::Desktop::getInstance().addGlobalMouseListener (&outside);
    }
    ~InlineTypeIn() override
    {
        juce::Desktop::getInstance().removeGlobalMouseListener (&outside);
        juce::Desktop::getInstance().removeFocusChangeListener (this);
    }

    static constexpr int boxHeight = 28, hintHeight = 22;

    // (round 190ri) what may be typed: at most `maxLength` characters of `allowed` (empty: any)
    void restrict (int maxLength, const juce::String& allowed) { editor.setInputRestrictions (maxLength, allowed); }

    void start()
    {
        editor.grabKeyboardFocus();
        editor.selectAll();
        // Issue #505 (round 190yr): on Linux the window a menu was picked in often gets the keyboard back only after the
        // box opened (X11 confirms the focus later, and JUCE then hands it to the component that had it before the menu):
        // the box saw that focus change as "a click elsewhere" and closed at once, so Transpose... showed nothing. Until
        // its text box has held the focus once, the box takes it back (for at most a second) instead of closing.
        opened = juce::Time::getMillisecondCounter();
        startTimer (50);
    }

    void resized() override { editor.setBounds (0, 0, getWidth(), boxHeight); }

    // (rollup 0.1.33 step 26) answered or cancelled already (a check's report says which, when an answer did not arrive)
    bool isFinished() const noexcept { return done; }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().withTrimmedTop (boxHeight).toFloat();
        g.setColour (theme::colour::bg0.withAlpha (0.92f));
        g.fillRect (r);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textSecondary);
        g.drawText (juce::String::fromUTF8 ("\xe2\x9c\x93"), tickArea().toFloat(), juce::Justification::centred);
        g.drawText (juce::String::fromUTF8 ("\xe2\x9c\x95"), crossArea().toFloat(), juce::Justification::centred);
        g.drawText (hint, r.withTrimmedLeft ((float) crossArea().getRight() + 8.0f), juce::Justification::centredLeft, true);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (tickArea().contains (e.getPosition()))
            finish (true);
        else if (crossArea().contains (e.getPosition()))
            finish (false);
    }

private:
    juce::Rectangle<int> tickArea() const { return { 4, boxHeight, 18, hintHeight }; }
    juce::Rectangle<int> crossArea() const { return { 22, boxHeight, 18, hintHeight }; }

    bool settling() const noexcept { return ! hadFocus && juce::Time::getMillisecondCounter() - opened < settleMs; }

    void timerCallback() override
    {
        if (done || ! isShowing())
        {
            stopTimer();
            return;
        }
        if (editor.hasKeyboardFocus (false))
            hadFocus = true;
        if (hadFocus || ! settling())
            stopTimer();
        else
            editor.grabKeyboardFocus(); // (the window got the focus back late: give it to the box)
    }

    void globalFocusChanged (juce::Component* focused) override
    {
        if (focused == &editor || focused == this)
        {
            hadFocus = true;
            return;
        }
        // (#505) nothing focused = the window itself lost the keyboard (another window, a closing menu): the box stays,
        // and JUCE gives its text box the focus back when the window is active again
        if (focused == nullptr || done)
            return;
        if (settling())
        {
            juce::Component::SafePointer<juce::TextEditor> safe (&editor);
            juce::MessageManager::callAsync ([safe] {
                if (safe != nullptr && safe->isShowing())
                    safe->grabKeyboardFocus();
            });
            return;
        }
        finish (false);
    }

    // (#505) FL's "a click elsewhere cancels", also on the parts that take no keyboard focus (they left the box open)
    void outsideMouseDown (const juce::MouseEvent& e)
    {
        if (done || ! isShowing() || e.eventComponent == nullptr)
            return;
        if (e.eventComponent == this || isParentOf (e.eventComponent))
            return;
        if (getScreenBounds().contains (e.getScreenPosition()))
            return;
        finish (false);
    }

    void finish (bool ok)
    {
        if (done)
            return;
        done = true;
        if (onDone)
            onDone (ok, editor.getText()); // (the owner removes this box asynchronously)
    }

public:
    std::function<void (bool ok, const juce::String& text)> onDone;

private:
    juce::TextEditor editor;
    juce::String hint;
    bool done = false;
    bool hadFocus = false;              // (#505) its text box has held the keyboard focus once
    juce::uint32 opened = 0;            // (#505) when start() ran
    static constexpr juce::uint32 settleMs = 1000;
    struct OutsideClicks final : juce::MouseListener
    {
        explicit OutsideClicks (InlineTypeIn& o) : owner (o) {}
        void mouseDown (const juce::MouseEvent& e) override { owner.outsideMouseDown (e); }
        InlineTypeIn& owner;
    } outside { *this };
};

// Round 190ri (FL 2026 live, Patterns › Transpose...: FL's TNameEditForm "Semitones" at 39,190-241,241 with the mouse at
// 231,231; the F2 name box the same way): the box over the window under the mouse, its bottom-right corner 10 px past the
// mouse, kept inside the window. `accept` gets the text on Enter or ✓; Esc, ✕ or a click elsewhere cancel. One at a time.
struct InlineTypeInHolder final : juce::DeletedAtShutdown
{
    std::unique_ptr<InlineTypeIn> box;
    static InlineTypeInHolder& get()
    {
        static InlineTypeInHolder* holder = nullptr;
        if (holder == nullptr)
            holder = new InlineTypeInHolder();
        return *holder;
    }
};

// `over` (round 190tc, FL's slot "Plugin name" box): a screen area the box's top-left takes instead of the mouse's place
inline InlineTypeIn* openInlineTypeIn (const juce::String& text, const juce::String& caption, std::function<void (const juce::String&)> accept,
                                       int width = 202, juce::Component* host = nullptr, std::optional<juce::Point<int>> over = std::nullopt)
{
    auto& holder = InlineTypeInHolder::get();
    if (holder.box != nullptr && holder.box->isShowing())
        return holder.box.get();
    const auto mouse = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
    if (host == nullptr)
        if (auto* under = juce::Desktop::getInstance().findComponentAt (mouse))
            host = under->getTopLevelComponent();
    if (host == nullptr && juce::TopLevelWindow::getNumTopLevelWindows() > 0)
        host = juce::TopLevelWindow::getTopLevelWindow (0);
    if (host == nullptr)
        return nullptr;
    // (round 192b) who had the keyboard: it goes back there after Return and Esc. In a docked panel (Windows: a native window
    // of its own) it went to the panel's first button instead, in the Mixer "add a track": one more Return pressed that
    juce::Component::SafePointer<juce::Component> before (juce::Component::getCurrentlyFocusedComponent());
    if (dynamic_cast<juce::TextInputTarget*> (before.getComponent()) != nullptr)
        before = nullptr;
    holder.box = std::make_unique<InlineTypeIn> (text, caption);
    auto* box = holder.box.get();
    box->onDone = [box, before, accept = std::move (accept)] (bool ok, const juce::String& typed) {
        juce::MessageManager::callAsync ([box, before, ok, typed, accept] {
            auto& h = InlineTypeInHolder::get();
            if (h.box.get() == box)
            {
                const auto hadKeys = box->hasKeyboardFocus (true); // (not after a click elsewhere: what was clicked has it)
                h.box.reset();
                if (hadKeys && before != nullptr && before->isShowing())
                    before->grabKeyboardFocus();
            }
            if (ok && accept)
                accept (typed);
        });
    };
    const auto at = host->getLocalPoint (nullptr, mouse);
    const auto height = InlineTypeIn::boxHeight + InlineTypeIn::hintHeight;
    if (over.has_value())
        box->setBounds (juce::Rectangle<int> (host->getLocalPoint (nullptr, *over).x, host->getLocalPoint (nullptr, *over).y, width, height)
                            .constrainedWithin (host->getLocalBounds()));
    else
        box->setBounds (juce::Rectangle<int> (at.x + 10 - width, at.y + 10 - height, width, height).constrainedWithin (host->getLocalBounds()));
    host->addAndMakeVisible (*box);
    box->toFront (false);
    box->start();
    return box;
}
} // namespace lynx::ui
