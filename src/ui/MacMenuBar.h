#pragma once

#include <functional>
#include <map>
#include <optional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "core/MacMenuBar.h"

namespace lynx
{
// Issue #322 (round 190sw, core/MacMenuBar.h): the menu bar model macOS's system menu bar shows. It forwards to the window's
// own model (MainComponent: the same names, the same menus, built when a menu opens) and changes each menu on the way:
//  - the shortcut LYNX writes after a tab ("Save\t⌘S") leaves the title and becomes the item's key equivalent, so macOS
//    draws it right-aligned the Mac way (JUCE sets an NSMenuItem's key equivalent from a command manager's key mapping:
//    each shortcut gets a command id here, the item keeps its own action);
//  - the rest (ticks, disabled items, submenus, section headers) is as in the window.
// A key goes to the focused LYNX panel first (JUCE's performKeyEquivalent: the view, then the menu), so a shortcut a panel
// takes runs once; the menu runs it only when no panel took the key.
class MacMenuModel final : public juce::MenuBarModel,
                           private juce::MenuBarModel::Listener
{
public:
    // `keyFor`: the key press a shortcut's display text stands for (nothing: the item gets no key equivalent)
    MacMenuModel (juce::MenuBarModel& source, std::function<std::optional<juce::KeyPress> (const juce::String&)> keyFor);
    ~MacMenuModel() override;

    juce::StringArray getMenuBarNames() override { return source.getMenuBarNames(); }
    juce::PopupMenu getMenuForIndex (int index, const juce::String& name) override;
    void menuItemSelected (int itemId, int topLevelIndex) override { source.menuItemSelected (itemId, topLevelIndex); }

    // Whether macOS can take `key` as a menu item's key equivalent: JUCE passes the key's character (or its key code) to
    // NSMenuItem setKeyEquivalent, which throws (and ends the app) when that string is nil. On a Mac, KeyPress::insertKey is
    // -1 (no Insert key), which made one: the first macOS CI run of this model died at "Invalid parameter not satisfying:
    // aKeyEquivalent != nil". Keys without a usable code point stay without an equivalent (the item still works).
    static bool usableKey (const juce::KeyPress& key) noexcept;

    // The menu as the system menu bar gets it (see above; for the checks too)
    juce::PopupMenu convert (const juce::PopupMenu& menu);
    juce::ApplicationCommandManager& commands() noexcept { return keys; }

    // In or out of macOS's menu bar (`appleItems`: About and Settings in the application menu). No-op off macOS.
    void install (bool on, const juce::PopupMenu* appleItems);
    bool isInstalled() const noexcept { return installed; }

private:
    void menuBarItemsChanged (juce::MenuBarModel*) override { menuItemsChanged(); }
    void menuCommandInvoked (juce::MenuBarModel*, const juce::ApplicationCommandTarget::InvocationInfo&) override {}
    int commandFor (const juce::KeyPress& key);

    juce::MenuBarModel& source;
    std::function<std::optional<juce::KeyPress> (const juce::String&)> keyFor;
    juce::ApplicationCommandManager keys;
    std::map<juce::String, int> commandOfKey; // (KeyPress::getTextDescription -> its command id)
    bool installed = false;
};
} // namespace lynx
