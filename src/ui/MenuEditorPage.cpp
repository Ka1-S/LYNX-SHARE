#include "ui/MenuEditorPage.h"
#include "engine/SafeText.h"
#include "ui/KeyText.h" // round 190uv (issue #393)

#include "ui/HintBar.h"
#include "ui/I18n.h"
#include "ui/MenuCustomUi.h"
#include "ui/Notices.h" // round 190wt
#include "ui/Theme.h"

namespace lynx
{
namespace
{
constexpr int rowHeight = 22;
constexpr int checkWidth = 26;
}

MenuEditorPage::MenuEditorPage (Host h) : host (std::move (h))
{
    setWantsKeyboardFocus (true);
    menuLabel.setText (tr ("Menu"), juce::dontSendNotification);
    colourLabel.setText (tr ("Color"), juce::dontSendNotification);
    for (auto* l : { &menuLabel, &colourLabel })
    {
        l->setFont (theme::font (theme::type::small, true));
        l->setColour (juce::Label::textColourId, theme::colour::textSecondary);
        addAndMakeVisible (*l);
    }
    emptyNote.setFont (theme::font (theme::type::body));
    emptyNote.setColour (juce::Label::textColourId, theme::colour::textDisabled);
    emptyNote.setJustificationType (juce::Justification::centred);
    emptyNote.setText (tr ("Nothing to list now: this menu needs its object in the project (a clip of that kind, a channel). Add one, then come back."),
                       juce::dontSendNotification);
    addChildComponent (emptyNote);

    menuBox.onChange = [this] {
        const auto i = menuBox.getSelectedId() - 1;
        if (juce::isPositiveAndBelow (i, (int) menus.size()))
            showMenu (menus[(std::size_t) i].id);
    };
    addAndMakeVisible (menuBox);

    list.setModel (this);
    list.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key); };
    list.setRowHeight (rowHeight);
    list.setColour (juce::ListBox::backgroundColourId, theme::colour::bg1);
    list.setColour (juce::ListBox::outlineColourId, theme::colour::border);
    list.setOutlineThickness (1);
    list.setComponentID ("customize.menus.list");
    addAndMakeVisible (list);

    upButton.setButtonText (tr ("Move up"));
    downButton.setButtonText (tr ("Move down"));
    addSepButton.setButtonText (tr ("Add separator"));
    removeSepButton.setButtonText (tr ("Remove separator"));
    resetButton.setButtonText (tr ("Reset this menu"));
    resetAllButton.setButtonText (tr ("Reset all menus"));
    shownToggle.setButtonText (tr ("Shown in the menu"));
    upButton.onClick = [this] { moveSelected (-1); };
    downButton.onClick = [this] { moveSelected (1); };
    addSepButton.onClick = [this] { addSeparatorAfterSelected(); };
    removeSepButton.onClick = [this] { removeSelected(); };
    resetButton.onClick = [this] { resetMenu(); };
    resetAllButton.onClick = [this] { resetAll(); };
    shownToggle.onClick = [this] {
        if (juce::isPositiveAndBelow (selected, (int) rows.size()) && rows[(std::size_t) selected].hidden == shownToggle.getToggleState())
            toggleRow (selected);
    };
    for (int c = 0; c < menucustom::colourCount; ++c)
        colourBox.addItem (tr (menucustom::colourName (c)), c + 1);
    colourBox.onChange = [this] { setSelectedColour (colourBox.getSelectedId() - 1); };
    ui::setHint (upButton, tr ("Moves the item up in the menu (Alt+Up)"));
    ui::setHint (downButton, tr ("Moves the item down in the menu (Alt+Down)"));
    ui::setHint (addSepButton, tr ("Adds a separator under the chosen item"));
    ui::setHint (removeSepButton, tr ("Removes a separator you added (the menu's own separators can be hidden)"));
    ui::setHint (colourBox, tr ("The color of the item's text in the menu"));
    ui::setHint (resetButton, tr ("This menu and its submenus as LYNX builds them"));
    ui::setHint (resetAllButton, tr ("Every menu as LYNX builds it"));
    for (auto* c : std::initializer_list<juce::Component*> { &upButton, &downButton, &addSepButton, &removeSepButton, &resetButton, &resetAllButton,
                                                             &shownToggle, &colourBox })
        addAndMakeVisible (c);
    refreshButtons();
}

MenuEditorPage::~MenuEditorPage() { list.setModel (nullptr); }

void MenuEditorPage::visibilityChanged()
{
    if (isShowing() && ! filled)
        fillMenuBox();
}

juce::StringArray MenuEditorPage::menuIds() const
{
    juce::StringArray ids;
    for (const auto& m : menus)
        ids.add (lynx::utf8text::toJuce (m.id));
    return ids;
}

void MenuEditorPage::fillMenuBox()
{
    filled = true;
    menus.clear();
    menuBox.clear (juce::dontSendNotification);
    // a menu and its submenus (two levels: "File > Export", "Piano Roll > Edit > ...")
    std::function<void (const juce::PopupMenu&, const std::string&, int)> addSubs = [&] (const juce::PopupMenu& menu, const std::string& id, int depth) {
        if (depth > 2)
            return;
        const auto live = menuui::liveItems (menu);
        const auto shown = menuui::liveTexts (menu);
        for (int i = 0; i < (int) live.size(); ++i)
            if (const auto* sub = menuui::subMenuOf (menu, i); sub != nullptr && sub->getNumItems() > 0 && ! live[(std::size_t) i].header)
            {
                const auto subId = id + " > " + live[(std::size_t) i].key;
                menus.push_back ({ subId, juce::String::repeatedString ("      ", depth) + juce::String::fromUTF8 ("\xe2\x80\xba ") + shown[i] });
                addSubs (*sub, subId, depth + 1);
            }
    };
    const auto addTop = [&] (const char* id) {
        menus.push_back ({ id, tr (id) });
        if (host.buildMenu)
            addSubs (host.buildMenu (id), id, 1);
    };
    for (const auto* id : menucustom::mainMenus())
        addTop (id);
    const auto contextFrom = (int) menus.size();
    for (const auto* id : menucustom::contextMenus())
        addTop (id);
    for (int i = 0; i < (int) menus.size(); ++i)
    {
        if (i == contextFrom)
        {
            menuBox.addSeparator();
            menuBox.addSectionHeading (tr ("Context menus (right-click)"));
        }
        if (i == 0)
            menuBox.addSectionHeading (tr ("Main menu"));
        menuBox.addItem (menus[(std::size_t) i].shown, i + 1);
    }
    showMenu (menuId.empty() ? std::string (menucustom::mainMenus().front()) : menuId);
}

void MenuEditorPage::showMenu (const std::string& id)
{
    if (! filled)
        fillMenuBox();
    menuId = id;
    for (int i = 0; i < (int) menus.size(); ++i)
        if (menus[(std::size_t) i].id == id)
            menuBox.setSelectedId (i + 1, juce::dontSendNotification);
    selected = -1;
    reload();
}

void MenuEditorPage::reload()
{
    rows.clear();
    texts.clear();
    isSubmenu.clear();
    // the top menu built now, then down the path's keys
    const auto top = menuId.substr (0, menuId.find (" > "));
    juce::PopupMenu built;
    if (host.buildMenu)
        built = host.buildMenu (top);
    const juce::PopupMenu* menu = &built;
    for (auto at = menuId.find (" > "); at != std::string::npos && menu != nullptr;)
    {
        const auto next = menuId.find (" > ", at + 3);
        const auto key = menuId.substr (at + 3, next == std::string::npos ? std::string::npos : next - at - 3);
        const auto live = menuui::liveItems (*menu);
        const juce::PopupMenu* found = nullptr;
        for (int i = 0; i < (int) live.size() && found == nullptr; ++i)
            if (live[(std::size_t) i].key == key)
                found = menuui::subMenuOf (*menu, i);
        menu = found;
        at = next;
    }
    if (menu != nullptr)
    {
        const auto live = menuui::liveItems (*menu);
        texts = menuui::liveTexts (*menu);
        for (int i = 0; i < (int) live.size(); ++i)
            isSubmenu.push_back (menuui::subMenuOf (*menu, i) != nullptr);
        const auto& s = menuui::store();
        const auto it = s.menus.find (menuId);
        rows = menucustom::arrangeAll (live, it != s.menus.end() ? &it->second : nullptr);
    }
    emptyNote.setVisible (rows.empty());
    if (! juce::isPositiveAndBelow (selected, (int) rows.size()))
        selected = rows.empty() ? -1 : 0;
    list.updateContent();
    if (selected >= 0)
        list.selectRow (selected, true, true);
    else
        list.deselectAllRows();
    list.repaint();
    refreshButtons();
}

void MenuEditorPage::commit()
{
    auto& s = menuui::store();
    auto m = menucustom::menuOf (rows);
    if (m.isEmpty())
        s.menus.erase (menuId);
    else
        s.menus[menuId] = std::move (m);
    menuui::save();
    if (host.changed)
        host.changed();
    list.updateContent();
    list.repaint();
    refreshButtons();
}

juce::String MenuEditorPage::rowText (int i) const
{
    if (! juce::isPositiveAndBelow (i, (int) rows.size()))
        return {};
    const auto& r = rows[(std::size_t) i];
    if (r.separator)
        return menucustom::isUserSeparator (r.key) ? tr ("Separator (yours)") : tr ("Separator");
    auto text = juce::isPositiveAndBelow (r.live, texts.size()) ? texts[r.live] : lynx::utf8text::toJuce (r.key);
    if (r.live >= 0 && r.live < (int) isSubmenu.size() && isSubmenu[(std::size_t) r.live])
        text += juce::String::fromUTF8 ("  \xe2\x80\xba");
    return text;
}

void MenuEditorPage::selectRow (int i)
{
    selected = juce::isPositiveAndBelow (i, (int) rows.size()) ? i : -1;
    if (selected >= 0)
        list.selectRow (selected, false, true);
    refreshButtons();
}

void MenuEditorPage::toggleRow (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) rows.size()))
        return;
    auto& r = rows[(std::size_t) i];
    if (menucustom::isUserSeparator (r.key))
        return; // (removed, not hidden)
    r.hidden = ! r.hidden;
    commit();
}

void MenuEditorPage::moveSelected (int delta)
{
    if (menucustom::moveRow (rows, selected, delta))
    {
        selected += delta;
        commit();
        list.selectRow (selected, false, true);
    }
}

void MenuEditorPage::addSeparatorAfterSelected()
{
    if (rows.empty() && ! juce::isPositiveAndBelow (selected, 1))
        return;
    selected = menucustom::addSeparator (rows, selected);
    commit();
    list.selectRow (selected, false, true);
}

void MenuEditorPage::removeSelected()
{
    if (menucustom::removeRow (rows, selected))
    {
        selected = juce::jmin (selected, (int) rows.size() - 1);
        commit();
        if (selected >= 0)
            list.selectRow (selected, false, true);
    }
}

void MenuEditorPage::setSelectedColour (int colour)
{
    if (! juce::isPositiveAndBelow (selected, (int) rows.size()))
        return;
    auto& r = rows[(std::size_t) selected];
    if (r.separator || r.header || r.colour == colour)
        return;
    r.colour = juce::jlimit (0, menucustom::colourCount - 1, colour);
    commit();
}

// Round 190wt (audit W3 UX-customize-D01): "Reset this menu" / "Reset all menus" acted at once with no confirm and no undo,
// while the Shortcut manager asks first. The reset stays one click (as LYNX's other resets); its notice undoes it.
void MenuEditorPage::offerUndo (const juce::String& text, menucustom::Store before)
{
    ui::notify ({ ui::Notice::Kind::done, text, {}, tr ("Undo"),
                  [safe = juce::Component::SafePointer<MenuEditorPage> (this), before = std::move (before)] {
                      menuui::store() = before;
                      menuui::save();
                      if (safe == nullptr)
                          return;
                      if (safe->host.changed)
                          safe->host.changed();
                      safe->reload();
                  },
                  10000, "menus.reset" });
}

void MenuEditorPage::resetMenu()
{
    auto before = menuui::store();
    menuui::store().reset (menuId);
    menuui::save();
    if (host.changed)
        host.changed();
    reload();
    offerUndo (tr ("This menu is back to LYNX's own."), std::move (before));
}

void MenuEditorPage::resetAll()
{
    auto before = menuui::store();
    menuui::store() = {};
    menuui::save();
    if (host.changed)
        host.changed();
    reload();
    offerUndo (tr ("Every menu is back to LYNX's own."), std::move (before));
}

void MenuEditorPage::refreshButtons()
{
    const auto any = juce::isPositiveAndBelow (selected, (int) rows.size());
    const auto* r = any ? &rows[(std::size_t) selected] : nullptr;
    upButton.setEnabled (any && selected > 0);
    downButton.setEnabled (any && selected + 1 < (int) rows.size());
    addSepButton.setEnabled (! rows.empty());
    removeSepButton.setEnabled (r != nullptr && menucustom::isUserSeparator (r->key));
    shownToggle.setEnabled (r != nullptr && ! menucustom::isUserSeparator (r->key));
    shownToggle.setToggleState (r != nullptr && ! r->hidden, juce::dontSendNotification);
    if (const auto on = r != nullptr && ! r->separator && ! r->header; on != colourBox.isEnabled())
    {
        colourBox.setEnabled (on);
        colourBox.resized(); // (the look and feel sets the text's colour, greyed or not, when it places the text)
    }
    colourBox.setSelectedId (r != nullptr ? r->colour + 1 : 1, juce::dontSendNotification);
    const auto& s = menuui::store();
    resetButton.setEnabled (s.touches (menuId));
    resetAllButton.setEnabled (! s.isEmpty());
}

void MenuEditorPage::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (40); // (the explanation, painted)
    auto top = r.removeFromTop (30).reduced (0, 2);
    menuLabel.setBounds (top.removeFromLeft (70));
    menuBox.setBounds (top.withWidth (juce::jmin (top.getWidth(), 360)));
    r.removeFromTop (10);
    auto side = r.removeFromRight (170);
    r.removeFromRight (12);
    list.setBounds (r);
    emptyNote.setBounds (r.reduced (20));
    for (auto* b : { &upButton, &downButton })
    {
        b->setBounds (side.removeFromTop (28));
        side.removeFromTop (6);
    }
    side.removeFromTop (8);
    shownToggle.setBounds (side.removeFromTop (26));
    side.removeFromTop (4);
    colourLabel.setBounds (side.removeFromTop (20));
    colourBox.setBounds (side.removeFromTop (28));
    side.removeFromTop (14);
    for (auto* b : { &addSepButton, &removeSepButton })
    {
        b->setBounds (side.removeFromTop (28));
        side.removeFromTop (6);
    }
    resetAllButton.setBounds (side.removeFromBottom (28));
    side.removeFromBottom (6);
    resetButton.setBounds (side.removeFromBottom (28));
}

void MenuEditorPage::paint (juce::Graphics& g)
{
    g.setFont (theme::font (theme::type::small, true));
    g.setColour (theme::colour::textSecondary);
    g.drawFittedText (trKeys ("Hide, move or color the items of a menu, or add separators. Hidden items still run from the command palette ({0}) and from their shortcuts. Saved for you, not in the project.", { ui::keytext::action ("view.commandPalette") }),
                      getLocalBounds().withHeight (36), juce::Justification::topLeft, 2, 1.0f);
}

bool MenuEditorPage::keyPressed (const juce::KeyPress& key)
{
    const auto up = key.getKeyCode() == juce::KeyPress::upKey, down = key.getKeyCode() == juce::KeyPress::downKey;
    if (key.getModifiers().isAltDown() && (up || down))
    {
        moveSelected (up ? -1 : 1);
        return true;
    }
    if (key.getKeyCode() == juce::KeyPress::spaceKey)
    {
        toggleRow (selected);
        return true;
    }
    return false;
}

int MenuEditorPage::getNumRows() { return (int) rows.size(); }

void MenuEditorPage::paintListBoxItem (int i, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (! juce::isPositiveAndBelow (i, (int) rows.size()))
        return;
    const auto& r = rows[(std::size_t) i];
    if (isSelected)
    {
        g.setColour (theme::colour::accent.withAlpha (theme::alpha::wash));
        g.fillRect (0, 0, width, height);
    }
    // the check box: shown (a user separator has none: it is removed, not hidden)
    const auto box = juce::Rectangle<float> (8.0f, (float) (height - 12) * 0.5f, 12.0f, 12.0f);
    if (! menucustom::isUserSeparator (r.key))
    {
        g.setColour (theme::colour::outline);
        g.drawRoundedRectangle (box, 2.0f, 1.0f);
        if (! r.hidden)
        {
            g.setColour (theme::colour::accent);
            g.fillRoundedRectangle (box.reduced (2.5f), 1.5f);
        }
    }
    auto text = juce::Rectangle<int> (checkWidth + 4, 0, width - checkWidth - 10, height);
    if (r.separator)
    {
        g.setColour (r.hidden ? theme::colour::border : theme::colour::textDisabled);
        const auto y = (float) height * 0.5f;
        g.drawLine ((float) text.getX(), y, (float) text.getX() + 40.0f, y, 1.0f);
        g.setFont (theme::font (theme::type::small));
        g.drawText (rowText (i), text.withTrimmedLeft (48), juce::Justification::centredLeft, true);
        return;
    }
    g.setFont (theme::font (theme::type::body, r.header));
    auto colour = r.header ? theme::colour::textSecondary : theme::colour::textPrimary;
    if (r.colour > 0)
        colour = menuui::colourOf (r.colour);
    if (r.hidden)
        colour = theme::colour::textDisabled.withAlpha (0.8f);
    g.setColour (colour);
    g.drawText (rowText (i), text, juce::Justification::centredLeft, true);
    if (r.hidden)
    {
        g.setFont (theme::font (theme::type::small));
        g.setColour (theme::colour::textDisabled);
        g.drawText (tr ("hidden"), text, juce::Justification::centredRight, false);
    }
}

void MenuEditorPage::listBoxItemClicked (int i, const juce::MouseEvent& e)
{
    selectRow (i);
    if (e.x < checkWidth)
        toggleRow (i);
}

void MenuEditorPage::listBoxItemDoubleClicked (int i, const juce::MouseEvent&)
{
    // a submenu's row opens that submenu
    if (! juce::isPositiveAndBelow (i, (int) rows.size()))
        return;
    const auto& r = rows[(std::size_t) i];
    if (r.live >= 0 && r.live < (int) isSubmenu.size() && isSubmenu[(std::size_t) r.live])
    {
        const auto id = menuId + " > " + r.key;
        for (const auto& m : menus)
            if (m.id == id)
            {
                showMenu (id);
                return;
            }
    }
}

void MenuEditorPage::selectedRowsChanged (int lastRowSelected)
{
    if (lastRowSelected != selected)
    {
        selected = lastRowSelected;
        refreshButtons();
    }
}
} // namespace lynx
