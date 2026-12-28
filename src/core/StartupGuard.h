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
// When the safe start does not finish either (#433's case: every start crashed in its first second, before the audio
// device; only a fresh profile helped, so something in the settings themselves), the next start is a clean start: the
// settings files are moved into a folder of their own ("Settings before the clean start <date>", nothing deleted), and
// LYNX starts as on a fresh profile but for the language, the finished setup and the crash history (keptFiles).
//
// How a session tells that it finished starting: its session file (the crash guard's breadcrumbs, sessions/session-<pid>
// .txt) carries the line "startupSteps=1" in its header and the step `finishedStep` once the start is through. A
// session file without that header line is an older LYNX's (0.1.33 and before): it cannot tell, so it never asks for a
// safe start. No JUCE here (tests/Startup190vuTests.inc).
// Round 192a (issue #572): the file keeps its last 60 steps only, so in a long session that step was gone, and a crash after
// an hour of work made a safe start. "info.startFinished=1" is a line of its own that stays, written in one go with the step;
// "startupLine=1" in the header says that this LYNX writes it. (No write more in a start: each makes a new file, and the window's
// thread may wait for it, platform/CrashGuard.cpp.)

#include <string>
#include <string_view>
#include <vector>

namespace lynx::startupguard
{
// The header line a session file has when its LYNX notes `finishedStep` (written by beginSession's header)
inline constexpr std::string_view headerLine = "startupSteps=1";
// The breadcrumb noted once the start is through (the window is on the screen and the start-up project open)
inline constexpr std::string_view finishedStep = "start-up finished";
// The same as a line that stays (round 192a), and the header line of a LYNX that writes it
inline constexpr std::string_view lineHeader = "startupLine=1";
inline constexpr std::string_view finishedInfo = "startFinished";
// How many steps a session file keeps (platform/CrashGuard.cpp): with that many, an older LYNX's file has lost its first ones
inline constexpr std::size_t keptSteps = 60;
// The breadcrumb a safe start notes first (the next start knows a safe start did not finish either)
inline constexpr std::string_view safeStartStep = "safe start";

enum class Why
{
    none,
    asked,           // LYNX --safe-mode
    unfinishedStart, // the last session ended before its start finished
    unfinishedSafe   // ... and it was a safe start itself: a clean start (the settings set aside)
};

// Whether `wanted` is a whole line of the session file `text`
inline bool hasLine (std::string_view text, std::string_view wanted)
{
    for (std::size_t at = 0; at < text.size();)
    {
        const auto end = text.find ('\n', at);
        auto line = text.substr (at, end == std::string_view::npos ? std::string_view::npos : end - at);
        while (! line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.remove_suffix (1);
        if (line == wanted)
            return true;
        if (end == std::string_view::npos)
            break;
        at = end + 1;
    }
    return false;
}

inline bool hasInfo (std::string_view text, std::string_view key, std::string_view value)
{
    return hasLine (text, "info." + std::string (key) + "=" + std::string (value));
}

// Whether the session `text` with its last `steps` (the step lines' texts, without their times) got through its start
inline bool startFinished (std::string_view text, const std::vector<std::string>& steps)
{
    if (hasInfo (text, finishedInfo, "1"))
        return true;
    for (const auto& step : steps)
        if (step == finishedStep)
            return true;
    // 0.1.34 to 0.1.35.1 have the step alone: when the file is full it may be gone, and it takes more than a start to fill it
    return ! hasLine (text, lineHeader) && steps.size() >= keptSteps;
}

// True when the session file `text` (a whole sessions/session-<pid>.txt) is one that notes its start, and it never got
// through it (startFinished).
inline bool endedBeforeStartFinished (std::string_view text, const std::vector<std::string>& steps)
{
    return hasLine (text, headerLine) && ! startFinished (text, steps); // (no such line: an older LYNX's session, it cannot tell)
}

// Round 190zb_b (audit J-safeStart 3d44a7): the newest unclean session DID finish its start (it crashed or froze while
// the user worked): the next start is a normal one, and offers once to open its project again without third-party
// plugins (MainComponent::offerPluginFreeStart). False for an older LYNX's session (no header line).
inline bool endedAfterStartFinished (std::string_view text, const std::vector<std::string>& steps)
{
    return hasLine (text, headerLine) && startFinished (text, steps);
}

// Whether this start is a safe start, and why. `askedOnCommandLine`: --safe-mode; `uncleanSessionText` / `uncleanSteps`:
// the newest session that ended without closing ("" / {} when none).
inline Why decide (bool askedOnCommandLine, std::string_view uncleanSessionText, const std::vector<std::string>& uncleanSteps)
{
    if (askedOnCommandLine)
        return Why::asked;
    if (! uncleanSessionText.empty() && endedBeforeStartFinished (uncleanSessionText, uncleanSteps))
    {
        // (round 192a: and by the line that stays, startModeName)
        for (const auto* mode : { "asked", "safe", "clean" })
            if (hasInfo (uncleanSessionText, "startMode", mode))
                return Why::unfinishedSafe;
        for (const auto& step : uncleanSteps)
            if (step == safeStartStep)
                return Why::unfinishedSafe;
        return Why::unfinishedStart;
    }
    return Why::none;
}

// Round 190yi (notes C19, 190we S9 "safe starts are invisible"): how a session started, for its crash / freeze report
// ("startMode" in the report's "app" part, kept in the session file as info.startMode): normal, asked (--safe-mode),
// safe (the last start did not finish) or clean (the safe start did not finish either). A count of #433-like starts.
inline const char* startModeName (Why why) noexcept
{
    switch (why)
    {
        case Why::asked: return "asked";
        case Why::unfinishedStart: return "safe";
        case Why::unfinishedSafe: return "clean";
        case Why::none: break;
    }
    return "normal";
}

// This run is a safe start (set once, before the engine and the window are made; read by the PluginHost, the main
// component and the start-up steps)
inline bool& active() noexcept
{
    static bool on = false;
    return on;
}

// Round 190zb_b: the newest unclean session finished its start (endedAfterStartFinished), set once by the start-up
// (Main.cpp) when this start is not a safe start; MainComponent::offerPluginFreeStart uses it up
inline bool& endedAfterStart() noexcept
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
// A clean start: the settings folder's top-level entries that stay where they are (every other file, and the Windows
// folder of the open windows' states, moves into the clean start's folder): the UI language, the finished setup and
// onboarding (no first-run card), the crash history, the running sessions' markers; the folders (breadcrumbs, backups
// and crash files, presets, the JSFX pack, plugins, earlier set-aside folders) all stay
inline bool keptByCleanStart (const std::string& name, bool isFolder)
{
    if (isFolder)
        return name != "Windows";
    return name == "language.txt" || name == "setup-done.txt" || name == "onboarding.txt" || name == "crash-history.log"
           || name.rfind ("session-running", 0) == 0 || name.rfind (".session-running", 0) == 0;
}

// The clean start's folder name for a date ("2026-12-06 09-30")
inline std::string cleanStartFolder (const std::string& when)
{
    return "Settings before the clean start " + when;
}
} // namespace lynx::startupguard
