#pragma once

// Issue #366 (round 190tp, a LYNX extra on by default; FL Studio 2026 pastes nothing from a file manager, live check in
// docs/analise/REA_rodada190tp.md): Ctrl+V in the Playlist, the Channel rack or the Browser takes the files copied in the
// file manager (Explorer, Finder, Files / Dolphin...) when the system clipboard is newer than LYNX's own copy, or when
// LYNX's own clipboard is empty, and places them as a drop of those files would. LYNX's clipboard pastes otherwise.
//
// This header holds the rules only (no JUCE: tests/OsPaste190tpTests.inc): the switch, which clipboard a paste takes, and
// the text forms a file list comes in (text/uri-list, GNOME's x-special/gnome-copied-files, KDE's and plain paths). The
// platform layer (platform/OsClipboardFiles) reads the clipboard: Windows CF_HDROP, macOS NSPasteboard's file URLs, X11
// text/uri-list (Wayland sessions run LYNX through XWayland), and the clipboard's text as the fallback.

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace lynx::ospaste
{
// Settings › LYNX extras › "Ctrl+V pastes files copied in the file manager (LYNX)", ui-options.txt "pasteOsFiles"
inline bool enabled = true;

// Which clipboard a Ctrl+V takes.
enum class Source { lynx, systemFiles };

// `systemHasFiles`: the system clipboard holds files LYNX can place; `lynxHasContent`: the view's own clipboard (or a copy
// from another LYNX window) would paste something; `systemChangedSinceLynxCopy`: the system clipboard changed after
// LYNX's last copy (Windows' sequence number, macOS' change count, elsewhere the file list itself).
constexpr Source choose (bool switchOn, bool systemHasFiles, bool lynxHasContent, bool systemChangedSinceLynxCopy) noexcept
{
    if (! switchOn || ! systemHasFiles)
        return Source::lynx;
    if (! lynxHasContent || systemChangedSinceLynxCopy)
        return Source::systemFiles;
    return Source::lynx;
}

inline int hexValue (char c) noexcept
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

// "file:///home/me/My%20loop.wav" -> "/home/me/My loop.wav"; "file://localhost/..." and "file:/..." too. On Windows
// "file:///C:/x/y.wav" -> "C:/x/y.wav". Empty for any other scheme (http:, smb: through a mount is a path already).
inline std::string pathOfFileUri (std::string_view uri)
{
    auto starts = [&uri] (std::string_view p) {
        if (uri.size() < p.size())
            return false;
        for (std::size_t i = 0; i < p.size(); ++i)
            if (std::tolower ((unsigned char) uri[i]) != p[i])
                return false;
        return true;
    };
    std::string_view rest;
    if (starts ("file://localhost/"))
        rest = uri.substr (16);
    else if (starts ("file:///"))
        rest = uri.substr (7);
    else if (starts ("file:/"))
        rest = uri.substr (5);
    else
        return {};
    std::string out;
    out.reserve (rest.size());
    for (std::size_t i = 0; i < rest.size(); ++i)
    {
        if (rest[i] == '%' && i + 2 < rest.size() && hexValue (rest[i + 1]) >= 0 && hexValue (rest[i + 2]) >= 0)
        {
            out.push_back ((char) (hexValue (rest[i + 1]) * 16 + hexValue (rest[i + 2])));
            i += 2;
        }
        else
            out.push_back (rest[i]);
    }
    // "/C:/x" (a Windows drive in a URI): the drive letter starts the path
    if (out.size() >= 3 && out[0] == '/' && std::isalpha ((unsigned char) out[1]) && out[2] == ':')
        out.erase (0, 1);
    return out;
}

inline bool isAbsolutePath (std::string_view p) noexcept
{
    if (! p.empty() && p.front() == '/')
        return true;
    if (p.size() >= 3 && std::isalpha ((unsigned char) p[0]) && p[1] == ':' && (p[2] == '\\' || p[2] == '/'))
        return true; // C:\ or C:/
    return p.size() > 2 && p[0] == '\\' && p[1] == '\\'; // \\server\share
}

// The paths a clipboard text names, in order: one per line, as text/uri-list (comments "#..." skipped), GNOME's
// "copy" / "cut" first line, or plain absolute paths. Any other line (words, a URL that is not file:) makes the text
// "not a file list": nothing is returned, so copied text never turns into files.
inline std::vector<std::string> pathsOfText (std::string_view text)
{
    std::vector<std::string> paths;
    std::size_t at = 0;
    bool first = true;
    while (at <= text.size())
    {
        auto end = text.find ('\n', at);
        if (end == std::string_view::npos)
            end = text.size();
        auto line = text.substr (at, end - at);
        at = end + 1;
        while (! line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t' || line.back() == '\0'))
            line.remove_suffix (1);
        while (! line.empty() && (line.front() == ' ' || line.front() == '\t'))
            line.remove_prefix (1);
        const auto wasFirst = first;
        first = false;
        if (line.empty() || line.front() == '#')
            continue;
        if (wasFirst && (line == "copy" || line == "cut")) // x-special/gnome-copied-files
            continue;
        if (auto p = pathOfFileUri (line); ! p.empty())
            paths.push_back (std::move (p));
        else if (isAbsolutePath (line))
            paths.emplace_back (line);
        else
            return {};
        if (end == text.size())
            break;
    }
    return paths;
}
} // namespace lynx::ospaste
