#pragma once

// QUEUE-0.1.37 Q46b follow-up (round 194t, 192d's read): a translation key may carry a context, "@gain: Trim", so two
// meanings of one English word get two translations. Where a key is not translated (English, or a table without it) the
// text shows without its "@context: " part. Only LYNX's own keys may lose that part: tr() is also handed names that come
// from outside (plugin, preset, file or user names), and one of those can start with "@" and hold ": " ("@home: mix");
// it must show exactly as written. Whether a key is LYNX's own is asked of `isOwnKey` (the UI: the keys of the reference
// table, resources/i18n/pt-BR.txt, which holds every key the code marks for translation).
//
// No JUCE: tests/Round194tTests.inc.

#include <functional>
#include <string>
#include <string_view>
#include <unordered_set>

namespace lynx::contextkey
{
// What an untranslated `key` shows: its text after "@context: " when it is one of LYNX's own context keys, else the key
inline std::string shownUntranslated (std::string_view key, const std::function<bool (std::string_view)>& isOwnKey)
{
    if (key.empty() || key.front() != '@')
        return std::string (key);
    const auto colon = key.find (": ");
    if (colon == std::string_view::npos || ! isOwnKey || ! isOwnKey (key))
        return std::string (key);
    return std::string (key.substr (colon + 2));
}

// LYNX's own context keys from a table's text (lines `"<key>" = "<text>"`): every key that starts with "@", as tr() is
// handed it, so with the table's escapes undone (\" \\ \n \t \'; 192d's read: an escaped key would not match itself)
inline std::unordered_set<std::string> ownKeysFromTable (std::string_view table)
{
    std::unordered_set<std::string> keys;
    std::size_t at = 0;
    while (at < table.size())
    {
        auto end = table.find ('\n', at);
        if (end == std::string_view::npos)
            end = table.size();
        const auto line = table.substr (at, end - at);
        at = end + 1;
        if (line.size() < 3 || line[0] != '"' || line[1] != '@')
            continue;
        std::string key;
        auto closed = false;
        for (std::size_t i = 1; i < line.size(); ++i)
        {
            const auto c = line[i];
            if (c == '\\' && i + 1 < line.size())
            {
                const auto e = line[++i];
                key += e == 'n' ? '\n' : e == 't' ? '\t' : e == 'r' ? '\r' : e;
                continue;
            }
            if (c == '"')
            {
                closed = true;
                break;
            }
            key += c;
        }
        if (closed)
            keys.insert (std::move (key));
    }
    return keys;
}
} // namespace lynx::contextkey
