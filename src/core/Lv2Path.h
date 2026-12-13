#pragma once

// Round 190xp (audit 0.1.35, W5 K5): the folders of the LV2_PATH environment variable. Other Linux hosts (Ardour,
// Carla, REAPER, lilv itself) read it, and Nix, Guix, Flatpak runtimes and custom prefixes install LV2 bundles only
// there. Entries are separated by ':' (';' on Windows), may start with "~/", and only absolute folders count. No JUCE.

#include <string>
#include <vector>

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
} // namespace lynx::lv2path
