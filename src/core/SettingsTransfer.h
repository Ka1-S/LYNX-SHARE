#pragma once

// Round 190zb_b (0.1.35 audit J-profile fc6946): settings to a new computer. Settings › General › Backup › "Export
// settings..." writes one .zip of the profile's settings (the settings folder's own files and a few folders of the
// user's things: presets, themes, controller profiles, layouts); "Import settings..." reads such a file back. A LYNX-own
// feature (FL keeps its settings in the registry and has no export of them).
//
// Never in the file: caches and indexes (they are rebuilt), logs, crash reports and the sessions' breadcrumbs, the plugin
// database (plugins.xml: this computer's plugin files; the new computer scans its own), the audio device (another
// computer has other devices), the update state, the remote-control switch and its connection file, and anything that
// looks like a licence, token or password. The import takes only entries this filter allows, whatever the zip holds,
// and never a path that leaves the settings folder (".." or an absolute path: "zip slip").
//
// The import is staged: the files go to a folder of their own ("settings-import-pending") and are applied at the next
// start, before anything reads them (Main.cpp, applyPending), once the LYNX SHARE that imported them has quit (it writes
// its own settings as it quits, which would overwrite the imported ones). The files they replace move into
// "Settings before the import <date>" in the settings folder: nothing is deleted. No JUCE here (tests/Safety190zbbTests.inc).

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace lynx::settingstransfer
{
// The file at the zip's root that marks it as LYNX SHARE settings (an import refuses a zip without it)
inline constexpr std::string_view manifestName = "lynx-settings.txt";
inline constexpr std::string_view manifestFirstLine = "LYNX SHARE settings";
// The staging folder and its note (in the settings folder)
inline constexpr std::string_view pendingFolder = "settings-import-pending";
inline constexpr std::string_view pendingNote = "import.txt";
// What the start that applied an import leaves for the window's notice (read once, then removed)
inline constexpr std::string_view doneNote = "settings-import-done.txt";
// Limits: a settings file is small; anything bigger is not a setting
inline constexpr std::int64_t maxFileBytes = 8 * 1024 * 1024;
inline constexpr std::int64_t maxTotalBytes = 64 * 1024 * 1024;

namespace detail
{
inline std::string lower (std::string_view s)
{
    std::string out (s);
    for (auto& c : out)
        if (c >= 'A' && c <= 'Z')
            c = (char) (c - 'A' + 'a');
    return out;
}
inline bool endsWith (std::string_view s, std::string_view tail) { return s.size() >= tail.size() && s.substr (s.size() - tail.size()) == tail; }
inline bool startsWith (std::string_view s, std::string_view head) { return s.substr (0, head.size()) == head; }
} // namespace detail

// Whether a top-level entry of the settings folder (`name`, a folder when `isFolder`) belongs in the export
inline bool exportable (std::string_view name, bool isFolder)
{
    if (name.empty() || name[0] == '.')
        return false;
    const auto n = detail::lower (name);
    for (const auto* secret : { "token", "licen", "secret", "password", "credential", "connection" })
        if (n.find (secret) != std::string::npos)
            return false;
    if (isFolder)
    {
        // the user's own things kept in the settings folder; never autosave, sessions, crash reports, caches, models, tools
        for (const auto* folder : { "presets", "themes", "theme", "controllers", "backgrounds", "layouts", "windows", "typing" })
            if (n == folder)
                return true;
        return false;
    }
    if (n == "drum-default-pad.lynx")
        return true;
    if (! (detail::endsWith (n, ".txt") || detail::endsWith (n, ".xml") || detail::endsWith (n, ".json")))
        return false;
    // this computer's state, caches and indexes, logs' companions, history
    for (const auto* local : { "plugins.xml", "plugin-bits.txt", "plugin-names.txt", "fl-plugin-database-cache.txt", "update-cache.json", "updates.txt",
                               "settings-index.txt", "soundfont-index.txt", "browser-index.txt", "browser-index-roots.txt", "audio-device.xml",
                               "crashed-plugins.txt", "session-name.txt", "recordings-in-progress.txt", "whats-new-shown.txt", "appimage-update.txt",
                               "recentes.txt", "plugin-recent.txt", "command-palette-recent.txt", "export-last.txt", "latency-offered.txt",
                               "remote-control.txt", "startup.log", "test-mode.log", "sandbox-offer.txt",
                               "ai-assistant.json" /* round 197d: its endpoint may be a private address */ })
        if (n == local)
            return false;
    for (const auto* prefix : { "scan-", "session-running", "cache-" })
        if (detail::startsWith (n, prefix))
            return false;
    if (n == std::string (pendingNote) || n == std::string (doneNote) || n == std::string (manifestName))
        return false;
    return true;
}

// Whether `path` (a zip entry, '/' or '\\' separated) may be written into the settings folder: relative, no "..", no
// drive or device part, and its first part passes `exportable` (a folder's files: the folder does)
inline bool importablePath (std::string_view path)
{
    if (path.empty() || path[0] == '/' || path[0] == '\\' || path.find (':') != std::string_view::npos)
        return false;
    std::vector<std::string> parts;
    std::string part;
    for (const auto c : path)
    {
        if (c == '/' || c == '\\')
        {
            parts.push_back (part);
            part.clear();
        }
        else if (c == '\0')
            return false;
        else
            part += c;
    }
    parts.push_back (part);
    for (const auto& p : parts)
        if (p.empty() || p == "." || p == "..")
            return false;
    return exportable (parts.front(), parts.size() > 1);
}

// The manifest's text ("LYNX SHARE settings", then key=value lines)
inline std::string manifest (const std::string& version, const std::string& os, const std::string& created, int files)
{
    return std::string (manifestFirstLine) + "\nversion=" + version + "\nos=" + os + "\ncreated=" + created + "\nfiles=" + std::to_string (files) + "\n";
}
// Whether `text` is such a manifest (its first line); `version` gets the LYNX SHARE version that wrote it
inline bool isManifest (std::string_view text, std::string* version = nullptr)
{
    auto firstEnd = text.find ('\n');
    auto first = text.substr (0, firstEnd);
    while (! first.empty() && (first.back() == '\r' || first.back() == ' '))
        first.remove_suffix (1);
    if (first != manifestFirstLine)
        return false;
    if (version != nullptr)
    {
        version->clear();
        if (const auto at = text.find ("\nversion="); at != std::string_view::npos)
        {
            auto v = text.substr (at + 9);
            v = v.substr (0, v.find ('\n'));
            while (! v.empty() && (v.back() == '\r' || v.back() == ' '))
                v.remove_suffix (1);
            *version = std::string (v);
        }
    }
    return true;
}

// The staging note: which LYNX SHARE process imported (applied only once it no longer runs) and from which file
struct Pending
{
    std::uint32_t pid = 0;
    std::uint64_t processStart = 0;
    std::string from;
};
inline std::string formatPending (const Pending& p)
{
    return "pid=" + std::to_string (p.pid) + "\nstart=" + std::to_string (p.processStart) + "\nfrom=" + p.from + "\n";
}
inline Pending parsePending (std::string_view text)
{
    Pending p;
    std::size_t at = 0;
    while (at < text.size())
    {
        auto end = text.find ('\n', at);
        auto line = text.substr (at, end == std::string_view::npos ? std::string_view::npos : end - at);
        while (! line.empty() && line.back() == '\r')
            line.remove_suffix (1);
        const auto digits = [] (std::string_view v) {
            std::uint64_t n = 0;
            for (const auto c : v)
            {
                if (c < '0' || c > '9')
                    return std::uint64_t (0);
                n = n * 10 + (std::uint64_t) (c - '0');
            }
            return n;
        };
        if (detail::startsWith (line, "pid="))
            p.pid = (std::uint32_t) digits (line.substr (4));
        else if (detail::startsWith (line, "start="))
            p.processStart = digits (line.substr (6));
        else if (detail::startsWith (line, "from="))
            p.from = std::string (line.substr (5));
        if (end == std::string_view::npos)
            break;
        at = end + 1;
    }
    return p;
}

// The folder the replaced settings move into ("Settings before the import 2026-12-14 10-30")
inline std::string beforeImportFolder (const std::string& when)
{
    return "Settings before the import " + when;
}
} // namespace lynx::settingstransfer
