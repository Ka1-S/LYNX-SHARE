#pragma once

// Round 190tr (#300): Customize › Menus — the user's own menus (core/MenuCustom.h, ui/MenuCustomUi.h). REAPER's
// "Customize menus/toolbars" is the model: a menu box (the main menus, the main context menus and their submenus), the
// menu's items in a list with a check box each (shown / hidden), Move up / Move down (Alt+Up / Down), Add separator /
// Remove separator, a colour for the item's text (PhotoCraft's shortcut window, yannik's pictures in #300), Reset this
// menu and Reset all menus. Every change applies at once and is saved in the settings folder (menus.txt). The list shows
// the menu as it is built now (what the menu has at this moment: a recent project, a greyed item), hidden rows greyed.

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <string>
#include <vector>

#include "core/MenuCustom.h"

namespace lynx
{
class MenuEditorPage final : public juce::Component,
                             private juce::ListBoxModel
{
public:
    struct Host
    {
        std::function<juce::PopupMenu (const std::string& id)> buildMenu; // a menu as it opens now ("File", "Playlist track"...)
        std::function<void()> changed;                                    // the store changed (saved; the menu bar refreshes)
    };
    explicit MenuEditorPage (Host host);
    ~MenuEditorPage() override;

    void resized() override;
    void paint (juce::Graphics& g) override;
    bool keyPressed (const juce::KeyPress& key) override;
    void visibilityChanged() override;

    // (the round's check and the shots)
    void showMenu (const std::string& id);
    const std::string& currentMenu() const noexcept { return menuId; }
    int rowCount() const noexcept { return (int) rows.size(); }
    const menucustom::Placed& row (int i) const { return rows[(std::size_t) i]; }
    juce::String rowText (int i) const;
    void selectRow (int i);
    int selectedRow() const noexcept { return selected; }
    void toggleRow (int i);
    void moveSelected (int delta);
    void addSeparatorAfterSelected();
    void removeSelected();
    void setSelectedColour (int colour);
    void resetMenu();
    void resetAll();
    void offerUndo (const juce::String& text, menucustom::Store before); // round 190wt: the reset's notice can undo it
    juce::StringArray menuIds() const;

private:
    struct MenuRef
    {
        std::string id;      // "File", "File > Export"
        juce::String shown;  // translated, indented for a submenu
    };
    void fillMenuBox();
    void reload();           // the current menu rebuilt, its rows from the store
    void commit();           // rows → the store, saved
    void refreshButtons();
    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override;
    void selectedRowsChanged (int lastRowSelected) override;

    Host host;
    std::vector<MenuRef> menus;
    bool filled = false;
    std::string menuId;
    std::vector<menucustom::Placed> rows;
    juce::StringArray texts;           // by live index
    std::vector<bool> isSubmenu;       // by live index
    int selected = -1;
    juce::ComboBox menuBox, colourBox;
    // the list's own keys first: Alt+Up / Down move the item, Space shows / hides it (ListBox would move the selection)
    struct List final : public juce::ListBox
    {
        std::function<bool (const juce::KeyPress&)> onKey;
        bool keyPressed (const juce::KeyPress& key) override { return (onKey && onKey (key)) || juce::ListBox::keyPressed (key); }
    };
    List list;
    juce::TextButton upButton, downButton, addSepButton, removeSepButton, resetButton, resetAllButton;
    juce::ToggleButton shownToggle;
    juce::Label menuLabel, colourLabel, emptyNote;
};
} // namespace lynx
