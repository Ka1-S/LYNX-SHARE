#pragma once

// Round 197a (research row 15; LYNX's own, Linux only): the yabridge helper of the Plugin manager. yabridge (GPL-3, run as a
// separate program; no code of it is in LYNX) makes Windows VST2 / VST3 / CLAP plug-ins usable on Linux: `yabridgectl sync`
// puts a small Linux plug-in for each of them into ~/.vst/yabridge, ~/.vst3/yabridge and ~/.clap/yabridge, which LYNX's scan
// finds like any other. This header is the rules only (no JUCE): where yabridgectl may be, and which of LYNX's plug-ins are
// yabridge's. The Plugin manager shows its "yabridge..." button only when yabridgectl is found, and runs only `yabridgectl
// status` (to show it) and, after the user says OK to the exact command, `yabridgectl sync`.

#include <string>
#include <string_view>
#include <vector>

namespace lynx::yabridge
{
// The places yabridgectl may be, in order: each folder of PATH (":"-separated; empty parts skipped), then
// ~/.local/share/yabridge (yabridge's own archive puts it there and its README says to run it from there).
inline std::vector<std::string> candidates (std::string_view path, std::string_view home)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= path.size())
    {
        const auto end = path.find (':', start);
        auto dir = std::string (path.substr (start, end == std::string_view::npos ? std::string_view::npos : end - start));
        while (dir.size() > 1 && dir.back() == '/')
            dir.pop_back();
        if (! dir.empty() && dir.front() == '/')
            out.push_back (dir + "/yabridgectl");
        if (end == std::string_view::npos)
            break;
        start = end + 1;
    }
    if (! home.empty() && home.front() == '/')
        out.push_back (std::string (home) + "/.local/share/yabridge/yabridgectl");
    return out;
}

// A plug-in file yabridge made: it lies in a "yabridge" folder of a plug-in folder (yabridgectl's default places, e.g.
// ~/.vst3/yabridge/Serum.vst3), or is one of yabridge's own libraries.
inline bool bridged (std::string_view file)
{
    if (file.find ("/yabridge/") != std::string_view::npos)
        return true;
    const auto slash = file.rfind ('/');
    const auto name = slash == std::string_view::npos ? file : file.substr (slash + 1);
    return name.rfind ("libyabridge", 0) == 0;
}

// The command shown to the user before Sync runs (the path quoted for a shell, as they could paste it)
inline std::string syncCommandText (const std::string& yabridgectl)
{
    std::string quoted = "'";
    for (const char c : yabridgectl)
        quoted += c == '\'' ? std::string ("'\\''") : std::string (1, c);
    return quoted + "' sync";
}
} // namespace lynx::yabridge
