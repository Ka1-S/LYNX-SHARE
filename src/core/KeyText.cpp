#include "core/KeyText.h"
#include "core/KeyMap.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <tuple>

namespace lynx::keytext
{
namespace
{
std::atomic<int>& osSlot()
{
    static std::atomic<int> os { (int) modmap::hostOs() };
    return os;
}

bool isWordChar (char c) noexcept
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

// `word` at `i` of `s`, as a whole word (an ASCII letter / digit on neither side)
bool wordAt (const std::string& s, std::size_t i, const char* word) noexcept
{
    const auto n = std::strlen (word);
    return s.compare (i, n, word) == 0 && (i == 0 || ! isWordChar (s[i - 1])) && (i + n >= s.size() || ! isWordChar (s[i + n]));
}

bool hasWord (const std::string& s, const char* word) noexcept
{
    for (auto at = s.find (word); at != std::string::npos; at = s.find (word, at + 1))
        if (wordAt (s, at, word))
            return true;
    return false;
}

const char* const cmd = "\xe2\x8c\x98";   // ⌘
const char* const opt = "\xe2\x8c\xa5";   // ⌥
const char* const shiftG = "\xe2\x87\xa7"; // ⇧

// the modifier words a chord in a translated text starts with (the tables' own names: German Strg / Umschalt, French
// Maj, Italian Maiusc)
struct ModWord
{
    const char* word;
    std::uint8_t mod;
};
const ModWord modWords[] = {
    { "Ctrl", keys::ctrl }, { "Strg", keys::ctrl }, { "Alt", keys::alt }, { "Shift", keys::shift }, { "Umschalt", keys::shift },
    { "Maj", keys::shift }, { "Maiusc", keys::shift },
};

// the key names a chord in a text can end with (longest first where one starts another)
struct KeyWord
{
    const char* word;
    int key;
};
const KeyWord keyWords[] = {
    { "F10", keys::f10 }, { "F11", keys::f11 }, { "F12", keys::f12 }, { "F1", keys::f1 }, { "F2", keys::f2 }, { "F3", keys::f3 },
    { "F4", keys::f4 }, { "F5", keys::f5 }, { "F6", keys::f6 }, { "F7", keys::f7 }, { "F8", keys::f8 }, { "F9", keys::f9 },
    { "Numpad +", keys::numpadPlus }, { "Numpad -", keys::numpadMinus }, { "Numpad *", keys::numpadMultiply }, { "Numpad /", keys::numpadDivide },
    { "Space", keys::space }, { "Enter", keys::enter }, { "Return", keys::enter }, { "Escape", keys::escape }, { "Esc", keys::escape },
    { "Tab", keys::tab }, { "Backspace", keys::backspace }, { "Delete", keys::del }, { "Del", keys::del }, { "Insert", keys::insert },
    { "Ins", keys::insert }, { "Up", keys::up }, { "Down", keys::down }, { "Left", keys::left }, { "Right", keys::right },
    { "PageUp", keys::pageUp }, { "PageDown", keys::pageDown }, { "PgUp", keys::pageUp }, { "PgDn", keys::pageDown },
    { "Home", keys::home }, { "End", keys::end },
};

// the key whose name starts at `i` (and ends at a word boundary): its code and length, else 0
std::pair<int, std::size_t> keyAt (const std::string& s, std::size_t i)
{
    if (i >= s.size())
        return { 0, 0 };
    for (const auto& k : keyWords)
    {
        const auto n = std::strlen (k.word);
        const auto last = k.word[n - 1];
        if (s.compare (i, n, k.word) == 0 && (i + n >= s.size() || ! isWordChar (last) || ! isWordChar (s[i + n])))
            return { k.key, n };
    }
    // one character: a letter or digit not followed by another letter or digit ("Ctrl+B duplicates", not "Ctrl+LMB"), or
    // punctuation FL's keys use
    const auto c = s[i];
    if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) && (i + 1 >= s.size() || ! isWordChar (s[i + 1])))
        return { c, 1 };
    if (std::strchr ("=,.;'`[]\\", c) != nullptr && c != 0 && (i + 1 >= s.size() || s[i + 1] == ' ' || s[i + 1] == ')'))
        return { c, 1 };
    return { 0, 0 };
}
} // namespace

Os displayOs() noexcept
{
    return (Os) osSlot().load (std::memory_order_relaxed);
}

void setDisplayOs (Os os) noexcept
{
    osSlot().store ((int) os, std::memory_order_relaxed);
}

std::string keyName (int key, Os os)
{
    if (os == Os::mac)
        switch (key)
        {
            case keys::up: return "\xe2\x86\x91";        // ↑
            case keys::down: return "\xe2\x86\x93";      // ↓
            case keys::left: return "\xe2\x86\x90";      // ←
            case keys::right: return "\xe2\x86\x92";     // →
            case keys::enter: return "\xe2\x86\xa9";     // ↩
            case keys::backspace: return "\xe2\x8c\xab"; // ⌫ (the Mac's delete key)
            case keys::del: return "\xe2\x8c\xa6";       // ⌦ (forward delete)
            case keys::escape: return "\xe2\x8e\x8b";    // ⎋
            case keys::tab: return "\xe2\x87\xa5";       // ⇥
            default: break;
        }
    return keys::toString (keys::Chord { key, keys::none });
}

std::string chordLabel (const keys::Chord& c, Os os)
{
    if (! c.isValid())
        return {};
    if (os != Os::mac)
        return keys::toString (c);
    std::string out;
    if (c.mods & keys::alt)
        out += opt;
    if (c.mods & keys::shift)
        out += shiftG;
    if (c.mods & keys::ctrl)
        out += cmd;
    return out + keyName (c.key, os);
}

keys::Chord parseLabel (const std::string& text, Os os)
{
    if (const auto c = keys::parseChord (text); c.has_value())
        return *c;
    if (os != Os::mac)
        return {};
    keys::Chord c;
    std::size_t i = 0;
    for (;;)
    {
        if (text.compare (i, 3, opt) == 0)
            c.mods |= keys::alt;
        else if (text.compare (i, 3, shiftG) == 0)
            c.mods |= keys::shift;
        else if (text.compare (i, 3, cmd) == 0)
            c.mods |= keys::ctrl;
        else
            break;
        i += 3;
    }
    const auto rest = text.substr (i);
    if (rest.empty())
        return {};
    for (const int key : { (int) keys::up, (int) keys::down, (int) keys::left, (int) keys::right, (int) keys::enter, (int) keys::backspace,
                           (int) keys::del, (int) keys::escape, (int) keys::tab })
        if (rest == keyName (key, os))
            return { key, c.mods };
    if (const auto plain = keys::parseChord (rest); plain.has_value() && plain->mods == 0)
        return { plain->key, c.mods };
    return {};
}

std::string actionLabel (const keys::KeyMap& map, const std::string& actionId, Os os)
{
    if (keys::findAction (actionId) == nullptr)
        return {};
    const auto& chords = map.chordsFor (actionId);
    return chords.empty() ? std::string() : chordLabel (chords.front(), os);
}

const std::vector<std::string>& namesNotKeys()
{
    static const std::vector<std::string> list {
        "Alt",                                                                     // a plugin's "Alternate" switch
        "Ctrl",                                                                    // the remote control's MIDI controller label
        "Chain Selector Filters MIDI Ctrl",                                        // Live's rack menu item
        "Alt solo selected track(s)",                                              // FL's Mixer menu item
        "Alt solo the selected mixer track(s) (with the tracks that feed them)",   // its key-map action
    };
    return list;
}

std::vector<keys::Chord> chordsIn (const std::string& english)
{
    std::vector<keys::Chord> out;
    const auto shiftChord = english.find ("Shift+") != std::string::npos;
    const auto& names = namesNotKeys();
    if (std::find (names.begin(), names.end(), english) != names.end())
        return out;
    for (std::size_t i = 0; i < english.size(); ++i)
    {
        if (i > 0 && isWordChar (english[i - 1]))
            continue;
        std::uint8_t mods = 0;
        auto j = i;
        for (bool more = true; more;)
        {
            more = false;
            for (const auto& m : { ModWord { "Ctrl", keys::ctrl }, ModWord { "Alt", keys::alt }, ModWord { "Shift", keys::shift } })
            {
                const auto n = std::strlen (m.word);
                if (wordAt (english, j, m.word) && j + n < english.size() && english[j + n] == '+')
                {
                    mods |= m.mod;
                    j += n + 1;
                    more = true;
                }
            }
        }
        if (mods == 0 || ((mods & (keys::ctrl | keys::alt)) == 0 && ! shiftChord))
            continue;
        auto [key, n] = keyAt (english, j);
        while (key != 0)
        {
            out.push_back ({ key, mods });
            j += n;
            i = j - 1; // (the scan goes on after the chord: "Ctrl+Shift+S" is one chord, not also Shift+S)
            if (j + 1 >= english.size() || english[j] != '/')
                break;
            std::tie (key, n) = keyAt (english, j + 1);
            ++j;
        }
    }
    return out;
}

std::string platformText (const std::string& english, const std::string& shown, Os os)
{
    if (os != Os::mac)
        return shown;
    const auto ctrlKey = hasWord (english, "Ctrl"), altKey = hasWord (english, "Alt");
    const auto shiftChord = english.find ("Shift+") != std::string::npos;
    if (! ctrlKey && ! altKey && ! shiftChord)
        return shown;
    const auto& names = namesNotKeys();
    if (std::find (names.begin(), names.end(), english) != names.end())
        return shown;

    const auto modAt = [&] (const std::string& s, std::size_t i) -> const ModWord* {
        for (const auto& m : modWords)
            if (wordAt (s, i, m.word) && ((m.mod == keys::ctrl && ctrlKey) || (m.mod == keys::alt && altKey) || m.mod == keys::shift))
                return &m;
        return nullptr;
    };

    std::string out;
    out.reserve (shown.size() + 8);
    for (std::size_t i = 0; i < shown.size();)
    {
        if (i > 0 && isWordChar (shown[i - 1]))
        {
            out += shown[i++];
            continue;
        }
        // a chord: modifier words joined by '+', then a key ("Ctrl+Shift+F", "Alt+Up/Down")
        std::uint8_t mods = 0;
        auto j = i;
        while (const auto* m = modAt (shown, j))
        {
            const auto end = j + std::strlen (m->word);
            if (end >= shown.size() || shown[end] != '+')
                break;
            mods |= m->mod;
            j = end + 1;
        }
        if (mods != 0 && (mods & (keys::ctrl | keys::alt)) == 0 && ! shiftChord)
            mods = 0; // (Shift alone chords only where the English writes one)
        if (mods != 0)
            if (const auto [key, n] = keyAt (shown, j); key != 0)
            {
                out += chordLabel (keys::Chord { key, mods }, os);
                j += n;
                // "Alt+Up/Down", "Ctrl+X/C/V": the keys after a slash with the same modifiers
                while (j + 1 < shown.size() && shown[j] == '/')
                {
                    const auto [next, m] = keyAt (shown, j + 1);
                    if (next == 0)
                        break;
                    out += "/" + keyName (next, os);
                    j += 1 + m;
                }
                i = j;
                continue;
            }
        // a modifier of a gesture or of a key a panel reads ("Ctrl+click", "[Ctrl]", "Alt: free"): FL for Mac's names
        if (ctrlKey && (wordAt (shown, i, "Ctrl") || wordAt (shown, i, "Strg")))
        {
            out += cmd;
            i += 4;
            continue;
        }
        if (altKey && wordAt (shown, i, "Alt"))
        {
            out += opt;
            i += 3;
            continue;
        }
        out += shown[i++];
    }
    return out;
}

std::string fillKeys (std::string text, const std::vector<std::string>& keys)
{
    const auto replaceAll = [&text] (const std::string& from, const std::string& to) {
        for (auto at = text.find (from); at != std::string::npos; at = text.find (from, at + to.size()))
            text.replace (at, from.size(), to);
    };
    for (std::size_t n = 0; n < keys.size(); ++n)
    {
        const auto p = "{" + std::to_string (n) + "}";
        if (! keys[n].empty())
        {
            replaceAll (p, keys[n]);
            continue;
        }
        // no key: the placeholder out with its brackets (and the space before them)
        for (const auto& form : { " (" + p + ")", "(" + p + ")", " \xef\xbc\x88" + p + "\xef\xbc\x89", "\xef\xbc\x88" + p + "\xef\xbc\x89",
                                  " [" + p + "]", "[" + p + "] ", "[" + p + "]" })
            replaceAll (form, "");
        replaceAll (p, "\xe2\x80\x94"); // —
    }
    return text;
}
} // namespace lynx::keytext
