#include "ui/MacMenuBar.h"
#include "engine/SafeText.h"

#include <cstdio>

namespace lynx
{
MacMenuModel::MacMenuModel (juce::MenuBarModel& s, std::function<std::optional<juce::KeyPress> (const juce::String&)> k)
    : source (s), keyFor (std::move (k))
{
    source.addListener (this);
}

MacMenuModel::~MacMenuModel()
{
    install (false, nullptr);
    source.removeListener (this);
}

juce::PopupMenu MacMenuModel::getMenuForIndex (int index, const juce::String& name)
{
    return convert (source.getMenuForIndex (index, name));
}

int MacMenuModel::commandFor (const juce::KeyPress& key)
{
    const auto description = key.getTextDescription();
    if (const auto found = commandOfKey.find (description); found != commandOfKey.end())
        return found->second;
    const auto id = 0x4c590000 + (int) commandOfKey.size() + 1; // ('LY'; any id the window's own model doesn't use)
    juce::ApplicationCommandInfo info (id);
    info.shortName = description;
    info.defaultKeypresses.add (key);
    keys.registerCommand (info);
    commandOfKey[description] = id;
    return id;
}

bool MacMenuModel::usableKey (const juce::KeyPress& key) noexcept
{
    if (! key.isValid() || key.getKeyCode() <= 0 || key.getKeyCode() == juce::KeyPress::backspaceKey || key.getKeyCode() == juce::KeyPress::deleteKey)
        return false;
    const auto c = key.getTextCharacter() != 0 ? key.getTextCharacter() : (juce::juce_wchar) key.getKeyCode();
    return c > 0 && c < 0x110000 && ! (c >= 0xd800 && c <= 0xdfff);
}

juce::PopupMenu MacMenuModel::convert (const juce::PopupMenu& menu)
{
    juce::PopupMenu out;
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
    {
        auto item = it.getItem(); // (a copy, submenu included)
        if (item.subMenu != nullptr)
            item.subMenu = std::make_unique<juce::PopupMenu> (convert (*item.subMenu));
        if (! item.isSeparator && ! item.isSectionHeader)
        {
            const auto parts = macmenu::split (item.text.toStdString());
            item.text = lynx::utf8text::toJuce (parts.title);
            if (! parts.shortcut.empty() && item.subMenu == nullptr && item.action != nullptr && keyFor)
                if (const auto key = keyFor (lynx::utf8text::toJuce (parts.shortcut)); key.has_value() && usableKey (*key))
                {
                    item.commandManager = &keys;
                    item.itemID = commandFor (*key);
                }
        }
        out.addItem (std::move (item));
    }
    return out;
}

void MacMenuModel::install (bool on, const juce::PopupMenu* appleItems)
{
#if JUCE_MAC
    // (one line on stderr each time: the macOS CI self-test log shows how far it got)
    if (on)
    {
        std::fprintf (stderr, "LYNX: menus into the macOS menu bar\n");
        juce::MenuBarModel::setMacMainMenu (this, appleItems);
        std::fprintf (stderr, "LYNX: menus in the macOS menu bar\n");
    }
    else if (installed && juce::MenuBarModel::getMacMainMenu() == this)
        juce::MenuBarModel::setMacMainMenu (nullptr);
    installed = on;
#else
    juce::ignoreUnused (on, appleItems);
    installed = false;
#endif
}
} // namespace lynx
