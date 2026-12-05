#pragma once

// Issue #433 (round 190vu, yannikthegenius, Linux AppImage 0.1.33): after one start LYNX SHARE no longer opened at all
// (the window never came up; the process was killed after the LV2 lines). Whatever stops a start before its window is
// ready must never stop every start after it. The safe start: when the last session ended (killed, crashed, hung and
// ended by the system) before it had finished starting — its window on the screen and its start-up project open — the
// next start skips what a start reads from the last session and the plugins: the start-up project (an empty project
// instead, the given file without third-party plugins), the start page, the window's saved place and the panel layout
// (both files kept, renamed, see setAsideNames), the in-process LV2 folder load and the start-up plugin scan. A notice
// says so; the start after it is a normal one. `LYNX --safe-mode` asks for the same by hand.
//
// How a session tells that it finished starting: its session file (the crash guard's breadcrumbs, sessions/session-<pid>
// .txt) carries the line "startupSteps=1" in its header and the step `finishedStep` once the start is through. A
// session file without that header line is an older LYNX's (0.1.33 and before): it cannot tell, so it never asks for a
// safe start. No JUCE here (tests/Startup190vuTests.inc).

#include <string>
#include <string_view>
#include <vector>

namespace lynx::startupguard
{
// The header line a session file has when its LYNX notes `finishedStep` (written by beginSession's header)
inline constexpr std::string_view headerLine = "startupSteps=1";
// The breadcrumb noted once the start is through (the window is on the screen and the start-up project open)
inline constexpr std::string_view finishedStep = "start-up finished";
// The breadcrumb a safe start notes first (the next start knows a safe start did not finish either)
inline constexpr std::string_view safeStartStep = "safe start";

enum class Why
{
    none,
    asked,          // LYNX --safe-mode
    unfinishedStart // the last session ended before its start finished
};

// True when the session file `text` (a whole sessions/session-<pid>.txt) is one that notes its start, and its steps
// (`steps`: the step lines' texts, without their times) never reached `finishedStep`.
inline bool endedBeforeStartFinished (std::string_view text, const std::vector<std::string>& steps)
{
    // the header line, at the start of a line
    bool notes = false;
    for (std::size_t at = 0; at < text.size();)
    {
        const auto end = text.find ('\n', at);
        auto line = text.substr (at, end == std::string_view::npos ? std::string_view::npos : end - at);
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix (1);
        if (line == headerLine)
        {
            notes = true;
            break;
        }
        if (end == std::string_view::npos)
            break;
        at = end + 1;
    }
    if (! notes)
        return false; // (an older LYNX's session: it cannot tell)
    for (const auto& step : steps)
        if (step == finishedStep)
            return false;
    return true;
}

// Whether this start is a safe start, and why. `askedOnCommandLine`: --safe-mode; `uncleanSessionText` / `uncleanSteps`:
// the newest session that ended without closing ("" / {} when none).
inline Why decide (bool askedOnCommandLine, std::string_view uncleanSessionText, const std::vector<std::string>& uncleanSteps)
{
    if (askedOnCommandLine)
        return Why::asked;
    if (! uncleanSessionText.empty() && endedBeforeStartFinished (uncleanSessionText, uncleanSteps))
        return Why::unfinishedStart;
    return Why::none;
}

// This run is a safe start (set once, before the engine and the window are made; read by the PluginHost, the main
// component and the start-up steps)
inline bool& active() noexcept
{
    static bool on = false;
    return on;
}

// The name a settings file is kept under while a safe start ignores it: "workspace.txt" -> "workspace (before safe
// start).txt" (an older copy of that name is replaced)
inline std::string setAsideName (const std::string& fileName)
{
    const auto dot = fileName.rfind ('.');
    if (dot == std::string::npos || dot == 0)
        return fileName + " (before safe start)";
    return fileName.substr (0, dot) + " (before safe start)" + fileName.substr (dot);
}

// The settings files a safe start sets aside: the main window's place and maximized state, the panel layout (with the
// detached panels' places)
inline std::vector<std::string> setAsideFiles()
{
    return { "main-window.txt", "workspace.txt" };
}
} // namespace lynx::startupguard
