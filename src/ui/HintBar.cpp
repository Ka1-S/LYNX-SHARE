#include "ui/FlMods.h"
#include "engine/SafeText.h"
#include "ui/KeyText.h" // round 190uv (issue #393)
#include "ui/ReusedPaths.h" // round 190vf (QUEUE-0.1.34 #16)
#include "ui/HintBar.h"
#include "ui/WindowOwner.h" // (issue #541: appLeftFront)

#include <cmath>

#include "core/HintMarkup.h"
#include "ui/I18n.h"
#include "ui/Icons.h"
#include "ui/Theme.h"
#include "ui/TextCache.h"

namespace lynx::ui
{
namespace
{
struct Posted
{
    Hint hint;
    double until = 0.0;
};

Posted& posted()
{
    static Posted p;
    return p;
}

Posted& notice() // round 190bj: postNotice's message, which a gesture's end or a hover does not replace
{
    static Posted p;
    return p;
}

// one drawable piece of a hint line
struct Item
{
    enum class Kind { word, mouse, key } kind = Kind::word;
    juce::String text;  // word, key name, or mouse token
    float gap = 0.0f;   // space before it
    float width = 0.0f;
    bool title = false; // the hint's subject ("Volume" in "Volume: drag...")
};

bool isCjk (juce::juce_wchar c)
{
    return (c >= 0x2e80 && c <= 0x9fff) || (c >= 0xf900 && c <= 0xfaff) || (c >= 0xff00 && c <= 0xffef);
}

// closing punctuation (、。，．：；！？）」』】〉》, the long-vowel mark ー, ASCII ),.:;!?) stays on the previous line
bool noLineStart (juce::juce_wchar c)
{
    static const auto marks = juce::String::fromUTF8 ("\xe3\x80\x81\xe3\x80\x82\xef\xbc\x8c\xef\xbc\x8e\xef\xbc\x9a\xef\xbc\x9b\xef\xbc\x81\xef\xbc\x9f"
                                   "\xef\xbc\x89\xe3\x80\x8d\xe3\x80\x8f\xe3\x80\x91\xe3\x80\x89\xe3\x80\x8b\xe3\x83\xbc");
    return marks.containsChar (c) || c == ')' || c == ',' || c == '.' || c == ':' || c == ';' || c == '!' || c == '?';
}

std::vector<Item> makeItems (const juce::String& text, const juce::Font& font, const juce::Font& keyFont, float glyph)
{
    std::vector<Item> items;
    const auto space = textcache::stringWidth (font, " ");

    // the subject: the words before the first ": " or " - " (when it comes early, before any glyph)
    auto titleEnd = -1;
    {
        auto colon = text.indexOf (": ");
        if (const auto wide = text.indexOf (juce::String::fromUTF8 ("\xef\xbc\x9a")); wide > 0 && (colon < 0 || wide < colon))
            colon = wide; // CJK full-width colon
        const auto dash = text.indexOf (" - "), bracket = text.indexOf ("[");
        const auto first = colon < 0 ? dash : dash < 0 ? colon : juce::jmin (colon, dash);
        if (first > 0 && first < 48 && (bracket < 0 || first < bracket))
            titleEnd = first + (first == colon ? 1 : 0);
    }

    int consumed = 0; // characters of `text` already turned into items (for the title)
    float pendingGap = 0.0f;

    for (const auto& segment : hintmarkup::parse (text.toStdString()))
    {
        // macOS: FL-for-Mac key names (Ctrl -> ⌘, Alt -> ⌥) in the key caps and in the words: tr() writes them (issue #393, round
        // 190uv: knowing the English, so Turkish "Alt" = lower stays; core/KeyText.h)
        const auto value = lynx::utf8text::toJuce (segment.value);

        if (segment.kind != hintmarkup::Segment::Kind::text)
        {
            Item item;
            item.kind = segment.kind == hintmarkup::Segment::Kind::mouse ? Item::Kind::mouse : Item::Kind::key;
            item.text = value;
            item.gap = pendingGap;
            item.width = item.kind == Item::Kind::mouse
                             ? glyph + (value == "2xLMB" ? textcache::stringWidth (keyFont, "x2") + 1.0f : 0.0f)
                             : textcache::stringWidth (keyFont, value) + 8.0f;
            items.push_back (item);
            pendingGap = 0.0f;
            consumed += (int) segment.value.size() + 2;
            continue;
        }

        // words, keeping how much space separates them (two spaces = a wider break between gestures)
        int i = 0;
        while (i < value.length())
        {
            int spaces = 0;
            while (i < value.length() && value[i] == ' ')
            {
                ++spaces;
                ++i;
            }

            pendingGap += spaces == 0 ? 0.0f : spaces == 1 ? space : space * 2.5f;
            const auto start = i;
            while (i < value.length() && value[i] != ' ')
                ++i;

            // Chinese/Japanese text has no spaces: a line may break before any of its characters (so each is its own item,
            // with the punctuation that must not start a line kept on the previous one)
            for (auto from = start; from < i;)
            {
                auto to = from + 1;
                if (! isCjk (value[from]))
                    while (to < i && ! isCjk (value[to]))
                        ++to;
                while (to < i && noLineStart (value[to]))
                    ++to;

                Item item;
                item.text = value.substring (from, to);
                item.gap = pendingGap;
                item.width = textcache::stringWidth (font, item.text);
                item.title = titleEnd > 0 && consumed + from < titleEnd;
                items.push_back (item);
                pendingGap = 0.0f;
                from = to;
            }
        }

        consumed += value.length();
    }

    return items;
}

// Splits the items into at most `maxLines` lines of `width`; false if they do not fit.
bool layOut (const std::vector<Item>& items, float width, int maxLines, std::vector<std::vector<Item>>& lines)
{
    lines.assign (1, {});
    float x = 0.0f;

    // a line only breaks after a word: key and mouse glyphs stay with what follows them ("[Ctrl][T] typing")
    for (std::size_t i = 0; i < items.size();)
    {
        auto end = i + 1;
        // (round 190qw: and a word glued to the key after it stays with it: "[F5]-[F9] windows" broke as "[F5]-" / "[F9]")
        while (end < items.size() && (items[end - 1].kind != Item::Kind::word || (items[end].kind != Item::Kind::word && items[end].gap == 0.0f)))
            ++end;

        float chunkWidth = 0.0f;
        for (auto j = i; j < end; ++j)
            chunkWidth += (j == i ? 0.0f : items[j].gap) + items[j].width;

        const auto needed = (lines.back().empty() ? 0.0f : items[i].gap) + chunkWidth;

        if (! lines.back().empty() && x + needed > width)
        {
            if ((int) lines.size() == maxLines)
                return false;

            lines.emplace_back();
            x = 0.0f;
        }

        for (auto j = i; j < end; ++j)
        {
            auto item = items[j];
            if (lines.back().empty())
                item.gap = 0.0f;
            x += item.gap + item.width;
            lines.back().push_back (item);
        }

        i = end;
    }

    return x <= width;
}

void drawLine (juce::Graphics& g, const std::vector<Item>& line, juce::Rectangle<float> area, const juce::Font& font,
               const juce::Font& keyFont, float glyph, juce::Colour plain = theme::colour::textSecondary)
{
    using namespace theme;
    auto x = area.getX();

    for (const auto& item : line)
    {
        x += item.gap;

        if (x >= area.getRight())
            break;

        const auto w = juce::jmin (item.width, area.getRight() - x);
        const auto box = juce::Rectangle<float> (x, area.getY(), w, area.getHeight());

        switch (item.kind)
        {
            case Item::Kind::word:
                g.setFont (font);
                g.setColour (item.title ? colour::textPrimary : plain);
                g.drawText (item.text, box, juce::Justification::centredLeft, true);
                break;

            case Item::Kind::mouse:
            {
                const auto icon = item.text == "RMB" ? Icon::rightClick : item.text == "MMB" ? Icon::mouseMiddle
                                                                          : item.text == "Wheel" ? Icon::mouseWheel
                                                                                                 : Icon::mouseLeft;
                icons::draw (g, icon, box.withWidth (glyph).withSizeKeepingCentre (glyph, glyph), colour::textPrimary);

                if (item.text == "2xLMB")
                {
                    g.setFont (keyFont);
                    g.setColour (colour::textPrimary);
                    g.drawText ("x2", box.withTrimmedLeft (glyph), juce::Justification::centredLeft, false);
                }
                break;
            }

            case Item::Kind::key:
            {
                const auto cap = box.withSizeKeepingCentre (box.getWidth(), juce::jmin (box.getHeight(), keyFont.getHeight() + 5.0f));
                g.setColour (colour::bg4);
                ui::paths::fillRoundedRectangle (g, cap, radius::sm);
                g.setColour (colour::borderStrong);
                ui::paths::drawRoundedRectangle (g, cap.reduced (0.5f), radius::sm, 1.0f);
                g.setColour (colour::textPrimary);
                g.setFont (keyFont);
                g.drawText (item.text, cap, juce::Justification::centred, false);
                break;
            }
        }

        x += item.width;
    }
}
} // namespace

void postHint (const Hint& hint, int holdMs)
{
    posted().hint = hint;
    posted().until = juce::Time::getMillisecondCounterHiRes() + holdMs;
}

void postNotice (const Hint& hint, int holdMs)
{
    // round 190yl (audit K-a11yScreenReader b1ace9): a notice (a refusal, an error, a warning) is also read out by a
    // screen reader; the same text twice in a row is said once
    static juce::String lastSaid;
    static double lastSaidAt = 0.0;
    const auto now = juce::Time::getMillisecondCounterHiRes();
    if (const auto said = plainHint (hint.text).trim(); said.isNotEmpty() && (said != lastSaid || now - lastSaidAt > 3000.0))
    {
        juce::AccessibilityHandler::postAnnouncement (said, juce::AccessibilityHandler::AnnouncementPriority::high);
        lastSaid = said;
        lastSaidAt = now;
    }
    notice().hint = hint;
    notice().until = now + holdMs;
}

void clearPostedHint()
{
    posted() = {};
}

std::optional<Hint> postedHint()
{
    if (notice().until > 0.0 && juce::Time::getMillisecondCounterHiRes() < notice().until && ! notice().hint.isEmpty())
        return notice().hint;

    if (posted().until > 0.0 && juce::Time::getMillisecondCounterHiRes() < posted().until && ! posted().hint.isEmpty())
        return posted().hint;

    return std::nullopt;
}

juce::String valueGestures()
{
    return tr ("[LMB] drag  [Ctrl] fine  [Wheel] step  [Alt][LMB] reset  [2xLMB] type  [RMB] menu");
}

juce::String plainHint (const juce::String& markup)
{
    const std::vector<std::string> words { tr ("click").toStdString(), tr ("double-click").toStdString(), tr ("right-click").toStdString(),
                                           tr ("middle-click").toStdString(), tr ("wheel").toStdString() };
    return lynx::utf8text::toJuce (hintmarkup::plain (markup.toStdString(), words)); // (the keys' names: tr(), issue #393)
}

juce::String withMarkup (const juce::String& text)
{
    // the old gesture phrases still used by some panels (kept translated, so they match in both languages)
    static const char* const valuePhrases[] = { TR_NOOP ("drag (Ctrl: fine), wheel, Alt+click resets") };

    for (const auto* phrase : valuePhrases)
        if (const auto translated = tr (phrase); text.contains (translated))
            return text.replace (translated, valueGestures());

    return text;
}

void HintBar::setHint (const Hint& hint, bool isLive)
{
    if (hint.text != current.text || hint.value != current.value || hint.automatable != current.automatable || hint.hasMenu != current.hasMenu
        || hint.mark != current.mark || isLive != live)
    {
        if (current.text == lastCut.text && current.value == lastCut.value && (hint.text != current.text || hint.value != current.value)) // (issue #296: the cut hint goes away now)
            lastCutMs = juce::Time::getMillisecondCounterHiRes();
        current = hint;
        live = isLive;
        repaint();
    }
}

void InfoView::setHint (const Hint& hint)
{
    if (hint.text == lastText && hint.value == lastValue) // (the hint timer's every tick: nothing new)
        return;
    lastText = hint.text;
    lastValue = hint.value;
    auto text = plainHint (withMarkup (hint.text)).trim();
    juce::String t, b = text;
    if (const auto colon = text.indexOfChar (':'); colon > 0 && colon <= 48 && ! text.substring (0, colon).containsChar ('\n'))
    {
        t = text.substring (0, colon).trim();
        b = text.substring (colon + 1).trim();
    }
    if (hint.value.isNotEmpty())
        b << (b.isEmpty() ? "" : "\n") << hint.value;
    if (t == title && b == body)
        return;
    title = t;
    body = b;
    layoutWidth = -1.0f;
    repaint();
}

void InfoView::paint (juce::Graphics& g)
{
    namespace ll = theme::livelook;
    auto r = getLocalBounds();
    g.setColour (ll::surface);
    g.fillRect (r);
    const auto bar = r.removeFromTop (17);
    g.setColour (ll::raised);
    g.fillRect (bar);
    // round 190oo (CS-17, Live's Info View): before anything has been pointed at, its own title and a line saying what it
    // is for, not an empty box
    const auto idle = title.isEmpty() && body.isEmpty();
    g.setColour (ll::text);
    g.setFont (theme::font (theme::type::small, true));
    textcache::drawText (g, idle ? tr ("Info View") : title, bar.withTrimmedLeft (5).withTrimmedRight (4), juce::Justification::centredLeft, true); // (cached glyphs: paint gate)
    g.setFont (theme::font (theme::type::small));
    // Live: 15 px lines from 6 px in (its text 15..226 in a 231 px view)
    const auto area = r.withTrimmedTop (4).reduced (6, 0).toFloat();
    if (idle) // (one line from the text cache: a TextLayout draws its glyphs again every frame, +1.8 % of the clip grid's frame)
    {
        // (round 190wt, audit W3: a translation longer than the view's width was cut: it wraps over up to three lines)
        textcache::drawFittedText (g, tr ("Point at anything to read about it here."), area.withHeight (45.0f).toNearestInt(),
                                   juce::Justification::topLeft, 3, 1.0f);
        return;
    }
    if (area.getWidth() != layoutWidth)
    {
        juce::AttributedString text;
        text.append (body, theme::font (theme::type::small), ll::text);
        text.setLineSpacing (15.0f - theme::font (theme::type::small).getHeight());
        text.setWordWrap (juce::AttributedString::byWord);
        layout.createLayout (text, area.getWidth());
        layoutWidth = area.getWidth();
    }
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (area.toNearestInt());
    layout.draw (g, area.withHeight (layout.getHeight()));
}

juce::PopupMenu HintBar::copyMenu() const
{
    juce::PopupMenu menu;
    const auto value = plainHint (current.value).trim();
    const auto text = plainHint (current.text).trim();
    menu.addItem (value.isEmpty() ? tr ("Copy value") : tr ("Copy value: {0}", { value }), value.isNotEmpty(), false,
                  [value] { juce::SystemClipboard::copyTextToClipboard (value); });
    menu.addItem (tr ("Copy text"), text.isNotEmpty(), false, [text] { juce::SystemClipboard::copyTextToClipboard (text); });
    return menu;
}

juce::PopupMenu HintBar::rightClickMenu() const
{
    auto menu = onMenu != nullptr ? onMenu() : juce::PopupMenu();
    if (menu.getNumItems() > 0)
        menu.addSeparator();
    // issue #269 (0.1.30 crashed on every right-click of the bar): the copy items are walked from a named menu. JUCE's
    // iterator keeps a pointer to the menu it walks; 0.1.30 gave it copyMenu's temporary result, destroyed at the end of
    // the declaration, so each Item copy read freed memory (a segfault in String's copy)
    const auto copy = copyMenu();
    for (juce::PopupMenu::MenuItemIterator it (copy); it.next();)
        menu.addItem (it.getItem());
    return menu;
}

void HintBar::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    rightClickMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

// rollup 0.1.30 step 13 (CI paint gate, stream playlist +5 %): the laid-out text kept between paints
struct HintBar::LaidOut
{
    juce::String text;
    float width = -1.0f;
    juce::Font big { theme::font (theme::type::body) }, bigKey { theme::font (theme::type::body) }, small { theme::font (theme::type::body) }, smallKey { theme::font (theme::type::body) }; // (placeholders, laid out before use)
    bool larger = false;
    bool oneLine = false, fits = false;
    bool tiny = false; // round 190nr: the two lines in the next smaller font (a long hint that the small font cut)
    std::vector<std::vector<Item>> lines;
};

Hint HintBar::hintToKeep (double seconds) const
{
    if (lastCut.text.isNotEmpty() && (lastCut.text != current.text || lastCut.value != current.value)
        && juce::Time::getMillisecondCounterHiRes() - lastCutMs < seconds * 1000.0)
        return lastCut;
    return current;
}

bool HintBar::textFits (const juce::String& hintText, int width) const
{
    using namespace theme;
    const auto w = (float) width - 12.0f; // (paint's reduced (6, 1))
    const auto text = withMarkup (hintText);
    const juce::Font big (font (larger ? type::body + 1.0f : type::small)), bigKey (font (larger ? type::caption : type::caption - 1.0f, true));
    const juce::Font smallFont (font (larger ? type::small : type::caption)), smallKey (font (larger ? type::caption - 1.0f : type::caption - 2.0f, true));
    const juce::Font tinyFont (font (larger ? type::caption : type::caption - 1.0f)), tinyKey (font (larger ? type::caption - 2.0f : type::caption - 3.0f, true));
    const auto bigGlyph = larger ? 16.0f : 15.0f, smallGlyph = larger ? 13.0f : 12.0f, tinyGlyph = smallGlyph - 1.0f;
    std::vector<std::vector<Item>> lines;
    return layOut (makeItems (text, big, bigKey, bigGlyph), w, 1, lines) || layOut (makeItems (text, smallFont, smallKey, smallGlyph), w, 2, lines)
           || layOut (makeItems (text, tinyFont, tinyKey, tinyGlyph), w, 2, lines);
}

void HintBar::paint (juce::Graphics& g)
{
    using namespace theme;
    auto r = getLocalBounds().toFloat().reduced (6.0f, 1.0f);

    // round 190oa (DF-45, capture 190oa A3): FL's status icons — a red (239,65,64) circle with a white "!" on a hint
    // that asks for attention, a piano keyboard on a played note's
    if (current.mark == Hint::Mark::warning)
    {
        const auto box = r.removeFromLeft (16.0f).withSizeKeepingCentre (13.0f, 13.0f);
        g.setColour (juce::Colour (0xffef4140));
        g.fillEllipse (box);
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (1.6f, 5.0f).withCentre ({ box.getCentreX(), box.getY() + 5.2f }));
        g.fillRect (juce::Rectangle<float> (1.6f, 1.6f).withCentre ({ box.getCentreX(), box.getBottom() - 3.0f }));
        r.removeFromLeft (6.0f);
    }
    else if (current.mark == Hint::Mark::note)
    {
        icons::draw (g, Icon::keyboard, r.removeFromLeft (16.0f).withSizeKeepingCentre (14.0f, 14.0f), colour::textSecondary);
        r.removeFromLeft (6.0f);
    }

    // capability markers (dim when not applicable, so the text does not jump)
    if (current.automatable || current.hasMenu)
    {
        icons::draw (g, Icon::automate, r.removeFromLeft (16.0f).withSizeKeepingCentre (14.0f, 14.0f),
                     current.automatable ? colour::automation : colour::textDisabled.withAlpha (0.35f));
        r.removeFromLeft (2.0f);
        icons::draw (g, Icon::rightClick, r.removeFromLeft (16.0f).withSizeKeepingCentre (14.0f, 14.0f),
                     current.hasMenu ? colour::textSecondary : colour::textDisabled.withAlpha (0.35f));
        r.removeFromLeft (8.0f);
    }

    // the value, in a pill on the right (accent while it changes under the mouse)
    auto valueCut = false; // (issue #301: a long name there — a Playlist track's, a picker row's — is shortened; the bubble shows it)
    if (current.value.isNotEmpty())
    {
        const juce::Font valueFont (font (type::small, true));
        // round 190wt (audit W3 C-toolbar A02 / C03, K-feedback): a readout with numbers ("1:01:00 for 1:04:00", "77:01:00 for
        // 4:00:00") gets its text width first, up to 55 % of the bar (the hint text moves to two smaller lines); a name
        // keeps the third, as before, and is the one shortened
        const auto numeric = current.value.containsAnyOf ("0123456789");
        const auto w = juce::jmin (r.getWidth() * (numeric ? 0.55f : 1.0f / 3.0f), textcache::stringWidth (valueFont, current.value) + 18.0f);
        const auto valueArea = r.removeFromRight (juce::jmax (44.0f, w)).reduced (0.0f, 3.0f);
        g.setColour (live ? colour::accentMuted : colour::bg3);
        g.fillRoundedRectangle (valueArea, radius::sm);
        if (live)
        {
            g.setColour (colour::accent);
            g.drawRoundedRectangle (valueArea.reduced (0.5f), radius::sm, 1.0f);
        }
        g.setColour (colour::textPrimary);
        g.setFont (valueFont);
        g.drawFittedText (current.value, valueArea.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        valueCut = textcache::stringWidth (valueFont, current.value) > valueArea.getWidth() - 4.0f; // (cut with "…", never squeezed: #379)
        r.removeFromRight (8.0f);
    }

    // the text: one line if it fits, else two smaller lines, else two lines cut at the end
    const auto text = withMarkup (current.text);

    // (round 190jo FM-7: the Pattern toolbar's hint one step larger, its words in the primary text colour)
    const auto plain = larger ? colour::textPrimary.withAlpha (0.88f) : colour::textSecondary;
    const juce::Font big (font (larger ? type::body + 1.0f : type::small)), bigKey (font (larger ? type::caption : type::caption - 1.0f, true));
    const auto bigGlyph = larger ? 16.0f : 15.0f;
    const juce::Font smallFont (font (larger ? type::small : type::caption)), smallKey (font (larger ? type::caption - 1.0f : type::caption - 2.0f, true));
    const auto smallGlyph = larger ? 13.0f : 12.0f;
    const juce::Font tinyFont (font (larger ? type::caption : type::caption - 1.0f)), tinyKey (font (larger ? type::caption - 2.0f : type::caption - 3.0f, true));
    const auto tinyGlyph = smallGlyph - 1.0f;
    if (laidOut == nullptr)
        laidOut = std::make_shared<LaidOut>();
    auto& laid = *laidOut;
    if (laid.text != text || laid.width != r.getWidth() || laid.larger != larger || laid.big != big || laid.bigKey != bigKey
        || laid.small != smallFont || laid.smallKey != smallKey)
    {
        laid.text = text;
        laid.width = r.getWidth();
        laid.larger = larger;
        laid.big = big;
        laid.bigKey = bigKey;
        laid.small = smallFont;
        laid.smallKey = smallKey;
        laid.oneLine = layOut (makeItems (text, big, bigKey, bigGlyph), r.getWidth(), 1, laid.lines);
        laid.fits = laid.oneLine || layOut (makeItems (text, smallFont, smallKey, smallGlyph), r.getWidth(), 2, laid.lines);
        // round 190nr (0.1.30 release QA, 1920 px on Windows): a long hint that needs a third line in the small font gets
        // two lines one step smaller before it is cut (the line pitch stays)
        laid.tiny = false;
        if (! laid.fits)
        {
            std::vector<std::vector<Item>> tinyLines;
            if (layOut (makeItems (text, tinyFont, tinyKey, tinyGlyph), r.getWidth(), 2, tinyLines))
            {
                laid.lines = std::move (tinyLines);
                laid.fits = laid.tiny = true;
            }
        }
    }
    // issue #296 (round 190ri): a hint cut at the end of its two lines shows whole in the quick-tip bubble while the mouse rests
    // on the bar (the bar keeps the hint while the pointer is on it, round 190kn); FL's own hints are short enough for its two
    // lines. Issue #301: a value cut in its pill (a shortened name) shows whole there too.
    const auto cut = ! laid.fits || valueCut;
    setQuickTip (*this, ! cut ? juce::String()
                              : plainHint (text).replaceCharacters ("\t\n", "  ") + (valueCut ? "  -  " + current.value : juce::String()));
    if (cut && (lastCut.text != current.text || lastCut.value != current.value))
    {
        lastCut = current;
        lastCutMs = juce::Time::getMillisecondCounterHiRes();
    }
    const auto& lines = laid.lines;
    if (laid.oneLine)
    {
        drawLine (g, lines.front(), r.withSizeKeepingCentre (r.getWidth(), larger ? 19.0f : 17.0f), big, bigKey, bigGlyph, plain);
        return;
    }

    const auto fits = laid.fits;
    const auto lineHeight = juce::jmin (larger ? 14.0f : 13.0f, r.getHeight() / 2.0f);
    auto area = r.withSizeKeepingCentre (r.getWidth(), lineHeight * 2.0f);

    for (std::size_t i = 0; i < lines.size() && i < 2; ++i)
        drawLine (g, lines[i], area.removeFromTop (lineHeight), laid.tiny ? tinyFont : smallFont, laid.tiny ? tinyKey : smallKey,
                  laid.tiny ? tinyGlyph : smallGlyph, plain);

    if (! fits) // the rest did not fit: a fade at the end of the second line says so
    {
        const auto fade = r.withLeft (r.getRight() - 24.0f).withTrimmedTop (r.getHeight() / 2.0f);
        g.setGradientFill (juce::ColourGradient (colour::bg1.withAlpha (0.0f), fade.getX(), 0.0f, colour::bg1, fade.getRight(), 0.0f, false));
        g.fillRect (fade);
    }
}
// --- quick tips ----------------------------------------------------------------------------------

namespace
{
const juce::Identifier quickTipProperty ("lynxQuickTip");

juce::Font tipNameFont() { return juce::Font (theme::font (theme::type::caption)); }
juce::Font tipKeyFont() { return juce::Font (theme::font (theme::type::caption - 1.0f)); }
constexpr float tipPadX = 7.0f, tipGap = 8.0f;
constexpr float tipCapPad = 8.0f; // the shortcut's key cap around its text (round 190je, SG-25: as the hint bar's keys)
constexpr int tipHeight = 20;
} // namespace

void setQuickTip (juce::Component& c, const juce::String& name, const juce::String& shortcut)
{
    // (issue #393: a key written with Windows names as the platform writes it: "Alt+V" is ⌥V on a Mac)
    c.getProperties().set (quickTipProperty, shortcut.trim().isEmpty() ? name : name + "\t" + keytext::chordText (shortcut.trim()));
    titleFromHint (c, name);
}

void titleFromHint (juce::Component& c, const juce::String& text)
{
    // (sliders keep theirs: ui::installSliderContract names the value controls, and checks find knobs by a title)
    if (c.getTitle().isNotEmpty() || dynamic_cast<juce::Label*> (&c) != nullptr || dynamic_cast<juce::TextEditor*> (&c) != nullptr
        || dynamic_cast<juce::Slider*> (&c) != nullptr)
        return;
    if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getButtonText().isNotEmpty())
        return;
    auto title = plainHint (text).upToFirstOccurrenceOf ("\n", false, false).trim();
    for (const auto* stop : { ": ", ". ", " (", "; " }) // (the name, not the explanation after it)
        if (const auto at = title.indexOf (stop); at > 2)
            title = title.substring (0, at);
    if (title.length() > 80)
        title = title.substring (0, 80).trimEnd() + "…";
    if (title.isNotEmpty())
        c.setTitle (title);
}

juce::String quickTipOf (const juce::Component& c)
{
    return c.getProperties()[quickTipProperty].toString();
}

// (issue #296, round 190ri) a long tip — a hint the bar had to cut — wraps at this width
static constexpr float tipWrapWidth = 560.0f;

static juce::TextLayout wrappedTip (const juce::String& text)
{
    juce::AttributedString s (text);
    s.setFont (tipNameFont());
    s.setColour (theme::colour::textPrimary);
    s.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout layout;
    layout.createLayout (s, tipWrapWidth - 2.0f * tipPadX);
    return layout;
}

// Round 193b (#561, #553): a tip's parts, see quickTipNote
static juce::String tipHead (const juce::String& tip) { return tip.upToFirstOccurrenceOf (juce::String::charToString (quickTipNote), false, false); }
static juce::String tipNote (const juce::String& tip) { return tip.fromFirstOccurrenceOf (juce::String::charToString (quickTipNote), false, false).trim(); }
static juce::StringArray tipKeys (const juce::String& head)
{
    auto keys = juce::StringArray::fromTokens (head.fromFirstOccurrenceOf ("\t", false, false), "\t", {});
    keys.removeEmptyStrings();
    return keys;
}

static constexpr float tipNoteWidth = 360.0f; // (a longer note wraps)

static juce::TextLayout noteLayout (const juce::String& note)
{
    juce::AttributedString s (note);
    s.setFont (theme::font (theme::type::small));
    s.setColour (theme::colour::textSecondary);
    s.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout layout;
    layout.createLayout (s, tipNoteWidth);
    return layout;
}

static bool tipWraps (const juce::String& tip)
{
    return ! tip.containsChar ('\t') && ! tip.containsChar (quickTipNote) && textcache::stringWidth (tipNameFont(), tip) + 2.0f * tipPadX > tipWrapWidth;
}

juce::Rectangle<int> quickTipSize (const juce::String& tip)
{
    if (tipWraps (tip))
    {
        const auto layout = wrappedTip (tip);
        return { 0, 0, (int) std::ceil (tipWrapWidth) + 2, (int) std::ceil (layout.getHeight()) + 10 };
    }
    const auto head = tipHead (tip);
    const auto name = head.upToFirstOccurrenceOf ("\t", false, false);
    auto w = textcache::stringWidth (tipNameFont(), name);
    for (const auto& key : tipKeys (head))
        w += tipGap + textcache::stringWidth (tipKeyFont(), key) + tipCapPad;
    auto h = tipHeight;
    if (const auto note = tipNote (tip); note.isNotEmpty())
    {
        const auto layout = noteLayout (note);
        w = juce::jmax (w, layout.getWidth() + 1.0f);
        h += (int) std::ceil (layout.getHeight()) + 5;
    }
    return { 0, 0, (int) std::ceil (w + 2.0f * tipPadX) + 2, h };
}

void paintQuickTip (juce::Graphics& g, juce::Rectangle<float> bubble, const juce::String& tip)
{
    using namespace theme;
    const auto head = tipHead (tip), name = head.upToFirstOccurrenceOf ("\t", false, false);
    g.setColour (colour::bg0.withAlpha (0.96f));
    g.fillRoundedRectangle (bubble, radius::sm);
    g.setColour (colour::borderStrong.withAlpha (0.9f));
    g.drawRoundedRectangle (bubble.reduced (0.5f), radius::sm, 1.0f);

    if (tipWraps (tip))
    {
        wrappedTip (tip).draw (g, bubble.reduced (tipPadX, 5.0f));
        return;
    }
    auto text = bubble.reduced (tipPadX, 0.0f);
    if (const auto note = tipNote (tip); note.isNotEmpty())
        noteLayout (note).draw (g, text.withTrimmedTop ((float) tipHeight));
    text = text.withHeight (juce::jmin (text.getHeight(), (float) tipHeight));
    g.setColour (colour::textPrimary); // (round 190je, SG-25: the full token, was × 0.92)
    g.setFont (tipNameFont());
    const auto nameWidth = textcache::stringWidth (tipNameFont(), name);
    g.drawText (name, text.removeFromLeft (nameWidth + 1.0f), juce::Justification::centredLeft, false);

    for (const auto& key : tipKeys (head))
    {
        // the shortcut as a key cap, the way the hint bar shows keys (round 190je, SG-25: the text read 4.6:1 at × 0.85)
        text.removeFromLeft (tipGap);
        const auto keyWidth = textcache::stringWidth (tipKeyFont(), key) + tipCapPad;
        const auto cap = text.withWidth (juce::jmin (keyWidth, text.getWidth()))
                             .withSizeKeepingCentre (juce::jmin (keyWidth, text.getWidth()), juce::jmin (text.getHeight() - 4.0f, tipKeyFont().getHeight() + 4.0f));
        g.setColour (colour::bg4);
        g.fillRoundedRectangle (cap, radius::sm);
        g.setColour (colour::borderStrong);
        g.drawRoundedRectangle (cap.reduced (0.5f), radius::sm, 1.0f);
        g.setColour (colour::textPrimary);
        g.setFont (tipKeyFont());
        g.drawText (key, cap, juce::Justification::centred, false);
        text.removeFromLeft (cap.getWidth());
    }
}

juce::Rectangle<int> quickTipBounds (const juce::String& tip, juce::Rectangle<int> target, juce::Rectangle<int> area)
{
    auto r = quickTipSize (tip).withCentre ({ target.getCentreX(), 0 }).withY (target.getBottom() + 5);
    if (r.getBottom() > area.getBottom())
        r.setY (target.getY() - 5 - r.getHeight());
    return r.constrainedWithin (area);
}

struct QuickTipWindow::Look final : juce::LookAndFeel_V4
{
    juce::Rectangle<int> target; // screen bounds of the control the tip is for

    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parentArea) override
    {
        return quickTipBounds (tip, target.isEmpty() ? juce::Rectangle<int> (pos.x, pos.y, 1, 16) : target, parentArea);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& tip, int width, int height) override
    {
        paintQuickTip (g, juce::Rectangle<int> (width, height).toFloat(), tip);
    }
};

QuickTipWindow::QuickTipWindow() : juce::TooltipWindow (nullptr, 400), look (std::make_unique<Look>())
{
    setOpaque (false);
    setLookAndFeel (look.get());
}

float QuickTipWindow::scaleFor (const juce::Component* underMouse)
{
    const auto global = juce::Desktop::getInstance().getGlobalScaleFactor();
    return underMouse != nullptr ? juce::Component::getApproximateScaleFactorForComponent (underMouse) * global : global;
}

float QuickTipWindow::getDesktopScaleFactor() const
{
    return scaleForPointerOn (juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse());
}

float QuickTipWindow::scaleForPointerOn (const juce::Component* underMouse) const
{
    // issues #401 / #403 (round 190vl): the pointer on the bubble itself (X11 gives its window the moves), or a scale
    // question that comes back here through another window: the bubble keeps the scale it has
    const auto fallback = lastScale > 0.0f ? lastScale : juce::Desktop::getInstance().getGlobalScaleFactor();
    if (askingScale || (underMouse != nullptr && (underMouse == this || isParentOf (underMouse))))
        return fallback;
    const juce::ScopedValueSetter<bool> asking (askingScale, true);
    const auto scale = scaleFor (underMouse);
    if (scale > 0.0f && std::isfinite (scale))
        lastScale = scale;
    return lastScale > 0.0f ? lastScale : fallback;
}

QuickTipWindow::~QuickTipWindow()
{
    hideTip();
    setLookAndFeel (nullptr);
}

void QuickTipWindow::showHeld (const juce::String& text)
{
    if (text == held)
        return;
    held = text;
    if (held.isEmpty())
    {
        hideTip();
        return;
    }
    look->target = {}; // (under the pointer, not under a control)
    displayTip (juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt(), held);
}

juce::String QuickTipWindow::getTipFor (juce::Component& c)
{
    if (held.isNotEmpty())
        return {};
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown() || c.isCurrentlyBlockedByAnotherModalComponent())
        return {};
    // issue #541 (round 191ab): no bubble once LYNX has left the front (it stayed over the other app while the pointer rested on
    // a control; JUCE's own tooltips ask the same)
    if (appLeftFront())
        return {};

    // (issue #553) several controls drawn by one component: the one under the mouse
    if (const auto* source = dynamic_cast<const QuickTipSource*> (&c); source != nullptr && c.isEnabled())
    {
        juce::Rectangle<int> area;
        if (const auto tip = source->quickTipAt (c.getMouseXYRelative(), area); tip.isNotEmpty())
        {
            look->target = c.localAreaToGlobal (area);
            return tip;
        }
    }

    // the control itself or the component it is drawn in (a button's inner parts)
    auto* owner = &c;
    for (int depth = 0; owner != nullptr && depth < 3 && quickTipOf (*owner).isEmpty(); ++depth)
        owner = owner->getParentComponent();

    if (owner == nullptr || quickTipOf (*owner).isEmpty() || ! owner->isEnabled())
        return {};

    look->target = owner->getScreenBounds();
    return quickTipOf (*owner);
}

// --- last tweaked read-out (round 162d) -------------------------------------------------------------------------

TweakReadout::TweakReadout()
{
    setRepaintsOnMouseActivity (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTooltip (tr ("Last tweaked parameter: the control you moved last and its value. Click for its menu (automation clip, link to controller, events, value)"));
    setHint (*this, tr ("Last tweaked parameter: [LMB] its menu (create automation clip, link to controller, edit events, init song with this position, value)"),
             true, true);
}

void TweakReadout::setContent (const juce::String& newName, const juce::String& newValue)
{
    if (newName == name && newValue == value)
        return;
    if (newName == name && newValue != value)
    {
        startTimer (900); // (lit while it runs)
    }
    name = newName;
    value = newValue;
    repaint();
}

void TweakReadout::paint (juce::Graphics& g)
{
    using namespace theme;
    auto r = getLocalBounds().toFloat().reduced (0.0f, 1.0f);
    const auto hover = isMouseOver();
    fillRoundRect (g, r, radius::md, hover ? colour::bg4 : colour::bg1);
    if (hover)
    {
        g.setColour (colour::borderStrong);
        g.drawRoundedRectangle (r.reduced (0.5f), radius::md, 1.0f);
    }
    r = r.reduced (6.0f, 0.0f);
    // round 170e (Busy Works review #2: "I can't tell what that is"): a knob icon and a "LAST TWEAKED" caption over the
    // parameter's name, as the toolbar's SNAP / PATTERN captions
    icons::draw (g, Icon::tweak, r.removeFromLeft (17.0f).withSizeKeepingCentre (16.0f, 16.0f),
                 name.isNotEmpty() ? colour::automation : colour::textDisabled);
    r.removeFromLeft (6.0f);

    const auto fresh = isTimerRunning(); // (round 192b: a clock of its own said "over" 50 ms before the repaint came)
    if (name.isNotEmpty() && value.isNotEmpty())
    {
        const juce::Font valueFont (font (type::small, true));
        const auto w = juce::jmin (r.getWidth() * 0.4f, textcache::stringWidth (valueFont, value) + 14.0f);
        const auto valueArea = r.removeFromRight (juce::jmax (36.0f, w)).reduced (0.0f, 3.0f);
        g.setColour (fresh ? colour::accentMuted : colour::bg3);
        g.fillRoundedRectangle (valueArea, radius::sm);
        g.setColour (colour::textPrimary);
        g.setFont (valueFont);
        g.drawFittedText (value, valueArea.toNearestInt(), juce::Justification::centred, 1, 1.0f);
        r.removeFromRight (6.0f);
    }

    const auto twoLines = r.getHeight() >= 22.0f;
    if (twoLines)
    {
        auto caption = r.removeFromTop (r.getHeight() * 0.42f);
        g.setFont (font (type::caption - 1.0f, true));
        g.setColour (colour::textDisabled);
        g.drawFittedText (tr ("LAST TWEAKED"), caption.withTrimmedTop (2.0f).toNearestInt(), juce::Justification::bottomLeft, 1, 1.0f);
    }
    g.setFont (font (type::small));
    if (name.isEmpty())
    {
        g.setColour (colour::textDisabled);
        g.drawFittedText (twoLines ? tr ("none yet: move any knob") : tr ("Last tweaked: none"), r.toNearestInt(),
                          twoLines ? juce::Justification::topLeft : juce::Justification::centredLeft, 1, 1.0f);
        return;
    }
    g.setColour (hover ? colour::textPrimary : colour::textSecondary);
    g.drawFittedText (twoLines ? name : tr ("Last tweaked: {0}", { name }), r.toNearestInt(),
                      twoLines ? juce::Justification::topLeft : juce::Justification::centredLeft, 1, 1.0f);
}

void TweakReadout::mouseDown (const juce::MouseEvent&)
{
    if (onClick)
        onClick();
}

} // namespace lynx::ui
