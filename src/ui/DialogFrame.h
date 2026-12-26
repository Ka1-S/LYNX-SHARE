#pragma once

#include <cmath>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/DialogRules.h"
#include "ui/Theme.h"
#include "ui/WindowHints.h"

// One dialog system for LYNX's own dialogs (round 190jp, design190ia slice 20 X-DIALOG = SG-20/21/22 + FW-17).
//
// Before it there were four dialog frames (the Setup wizard's red outline, About / Support's 3 px top strip, the Simple
// cards' red divider, the tour's red outline), three title sizes and a primary button that was sometimes the accent and
// sometimes not. Now:
//  - every LYNX-own modal is a bg2 body in a 1 px borderStrong frame with the brand's 3 px accent strip on top, a 44 px
//    title row (the title in type::title bold, centred) over a 1 px divider; a card inside the main window (Kind::overlay)
//    also gets rounded corners and a soft shadow, a top-level dialog window (Kind::window) is square;
//  - the tour's coachmark (Kind::coach) keeps its accent outline: it must stand out on the dimmed window;
//  - exactly one accent button per dialog, the Return default (SG-21);
//  - FL's confirm habits (FW-17): the file name in the sentence, in the highlight colour; the default button stands out;
//    every button has an underlined letter that presses it (FL's Y / N also answer Save / Discard).
// Header-only: Dialog is an AlertWindow (so the shot routes and modal helpers that take one keep working) that draws and
// lays itself out. Static paints only: no timer, nothing animates.
namespace lynx::ui::dialog
{
inline constexpr int titleRowHeight = 44; // the strip, the title, the divider
inline constexpr int accentStrip = 3;
// Issue #562 (round 193b): a window with the system's title bar is named there, so its content has no title row: only the
// strip at the top, then the body. (Dialog and Alert below ask for no title bar; where the window manager
// gives them one all the same, windowhints::namedBySystem, they leave their title row out too.)
inline constexpr int underBarTop = accentStrip;
inline constexpr int padding = 24;
inline constexpr int buttonHeight = 28, minButtonWidth = 76, buttonGap = 8;

enum class Kind
{
    window,  // a top-level dialog window: square corners
    overlay, // a card inside the main window: rounded, with a shadow
    coach    // the tour's coachmark: rounded, with a shadow and the accent outline (no strip)
};

// The dim behind an overlay card (the window stays faintly visible).
inline void paintDim (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (theme::colour::bg0.withAlpha (0.72f));
    g.fillRect (area);
}

// A horizontal band (the accent strip, a divider) on whole physical pixels (round 190oo, WG-22): at @150 the 3 px strip
// was 4.5 rows (4 full and one at 50 %) and the 1 px divider a full row and a faint one. The band's rows are rounded to
// whole device pixels (a 1 px hairline stays one device row per whole scale step: 1 @150, 2 @200); at a whole scale it
// is the plain fill it always was.
inline void fillBand (juce::Graphics& g, float x, float y, float width, float height)
{
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    if (scale <= 0.0f || std::abs (scale - std::round (scale)) < 0.01f)
    {
        g.fillRect (x, y, width, height);
        return;
    }
    juce::Graphics::ScopedSaveState keep (g);
    g.addTransform (juce::AffineTransform::scale (1.0f / scale)); // (device pixels from here on)
    const auto left = std::round (x * scale), right = std::round ((x + width) * scale), top = std::round (y * scale);
    g.fillRect (left, top, right - left, dialogrules::bandRows (height, scale));
}

// The frame of a dialog card at `card` (body, border, accent strip; the title row's divider when `withTitleRow`).
inline void paintFrame (juce::Graphics& g, juce::Rectangle<float> card, Kind kind, bool withTitleRow = true)
{
    using namespace theme::colour;
    const auto corner = kind == Kind::window ? 0.0f : theme::radius::lg;
    if (kind != Kind::window)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (card.translated (0.0f, 4.0f).expanded (2.0f), corner + 2.0f);
    }
    juce::Path shape;
    shape.addRoundedRectangle (card, corner);
    g.setColour (bg2);
    g.fillPath (shape);
    if (kind == Kind::coach)
    {
        g.setColour (accent.withAlpha (theme::alpha::bold));
        g.drawRoundedRectangle (card.reduced (0.5f), corner, 1.2f);
        return;
    }
    g.setColour (borderStrong);
    if (corner > 0.0f)
        g.drawRoundedRectangle (card.reduced (0.5f), corner, 1.0f);
    else
        g.drawRect (card, 1.0f);
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (shape);
    if (withTitleRow) // the divider under the title row
    {
        g.setColour (border);
        fillBand (g, card.getX() + 1.0f, std::round (card.getY()) + (float) titleRowHeight, card.getWidth() - 2.0f, 1.0f);
    }
    g.setColour (accent); // the brand's strip (Support's, now on every LYNX-own modal), over the frame's top line
    fillBand (g, card.getX(), card.getY(), card.getWidth(), (float) accentStrip);
}

// The title row of a card (below the strip, above the divider) and the area under it.
inline juce::Rectangle<int> titleRow (juce::Rectangle<int> card) { return card.withHeight (titleRowHeight).withTrimmedTop (accentStrip); }
inline juce::Rectangle<int> bodyOf (juce::Rectangle<int> card) { return card.withTrimmedTop (titleRowHeight + 1); }
// ... of a window with the system's title bar (issue #562)
inline void paintFrameUnderBar (juce::Graphics& g, juce::Rectangle<int> card) { paintFrame (g, card.toFloat(), Kind::window, false); }
inline juce::Rectangle<int> bodyUnderBar (juce::Rectangle<int> card) { return card.withTrimmedTop (underBarTop); }

inline juce::Font titleFont() { return theme::font (theme::type::title, true); }

// A title label in the title row's style.
inline void styleTitle (juce::Label& title)
{
    title.setFont (titleFont());
    title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
    title.setJustificationType (juce::Justification::centred);
    title.setMinimumHorizontalScale (1.0f);
}

inline void paintTitle (juce::Graphics& g, juce::Rectangle<int> card, const juce::String& title)
{
    g.setColour (theme::colour::textPrimary);
    g.setFont (titleFont());
    g.drawFittedText (title, titleRow (card).reduced (48, 0), juce::Justification::centred, 1, 1.0f);
}

// SG-21: one accent button per dialog, the Return default; the others are secondary (bg4).
inline void styleButton (juce::Button& b, bool primary)
{
    using namespace theme::colour;
    b.setColour (juce::TextButton::buttonColourId, primary ? accent : bg4);
    b.setColour (juce::TextButton::textColourOffId, primary ? onAccent : textPrimary);
}

// "Save changes to {0}?" with {0} in the accent (FL's confirm names the file in its highlight colour).
inline juce::AttributedString sentence (const juce::String& text, const juce::String& name, const juce::Font& font)
{
    juce::AttributedString s;
    const auto at = text.indexOf ("{0}");
    const auto plain = theme::colour::textPrimary;
    if (at < 0)
        s.append (text, font, plain);
    else
    {
        if (at > 0)
            s.append (text.substring (0, at), font, plain);
        s.append (name, font, theme::colour::accent);
        if (at + 3 < text.length())
            s.append (text.substring (at + 3), font, plain);
    }
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (2.0f);
    return s;
}

// A plain sentence (no name to highlight), wrapped by word as `sentence` wraps.
inline juce::AttributedString plainSentence (const juce::String& text)
{
    juce::AttributedString s;
    s.append (text, theme::font (theme::type::body), theme::colour::textPrimary);
    s.setWordWrap (juce::AttributedString::byWord);
    s.setLineSpacing (2.0f);
    return s;
}

// The sentence of a dialog in `area` (laid out in `layout`), after LYNX's round sign when the dialog has an icon.
inline void paintSentence (juce::Graphics& g, juce::Rectangle<int> area, const juce::TextLayout& layout, juce::MessageBoxIconType icon)
{
    if (area.isEmpty())
        return;
    auto text = area.toFloat();
    if (icon != juce::MessageBoxIconType::NoIcon)
    {
        // LYNX's round sign (as every alert of the app): ? i !
        const auto box = text.removeFromLeft (32.0f).withHeight (32.0f);
        text.removeFromLeft (14.0f);
        const auto tint = icon == juce::MessageBoxIconType::WarningIcon ? theme::colour::warning
                          : icon == juce::MessageBoxIconType::InfoIcon  ? theme::colour::info
                                                                         : theme::colour::accent;
        g.setColour (tint.withAlpha (0.16f));
        g.fillEllipse (box);
        g.setColour (tint);
        g.setFont (theme::font (theme::px (18.0f), true));
        g.drawText (icon == juce::MessageBoxIconType::QuestionIcon ? "?" : icon == juce::MessageBoxIconType::InfoIcon ? "i" : "!", box,
                    juce::Justification::centred);
        // a one-line sentence sits on the sign's middle
        if (layout.getHeight() < 32.0f)
            text = text.withTrimmedTop ((32.0f - layout.getHeight()) / 2.0f);
    }
    layout.draw (g, text);
}

// Issue #471 (round 190wm, audio2000): the keyboard way through a dialog's buttons. Tab / Shift+Tab and Right / Left move a
// focus ring along the button row (wrapping), Enter or Space presses the button with the ring. The ring shows only once
// the keyboard moved it: until then Enter presses the highlighted button as before. A text field or list with the
// keyboard focus keeps its own keys (Tab then leaves the field as JUCE does).
namespace keyring
{
// +1 / -1 for the keys that move the ring, 0 for any other
inline int step (const juce::KeyPress& key) noexcept
{
    const auto m = key.getModifiers();
    if (m.isCtrlDown() || m.isAltDown() || m.isCommandDown())
        return 0;
    if (key.getKeyCode() == juce::KeyPress::tabKey)
        return m.isShiftDown() ? -1 : 1;
    if (m.isShiftDown())
        return 0;
    if (key.getKeyCode() == juce::KeyPress::rightKey)
        return 1;
    if (key.getKeyCode() == juce::KeyPress::leftKey)
        return -1;
    return 0;
}
inline bool presses (const juce::KeyPress& key) noexcept
{
    return ! key.getModifiers().isAnyModifierKeyDown()
           && (key.getKeyCode() == juce::KeyPress::returnKey || key.getKeyCode() == juce::KeyPress::spaceKey);
}
// a part of `window` other than its buttons has the keyboard focus (a text field, a list): its keys stay its own
inline bool partHasFocus (const juce::Component& window, const std::function<bool (const juce::Component*)>& isButton)
{
    const auto* focused = juce::Component::getCurrentlyFocusedComponent();
    return focused != nullptr && focused != &window && window.isParentOf (focused) && ! isButton (focused);
}
// the next enabled button from `from` (-1: from `start`) by `delta`, wrapping; -1 when none is enabled
inline int next (const std::vector<juce::Button*>& row, int from, int start, int delta)
{
    const auto n = (int) row.size();
    if (n == 0)
        return -1;
    auto at = from >= 0 ? from : start;
    if (from < 0 && at >= 0 && at < n && row[(std::size_t) at]->isEnabled())
        return at; // (the first press shows the ring on the highlighted button)
    for (int k = 0; k < n; ++k)
    {
        at = ((at < 0 ? (delta > 0 ? -1 : 0) : at) + delta + n) % n;
        if (row[(std::size_t) at]->isEnabled())
            return at;
    }
    return -1;
}
// the ring: 2 px in the accent, 2 px outside the button
inline void paint (juce::Graphics& g, const juce::Button* b)
{
    if (b == nullptr || ! b->isVisible())
        return;
    g.setColour (theme::colour::accentHover);
    g.drawRoundedRectangle (b->getBounds().toFloat().expanded (3.0f), theme::radius::md + 3.0f, 2.0f);
}
} // namespace keyring

// A dialog button with FL's underlined access letter (the key that presses it).
class Button final : public juce::TextButton
{
public:
    Button (const juce::String& text, int resultValue) : juce::TextButton (text), result (resultValue) {}

    int result;
    int letterIndex = -1; // the underlined character of the text (-1: none)
    bool primary = false, cancels = false;
    juce::String aliases; // more letters that press it (lower case), e.g. FL's "y" for Save

    juce::juce_wchar letter() const
    {
        const auto t = getButtonText();
        return juce::isPositiveAndBelow (letterIndex, t.length()) ? juce::CharacterFunctions::toLowerCase (t[letterIndex]) : 0;
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto& lf = getLookAndFeel();
        lf.drawButtonBackground (g, *this, findColour (getToggleState() ? buttonOnColourId : buttonColourId), over, down);
        const auto font = theme::font (theme::type::body, primary);
        const auto text = getButtonText();
        const auto fg = findColour (textColourOffId).withMultipliedAlpha (isEnabled() ? 1.0f : theme::colour::disabledAlpha);
        g.setColour (fg);
        g.setFont (font);
        const auto area = getLocalBounds().reduced (8, 0);
        g.drawFittedText (text, area, juce::Justification::centred, 1, 1.0f);
        if (juce::isPositiveAndBelow (letterIndex, text.length()))
        {
            // the access letter, underlined 1 px under the baseline (whole pixels)
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (font, text, 0.0f, 0.0f);
            const auto width = glyphs.getBoundingBox (0, -1, true).getWidth();
            const auto x0 = (float) area.getX() + ((float) area.getWidth() - width) / 2.0f;
            const auto glyph = glyphs.getBoundingBox (letterIndex, 1, true);
            const auto baseline = std::round ((float) getHeight() / 2.0f + font.getAscent() / 2.0f - font.getDescent() / 4.0f) + 1.0f;
            g.fillRect (std::round (x0 + glyph.getX()), baseline, std::round (juce::jmax (4.0f, glyph.getWidth())), 1.0f);
        }
    }
};

// Issue #402 (round 190vl, yannikthegenius): a dialog window made shorter than its parts (a window manager that fits it
// to a small screen or tiles it, a resize) kept the buttons at the bottom and the text where it was: the About window's
// last lines ran under Support / OK. Now the buttons keep their own row at the bottom and, when the parts don't fit
// above it, the parts (and the sentence) move into a scrolling area between the title row and the buttons. A window of
// its full height lays out and paints exactly as before (the parts stay on the window; nothing is added).
class ContentScroll
{
public:
    // `parts`: laid out on `owner` for the full height, from `top` (under the title row) to `bottom` (after the last part's
    // gap); `limit`: where the content must end (above the button row). `paintContent` draws the window-painted content
    // (the sentence, field labels) in the owner's coordinates. Returns true when the parts scroll.
    bool fit (juce::Component& owner, const std::vector<juce::Component*>& parts, int top, int bottom, int limit,
              std::function<void (juce::Graphics&)> paintContent)
    {
        restore (owner);
        const auto area = dialogrules::scrollArea (top, bottom, limit);
        if (! area.scrolls())
            return false;
        if (viewport.getParentComponent() != &owner)
        {
            viewport.setComponentID ("dialog.scroll");
            viewport.setViewedComponent (&holder, false);
            viewport.setScrollBarsShown (true, false, true, false);
            owner.addChildComponent (viewport);
        }
        const auto x = 1; // (inside the frame's 1 px border)
        holder.offset = { x, top };
        holder.paintContent = std::move (paintContent);
        holder.setSize (juce::jmax (1, owner.getWidth() - 2 * x), area.contentHeight);
        for (auto* c : parts)
        {
            if (c == nullptr || c == &viewport)
                continue;
            moved.push_back ({ c, c->getBounds() });
            const auto keep = c->getBounds();
            holder.addChildComponent (c); // (its own visibility kept)
            c->setBounds (keep.translated (-x, -top));
        }
        viewport.setBounds (x, area.top, owner.getWidth() - 2 * x, area.height);
        viewport.setViewPosition (viewport.getViewPosition()); // (kept within the new size)
        viewport.setVisible (true);
        viewport.toBack();
        active = true;
        return true;
    }
    // the parts back on the window, where the full-height layout put them
    void restore (juce::Component& owner)
    {
        for (auto& m : moved)
            if (m.part != nullptr)
            {
                owner.addChildComponent (m.part.getComponent());
                m.part->setBounds (m.bounds);
            }
        moved.clear();
        viewport.setVisible (false);
        active = false;
    }
    ~ContentScroll() { viewport.setViewedComponent (nullptr, false); }
    bool scrolling() const noexcept { return active; }
    bool owns (const juce::Component* c) const noexcept { return c == &viewport; }
    juce::Viewport& scroller() noexcept { return viewport; }

private:
    struct Holder final : juce::Component
    {
        juce::Point<int> offset;
        std::function<void (juce::Graphics&)> paintContent;
        void paint (juce::Graphics& g) override
        {
            if (paintContent == nullptr)
                return;
            g.setOrigin (-offset);
            paintContent (g);
        }
    };
    struct Moved
    {
        juce::Component::SafePointer<juce::Component> part;
        juce::Rectangle<int> bounds;
    };
    juce::Viewport viewport;
    Holder holder;
    std::vector<Moved> moved;
    bool active = false;
};

// A LYNX dialog window. Add the buttons (and any content) then call `layout()`. `enterModalState` as for any
// AlertWindow; the modal result is the pressed button's result.
class Dialog : public juce::AlertWindow
{
public:
    Dialog (const juce::String& title, int width = 400, juce::MessageBoxIconType iconType = juce::MessageBoxIconType::NoIcon)
        : juce::AlertWindow (title, {}, iconType), dialogWidth (width), icon (iconType)
    {
    }

    void setSentence (juce::AttributedString text)
    {
        message = std::move (text);
        layout();
    }
    void setSentence (const juce::String& text)
    {
        auto s = sentence (text, {}, theme::font (theme::type::body));
        setSentence (s);
    }

    // `primary`: the accent button and the Return key; `cancels`: Escape. The access letter is the first letter of the
    // text no other button took (FL underlines one per button); `aliases` are more letters that press it.
    Button& addDialogButton (const juce::String& text, int result, bool primary = false, bool cancels = false, const juce::String& aliases = {})
    {
        auto* b = buttons.add (new Button (text, result));
        b->primary = primary;
        b->cancels = cancels;
        b->aliases = aliases.toLowerCase();
        styleButton (*b, primary);
        b->setWantsKeyboardFocus (false);
        b->onClick = [this, b] { exitModalState (b->result); };
        for (int i = 0; i < text.length(); ++i)
        {
            const auto c = juce::CharacterFunctions::toLowerCase (text[i]);
            if (! juce::CharacterFunctions::isLetterOrDigit (c))
                continue;
            auto taken = false;
            for (auto* other : buttons)
                taken = taken || (other != b && (other->letter() == c || other->aliases.containsChar (c)));
            if (! taken)
            {
                b->letterIndex = i;
                break;
            }
        }
        addAndMakeVisible (b);
        layout();
        return *b;
    }

    // a component shown under the sentence, centred (not owned); its width and height are kept
    void addContent (juce::Component& c)
    {
        contents.push_back (&c);
        addAndMakeVisible (c);
        layout();
    }

    void setButtonsCentred (bool centred)
    {
        buttonsCentred = centred;
        layout();
    }

    int numDialogButtons() const { return buttons.size(); }
    Button* dialogButton (int index) const { return buttons[index]; }
    juce::StringArray dialogButtonTexts() const
    {
        juce::StringArray texts;
        for (auto* b : buttons)
            texts.add (b->getButtonText());
        return texts;
    }
    const juce::AttributedString& sentenceText() const { return message; }

    // Sizes the window from its parts (it keeps its centre once shown).
    void layout()
    {
        // 0.1.35 (the Support window's five buttons): a button row wider than the asked width widens the window, so no
        // button is cut off at the left edge (a translation or a larger Text size can do the same)
        auto rowWidth = -buttonGap;
        for (auto* b : buttons)
            rowWidth += buttonWidthFor (*b) + buttonGap;
        const auto width = juce::jmax (dialogWidth, buttons.isEmpty() ? 0 : rowWidth + 2 * padding);
        const auto textWidth = (float) (width - 2 * padding - (hasIcon() ? 46 : 0));
        textLayout.createLayout (message, textWidth);
        auto h = headHeight() + 20;
        if (message.getNumAttributes() > 0)
            h += juce::jmax (hasIcon() ? 32 : 0, (int) std::ceil (textLayout.getHeight())) + 16;
        for (auto* c : contents)
            h += c->getHeight() + 12;
        if (! buttons.isEmpty())
            h += 8 + buttonHeight;
        h += 20;
        // (issue #402, round 190vl: as the Alert below and JUCE's own, never taller than the screen; the parts scroll)
        if (getParentComponent() == nullptr && getParentHeight() > 200)
            h = juce::jmin (h, getParentHeight() - 50);
        if (isVisible())
            setBounds (getBounds().withSizeKeepingCentre (width, h));
        else
            centreAroundComponent (nullptr, width, h);
        resized();
    }

    void resized() override
    {
        scroll.restore (*this); // (issue #402: the full-height layout first)
        auto r = getLocalBounds().withTrimmedTop (headHeight()).reduced (padding, 0);
        r.removeFromTop (20);
        textArea = {};
        if (message.getNumAttributes() > 0)
        {
            const auto h = juce::jmax (hasIcon() ? 32 : 0, (int) std::ceil (textLayout.getHeight()));
            textArea = r.removeFromTop (h);
            r.removeFromTop (16);
        }
        for (auto* c : contents)
        {
            c->setTopLeftPosition ((getWidth() - c->getWidth()) / 2, r.getY());
            r.removeFromTop (c->getHeight() + 12);
        }
        // the buttons: FL's row at the bottom right (centred when asked), in the order they were added
        auto row = getLocalBounds().removeFromBottom (20 + buttonHeight).withTrimmedBottom (20).reduced (padding, 0);
        auto total = -buttonGap;
        for (auto* b : buttons)
        {
            b->setSize (buttonWidthFor (*b), buttonHeight);
            total += b->getWidth() + buttonGap;
        }
        auto x = buttonsCentred ? row.getX() + (row.getWidth() - total) / 2 : row.getRight() - total;
        for (auto* b : buttons)
        {
            b->setTopLeftPosition (x, row.getY());
            x += b->getWidth() + buttonGap;
        }
        // issue #402 (round 190vl): shorter than its parts, the sentence and the parts scroll above the button row
        const auto top = headHeight();
        const auto limit = buttons.isEmpty() ? getHeight() - 20 : row.getY() - 8;
        scroll.fit (*this, contents, top, r.getY(), limit, [this] (juce::Graphics& g) { paintSentence (g, textArea, textLayout, icon); });
    }

    void paint (juce::Graphics& g) override
    {
        paintFrame (g, getLocalBounds().toFloat(), Kind::window, ! windowhints::namedBySystem (*this));
        if (! windowhints::namedBySystem (*this)) // (issue #562: the system's title bar has the name then)
            paintTitle (g, getLocalBounds(), getName());
        if (! scroll.scrolling())
            paintSentence (g, textArea, textLayout, icon);
    }
    // what is above the body: the title row and its divider; only the strip under a system title bar (issue #562)
    int headHeight() const { return windowhints::namedBySystem (*this) ? underBarTop : titleRowHeight + 1; }
    bool contentScrolls() const noexcept { return scroll.scrolling(); } // (issue #402: the parts are in the scrolling area)
    juce::Viewport& contentScroller() noexcept { return scroll.scroller(); }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto press = [this] (Button* b) {
            if (b == nullptr || ! b->isEnabled())
                return false;
            b->triggerClick();
            return true;
        };
        // issue #471 (round 190wm): Tab / arrows move the focus ring, Enter / Space press the button that has it
        if (! keyring::partHasFocus (*this, [this] (const juce::Component* c) { return buttons.contains (dynamic_cast<Button*> (const_cast<juce::Component*> (c))); }))
        {
            std::vector<juce::Button*> row (buttons.begin(), buttons.end());
            if (const auto delta = keyring::step (key); delta != 0 && ! row.empty())
            {
                int start = 0;
                for (int i = 0; i < buttons.size(); ++i)
                    if (buttons[i]->primary)
                        start = i;
                ringAt = keyring::next (row, ringAt, start, delta);
                repaint();
                return true;
            }
            if (ringAt >= 0 && ringAt < buttons.size() && keyring::presses (key))
                return press (buttons[ringAt]);
        }
        if (key == juce::KeyPress::returnKey)
            for (auto* b : buttons)
                if (b->primary)
                    return press (b);
        if (key == juce::KeyPress::escapeKey)
        {
            for (auto* b : buttons)
                if (b->cancels)
                    return press (b);
            exitModalState (0);
            return true;
        }
        if (! key.getModifiers().isAnyModifierKeyDown() || key.getModifiers().isShiftDown())
            if (const auto c = juce::CharacterFunctions::toLowerCase (key.getTextCharacter()); c != 0)
                for (auto* b : buttons)
                    if (b->letter() == c || b->aliases.containsChar (c))
                        return press (b);
        return juce::AlertWindow::keyPressed (key);
    }

    // Round 190xm (issue #499, Linux): a dialog window on the desktop gets its window hints (transient for the main
    // window, the dialog type, its size) before it is shown, so a tiling window manager floats it (ui/WindowHints.h)
    void setVisible (bool shouldBeVisible) override
    {
        if (shouldBeVisible && ! isVisible() && isOnDesktop())
            windowhints::prepare (*this);
        const auto shown = shouldBeVisible && ! isVisible();
        juce::AlertWindow::setVisible (shouldBeVisible);
        if (shown) // (issue #562: a title bar the window manager put there all the same; before the first paint)
            windowhints::checkFrame (*this);
    }

    void lookAndFeelChanged() override
    {
        juce::AlertWindow::lookAndFeelChanged(); // (JUCE's own layout sizes the window: ours follows)
        if (dialogWidth > 0)
            layout();
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        if (ringAt >= 0 && ringAt < buttons.size()) // (issue #471: the keyboard's focus ring)
            keyring::paint (g, buttons[ringAt]);
    }
    int focusRingIndex() const noexcept { return ringAt; } // (issue #471, checks: -1 = no ring)

private:
    bool hasIcon() const { return icon != juce::MessageBoxIconType::NoIcon; }
    int ringAt = -1; // (issue #471, round 190wm: the button with the keyboard's focus ring, -1 = none yet)

    int buttonWidthFor (Button& b) const
    {
        const auto text = juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body, b.primary), b.getButtonText());
        return juce::jmax (minButtonWidth, (int) std::ceil (text) + 32);
    }

    int dialogWidth = 0;
    juce::MessageBoxIconType icon;
    juce::AttributedString message;
    juce::TextLayout textLayout;
    juce::Rectangle<int> textArea;
    juce::OwnedArray<Button> buttons;
    std::vector<juce::Component*> contents;
    bool buttonsCentred = false;
    ContentScroll scroll; // (issue #402, round 190vl; declared last: destroyed first, its parts go back to the window)
};

// A LYNX dialog made of JUCE's AlertWindow parts (round 190oo, design review 2 WG-6): the windows built with addButton /
// addTextEditor / addComboBox / addCustomComponent, and JUCE's own message boxes (showMessageBoxAsync, showOkCancelBox,
// showAsync: theme::LookAndFeel::createAlertWindow makes them as one), on the one dialog frame: the strip and the 44 px
// title row, the sentence after the round sign, the parts one under the other (centred; a field as wide as the
// sentence, its label above it), the buttons at the bottom right, exactly one in the accent: the Return one (in a box
// without a Return button, the first one: the keyboard focus and so Return go there, as in JUCE's own layout).
// The AlertWindow API stays as it was (getTextEditorContents, getButton, every button's shortcuts and result).
// The add* calls and setMessage below hide AlertWindow's own (they also lay the window out again): call them on the Alert
// or its subclass. Order::lynx puts the other buttons first, then the Escape one (Cancel), the Return one (the primary)
// at the far right; Order::asAdded keeps the order the buttons were added in (FL's message windows: Yes | No).
class Alert : public juce::AlertWindow
{
public:
    enum class Order
    {
        lynx,
        asAdded
    };

    Alert (const juce::String& title, const juce::String& message, juce::MessageBoxIconType iconType = juce::MessageBoxIconType::NoIcon,
           juce::Component* associated = nullptr, int width = 460)
        : juce::AlertWindow (title, message, iconType, associated), icon (iconType), around (associated), minWidth (width)
    {
        if (message.trim().isNotEmpty())
        {
            sentenceText = plainSentence (message);
            sentenceSource = message;
        }
        ready = true;
        relayout();
    }

    void setButtonOrder (Order o)
    {
        order = o;
        relayout();
    }
    void setMinimumWidth (int width)
    {
        minWidth = width;
        relayout();
    }
    void setSentence (juce::AttributedString text)
    {
        sentenceText = std::move (text);
        relayout();
    }
    void setMessage (const juce::String& text)
    {
        juce::AlertWindow::setMessage (text);
        sentenceSource = text;
        setSentence (text.trim().isNotEmpty() ? plainSentence (text) : juce::AttributedString());
    }

    void addButton (const juce::String& name, int returnValue, const juce::KeyPress& key1 = juce::KeyPress(), const juce::KeyPress& key2 = juce::KeyPress())
    {
        juce::AlertWindow::addButton (name, returnValue, key1, key2);
        relayout();
    }
    void addTextEditor (const juce::String& name, const juce::String& initialContents, const juce::String& onScreenLabel = {}, bool isPasswordBox = false)
    {
        adding ([&] {
            juce::AlertWindow::addTextEditor (name, initialContents, {}, isPasswordBox); // (the frame draws the label)
            if (auto* e = getTextEditor (name))
                fields.push_back ({ e, onScreenLabel });
        });
    }
    void addComboBox (const juce::String& name, const juce::StringArray& items, const juce::String& onScreenLabel = {})
    {
        adding ([&] {
            juce::AlertWindow::addComboBox (name, items, {});
            if (auto* c = getComboBoxComponent (name))
                fields.push_back ({ c, onScreenLabel });
        });
    }
    void addCustomComponent (juce::Component* component)
    {
        adding ([&] { juce::AlertWindow::addCustomComponent (component); });
    }
    // Round 190zg-c (audit K-errors 992535): a "Help" link at the left of the button row that opens `url` (a wiki page
    // about this message) and leaves the box open; `open` opens the link (ui/OpenLink.h's openWebLink, given by the caller
    // so this header needs no network code)
    void addHelpLink (const juce::String& caption, const juce::String& tooltip, std::function<void()> open)
    {
        helpLink = std::make_unique<juce::TextButton> (caption);
        helpLink->setComponentID ("dialog.help");
        helpLink->setTooltip (tooltip);
        helpLink->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        helpLink->setColour (juce::TextButton::textColourOffId, theme::colour::info);
        helpLink->onClick = std::move (open);
        helpLink->setWantsKeyboardFocus (true);
        addAndMakeVisible (*helpLink);
        relayout();
    }
    juce::Button* helpLinkForChecks() const noexcept { return helpLink.get(); }

    // Sizes and places everything (it keeps its centre once shown). The add* calls do it; call it after resizing a part.
    void relayout()
    {
        if (! ready)
            return;
        scroll.restore (*this); // (issue #402, round 190vl: the parts back on the window for the full-height layout)
        std::vector<juce::Component*> parts;
        juce::Component* accessLabel = nullptr;
        for (auto* c : getChildren())
        {
            if (isAlertButton (c) || scroll.owns (c) || c == helpLink.get())
                continue;
            if (dynamic_cast<juce::Label*> (c) != nullptr && ! isCustom (c))
                accessLabel = c; // (AlertWindow's invisible message label, for screen readers)
            else
                parts.push_back (c);
        }

        // the buttons: their order, their look, their size
        int primaryIndex = -1, cancelIndex = -1;
        for (int i = 0; i < getNumButtons(); ++i)
            if (auto* b = getButton (i))
            {
                if (primaryIndex < 0 && b->isRegisteredForShortcut (juce::KeyPress (juce::KeyPress::returnKey)))
                    primaryIndex = i;
                else if (cancelIndex < 0 && b->isRegisteredForShortcut (juce::KeyPress (juce::KeyPress::escapeKey)))
                    cancelIndex = i;
            }
        primaryIndex = dialogrules::primaryButton (getNumButtons(), primaryIndex, cancelIndex);
        auto* primary = primaryIndex >= 0 ? getButton (primaryIndex) : nullptr;
        // the keyboard focus goes where JUCE's own layout sent it, whatever the order on screen: the first button added
        // first (it took Return in the boxes without a Return button), then the others in the order they were added
        for (int i = 0; i < getNumButtons(); ++i)
            if (auto* b = getButton (i))
                b->setExplicitFocusOrder (i + 1);
        std::vector<juce::Button*> row;
        for (const auto i : dialogrules::buttonOrder (getNumButtons(), primaryIndex, cancelIndex, order == Order::asAdded))
            if (auto* b = getButton (i))
                row.push_back (b);
        auto width = minWidth;
        auto rowWidth = -buttonGap;
        for (auto* b : row)
        {
            styleButton (*b, b == primary);
            const auto text = juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body), b->getButtonText());
            b->setSize (juce::jmax (minButtonWidth, (int) std::ceil (text) + 32), buttonHeight);
            rowWidth += b->getWidth() + buttonGap;
        }
        if (helpLink != nullptr) // (round 190zg-c: the Help link at the row's left)
        {
            helpLink->setSize ((int) std::ceil (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body), helpLink->getButtonText())) + 16, buttonHeight);
            rowWidth += helpLink->getWidth() + buttonGap;
        }
        width = juce::jmax (width, rowWidth + 2 * padding);
        // round 190zp-a (190zg's note, ru "Не удалось экспортировать: причина указана ниже..."): the title row's text whole,
        // the window up to 720 px wide for it (paintTitle keeps 48 px clear on each side)
        width = juce::jmax (width, juce::jmin (720, (int) std::ceil (juce::GlyphArrangement::getStringWidth (titleFont(), getName())) + 2 * 48 + 4));
        for (auto* c : parts)
            if (! isField (c))
                width = juce::jmax (width, c->getWidth() + 2 * padding);
        const auto sign = icon != juce::MessageBoxIconType::NoIcon;
        if (sentenceText.getNumAttributes() > 0 && sentenceSource.isNotEmpty())
        {
            // a word the text width can't hold (a file path) widens the window, up to 720 px, as JUCE's own grew
            float widest = 0.0f;
            for (const auto& word : juce::StringArray::fromTokens (sentenceSource, " \t\r\n", {}))
                widest = juce::jmax (widest, juce::GlyphArrangement::getStringWidth (theme::font (theme::type::body), word));
            width = juce::jmax (width, juce::jmin (720, (int) std::ceil (widest) + 4 + 2 * padding + (sign ? 46 : 0)));
        }

        // top to bottom: the title row, the sentence, the parts, the buttons
        const auto inner = width - 2 * padding;
        auto y = headHeight() + 20;
        textArea = {};
        if (sentenceText.getNumAttributes() > 0)
        {
            textLayout.createLayout (sentenceText, (float) (inner - (sign ? 46 : 0)));
            const auto h = juce::jmax (sign ? 32 : 0, (int) std::ceil (textLayout.getHeight()));
            textArea = { padding, y, inner, h };
            y += h + 16;
        }
        if (accessLabel != nullptr)
            accessLabel->setBounds (textArea);
        for (auto* c : parts)
        {
            if (labelOf (c).isNotEmpty() || (isCustom (c) && c->getName().isNotEmpty()))
                y += 18;
            if (isField (c))
            {
                c->setBounds (padding, y, inner, 26);
                y += 26 + 10;
            }
            else
            {
                c->setTopLeftPosition ((width - c->getWidth()) / 2, y);
                y += c->getHeight() + 10;
            }
        }
        y += parts.empty() ? 8 : 10;
        if (! row.empty())
            y += buttonHeight;
        y += 20;
        // (as JUCE's own: never taller than the screen; the buttons stay at the bottom; issue #402: the parts scroll)
        auto height = y;
        if (getParentComponent() == nullptr && getParentHeight() > 200)
            height = juce::jmin (height, getParentHeight() - 50);

        buttonRow = row;
        scrollParts = parts;
        contentBottom = y - 20 - (row.empty() ? 0 : buttonHeight) - 8; // (where the parts end, their last gap included)
        laidOut = true;
        if (isVisible())
            setBounds (getBounds().withSizeKeepingCentre (width, height));
        else
            centreAroundComponent (around, width, height);
        placeButtonsAndScroll();
        repaint();
    }

    // issue #402 (round 190vl): a window manager's resize keeps the button row at the bottom and scrolls the parts
    void resized() override
    {
        if (ready && laidOut)
            placeButtonsAndScroll();
    }
    // what is above the body: the title row and its divider; only the strip under a system title bar (issue #562)
    int headHeight() const { return windowhints::namedBySystem (*this) ? underBarTop : titleRowHeight + 1; }
    bool contentScrolls() const noexcept { return scroll.scrolling(); }
    juce::Viewport& contentScroller() noexcept { return scroll.scroller(); }

    void paint (juce::Graphics& g) override
    {
        paintFrame (g, getLocalBounds().toFloat(), Kind::window, ! windowhints::namedBySystem (*this));
        if (! windowhints::namedBySystem (*this)) // (issue #562: the system's title bar has the name then)
            paintTitle (g, getLocalBounds(), getName());
        if (! scroll.scrolling())
            paintContent (g, {});
    }

    // the sentence and the labels above the fields (and above a named part, as AlertWindow draws them); `partsOffset`: where
    // the parts' parent is in the window's coordinates (the scrolling area's content while the parts scroll)
    void paintContent (juce::Graphics& g, juce::Point<int> partsOffset)
    {
        paintSentence (g, textArea, textLayout, icon);
        g.setColour (theme::colour::textSecondary);
        g.setFont (theme::font (theme::type::small));
        for (const auto& f : fields)
            if (f.label.isNotEmpty() && f.part->isVisible())
                g.drawFittedText (f.label, partsOffset.x + f.part->getX(), partsOffset.y + f.part->getY() - 17, f.part->getWidth(), 15, juce::Justification::centredLeft, 1);
        for (int i = 0; i < getNumCustomComponents(); ++i)
            if (auto* c = getCustomComponent (i); c != nullptr && c->isVisible() && c->getName().isNotEmpty())
                g.drawFittedText (c->getName(), partsOffset.x + c->getX(), partsOffset.y + c->getY() - 17, c->getWidth(), 15, juce::Justification::centredLeft, 1);
    }

    // Round 190xm (issue #499, Linux): a dialog window on the desktop gets its window hints (transient for the main
    // window, the dialog type, its size) before it is shown, so a tiling window manager floats it (ui/WindowHints.h)
    void setVisible (bool shouldBeVisible) override
    {
        if (shouldBeVisible && ! isVisible() && isOnDesktop())
            windowhints::prepare (*this);
        const auto shown = shouldBeVisible && ! isVisible();
        juce::AlertWindow::setVisible (shouldBeVisible);
        if (shown) // (issue #562: a title bar the window manager put there all the same; before the first paint)
            windowhints::checkFrame (*this);
    }

    void lookAndFeelChanged() override
    {
        juce::AlertWindow::lookAndFeelChanged(); // (JUCE's own layout sizes the window: ours follows)
        relayout();
    }

    // issue #471 (round 190wm): Tab / arrows move a focus ring along the button row (in its order on screen), Enter / Space
    // press the button that has it; until the keyboard moves it Enter does what it did
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (! keyring::partHasFocus (*this, [this] (const juce::Component* c) { return isAlertButton (c); }))
        {
            if (const auto delta = keyring::step (key); delta != 0 && ! buttonRow.empty())
            {
                int start = 0;
                for (int i = 0; i < (int) buttonRow.size(); ++i)
                    if (buttonRow[(std::size_t) i]->isRegisteredForShortcut (juce::KeyPress (juce::KeyPress::returnKey))
                        || buttonRow[(std::size_t) i]->hasKeyboardFocus (false))
                        start = i;
                ringAt = keyring::next (buttonRow, ringAt, start, delta);
                if (ringAt >= 0 && buttonRow[(std::size_t) ringAt]->getWantsKeyboardFocus())
                    buttonRow[(std::size_t) ringAt]->grabKeyboardFocus();
                repaint();
                return true;
            }
            if (ringAt >= 0 && ringAt < (int) buttonRow.size() && keyring::presses (key) && buttonRow[(std::size_t) ringAt]->isEnabled())
            {
                buttonRow[(std::size_t) ringAt]->triggerClick();
                return true;
            }
        }
        return juce::AlertWindow::keyPressed (key);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (ringAt >= 0 && ringAt < (int) buttonRow.size())
            keyring::paint (g, buttonRow[(std::size_t) ringAt]);
    }
    int focusRingIndex() const noexcept { return ringAt; } // (issue #471, checks: -1 = no ring; an index of the row on screen)
    const std::vector<juce::Button*>& buttonsOnScreen() const noexcept { return buttonRow; }

private:
    int ringAt = -1; // (issue #471, round 190wm)
    struct Field
    {
        juce::Component* part;
        juce::String label;
    };

    // Round 193b: the parts stay in the order they were added. JUCE's add* sizes the window for its own layout, which is
    // shorter than this one: resized() then moved the parts known so far to the scrolling area and back behind the new one
    // (the rename windows' hint about the colours stood above the name)
    template <typename Add>
    void adding (Add&& add)
    {
        scroll.restore (*this);
        const auto was = std::exchange (ready, false);
        add();
        ready = was;
        relayout();
    }

    void placeButtonsAndScroll()
    {
        const auto height = getHeight();
        auto x = getWidth() - padding;
        for (auto it = buttonRow.rbegin(); it != buttonRow.rend(); ++it)
        {
            x -= (*it)->getWidth();
            (*it)->setTopLeftPosition (x, height - 20 - buttonHeight);
            x -= buttonGap;
        }
        if (helpLink != nullptr)
            helpLink->setTopLeftPosition (padding - 8, height - 20 - buttonHeight);
        const auto limit = buttonRow.empty() && helpLink == nullptr ? height - 20 : height - 20 - buttonHeight - 8;
        scroll.fit (*this, scrollParts, headHeight(), contentBottom, limit, [this] (juce::Graphics& g) {
            paintContent (g, { 1, headHeight() }); // (the parts are in the scrolling area's content: x 1, y under the title row)
        });
    }

    bool isAlertButton (const juce::Component* c) const
    {
        for (int i = 0; i < getNumButtons(); ++i)
            if (getButton (i) == c)
                return true;
        return false;
    }
    bool isCustom (const juce::Component* c) const
    {
        for (int i = 0; i < getNumCustomComponents(); ++i)
            if (getCustomComponent (i) == c)
                return true;
        return false;
    }
    bool isField (const juce::Component* c) const
    {
        for (const auto& f : fields)
            if (f.part == c)
                return true;
        return false;
    }
    juce::String labelOf (const juce::Component* c) const
    {
        for (const auto& f : fields)
            if (f.part == c)
                return f.label;
        return {};
    }

    juce::MessageBoxIconType icon;
    juce::Component* around;
    int minWidth;
    Order order = Order::lynx;
    bool ready = false;
    juce::AttributedString sentenceText;
    juce::String sentenceSource; // (the plain text of a sentence made from a string: its longest word sizes the window)
    juce::TextLayout textLayout;
    juce::Rectangle<int> textArea;
    std::vector<Field> fields;
    std::vector<juce::Button*> buttonRow;      // (issue #402, round 190vl: the row relayout ordered, kept for a resize)
    std::vector<juce::Component*> scrollParts; // (the parts relayout placed)
    int contentBottom = 0;
    bool laidOut = false;
    std::unique_ptr<juce::TextButton> helpLink; // (round 190zg-c)
    ContentScroll scroll; // (declared last: destroyed first, its parts go back to the window)
};
} // namespace lynx::ui::dialog
