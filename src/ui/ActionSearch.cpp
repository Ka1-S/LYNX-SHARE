#include "ui/ActionSearch.h"
#include "engine/SafeText.h"
#include "engine/SafeWrite.h"

#include "platform/Paths.h"
#include "ui/HintBar.h" // (round 190yl: a row's hint)
#include "ui/ValueControl.h" // (round 190yl: the field's hint, ui::setHint)
#include "ui/I18n.h"
#include "ui/Icons.h" // (round 190ss: the pin)
#include "ui/Theme.h"
#include "ui/KeyText.h" // round 190uv (issue #395: the footer's keys)
#include "ui/TextCache.h"

namespace lynx
{
namespace
{
juce::String whereName (keys::Context c)
{
    switch (c)
    {
        case keys::Context::global: return tr ("Everywhere");
        case keys::Context::channelRack: return tr ("Channel Rack");
        case keys::Context::pianoRoll: return tr ("Piano Roll");
        case keys::Context::playlist: return tr ("Playlist");
        case keys::Context::mixer: return tr ("Mixer");
        case keys::Context::browser: return tr ("Browser");
        case keys::Context::audioEditor: return tr ("Audio editor"); // (round 190zg-b)
        case keys::Context::tracker: return tr ("Tracker");
    }
    return {};
}

juce::File recentFile() { return platform::settingsFile ("command-palette-recent.txt"); }

std::string utf8 (const juce::String& s) { return s.toStdString(); }
} // namespace

std::vector<actionsearch::Entry> actionSearchEntries (const keys::KeyMap& map)
{
    std::vector<actionsearch::Entry> out;
    for (const auto& a : keys::actions())
    {
        if (! keys::isShown (a)) // (#486)
            continue;
        actionsearch::Entry e;
        e.id = a.id;
        e.text = tr (a.description).toStdString();
        e.english = a.description;
        e.where = whereName (a.context).toStdString();
        for (const auto& c : map.chordsFor (a.id))
            e.keys += (e.keys.empty() ? "" : "   ") + keys::displayString (c);
        out.push_back (std::move (e));
    }
    return out;
}

juce::String englishMenuPath (const juce::String& shownPath)
{
    juce::StringArray parts;
    auto rest = shownPath;
    for (auto at = rest.indexOf (" > "); at >= 0; at = rest.indexOf (" > "))
    {
        parts.add (rest.substring (0, at));
        rest = rest.substring (at + 3);
    }
    parts.add (rest);
    for (auto& part : parts)
    {
        part = part.trim();
        auto key = i18n::english (part);
        if (key == part && part.containsChar ('&')) // (a menu mnemonic's marker: the key has none)
            key = i18n::english (part.removeCharacters ("&"));
        part = key;
    }
    return parts.joinIntoString (" > ");
}

void addMenuItems (std::vector<PaletteItem>& out, const juce::PopupMenu& menu, const juce::String& path, const juce::String& skipSection)
{
    bool skipping = false;
    for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
    {
        const auto& item = it.getItem();
        if (item.isSectionHeader)
        {
            skipping = skipSection.isNotEmpty() && item.text == skipSection;
            continue;
        }
        if (item.isSeparator)
        {
            skipping = false;
            continue;
        }
        if (skipping)
            continue;
        auto text = item.text;
        auto keysText = item.shortcutKeyDescription;
        if (const auto tab = text.indexOfChar ('\t'); tab >= 0)
        {
            keysText = text.substring (tab + 1).trim();
            text = text.substring (0, tab);
        }
        text = text.trim();
        if (text.isEmpty())
            continue;
        if (item.subMenu != nullptr)
        {
            addMenuItems (out, *item.subMenu, path + " > " + text, skipSection);
            continue;
        }
        if (! item.action || item.customComponent != nullptr)
            continue;
        PaletteItem p;
        p.entry.kind = actionsearch::Kind::menu;
        // round 190ss: the id is the item's English path, so a pin or a recent entry outlives a change of language
        p.entry.id = utf8 ("menu:" + englishMenuPath (path + " > " + text));
        p.entry.text = utf8 (text);
        p.entry.english = utf8 (i18n::english (text));
        p.entry.where = utf8 (path);
        p.entry.keys = utf8 (keysText);
        p.entry.enabled = item.isEnabled;
        if (item.isTicked)
            p.entry.state = utf8 (tr ("on"));
        p.run = [action = item.action, enabled = item.isEnabled] {
            if (! enabled)
                return false;
            action();
            return true;
        };
        out.push_back (std::move (p));
    }
}

std::function<void (juce::PopupMenu&, const actionsearch::Entry&)>& ActionSearchOverlay::rowMenuHook()
{
    static std::function<void (juce::PopupMenu&, const actionsearch::Entry&)> hook;
    return hook;
}

std::function<bool (const std::string&)>& ActionSearchOverlay::pinnedHook()
{
    static std::function<bool (const std::string&)> hook;
    return hook;
}

std::vector<std::string>& ActionSearchOverlay::recentIds()
{
    static std::vector<std::string> ids = [] {
        std::vector<std::string> v;
        juce::StringArray lines;
        lines.addLines (safewrite::loadTextLatest (recentFile()));
        for (const auto& l : lines)
            if (l.trim().isNotEmpty() && v.size() < 20)
                v.push_back (l.trim().toStdString());
        return v;
    }();
    return ids;
}

// Issue #395 (round 190uv, stabbing-emoji): the palette's footer. The action first, then its key as a key cap (the hint bar's
// and the quick tips' caps: bg4, the strong border, small corners), the keys as the platform writes them (macOS ↑ / ↓, ↩, ⎋;
// core/KeyText.h); the item count apart on the right ("1539 items", "1 item"). A message (an item that can't run) takes the
// footer's place until the next search.
class PaletteFooter final : public juce::Component
{
public:
    void setCount (int n)
    {
        count = n;
        message.clear();
        repaint();
    }
    void setMessage (const juce::String& m)
    {
        message = m;
        repaint();
    }

    // the keys' line: words and key caps in the translation's order ({0} {1} {2} are the caps)
    struct Part
    {
        juce::String text;
        bool key = false;
    };
    static std::vector<Part> keyParts()
    {
        using lynx::keytext::displayOs;
        using lynx::keytext::keyName;
        const juce::String keysText[] = { lynx::utf8text::toJuce ((keyName (keys::up, displayOs()) + " / " + keyName (keys::down, displayOs()))),
                                          lynx::utf8text::toJuce (keyName (keys::enter, displayOs())),
                                          lynx::utf8text::toJuce (keyName (keys::escape, displayOs())) };
        std::vector<Part> parts;
        auto rest = tr ("Pick: {0}   Run: {1}   Close: {2}");
        while (rest.isNotEmpty())
        {
            const auto open = rest.indexOfChar ('{');
            const auto close = open >= 0 ? rest.indexOfChar (open, '}') : -1;
            const auto n = close > open + 1 ? rest.substring (open + 1, close).getIntValue() : -1;
            if (open < 0 || close < 0 || n < 0 || n > 2)
            {
                parts.push_back ({ rest, false });
                break;
            }
            if (open > 0)
                parts.push_back ({ rest.substring (0, open), false });
            parts.push_back ({ keysText[n], true });
            rest = rest.substring (close + 1);
        }
        return parts;
    }
    juce::String countText() const { return count == 1 ? tr ("1 item") : tr ("{0} items", { juce::String (count) }); }
    // "Pick: [↑ / ↓]   Run: [↩]   Close: [⎋] | 1539 items" (checks); the message when one shows
    juce::String plainText() const
    {
        if (message.isNotEmpty())
            return message;
        juce::String out;
        for (const auto& p : keyParts())
            out << (p.key ? "[" + p.text + "]" : p.text);
        return out + " | " + countText();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        const juce::Font textFont (font (type::small)), keyFont (font (type::caption - 1.0f, true));
        auto r = getLocalBounds().toFloat();
        if (message.isNotEmpty())
        {
            g.setFont (textFont);
            g.setColour (colour::textSecondary);
            g.drawFittedText (message, r.toNearestInt(), juce::Justification::centredLeft, 1, 1.0f);
            return;
        }
        // the count on the right
        const auto counted = countText();
        g.setFont (textFont);
        g.setColour (colour::textSecondary);
        const auto countWidth = textcache::stringWidth (textFont, counted) + 2.0f;
        g.drawText (counted, r.removeFromRight (countWidth), juce::Justification::centredRight, false);
        r.removeFromRight (12.0f);
        // the actions and their keys
        auto x = r.getX();
        for (const auto& p : keyParts())
        {
            if (p.key)
            {
                const auto w = textcache::stringWidth (keyFont, p.text) + 10.0f;
                if (x + w > r.getRight())
                    break;
                const auto cap = juce::Rectangle<float> (x, r.getY(), w, r.getHeight()).withSizeKeepingCentre (w, juce::jmin (r.getHeight(), keyFont.getHeight() + 5.0f));
                g.setColour (colour::bg4);
                g.fillRoundedRectangle (cap, radius::sm);
                g.setColour (colour::borderStrong);
                g.drawRoundedRectangle (cap.reduced (0.5f), radius::sm, 1.0f);
                g.setColour (colour::textPrimary);
                g.setFont (keyFont);
                g.drawText (p.text, cap, juce::Justification::centred, false);
                x += w;
            }
            else
            {
                const auto w = textcache::stringWidth (textFont, p.text);
                if (x + w > r.getRight())
                    break;
                g.setColour (colour::textSecondary);
                g.setFont (textFont);
                g.drawText (p.text, juce::Rectangle<float> (x, r.getY(), w + 1.0f, r.getHeight()), juce::Justification::centredLeft, false);
                x += w;
            }
        }
    }

private:
    int count = 0;
    juce::String message;
};

class ActionSearchOverlay::Panel final : public juce::Component, private juce::ListBoxModel
{
public:
    Panel (ActionSearchOverlay& o, std::vector<PaletteItem> all) : owner (o), items (std::move (all))
    {
        entries.reserve (items.size());
        for (const auto& i : items)
            entries.push_back (i.entry);
        field.setTextToShowWhenEmpty (tr ("Search commands, menus, LYNX extras, settings and recent projects"), theme::colour::textDisabled);
        field.setFont (theme::font (theme::type::body));
        field.onTextChange = [this] { refilter(); };
        field.onReturnKey = [this] { owner.runSelected(); };
        field.onEscapeKey = [this] { owner.close(); };
        field.onArrow = [this] (int delta) { step (delta); };
        addAndMakeVisible (field);
        ui::setHint (field, tr ("Type to search. Up / Down choose a row, Enter runs it, Esc closes")); // (round 190yl, aa4de1)
        list.setModel (this);
        list.setRowHeight (26);
        list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg2);
        list.setWantsKeyboardFocus (false);
        list.addMouseListener (this, true); // (round 190yl, audit C-palette aa4de1: the row under the mouse)
        addAndMakeVisible (list);
        addAndMakeVisible (note);
        // round 190xt (audit UX-palette-D01): no match says so and what to try, not only "0 items"
        nothingLine.setJustificationType (juce::Justification::centredTop);
        nothingLine.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        nothingLine.setFont (theme::font (theme::type::small));
        nothingLine.setInterceptsMouseClicks (false, false);
        addChildComponent (nothingLine);
        refilter();
    }

    void refilter()
    {
        if (! extended && owner.moreItems != nullptr && field.getText().trim().isNotEmpty()) // (round 191u: the rows a search adds)
        {
            extended = true;
            owner.moreItems (items);
            entries.clear();
            entries.reserve (items.size());
            for (const auto& i : items)
                entries.push_back (i.entry);
        }
        shown = actionsearch::find (entries, field.getText().toStdString(), ActionSearchOverlay::recentIds());
        list.updateContent();
        list.selectRow (0);
        list.repaint();
        note.setCount ((int) shown.size()); // (issue #395: "Pick: [↑ / ↓]  Run: [↩]  Close: [⎋]", the count on the right)
        const auto typed = field.getText().trim();
        nothingLine.setText (tr ("Nothing matches \"{0}\". Try fewer letters or another word.", { typed }), juce::dontSendNotification);
        nothingLine.setVisible (shown.empty() && typed.isNotEmpty());
    }

    void step (int delta)
    {
        if (shown.empty())
            return;
        const auto row = juce::jlimit (0, (int) shown.size() - 1, list.getSelectedRow() + delta);
        list.selectRow (row);
        list.scrollToEnsureRowIsOnscreen (row);
    }

    int selectedIndex() const
    {
        const auto row = list.getSelectedRow();
        return juce::isPositiveAndBelow (row, (int) shown.size()) ? shown[(std::size_t) row] : -1;
    }

    std::string selectedId() const
    {
        const auto i = selectedIndex();
        return i >= 0 ? entries[(std::size_t) i].id : std::string();
    }

    void cannotRun (bool disabled)
    {
        note.setMessage (disabled ? tr ("That item can't be used now (it is greyed in its menu too).")
                                  : tr ("That action can't run here: open or click its panel first."));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::colour::bg3);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), theme::radius::lg);
        g.setColour (theme::colour::outline);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), theme::radius::lg, 1.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        field.setBounds (r.removeFromTop (30));
        r.removeFromTop (6);
        note.setBounds (r.removeFromBottom (20));
        r.removeFromBottom (4);
        list.setBounds (r);
        nothingLine.setBounds (r.reduced (8, 12));
    }

    void grabField (bool selectAll = false)
    {
        field.grabKeyboardFocus();
        if (selectAll) // (round 190zc-W, C-palette acc5ed: the last query comes back selected, so typing replaces it)
            field.selectAll();
    }
    juce::String text() const { return field.getText(); }

    // issue #387 (round 190ur): a click on the box's own area (its edge, the gaps between its parts) gives the keys back to
    // its text box: typing goes on, Esc closes
    void mouseDown (const juce::MouseEvent&) override { grabField(); }
    void setText (const juce::String& t)
    {
        field.setText (t, false);
        refilter(); // (a TextEditor tells its listeners later, by a message)
    }
    int count() const { return (int) shown.size(); }

    struct Field final : juce::TextEditor
    {
        std::function<void (int)> onArrow;
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (onArrow && (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::downKey)))
            {
                onArrow (k.isKeyCode (juce::KeyPress::upKey) ? -1 : 1);
                return true;
            }
            if (onArrow && (k.isKeyCode (juce::KeyPress::pageUpKey) || k.isKeyCode (juce::KeyPress::pageDownKey)))
            {
                onArrow (k.isKeyCode (juce::KeyPress::pageUpKey) ? -10 : 10);
                return true;
            }
            return juce::TextEditor::keyPressed (k);
        }
    };

private:
    int getNumRows() override { return (int) shown.size(); }

    static juce::String kindTag (const actionsearch::Entry& e)
    {
        switch (e.kind)
        {
            case actionsearch::Kind::action: return lynx::utf8text::toJuce (e.where);
            case actionsearch::Kind::menu: return lynx::utf8text::toJuce (e.where);
            case actionsearch::Kind::extra: return tr ("LYNX extras") + " > " + lynx::utf8text::toJuce (e.where);
            case actionsearch::Kind::setting: // (round 190qx: an option shows its page and section)
                return e.where.empty() ? tr ("Settings") : lynx::utf8text::toJuce (e.where);
            case actionsearch::Kind::recent: return tr ("Recent projects");
            // round 191u (round 2, item a1): where the row comes from (Instruments / Effects, the Tools guide's group, Help...)
            case actionsearch::Kind::plugin:
            case actionsearch::Kind::guide:
            case actionsearch::Kind::help:
            case actionsearch::Kind::layout: return lynx::utf8text::toJuce (e.where);
        }
        return {};
    }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size()))
            return;
        const auto& e = entries[(std::size_t) shown[(std::size_t) row]];
        if (selected)
            g.fillAll (theme::colour::accentMuted);
        else if (row == hoverRow) // (round 190yl, aa4de1)
            g.fillAll (theme::colour::bg3);
        // round 190zc-W (C-palette 4ec475, UX-palette-D02): an action that works everywhere shows no place (it was
        // "Everywhere" on almost every row); its name takes that room
        const auto tag = e.kind == actionsearch::Kind::action && e.where == whereName (keys::Context::global).toStdString() ? juce::String() : kindTag (e);
        const auto keysWidth = juce::jmin (160, width / 5), whereWidth = tag.isEmpty() ? 0 : juce::jmin (200, width / 4);
        auto text = lynx::utf8text::toJuce (e.text);
        g.setFont (theme::font (theme::type::body));
        g.setColour (e.enabled ? theme::colour::textPrimary : theme::colour::textDisabled);
        const auto textWidth = width - keysWidth - whereWidth - 24;
        if (! e.state.empty())
        {
            // a switch: its state in a small pill after the name
            const auto state = lynx::utf8text::toJuce (e.state);
            const auto pill = juce::jmin (48, textWidth / 4);
            g.drawText (text, 10, 0, textWidth - pill - 6, height, juce::Justification::centredLeft, true);
            const juce::Rectangle<float> box ((float) (10 + textWidth - pill), (float) height * 0.5f - 8.0f, (float) pill - 4.0f, 16.0f);
            const auto on = state == tr ("on");
            g.setColour (on ? theme::colour::accent : theme::colour::bg5);
            g.fillRoundedRectangle (box, 8.0f);
            g.setColour (on ? juce::Colours::white : theme::colour::textSecondary);
            g.setFont (theme::font (theme::type::small, true));
            g.drawText (state, box, juce::Justification::centred, true);
        }
        else
            g.drawText (text, 10, 0, textWidth, height, juce::Justification::centredLeft, true);
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textSecondary);
        g.drawText (tag, width - keysWidth - whereWidth - 8, 0, whereWidth, height, juce::Justification::centredLeft, true);
        g.setColour (e.keys.empty() ? theme::colour::textDisabled : theme::colour::textPrimary);
        g.drawText (e.keys.empty() ? juce::String::fromUTF8 ("\xe2\x80\x94") : lynx::utf8text::toJuce (e.keys), width - keysWidth, 0, keysWidth - 8, height,
                    juce::Justification::centredRight, true);
        // round 190ss (#352): a pinned action shows the pin left of its place
        if (auto& pinned = ActionSearchOverlay::pinnedHook(); pinned != nullptr && pinned (e.id))
            icons::draw (g, Icon::pin, juce::Rectangle<float> ((float) (width - keysWidth - whereWidth - 26), (float) height * 0.5f - 8.0f, 16.0f, 16.0f),
                         theme::colour::accent);
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { owner.runSelected(); }

    // round 190ss (#352): a right-click on a row: Run, then (issue #351, round 190sr) "Change shortcut..." on a key-map action,
    // then the hooks' items (Pin to toolbar). One menu for both rounds (rollup 0.1.33 step 8)
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            owner.showRowMenu (row);
    }

public:
    juce::PopupMenu rowMenu (int row)
    {
        juce::PopupMenu menu;
        if (! juce::isPositiveAndBelow (row, (int) shown.size()))
            return menu;
        list.selectRow (row);
        const auto& e = entries[(std::size_t) shown[(std::size_t) row]];
        menu.addItem (tr ("Run"), e.enabled, false, [safe = juce::Component::SafePointer<ActionSearchOverlay> (&owner)] {
            if (safe != nullptr)
                safe->runSelected();
        });
        if (e.kind == actionsearch::Kind::action)
            menu.addItem (tr ("Change shortcut..."), owner.onChangeShortcut != nullptr, false, [this, id = e.id] {
                if (owner.onChangeShortcut)
                    owner.onChangeShortcut (id);
            });
        // round 190zc-W (C-palette 08f02a): the action's name and its keys, to paste into a note or a message
        menu.addItem (tr ("Copy name and keys"), [text = lynx::utf8text::toJuce (e.text), keys = lynx::utf8text::toJuce (e.keys)] {
            juce::SystemClipboard::copyTextToClipboard (keys.isEmpty() ? text : text + " (" + keys.trim() + ")");
        });
        if (auto& hook = ActionSearchOverlay::rowMenuHook(); hook != nullptr)
            hook (menu, e);
        return menu;
    }

private:
    // round 190yl (audit C-palette aa4de1): the row under the mouse is lit, and the hint bar says what a click does
    void mouseMove (const juce::MouseEvent& e) override { setHoverRow (list.getRowContainingPosition (e.getEventRelativeTo (&list).x, e.getEventRelativeTo (&list).y)); }
    void mouseExit (const juce::MouseEvent&) override
    {
        if (! list.getScreenBounds().contains (juce::Desktop::getMousePosition()))
            setHoverRow (-1);
    }
    void setHoverRow (int row)
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size()))
            row = -1;
        if (row == hoverRow)
            return;
        const auto old = std::exchange (hoverRow, row);
        list.repaintRow (old);
        list.repaintRow (row);
        if (row >= 0)
            ui::postHint ({ tr ("Click or Enter runs it; right-click to change its shortcut or pin it to the toolbar"), {}, false, false });
    }
    int hoverRow = -1;

    ActionSearchOverlay& owner;
    std::vector<PaletteItem> items;
    std::vector<actionsearch::Entry> entries;
    std::vector<int> shown;
    bool extended = false; // (round 191u: moreItems ran)
    Field field;
    juce::ListBox list;
    PaletteFooter note;
    juce::Label nothingLine; // (round 190xt)

    friend class ActionSearchOverlay;
};

juce::PopupMenu ActionSearchOverlay::rowMenuForCheck (int row) { return panel->rowMenu (row); }

void ActionSearchOverlay::setQueryAndSelectForCheck (const juce::String& text, int row)
{
    panel->setText (text);
    panel->list.selectRow (row);
}

juce::PopupMenu ActionSearchOverlay::rowMenuForSnapshot (int row) { return panel->rowMenu (row); }

void ActionSearchOverlay::showRowMenu (int row)
{
    panel->rowMenu (row).showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                                        [safe = juce::Component::SafePointer<ActionSearchOverlay> (this)] (int) {
                                            if (safe != nullptr)
                                                safe->panel->list.repaint(); // (a pin added or removed)
                                        });
}

// issue #387 (round 190ur): Esc reaching the palette's window with the keys nowhere (no component focused) or in a part
// that let it rise past the palette: the palette closes
struct ActionSearchOverlay::WindowKeys final : juce::KeyListener
{
    explicit WindowKeys (ActionSearchOverlay& o) : owner (o) {}
    ~WindowKeys() override { detach(); }

    void attachTo (juce::Component* window)
    {
        if (window == target.getComponent())
            return;
        detach();
        target = window;
        if (window != nullptr)
            window->addKeyListener (this);
    }
    void detach()
    {
        if (auto* t = target.getComponent())
            t->removeKeyListener (this);
        target = nullptr;
    }
    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        if (! key.isKeyCode (juce::KeyPress::escapeKey) || ! owner.isVisible())
            return false;
        owner.close();
        return true;
    }

    ActionSearchOverlay& owner;
    juce::Component::SafePointer<juce::Component> target;
};

ActionSearchOverlay::ActionSearchOverlay (std::vector<PaletteItem> items)
    : panel (std::make_unique<Panel> (*this, std::move (items))), windowKeys (std::make_unique<WindowKeys> (*this))
{
    setWantsKeyboardFocus (false);
    // issue #387 (round 190ur): a click in the palette leaves its keys where they are. In the Simple layout a click that
    // ended outside a text box gave the keys to the main window (MainComponent::simpleClickEnded, round 190fc), so after a
    // click on the box's edge Esc reached the window, not the palette
    getProperties().set ("lynxKeepsKeys", true);
    addAndMakeVisible (*panel);
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ActionSearchOverlay> (this)] {
        if (safe != nullptr && safe->isShowing())
            safe->panel->grabField (true);
    });
}

ActionSearchOverlay::~ActionSearchOverlay()
{
    windowKeys = nullptr; // (off the window before the panel goes)
}

void ActionSearchOverlay::close()
{
    if (onClose)
        onClose();
}

bool ActionSearchOverlay::keyPressed (const juce::KeyPress& key)
{
    if (key.isKeyCode (juce::KeyPress::escapeKey))
    {
        close();
        return true;
    }
    return false;
}

void ActionSearchOverlay::parentHierarchyChanged()
{
    if (windowKeys != nullptr)
        windowKeys->attachTo (getParentComponent() != nullptr ? getTopLevelComponent() : nullptr);
}

void ActionSearchOverlay::setQuery (const juce::String& text) { panel->setText (text); }
juce::String ActionSearchOverlay::query() const { return panel->text(); }
int ActionSearchOverlay::matchCount() const { return panel->count(); }
int ActionSearchOverlay::itemCount() const { return (int) panel->items.size(); }
juce::String ActionSearchOverlay::footerForCheck() const { return panel->note.plainText(); }
std::string ActionSearchOverlay::selectedId() const { return panel->selectedId(); }

bool ActionSearchOverlay::runSelected()
{
    const auto index = panel->selectedIndex();
    if (index < 0)
        return false;
    const auto& item = panel->items[(std::size_t) index];
    if (! item.run)
        return false;
    if (! item.entry.enabled)
    {
        panel->cannotRun (true);
        return false;
    }
    // (the box closes first, so the action finds the window as it was: its panel focused, nothing over it)
    auto run = item.run;
    auto close = onClose;
    const auto id = item.entry.id;
    setVisible (false);
    if (! run())
    {
        setVisible (true);
        panel->cannotRun (false);
        panel->grabField();
        return false;
    }
    actionsearch::noteRun (recentIds(), id);
    juce::StringArray lines;
    for (const auto& r : recentIds())
        lines.add (lynx::utf8text::toJuce (r));
    if (! platform::testMode())
        safewrite::saveSetting (recentFile(), lines.joinIntoString ("\n"));
    if (close)
        close();
    return true;
}

void ActionSearchOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.28f));
}

void ActionSearchOverlay::resized()
{
    const auto w = juce::jmin (760, getWidth() - 40), h = juce::jmin (460, getHeight() - 80);
    panel->setBounds ((getWidth() - w) / 2, juce::jmin (90, getHeight() / 8), w, h);
}

void ActionSearchOverlay::mouseDown (const juce::MouseEvent&)
{
    close();
}

void ActionSearchOverlay::parentSizeChanged()
{
    if (auto* p = getParentComponent())
        setBounds (p->getLocalBounds());
}
} // namespace lynx
