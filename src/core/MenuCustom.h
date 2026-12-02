#pragma once

// Round 190tr (#300, LYNX extra; 0.1.33): the user's own menus — Customize › Menus. Per menu (the main menu bar's menus,
// the main context menus and their submenus): items hidden or shown, moved, separators added, an item coloured; reset per
// menu and reset all. REAPER's "Customize menus/toolbars" is the model (its menu list, Add separator, Reset), PhotoCraft's
// shortcut window the colours (yannik's pictures, #300).
//
// LYNX's menus are built in code each time they open, with live state (ticks, greyed items, recent files, the instruments
// installed), so the user's menu is not a fixed copy: it is a filter that runs over the menu just built (arrange). Items
// are known by a key, their English text (a change of language keeps the edits). What the user never touched keeps FL's
// place; an item the menu did not have when it was edited (a new LYNX version, a recent project) lands after the item it
// followed in the built menu. Hidden items still run from the command palette (which reads the menus unfiltered) and from
// their shortcuts.
//
// Saved per user (settings folder, menus.txt), never in the project. Nothing saved = every menu exactly as before, and the
// filter is not even called. No JUCE: tests/Menus190trTests.inc.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifndef TR_NOOP
 #define TR_NOOP(text) text
#endif

namespace lynx::menucustom
{
// The colours an item's text can take (LYNX's palette; 0 = the menu's own text colour)
constexpr int colourCount = 7;
inline const char* colourName (int c)
{
    static constexpr std::array<const char*, colourCount> names { TR_NOOP ("No colour"), TR_NOOP ("Red"),  TR_NOOP ("Orange"), TR_NOOP ("Yellow"),
                                                                  TR_NOOP ("Green"),     TR_NOOP ("Blue"), TR_NOOP ("Purple") };
    return names[(std::size_t) std::clamp (c, 0, colourCount - 1)];
}
inline unsigned colourArgb (int c)
{
    // readable on the dark menus and on the light theme's (mid tones)
    static constexpr std::array<unsigned, colourCount> argb { 0u, 0xffef5350u, 0xffff9f43u, 0xffe6c229u, 0xff4cc76au, 0xff4a9df8u, 0xffb07cf0u };
    return argb[(std::size_t) std::clamp (c, 0, colourCount - 1)];
}

// Keys: an item's English text (without its shortcut); "head:<text>" a section header; "sep:<key before>" one of the
// menu's own separators (known by the item above it); "+sep:<n>" a separator the user added. A key seen twice in one
// menu gets "#2", "#3"...
inline bool isUserSeparator (const std::string& key) { return key.rfind ("+sep:", 0) == 0; }
inline bool isSeparator (const std::string& key) { return key.rfind ("sep:", 0) == 0 || isUserSeparator (key); }
inline bool isHeader (const std::string& key) { return key.rfind ("head:", 0) == 0; }

// a key or id as it may be saved (one line: no tabs or line breaks)
inline std::string clean (std::string s)
{
    for (auto& ch : s)
        if (ch == '\t' || ch == '\n' || ch == '\r')
            ch = ' ';
    return s;
}

struct Entry
{
    std::string key;
    bool hidden = false;
    int colour = 0;
    bool operator== (const Entry&) const = default;
};

// One menu's edits. `ordered`: `entries` is the whole menu in the user's order (after a move or an added separator);
// else `entries` lists only the items hidden or coloured and the menu keeps its own order.
struct Menu
{
    bool ordered = false;
    std::vector<Entry> entries;

    bool isEmpty() const noexcept
    {
        if (ordered)
            return false;
        return std::none_of (entries.begin(), entries.end(), [] (const Entry& e) { return e.hidden || e.colour != 0; });
    }
    const Entry* find (const std::string& key) const noexcept
    {
        for (const auto& e : entries)
            if (e.key == key)
                return &e;
        return nullptr;
    }
    bool operator== (const Menu&) const = default;
};

// A user separator key not used in `m` yet
inline std::string newSeparatorKey (const Menu& m)
{
    for (int n = 1;; ++n)
    {
        const auto key = "+sep:" + std::to_string (n);
        if (m.find (key) == nullptr)
            return key;
    }
}

// What the menu built now has, in its order
struct Live
{
    std::string key;
    bool separator = false;
    bool header = false;
};

// One row of the menu shown: a live item (its index in the built menu) or a user separator
struct Placed
{
    int live = -1;          // index into the built menu, or -1 for a separator the user added
    std::string key;
    bool hidden = false;
    int colour = 0;
    bool separator = false;
    bool header = false;
};

// The menu in the user's order with every row, hidden ones too (Customize › Menus lists this)
inline std::vector<Placed> arrangeAll (const std::vector<Live>& live, const Menu* m)
{
    std::vector<Placed> rows;
    rows.reserve (live.size() + 4);
    const auto liveRow = [&live, m] (int i) {
        Placed p;
        p.live = i;
        p.key = live[(std::size_t) i].key;
        p.separator = live[(std::size_t) i].separator;
        p.header = live[(std::size_t) i].header;
        if (m != nullptr)
            if (const auto* e = m->find (p.key))
            {
                p.hidden = e->hidden;
                p.colour = p.separator ? 0 : e->colour;
            }
        return p;
    };
    if (m == nullptr || ! m->ordered)
    {
        for (int i = 0; i < (int) live.size(); ++i)
            rows.push_back (liveRow (i));
        return rows;
    }
    std::map<std::string, int> liveIndex;
    for (int i = 0; i < (int) live.size(); ++i)
        liveIndex.emplace (live[(std::size_t) i].key, i);
    std::vector<bool> placed (live.size(), false);
    for (const auto& e : m->entries)
    {
        if (isUserSeparator (e.key))
        {
            Placed p;
            p.key = e.key;
            p.separator = true;
            p.hidden = e.hidden;
            rows.push_back (p);
            continue;
        }
        const auto it = liveIndex.find (e.key);
        if (it == liveIndex.end() || placed[(std::size_t) it->second])
            continue; // (not in the menu now)
        placed[(std::size_t) it->second] = true;
        rows.push_back (liveRow (it->second));
    }
    // the items the edit did not know: after the item they follow in the built menu (or first)
    for (int i = 0; i < (int) live.size(); ++i)
    {
        if (placed[(std::size_t) i])
            continue;
        auto at = 0;
        for (int j = i - 1; j >= 0; --j)
            if (placed[(std::size_t) j])
            {
                for (int r = 0; r < (int) rows.size(); ++r)
                    if (rows[(std::size_t) r].live == j)
                        at = r + 1;
                break;
            }
        rows.insert (rows.begin() + at, liveRow (i));
        placed[(std::size_t) i] = true;
    }
    return rows;
}

// The rows the menu shows: hidden rows out; a section header whose items are all hidden goes too; no separator first,
// last or twice in a row
inline std::vector<Placed> arrange (const std::vector<Live>& live, const Menu* m)
{
    auto rows = arrangeAll (live, m);
    // a header with only hidden items under it (up to the next header or separator)
    for (std::size_t r = 0; r < rows.size(); ++r)
    {
        if (! rows[r].header || rows[r].hidden)
            continue;
        int shown = 0, hidden = 0;
        for (auto k = r + 1; k < rows.size() && ! rows[k].header && ! rows[k].separator; ++k)
            (rows[k].hidden ? hidden : shown) += 1;
        if (shown == 0 && hidden > 0)
            rows[r].hidden = true;
    }
    std::vector<Placed> out;
    out.reserve (rows.size());
    for (auto& p : rows)
    {
        if (p.hidden)
            continue;
        if (p.separator && (out.empty() || out.back().separator))
            continue;
        out.push_back (std::move (p));
    }
    while (! out.empty() && out.back().separator)
        out.pop_back();
    return out;
}

// Every menu's edits, by menu id: the main menus by their English name ("File", "Edit", "Add", "Patterns", "View",
// "Options", "Tools", "Help"), the context menus by theirs ("Playlist track", "Playlist clip", ...), a submenu by its
// path ("File > Export")
struct Store
{
    std::map<std::string, Menu> menus;

    bool isEmpty() const noexcept
    {
        return std::all_of (menus.begin(), menus.end(), [] (const auto& m) { return m.second.isEmpty(); });
    }
    const Menu* find (const std::string& id) const noexcept
    {
        const auto it = menus.find (id);
        return it != menus.end() && ! it->second.isEmpty() ? &it->second : nullptr;
    }
    // `id` or one of its submenus has edits
    bool touches (const std::string& id) const noexcept
    {
        if (find (id) != nullptr)
            return true;
        const auto prefix = id + " > ";
        for (auto it = menus.lower_bound (prefix); it != menus.end() && it->first.compare (0, prefix.size(), prefix) == 0; ++it)
            if (! it->second.isEmpty())
                return true;
        return false;
    }
    // the menu and its submenus back to LYNX's own
    void reset (const std::string& id)
    {
        menus.erase (id);
        const auto prefix = id + " > ";
        for (auto it = menus.lower_bound (prefix); it != menus.end() && it->first.compare (0, prefix.size(), prefix) == 0;)
            it = menus.erase (it);
    }

    // "lynx-menus 1", then per menu "menu<TAB>id<TAB>ordered", then its entries "item<TAB>hidden<TAB>colour<TAB>key"
    std::string toString() const
    {
        std::string s = "lynx-menus 1\n";
        for (const auto& [id, m] : menus)
        {
            if (m.isEmpty())
                continue;
            s += "menu\t" + clean (id) + "\t" + (m.ordered ? "1" : "0") + "\n";
            for (const auto& e : m.entries)
                if (m.ordered || e.hidden || e.colour != 0)
                    s += "item\t" + std::string (e.hidden ? "1" : "0") + "\t" + std::to_string (std::clamp (e.colour, 0, colourCount - 1)) + "\t" + clean (e.key) + "\n";
        }
        return s;
    }
    static Store fromString (const std::string& text)
    {
        Store store;
        std::istringstream in (text);
        std::string line;
        Menu* current = nullptr;
        const auto fields = [] (const std::string& l) {
            std::vector<std::string> f;
            std::size_t from = 0;
            for (auto at = l.find ('\t'); at != std::string::npos; at = l.find ('\t', from))
            {
                f.push_back (l.substr (from, at - from));
                from = at + 1;
            }
            f.push_back (l.substr (from));
            return f;
        };
        while (std::getline (in, line))
        {
            if (! line.empty() && line.back() == '\r')
                line.pop_back();
            const auto f = fields (line);
            if (f.size() == 3 && f[0] == "menu" && ! f[1].empty())
            {
                current = &store.menus[f[1]];
                *current = {};
                current->ordered = f[2] == "1";
            }
            else if (f.size() == 4 && f[0] == "item" && current != nullptr && ! f[3].empty())
            {
                Entry e;
                e.key = f[3];
                e.hidden = f[1] == "1";
                e.colour = std::clamp (std::atoi (f[2].c_str()), 0, colourCount - 1);
                if (current->find (e.key) == nullptr)
                    current->entries.push_back (std::move (e));
            }
        }
        for (auto it = store.menus.begin(); it != store.menus.end();)
            it = it->second.isEmpty() ? store.menus.erase (it) : std::next (it);
        return store;
    }
};

// The menus Customize › Menus lists (their ids are their English names; tr() shows them)
inline const std::vector<const char*>& mainMenus()
{
    static const std::vector<const char*> ids { TR_NOOP ("File"), TR_NOOP ("Edit"), TR_NOOP ("Add"), TR_NOOP ("Patterns"),
                                                TR_NOOP ("View"), TR_NOOP ("Options"), TR_NOOP ("Tools"), TR_NOOP ("Help") };
    return ids;
}
inline const std::vector<const char*>& contextMenus()
{
    static const std::vector<const char*> ids { TR_NOOP ("Playlist track"), TR_NOOP ("Playlist clip"), TR_NOOP ("Playlist audio clip"),
                                                TR_NOOP ("Channel Rack channel"), TR_NOOP ("Mixer insert"), TR_NOOP ("Piano Roll") };
    return ids;
}

// The editor's operations on the rows `arrangeAll` gave (they turn the menu into an ordered one: what is listed is what
// is saved)
inline Menu fromRows (const std::vector<Placed>& rows)
{
    Menu m;
    m.ordered = true;
    for (const auto& p : rows)
        m.entries.push_back ({ p.key, p.hidden, p.colour });
    return m;
}
// the edit of a menu whose rows are in LYNX's own order and only hidden / coloured: kept unordered (so a later LYNX
// version's new items land where it puts them)
inline Menu fromRowsKeepingOrder (const std::vector<Placed>& rows)
{
    Menu m;
    for (const auto& p : rows)
        if (p.hidden || p.colour != 0)
            m.entries.push_back ({ p.key, p.hidden, p.colour });
    return m;
}
inline bool rowsInOwnOrder (const std::vector<Placed>& rows)
{
    int last = -1;
    for (const auto& p : rows)
    {
        if (p.live < 0 || p.live < last)
            return false;
        last = p.live;
    }
    return true;
}
inline Menu menuOf (const std::vector<Placed>& rows) { return rowsInOwnOrder (rows) ? fromRowsKeepingOrder (rows) : fromRows (rows); }

inline bool moveRow (std::vector<Placed>& rows, int row, int delta)
{
    const auto to = row + delta;
    if (row < 0 || to < 0 || row >= (int) rows.size() || to >= (int) rows.size())
        return false;
    std::swap (rows[(std::size_t) row], rows[(std::size_t) to]);
    return true;
}
// a separator after `row` (or first when row < 0); the row it is at
inline int addSeparator (std::vector<Placed>& rows, int row)
{
    Menu keys = fromRows (rows);
    Placed p;
    p.key = newSeparatorKey (keys);
    p.separator = true;
    const auto at = std::clamp (row + 1, 0, (int) rows.size());
    rows.insert (rows.begin() + at, p);
    return at;
}
// only a separator the user added can be removed (the others are hidden)
inline bool removeRow (std::vector<Placed>& rows, int row)
{
    if (row < 0 || row >= (int) rows.size() || ! isUserSeparator (rows[(std::size_t) row].key))
        return false;
    rows.erase (rows.begin() + row);
    return true;
}
} // namespace lynx::menucustom
