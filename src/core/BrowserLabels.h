#pragma once

// Round 190zp-B (audit C-browser:2.25:1ef910; Live 12 captures 190zp raw/lb-*.png): Live's Browser parity in the Clip-launch
// layout. Live keeps a search as a user label: the search's "Results" bar has an "Add Label" button ("Adds the current search
// results and active filters into a user label in the browser's sidebar", lb-savesearch-hover.png) that adds an entry under
// Library, named after the search (lb03-c.png); its right-click menu: Rename, Remove from Sidebar, Default Icon and an icon
// grid (lb-label-menu.png). The content's columns (lb-columns-rclick.png): Date Modified, Size, Type, Rank, Place, Hide All
// Extra Columns, Show File Extensions (on). Both are the user's own, kept in the profile beside the Browser's other files
// (browser-live.txt), never in a project. No JUCE: tests/Link190zpTests.inc.

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace lynx::browserlabels
{
// A saved search: its name in the sidebar, the search text, the Library / Places entry it searched in (browserplaces
// Category as a number, the folder's path for a folder place) and its icon (0 = the default).
struct Label
{
    std::string name, query;
    int category = 0;
    std::string path;
    int icon = 0;
    bool operator== (const Label&) const = default;
};

// The extra columns of Live's content pane; extensions on by default (Live's ✓ Show File Extensions)
struct Columns
{
    bool dateModified = false, size = false, type = false, place = false, extensions = true;
    bool any() const noexcept { return dateModified || size || type || place; }
    bool operator== (const Columns&) const = default;
};

struct State
{
    std::vector<Label> labels;
    Columns columns;
    bool operator== (const State&) const = default;
};

namespace detail
{
inline std::string escape (const std::string& s)
{
    std::string out;
    for (const auto c : s)
    {
        if (c == '\\')
            out += "\\\\";
        else if (c == '\t')
            out += "\\t";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else
            out += c;
    }
    return out;
}

inline std::string unescape (const std::string& s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '\\' && i + 1 < s.size())
        {
            const auto n = s[++i];
            out += n == 't' ? '\t' : n == 'n' ? '\n' : n == 'r' ? '\r' : n;
        }
        else
            out += s[i];
    }
    return out;
}

inline std::vector<std::string> split (const std::string& line)
{
    std::vector<std::string> out (1);
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        if (line[i] == '\\' && i + 1 < line.size())
        {
            out.back() += line[i];
            out.back() += line[++i];
        }
        else if (line[i] == '\t')
            out.emplace_back();
        else
            out.back() += line[i];
    }
    return out;
}
} // namespace detail

// "columns <date> <size> <type> <place> <extensions>" then one "label\t<name>\t<query>\t<category>\t<path>\t<icon>" per label
inline std::string toText (const State& s)
{
    std::ostringstream out;
    const auto& c = s.columns;
    out << "columns " << c.dateModified << ' ' << c.size << ' ' << c.type << ' ' << c.place << ' ' << c.extensions << '\n';
    for (const auto& l : s.labels)
        out << "label\t" << detail::escape (l.name) << '\t' << detail::escape (l.query) << '\t' << l.category << '\t' << detail::escape (l.path)
            << '\t' << l.icon << '\n';
    return out.str();
}

inline State fromText (const std::string& text)
{
    State s;
    std::istringstream in (text);
    std::string line;
    while (std::getline (in, line))
    {
        if (! line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.rfind ("columns ", 0) == 0)
        {
            std::istringstream v (line.substr (8));
            int d = 0, z = 0, t = 0, p = 0, e = 1;
            v >> d >> z >> t >> p >> e;
            s.columns = { d != 0, z != 0, t != 0, p != 0, e != 0 };
        }
        else if (line.rfind ("label\t", 0) == 0)
        {
            const auto f = detail::split (line.substr (6));
            if (f.size() < 5 || f[0].empty())
                continue;
            const auto number = [] (const std::string& t) {
                int v = 0;
                for (const auto ch : t)
                    if (ch >= '0' && ch <= '9' && v < 100000)
                        v = v * 10 + (ch - '0');
                    else
                        return 0;
                return v;
            };
            Label l;
            l.name = detail::unescape (f[0]);
            l.query = detail::unescape (f[1]);
            l.category = number (f[2]);
            l.path = detail::unescape (f[3]);
            l.icon = number (f[4]);
            s.labels.push_back (std::move (l));
        }
    }
    return s;
}

// The name a new label takes: the search text (Live names it after the search), "Label" for an empty one, numbered
// while taken ("kick 2")
inline std::string newName (const std::vector<Label>& labels, const std::string& query)
{
    const auto base = query.empty() ? std::string ("Label") : query;
    const auto taken = [&labels] (const std::string& n) {
        return std::any_of (labels.begin(), labels.end(), [&n] (const Label& l) { return l.name == n; });
    };
    if (! taken (base))
        return base;
    for (int n = 2;; ++n)
        if (const auto name = base + " " + std::to_string (n); ! taken (name))
            return name;
}

// A file's size as Live's Size column writes it ("812 KB", "4.2 MB")
inline std::string sizeText (long long bytes)
{
    if (bytes < 0)
        return {};
    if (bytes < 1024 * 1024)
        return std::to_string (std::max (1LL, (bytes + 512) / 1024)) + " KB";
    const auto tenths = (bytes * 10 + 512 * 1024) / (1024 * 1024);
    return std::to_string (tenths / 10) + "." + std::to_string (tenths % 10) + " MB";
}
} // namespace lynx::browserlabels
