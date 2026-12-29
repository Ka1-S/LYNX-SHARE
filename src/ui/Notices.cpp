#include "ui/Notices.h"

#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/OpenLink.h"
#include "ui/Onboarding.h"
#include "ui/Theme.h"
#include "ui/WaitClick.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace lynx::ui
{
namespace
{
class NoticeCard final : public juce::Component,
                         private juce::Timer
{
public:
    std::function<void (NoticeCard&)> closed;

    explicit NoticeCard (Notice n) : notice (std::move (n))
    {
        setComponentID ("notice");
        closeButton.setComponentID ("notice.close");
        closeButton.setTooltip (tr ("Close"));
        closeButton.onClick = [this] {
            const auto fn = notice.dismissed;
            close();
            if (fn)
                fn();
        };
        closeButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        closeButton.setColour (juce::TextButton::textColourOffId, theme::colour::textSecondary);
        addAndMakeVisible (closeButton);
        if (notice.actionText.isNotEmpty() && notice.action)
        {
            actionButton.setButtonText (notice.actionText);
            actionButton.setComponentID ("notice.action");
            actionButton.setColour (juce::TextButton::buttonColourId, theme::colour::bg5); // (a raised button on the card)
            actionButton.onClick = [this] {
                auto fn = notice.action;
                close();
                if (fn)
                    fn();
            };
            addAndMakeVisible (actionButton);
        }
        if (notice.secondText.isNotEmpty() && notice.second) // (round 191u: a quiet second button)
        {
            secondButton.setButtonText (notice.secondText);
            secondButton.setComponentID ("notice.second");
            secondButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
            secondButton.setColour (juce::TextButton::textColourOffId, theme::colour::textSecondary);
            secondButton.onClick = [this] {
                auto fn = notice.second;
                close();
                if (fn)
                    fn();
            };
            addAndMakeVisible (secondButton);
        }
        // round 190zg-c (K-errors 992535): a Help link to the wiki page about it, when there is one
        if (notice.help.isEmpty())
            notice.help = helpPageFor (notice.id);
        if (notice.help.isNotEmpty())
        {
            helpButton.setButtonText (tr ("Help"));
            helpButton.setComponentID ("notice.help");
            helpButton.setTooltip (tr ("Open the wiki page"));
            helpButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
            helpButton.setColour (juce::TextButton::textColourOffId, theme::colour::info);
            helpButton.onClick = [page = notice.help] { lynx::openWebLink (wikiUrl (page)); };
            addAndMakeVisible (helpButton);
        }
        setSize (width, idealHeight());
        restart();
    }

    ~NoticeCard() override { stopTimer(); }

    static constexpr int width = 380;
    const Notice& getNotice() const noexcept { return notice; }

    int idealHeight() const
    {
        auto h = 14 + textHeight (notice.text, theme::font (theme::type::body, true));
        if (notice.detail.isNotEmpty())
            h += 3 + textHeight (notice.detail, theme::font (theme::type::small));
        if (actionButton.isVisible() || helpButton.isVisible() || secondButton.isVisible())
            h += 8 + 24 + (secondRow() ? 28 : 0);
        return juce::jmax (44, h + 12);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme::colour;
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colours::black.withAlpha (0.35f)); // (a soft shadow, drawn: no effect component)
        g.fillRoundedRectangle (b.translated (0.0f, 2.0f), theme::radius::lg);
        g.setColour (bg3);
        g.fillRoundedRectangle (b, theme::radius::lg);
        g.setColour (borderStrong);
        g.drawRoundedRectangle (b, theme::radius::lg, 1.0f);
        g.setColour (stripe());
        g.fillRoundedRectangle (b.withWidth (4.0f).reduced (0.0f, 6.0f).translated (6.0f, 0.0f), 2.0f);
        auto r = textArea();
        g.setColour (textPrimary);
        g.setFont (theme::font (theme::type::body, true));
        const auto th = textHeight (notice.text, g.getCurrentFont());
        g.drawFittedText (notice.text, r.removeFromTop (th), juce::Justification::topLeft, 3, 1.0f);
        if (notice.detail.isNotEmpty())
        {
            r.removeFromTop (3);
            g.setColour (textSecondary);
            g.setFont (theme::font (theme::type::small));
            g.drawFittedText (notice.detail, r.removeFromTop (textHeight (notice.detail, g.getCurrentFont())), juce::Justification::topLeft, 8, 1.0f); // (issue #441: 8 lines, a folder's path in it)
        }
    }

    void resized() override
    {
        closeButton.setBounds (getWidth() - 30, 6, 24, 22);
        auto helpW = 0;
        if (helpButton.isVisible()) // (at the right of the button row, the action's place when there is none)
        {
            // (round 191p: rounded up, never down: a fraction of a pixel short, the theme cut the link: "Справ..." in Russian)
            helpW = (int) std::ceil (juce::GlyphArrangement::getStringWidth (getLookAndFeel().getTextButtonFont (helpButton, 24), helpButton.getButtonText())) + 16;
            helpButton.setBounds (getWidth() - 16 - helpW, getHeight() - 12 - 24, helpW, 24);
        }
        if (actionButton.isVisible())
        {
            const auto w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (getLookAndFeel().getTextButtonFont (actionButton, 24), actionButton.getButtonText())) + 24;
            actionButton.setBounds (textArea().getX(), getHeight() - 12 - 24, juce::jmin (w, getWidth() - 40 - (helpW > 0 ? helpW + 8 : 0)), 24);
        }
        if (secondButton.isVisible()) // (round 191u: after the action, before Help)
        {
            const auto x = actionButton.isVisible() ? actionButton.getRight() + 6 : textArea().getX();
            const auto w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (getLookAndFeel().getTextButtonFont (secondButton, 24), secondButton.getButtonText())) + 16;
            secondButton.setBounds (x, getHeight() - 12 - 24, juce::jmax (0, juce::jmin (w, getWidth() - 16 - (helpW > 0 ? helpW + 8 : 0) - x)), 24);
            if (secondRow()) // (round 192e: the action has the row above for itself)
            {
                actionButton.setTopLeftPosition (actionButton.getX(), getHeight() - 12 - 24 - 28);
                secondButton.setBounds (textArea().getX(), getHeight() - 12 - 24, juce::jmin (w, getWidth() - 40 - (helpW > 0 ? helpW + 8 : 0)), 24);
            }
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { stopTimer(); }
    void mouseExit (const juce::MouseEvent&) override
    {
        if (! isMouseOverOrDragging (true))
            restart();
    }

    juce::Rectangle<int> actionArea() const { return actionButton.isVisible() ? actionButton.getScreenBounds() : juce::Rectangle<int>(); } // (round 192a)
    bool actionWasClicked() { return actionButton.isVisible() && (takeClickOn (actionButton) || takeEscape()); }

    bool stays() const noexcept { return notice.holdMs < 0; } // (round 192e)
    void restart()
    {
        if (! stays())
            startTimer (notice.holdMs > 0 ? notice.holdMs : notice.kind == Notice::Kind::problem ? 10000 : 6000);
    }

private:
    juce::Colour stripe() const
    {
        switch (notice.kind)
        {
            case Notice::Kind::done: return theme::colour::ledOn;
            case Notice::Kind::problem: return theme::colour::warning;
            case Notice::Kind::info: break;
        }
        return theme::colour::accent;
    }

    // round 192e: whether the buttons need two rows (long words, as in French: the second one was cut)
    bool secondRow() const
    {
        if (! actionButton.isVisible() || ! secondButton.isVisible())
            return false;
        auto& look = getLookAndFeel();
        const auto wide = [&look] (const juce::TextButton& b, int extra) {
            return (int) std::ceil (juce::GlyphArrangement::getStringWidth (look.getTextButtonFont (const_cast<juce::TextButton&> (b), 24), b.getButtonText())) + extra;
        };
        return wide (actionButton, 24) + 6 + wide (secondButton, 16) + (helpButton.isVisible() ? 8 + wide (helpButton, 16) : 0) > width - 36;
    }

    juce::Rectangle<int> textArea() const { return getLocalBounds().reduced (20, 12).withTrimmedRight (20); }

    int textHeight (const juce::String& text, const juce::Font& font) const
    {
        juce::GlyphArrangement glyphs;
        glyphs.addJustifiedText (font, text, 0.0f, 0.0f, (float) (width - 60), juce::Justification::topLeft);
        return juce::jmax ((int) std::ceil (font.getHeight()), (int) std::ceil (glyphs.getBoundingBox (0, -1, true).getHeight()) + 2);
    }

    void timerCallback() override
    {
        if (isMouseOverOrDragging (true))
            return; // (read on: it waits)
        close();
    }

    void close()
    {
        stopTimer();
        if (closed)
            closed (*this);
    }

    Notice notice;
    juce::TextButton closeButton { juce::String::fromUTF8 ("\xc3\x97") }, actionButton, helpButton, secondButton; // (secondButton: round 191u)
};

struct Notices
{
    std::vector<juce::Component::SafePointer<juce::Component>> hosts;
    std::vector<std::unique_ptr<NoticeCard>> cards;
    juce::Component::SafePointer<juce::Component> hostShown;

    juce::Component* host()
    {
        hosts.erase (std::remove_if (hosts.begin(), hosts.end(), [] (const auto& h) { return h == nullptr; }), hosts.end());
        for (auto& h : hosts)
            if (auto* top = h->getTopLevelComponent(); top != nullptr && top->isShowing())
                if (auto* peer = top->getPeer(); peer != nullptr && peer->isFocused())
                    return h.getComponent();
        for (auto& h : hosts)
            if (h->isShowing())
                return h.getComponent();
        return hosts.empty() ? nullptr : hosts.front().getComponent();
    }

    void place()
    {
        auto* window = hostShown.getComponent();
        if (window == nullptr)
            return;
        // the lower right, over the hint bar's height from the bottom edge; the newest at the bottom
        auto bottom = window->getHeight() - 52;
        for (auto it = cards.rbegin(); it != cards.rend(); ++it)
        {
            auto& card = **it;
            const auto h = card.idealHeight();
            const auto bounds = juce::Rectangle<int> (window->getWidth() - NoticeCard::width - 16, bottom - h, NoticeCard::width, h);
            onboardui::hostOnTop (card, *window, bounds);
            bottom -= h + 8;
        }
    }

    void clear (const std::function<bool (const NoticeCard&)>& which)
    {
        for (auto it = cards.begin(); it != cards.end();)
        {
            if (! which (**it))
            {
                ++it;
                continue;
            }
            onboardui::removeHosted (**it);
            it = cards.erase (it);
        }
    }

    void remove (NoticeCard& card)
    {
        // (later: the card's own button is still on the stack)
        juce::Component::SafePointer<NoticeCard> safe (&card);
        juce::MessageManager::callAsync ([this, safe] {
            if (safe == nullptr)
                return;
            auto it = std::find_if (cards.begin(), cards.end(), [&safe] (const auto& c) { return c.get() == safe.getComponent(); });
            if (it == cards.end())
                return;
            onboardui::removeHosted (**it);
            cards.erase (it);
            place();
        });
    }
};

Notices& notices()
{
    static Notices n;
    return n;
}
} // namespace

void notify (Notice notice)
{
    // the hint bar says it too (FL users read the hint bar)
    postNotice ({ notice.text, notice.detail, false, false, notice.kind == Notice::Kind::problem ? Hint::Mark::warning : Hint::Mark::none },
                notice.kind == Notice::Kind::problem ? 6000 : 4000);
    auto& n = notices();
    auto* window = n.host();
    if (window == nullptr)
        return;
    if (n.hostShown != window)
    {
        // (round 192e: one that waits for an answer goes along)
        n.clear ([] (const NoticeCard& c) { return ! c.stays(); });
        for (auto& card : n.cards)
            onboardui::removeHosted (*card);
        n.hostShown = window;
    }
    if (notice.id.isNotEmpty())
        if (auto it = std::find_if (n.cards.begin(), n.cards.end(), [&notice] (const auto& c) { return c->getNotice().id == notice.id; }); it != n.cards.end())
        {
            onboardui::removeHosted (**it);
            n.cards.erase (it);
        }
    while (n.cards.size() >= 3)
    {
        // (the oldest; one that waits for an answer only when all of them do)
        auto oldest = std::find_if (n.cards.begin(), n.cards.end(), [] (const auto& c) { return ! c->stays(); });
        if (oldest == n.cards.end())
            oldest = n.cards.begin();
        onboardui::removeHosted (**oldest);
        n.cards.erase (oldest);
    }
    auto card = std::make_unique<NoticeCard> (std::move (notice));
    card->closed = [] (NoticeCard& c) { notices().remove (c); };
    n.cards.push_back (std::move (card));
    n.place();
}

void dismiss (const juce::String& id)
{
    auto& n = notices();
    if (id.isEmpty())
        return;
    if (auto it = std::find_if (n.cards.begin(), n.cards.end(), [&id] (const auto& c) { return c->getNotice().id == id; }); it != n.cards.end())
    {
        onboardui::removeHosted (**it);
        n.cards.erase (it);
        n.place();
    }
}

void paintNoticesNow()
{
    auto& n = notices();
    for (const auto& card : n.cards)
        if (auto* top = card->getTopLevelComponent())
            if (auto* peer = top->getPeer())
                peer->performAnyPendingRepaintsNow();
    if (n.hostShown != nullptr)
        if (auto* peer = n.hostShown->getPeer())
            peer->performAnyPendingRepaintsNow();
   #if JUCE_LINUX || JUCE_BSD
    // (what was drawn waits in Xlib's buffer until the program asks the X server something)
    juce::ignoreUnused (juce::Desktop::getMousePosition());
   #endif
}

bool noticeActionClicked (const juce::String& id)
{
    for (const auto& card : notices().cards)
        if (card->getNotice().id == id)
            return card->actionWasClicked();
    return false;
}

juce::Rectangle<int> noticeActionArea (const juce::String& id)
{
    for (const auto& card : notices().cards)
        if (card->getNotice().id == id)
            return card->actionArea();
    return {};
}

int noticeDetailLines (const juce::String& text)
{
    juce::GlyphArrangement glyphs;
    glyphs.addJustifiedText (theme::font (theme::type::small), text, 0.0f, 0.0f, (float) (NoticeCard::width - 60), juce::Justification::topLeft);
    auto lines = 0;
    auto last = -1000.0f; // (the first line's baseline is 0)
    for (int i = 0; i < glyphs.getNumGlyphs(); ++i)
        if (const auto y = glyphs.getGlyph (i).getBaselineY(); y > last + 1.0f)
            ++lines, last = y;
    return lines;
}

void addNoticeHost (juce::Component* window)
{
    if (window != nullptr)
        notices().hosts.emplace_back (window);
}

void removeNoticeHost (juce::Component* window)
{
    auto& n = notices();
    if (n.hostShown == window)
        clearNotices();
    n.hosts.erase (std::remove_if (n.hosts.begin(), n.hosts.end(), [window] (const auto& h) { return h == nullptr || h.getComponent() == window; }),
                   n.hosts.end());
}

void pluginNotLoaded (const juce::String& pluginName)
{
    Notice n;
    n.kind = Notice::Kind::problem;
    n.id = "plugin.notLoaded";
    n.text = pluginName.isNotEmpty() ? tr ("Couldn't open {0}", { pluginName }) : tr ("Couldn't open this plugin");
    n.detail = tr ("It isn't installed on this computer, or it hasn't been scanned yet: install it, then rescan in the Plugin manager. Its slot stays as it is in the project.");
    if (openPluginManager)
    {
        n.actionText = tr ("Plugin manager...");
        n.action = [] {
            if (openPluginManager)
                openPluginManager();
        };
    }
    notify (std::move (n));
}

void savedFile (const juce::String& what, const juce::File& file)
{
    Notice n;
    n.kind = Notice::Kind::done;
    n.id = "file.saved";
    n.text = what;
    n.detail = file.getFileName();
    if (file.exists())
    {
        n.actionText = tr ("Show in folder");
        n.action = [file] { file.revealToUser(); };
    }
    notify (std::move (n));
}

juce::String helpPageFor (const juce::String& id)
{
    // only pages that exist (website/_src/wiki/<page>.md; the check round190zgc reads the table against the folder)
    struct Entry
    {
        const char* prefix;
        const char* page;
    };
    static constexpr Entry table[] {
        { "audio.", "audio-setup" },       // the device lost / hung / not opened, the output guard, no callbacks
        { "plugin.", "plugins" },          // not loaded (not installed or not scanned), not restarted
        { "mixer.", "mixer" },             // no free effect slot, a routing loop
        { "autosave.", "troubleshooting" },
        { "save.", "troubleshooting" },    // a copy could not be saved
        { "safeStart", "troubleshooting" },
        { "sample.decoder.", "file-formats" },
        { "recording.", "recording" },
    };
    for (const auto& e : table)
        if (id.startsWith (e.prefix))
            return e.page;
    return {};
}

juce::String helpPageTableForChecks()
{
    juce::StringArray pages;
    for (const auto* id : { "audio.x", "plugin.x", "mixer.x", "autosave.x", "save.x", "safeStart", "sample.decoder.x", "recording.x" })
        pages.addIfNotAlreadyThere (helpPageFor (id));
    for (const auto* title : { "Could not export: see the reason below, then try again", "Could not save: see the reason below, then try again" })
        pages.addIfNotAlreadyThere (helpPageForBox (title));
    return pages.joinIntoString (" ");
}

juce::String helpPageForBox (const juce::String& title)
{
    struct Entry
    {
        const char* english;
        const char* page;
    };
    static constexpr Entry table[] {
        { "Could not export: see the reason below, then try again", "exporting" },
        { "Could not render: see the reason below, then try again", "exporting" },
        { "Could not write the video: see the reason below, then try again", "exporting" },
        { "Could not freeze: see the reason below, then try again", "exporting" },
        { "Could not save: see the reason below, then try again", "troubleshooting" },
        { "Could not copy: see the reason below, then try again", "troubleshooting" },
    };
    if (title.isEmpty())
        return {};
    for (const auto& e : table)
        if (title == e.english || title == tr (e.english))
            return e.page;
    return {};
}

juce::String wikiUrl (const juce::String& page)
{
    return "https://lynx-share.com/wiki/" + page + "/";
}

Notice interfaceSizeNotice (int percent, std::function<void()> use) { return interfaceSizeNotice (percent, 0, std::move (use)); }

Notice interfaceSizeNotice (int percent, int desktopPercent, std::function<void()> use)
{
    Notice n;
    n.kind = Notice::Kind::info;
    n.id = "ui.scaleHint";
    n.text = desktopPercent > 0 ? tr ("Your desktop is set to {0} %: Interface size {1} % matches it", { juce::String (desktopPercent), juce::String (percent) })
           : percent > 100      ? tr ("A high-resolution screen: Interface size {0} % may read better", { juce::String (percent) })
                                : tr ("A small screen: Interface size {0} % shows more", { juce::String (percent) });
    n.detail = tr ("Change it any time in Settings › General › Interface size.");
    n.actionText = tr ("Use {0} %", { juce::String (percent) });
    n.holdMs = 15000;
    n.action = std::move (use);
    return n;
}

int shownNoticeCount() { return (int) notices().cards.size(); }

juce::Component* shownNotice (int index)
{
    auto& cards = notices().cards;
    return juce::isPositiveAndBelow (index, (int) cards.size()) ? cards[(std::size_t) index].get() : nullptr;
}

void clearNotices()
{
    auto& n = notices();
    for (auto& c : n.cards)
        onboardui::removeHosted (*c);
    n.cards.clear();
}

std::unique_ptr<juce::Component> makeNoticeCard (const Notice& notice)
{
    auto card = std::make_unique<NoticeCard> (notice);
    card->setSize (NoticeCard::width, card->idealHeight());
    return card;
}
} // namespace lynx::ui
