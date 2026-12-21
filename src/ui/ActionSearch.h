#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/ActionSearch.h"
#include "core/KeyMap.h"

namespace lynx
{
// One row of the command palette: what it shows (core/ActionSearch.h) and what Enter does (false: it can't run now; the
// box says so and stays).
struct PaletteItem
{
    actionsearch::Entry entry;
    std::function<bool()> run;
};

// #228 (round 190nq), a LYNX extra: the action search ("?"). Round 190on (research190oe P2): the command palette — the same
// box over the main window, with the key map's actions, the main menus' items, the LYNX extras' switches, the Settings
// pages and the recent projects, each with its place and its keys. Up / Down pick, Enter or a double click runs it, Esc
// or a click beside the box closes it (issue #387, round 190ur: Esc wherever the keys are; a click on the box's edge gives
// them back to its text box).
class ActionSearchOverlay final : public juce::Component
{
public:
    ActionSearchOverlay (std::vector<PaletteItem> items);
    ~ActionSearchOverlay() override;

    void setQuery (const juce::String& text); // (--snapshot / tests)
    juce::String query() const; // round 190zc-W (C-palette acc5ed): the typed text (kept for the next open)
    int matchCount() const;
    std::string selectedId() const;
    bool runSelected();
    int itemCount() const;
    juce::String footerForCheck() const; // issue #395 (round 190uv): "Pick: [Up / Down]   Run: [Enter]   Close: [Esc] | 1539 items"

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void parentSizeChanged() override;
    // issue #387 (round 190ur): Esc closes the palette wherever the keys are: its text box, any of its parts (the keys
    // rise to the overlay), or nowhere at all (the window's own key listener, while the palette is up)
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;

    std::function<void()> onClose; // the owner removes it (called once)
    // round 191u (perf): called once, at the first letter typed, with every row: it may add rows (the plugins, the Tools
    // guide, help, layouts) and change rows (other apps' words) that an empty query doesn't need, so opening costs no more
    std::function<void (std::vector<PaletteItem>&)> moreItems;
    // issue #351 (round 190sr): a key-map action's row, right-click › "Change shortcut...": the owner opens Manage shortcuts
    // on it, waiting for its new keys
    std::function<void (const std::string& id)> onChangeShortcut;
    juce::PopupMenu rowMenuForCheck (int row); // (the right-click menu of a shown row)
    void setQueryAndSelectForCheck (const juce::String& text, int row);

    // the ids run from the palette lately, the latest first (kept in the settings folder; they go first in the list)
    static std::vector<std::string>& recentIds();

    // Round 190ss (#352): a row's right-click menu gets the main window's items ("Pin to toolbar"), and a pinned row shows
    // a pin. Kept as hooks, so other rounds' row items (#351 "Change shortcut...") sit beside them in the same menu.
    static std::function<void (juce::PopupMenu&, const actionsearch::Entry&)>& rowMenuHook();
    static std::function<bool (const std::string&)>& pinnedHook();
    void showRowMenu (int row); // (--custom190ssshot: the menu of the row)
    juce::PopupMenu rowMenuForSnapshot (int row);

private:
    class Panel;
    std::unique_ptr<Panel> panel;
    struct WindowKeys;
    std::unique_ptr<WindowKeys> windowKeys;
    void close();
};

// The entries for every action of `map` (translated, with the keys the user has now).
std::vector<actionsearch::Entry> actionSearchEntries (const keys::KeyMap& map);

// The items of `menu` (its submenus too), as palette items: "File > Export > MP3 file...", their shortcut text (after a
// tab or in the item's shortcut column), ticked = "on", greyed when disabled. Items without an action, headers and
// separators are left out; so are the items under a section heading named `skipSection` (the File menu's recent
// projects: the palette lists them itself).
// Round 190ss: "Datei > Exportieren > MP3..." -> "File > Export > MP3..." (each part's English key; a part that is no
// translation, as a project's name, stays as it is): the menu entries' ids
juce::String englishMenuPath (const juce::String& shownPath);

void addMenuItems (std::vector<PaletteItem>& out, const juce::PopupMenu& menu, const juce::String& path, const juce::String& skipSection = {});
} // namespace lynx
