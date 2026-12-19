#pragma once

// Round 190xp (audit 0.1.35, W5 K5): the folders of the LV2_PATH environment variable. Other Linux hosts (Ardour,
// Carla, REAPER, lilv itself) read it, and Nix, Guix, Flatpak runtimes and custom prefixes install LV2 bundles only
// there. Entries are separated by ':' (';' on Windows), may start with "~/", and only absolute folders count. No JUCE.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#if ! defined(_WIN32)
 #include <climits>
#endif

namespace lynx::lv2path
{
inline std::vector<std::string> entries (const char* value, const std::string& home)
{
    std::vector<std::string> out;
    if (value == nullptr)
        return out;
   #if defined(_WIN32)
    constexpr char separator = ';';
   #else
    constexpr char separator = ':';
   #endif
    const std::string text (value);
    std::size_t start = 0;
    while (start <= text.size())
    {
        auto end = text.find (separator, start);
        if (end == std::string::npos)
            end = text.size();
        auto item = text.substr (start, end - start);
        while (! item.empty() && (item.back() == ' ' || item.back() == '\t' || item.back() == '\r' || item.back() == '\n'))
            item.pop_back();
        while (! item.empty() && (item.front() == ' ' || item.front() == '\t'))
            item.erase (item.begin());
        if (item == "~")
            item = home;
        else if (item.rfind ("~/", 0) == 0 && ! home.empty())
            item = home + item.substr (1);
        // (a trailing slash would make the same folder twice: "/a/lv2" and "/a/lv2/")
        while (item.size() > 1 && (item.back() == '/' || item.back() == '\\'))
            item.pop_back();
        const auto absolute = ! item.empty() && (item.front() == '/' || (item.size() > 2 && item[1] == ':' && (item[2] == '\\' || item[2] == '/')));
        if (absolute)
        {
            bool seen = false;
            for (const auto& o : out)
                seen = seen || o == item;
            if (! seen)
                out.push_back (item);
        }
        start = end + 1;
    }
    return out;
}

// Round 190yw (audit H-lv2:2.0:75d363): the plugins a bundle's manifest.ttl declares and the binary each loads, so the
// scan can try the binary and list a plugin whose library does not load (a missing dependency) as failed, with the
// loader's reason, instead of dropping it. A small Turtle reader: @prefix / PREFIX lines, <IRI> and prefix:name terms,
// "a" / rdf:type, ';' ',' '.' lists; literals, comments and [ ] blank nodes are skipped. `binary` is as written (a
// relative IRI is relative to the bundle folder).
struct ManifestPlugin
{
    std::string uri;
    std::string binary;
};

inline std::vector<ManifestPlugin> manifestPlugins (const std::string& ttl)
{
    // --- tokens
    std::vector<std::string> tokens;
    for (std::size_t i = 0; i < ttl.size();)
    {
        const auto c = ttl[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            ++i;
            continue;
        }
        if (c == '#')
        {
            while (i < ttl.size() && ttl[i] != '\n')
                ++i;
            continue;
        }
        if (c == '<')
        {
            const auto end = ttl.find ('>', i);
            if (end == std::string::npos)
                break;
            tokens.push_back (ttl.substr (i, end + 1 - i));
            i = end + 1;
            continue;
        }
        if (c == '"' || c == '\'')
        {
            const auto quote = c;
            const auto triple = ttl.compare (i, 3, std::string (3, quote)) == 0;
            i += triple ? 3 : 1;
            while (i < ttl.size())
            {
                if (ttl[i] == '\\')
                    i += 2;
                else if (triple ? ttl.compare (i, 3, std::string (3, quote)) == 0 : ttl[i] == quote)
                {
                    i += triple ? 3 : 1;
                    break;
                }
                else
                    ++i;
            }
            while (i < ttl.size() && ttl[i] != ' ' && ttl[i] != '\t' && ttl[i] != '\r' && ttl[i] != '\n' && ttl[i] != ';' && ttl[i] != ','
                   && ttl[i] != ']' && ! (ttl[i] == '.' && (i + 1 >= ttl.size() || ttl[i + 1] == ' ' || ttl[i + 1] == '\n' || ttl[i + 1] == '\r' || ttl[i + 1] == '\t')))
                ++i; // (a language tag or ^^type after the literal)
            tokens.push_back ("\"");
            continue;
        }
        if (c == ';' || c == ',' || c == '[' || c == ']' || c == '(' || c == ')')
        {
            tokens.push_back (std::string (1, c));
            ++i;
            continue;
        }
        if (c == '.' && (i + 1 >= ttl.size() || ttl[i + 1] == ' ' || ttl[i + 1] == '\n' || ttl[i + 1] == '\r' || ttl[i + 1] == '\t'))
        {
            tokens.push_back (".");
            ++i;
            continue;
        }
        auto j = i;
        while (j < ttl.size() && ttl[j] != ' ' && ttl[j] != '\t' && ttl[j] != '\r' && ttl[j] != '\n' && ttl[j] != ';' && ttl[j] != ','
               && ttl[j] != '[' && ttl[j] != ']' && ttl[j] != '<' && ttl[j] != '"'
               && ! (ttl[j] == '.' && (j + 1 >= ttl.size() || ttl[j + 1] == ' ' || ttl[j + 1] == '\n' || ttl[j + 1] == '\r' || ttl[j + 1] == '\t')))
            ++j;
        tokens.push_back (ttl.substr (i, j - i));
        i = j;
    }

    // --- statements
    std::map<std::string, std::string> prefixes;
    const auto expand = [&prefixes] (const std::string& t) -> std::string {
        if (t.size() >= 2 && t.front() == '<' && t.back() == '>')
            return t.substr (1, t.size() - 2);
        if (t == "a")
            return "http://www.w3.org/1999/02/22-rdf-syntax-ns#type";
        const auto colon = t.find (':');
        if (colon != std::string::npos)
            if (const auto p = prefixes.find (t.substr (0, colon)); p != prefixes.end())
                return p->second + t.substr (colon + 1);
        return t;
    };
    const std::string type = "http://www.w3.org/1999/02/22-rdf-syntax-ns#type", lv2 = "http://lv2plug.in/ns/lv2core#";
    std::vector<ManifestPlugin> out;
    std::map<std::string, std::size_t> index; // uri -> out
    std::map<std::string, bool> isPlugin;
    std::map<std::string, std::string> binaries;
    std::size_t k = 0;
    const auto skipStatement = [&] {
        while (k < tokens.size() && tokens[k] != ".")
            ++k;
        ++k;
    };
    while (k < tokens.size())
    {
        const auto& t = tokens[k];
        if (t == "@prefix" || t == "PREFIX" || t == "prefix")
        {
            if (k + 2 < tokens.size())
            {
                auto name = tokens[k + 1];
                if (! name.empty() && name.back() == ':')
                    name.pop_back();
                prefixes[name] = expand (tokens[k + 2]);
            }
            k += 3;
            if (t == "@prefix" && k < tokens.size() && tokens[k] == ".")
                ++k;
            continue;
        }
        if (t == "@base" || t == "BASE" || t == "base")
        {
            k += 2;
            if (k < tokens.size() && tokens[k] == ".")
                ++k;
            continue;
        }
        if (t == "[" || t == "(" || t == "\"" || t == "." || t == ";" || t == ",")
        {
            skipStatement();
            continue;
        }
        const auto subject = expand (t);
        ++k;
        // predicate object (, object)* (; predicate object ...)* .
        while (k < tokens.size() && tokens[k] != ".")
        {
            if (tokens[k] == ";")
            {
                ++k;
                continue;
            }
            const auto predicate = expand (tokens[k]);
            ++k;
            while (k < tokens.size())
            {
                if (tokens[k] == "[" || tokens[k] == "(")
                {
                    int depth = 0;
                    do
                    {
                        if (tokens[k] == "[" || tokens[k] == "(")
                            ++depth;
                        else if (tokens[k] == "]" || tokens[k] == ")")
                            --depth;
                        ++k;
                    } while (k < tokens.size() && depth > 0);
                }
                else if (k < tokens.size())
                {
                    const auto object = expand (tokens[k]);
                    if (predicate == type && object == lv2 + "Plugin")
                        isPlugin[subject] = true;
                    else if (predicate == lv2 + "binary" && tokens[k] != "\"")
                        binaries[subject] = object;
                    ++k;
                }
                if (k < tokens.size() && tokens[k] == ",")
                {
                    ++k;
                    continue;
                }
                break;
            }
            if (k < tokens.size() && tokens[k] != ";" && tokens[k] != ".")
                ++k; // (something unexpected: move on)
        }
        ++k; // '.'
        if (isPlugin[subject] && index.count (subject) == 0)
        {
            index[subject] = out.size();
            out.push_back ({ subject, {} });
        }
    }
    for (auto& p : out)
        if (const auto b = binaries.find (p.uri); b != binaries.end())
            p.binary = b->second;
    return out;
}
// Issue #532 (round 191j): the folders with the same real folder once, in their order (the first spelling kept). On Arch,
// CachyOS, Manjaro and Fedora-style systems /usr/lib64 is a link to /usr/lib, so the standard folders /usr/lib/lv2 and
// /usr/lib64/lv2 are one folder: lilv read every bundle twice at start-up, on the message thread ("Duplicate plugin"
// warnings, twice the time: the reporter's start-up hang files). A folder whose real path cannot be read (missing, no
// permission) is kept as written; Windows: as written.
inline std::vector<std::string> distinctFolders (const std::vector<std::string>& folders)
{
    std::vector<std::string> out, seen;
    for (const auto& folder : folders)
    {
        auto real = folder;
       #if ! defined(_WIN32)
        if (char* resolved = ::realpath (folder.c_str(), nullptr))
        {
            real = resolved;
            std::free (resolved);
        }
       #endif
        bool known = false;
        for (const auto& s : seen)
            known = known || s == real;
        if (known)
            continue;
        seen.push_back (real);
        out.push_back (folder);
    }
    return out;
}
} // namespace lynx::lv2path
