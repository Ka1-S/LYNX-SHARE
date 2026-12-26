#include "engine/SafeWrite.h"
#include "ui/MenuCustomUi.h"
#include "engine/SafeText.h"

#include <map>
#include <utility>

#include "core/MenuMnemonic.h"
#include "platform/Paths.h"
#include "ui/I18n.h"

namespace lynx::menuui
{
namespace
{
bool persistentStore = false;

// "Text\tCtrl+S" → "Text"; the mnemonic marker out
juce::String plainText (const juce::String& shown)
{
    auto text = shown;
    if (const auto tab = text.indexOfChar ('\t'); tab >= 0)
        text = text.substring (0, tab);
    return text.removeCharacters (juce::String::charToString ((juce::juce_wchar) menumnemonic::mark)).trim(); // (a mnemonic's mark)
}

// "Metronome volume (100% (0.0 dB))..." → "Metronome volume...": the bracket that closes the text (before a closing "...")
juce::String withoutBracketValue (const juce::String& text)
{
    const auto dots = text.endsWith ("...");
    const auto body = dots ? text.dropLastCharacters (3) : text;
    if (! body.endsWithChar (')'))
        return text;
    int depth = 0;
    for (int i = body.length() - 1; i > 0; --i)
    {
        const auto c = body[i];
        if (c == ')')
            ++depth;
        else if (c == '(' && --depth == 0)
            return body[i - 1] == ' ' ? body.substring (0, i - 1).trim() + (dots ? "..." : "") : text;
    }
    return text;
}

juce::String englishOf (const juce::String& text)
{
    auto key = i18n::english (text);
    if (key == text && text.containsChar ('&')) // (a menu mnemonic's marker: the key has none)
        key = i18n::english (text.removeCharacters ("&"));
    return key;
}
} // namespace

menucustom::Store& store()
{
    static menucustom::Store s;
    return s;
}

juce::File file() { return platform::settingsFile ("menus.txt"); }

bool loadFrom (const juce::File& f)
{
    if (! f.existsAsFile())
    {
        store() = {};
        return false;
    }
    store() = menucustom::Store::fromString (f.loadFileAsString().toStdString());
    return true;
}

bool saveTo (const juce::File& f)
{
    if (store().isEmpty())
        return ! f.existsAsFile() || f.deleteFile();
    return f.replaceWithText (lynx::utf8text::toJuce (store().toString()));
}

void load (bool persistent)
{
    if (! persistent || std::exchange (persistentStore, true))
        return; // (an off-screen window, --selftest: the store stays as it is, in memory)
    loadFrom (file());
}

// (round 192b: off the message thread; the store is the truth meanwhile)
bool save()
{
    if (persistentStore && store().isEmpty())
        safewrite::removeSetting (file());
    else if (persistentStore)
        safewrite::saveSetting (file(), lynx::utf8text::toJuce (store().toString()));
    return true;
}

std::string keyOf (const juce::String& shownText)
{
    const auto text = plainText (shownText);
    auto english = englishOf (text);
    if (english != text)
        english = withoutBracketValue (english); // (a known text: its English, without a value at its end)
    else
        english = englishOf (withoutBracketValue (text)); // (a text with a value filled in: its start)
    return menucustom::clean (english.toStdString());
}

std::vector<menucustom::Live> liveItems (const juce::PopupMenu& menu)
{
    std::vector<menucustom::Live> out;
    std::map<std::string, int> seen;
    std::string previous;
    int custom = 0;
    for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
    {
        const auto& item = it.getItem();
        menucustom::Live l;
        if (item.isSeparator)
        {
            l.separator = true;
            l.key = "sep:" + previous;
        }
        else if (item.isSectionHeader)
        {
            l.header = true;
            l.key = "head:" + keyOf (item.text);
        }
        else if (item.customComponent != nullptr && plainText (item.text).isEmpty())
            l.key = "custom:" + std::to_string (++custom);
        else
            l.key = keyOf (item.text);
        if (const auto n = ++seen[l.key]; n > 1)
            l.key += "#" + std::to_string (n);
        if (! l.separator)
            previous = l.key;
        out.push_back (std::move (l));
    }
    return out;
}

juce::StringArray liveTexts (const juce::PopupMenu& menu)
{
    juce::StringArray out;
    for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
        out.add (plainText (it.getItem().text).removeCharacters ("&"));
    return out;
}

const juce::PopupMenu* subMenuOf (const juce::PopupMenu& menu, int liveIndex)
{
    int i = 0;
    for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next(); ++i)
        if (i == liveIndex)
            return it.getItem().subMenu.get();
    return nullptr;
}

juce::Colour colourOf (int colour) { return colour > 0 ? juce::Colour (menucustom::colourArgb (colour)) : juce::Colour(); }

void apply (juce::PopupMenu& menu, const std::string& id)
{
    const auto& s = store();
    if (s.menus.empty() || ! s.touches (id))
        return;
    const auto live = liveItems (menu);
    std::vector<juce::PopupMenu::Item> items;
    items.reserve (live.size());
    for (juce::PopupMenu::MenuItemIterator it (menu, false); it.next();)
        items.push_back (it.getItem());
    // the submenus first (their ids: this menu's id and the submenu's key)
    for (std::size_t i = 0; i < items.size() && i < live.size(); ++i)
        if (items[i].subMenu != nullptr)
            menuui::apply (*items[i].subMenu, id + " > " + live[i].key);
    const auto rows = menucustom::arrange (live, s.find (id));
    menu.clear(); // (keeps the menu's look and feel)
    for (const auto& row : rows)
    {
        if (row.separator)
        {
            menu.addSeparator();
            continue;
        }
        if (row.live < 0 || row.live >= (int) items.size())
            continue;
        auto item = items[(std::size_t) row.live];
        if (row.colour > 0)
            item.colour = colourOf (row.colour);
        menu.addItem (std::move (item));
    }
}
} // namespace lynx::menuui
