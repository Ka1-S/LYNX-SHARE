#pragma once
// Round 192a: what the "closed unexpectedly" window may say about a plugin's window, read from the session's steps (without
// their times, the oldest first). A step is a fact; that it explains the end is not: the window says "while ... was opening"
// only of an opening that is on file as begun and not as finished. No JUCE here (tests/UncleanSession192aTests.inc).

#include <string>
#include <string_view>
#include <vector>

namespace lynx::uncleansession
{
// collectUncleanSessions' word for a session whose last step can't be told (its file was cut off, round 192b)
inline constexpr const char* unknownStep = "unknown";

// Whether the newest opening of `plugin`'s window did not finish (ui/PluginWindow.cpp): it takes two steps, "editor open" (the
// plugin made it) and "editor shown" (LYNX put it on the screen), in either order: a window that says "Loading ..." is shown first
inline bool openingUnfinished (const std::vector<std::string>& steps, std::string_view plugin)
{
    const auto is = [plugin] (std::string_view step, std::string_view what) {
        return step.substr (0, what.size()) == what && step.substr (what.size()) == plugin;
    };
    bool made = false, shown = false;
    for (auto step = steps.rbegin(); step != steps.rend(); ++step)
    {
        made = made || is (*step, "editor open: ");
        shown = shown || is (*step, "editor shown: ");
        if (is (*step, "closing the editor of "))
            return false;
        if (is (*step, "opening the editor of "))
            return ! (made && shown);
    }
    return false; // (its opening is not among the steps kept: long ago)
}

// Whether the last step says itself why the session ended: a library or a plugin called exit() (platform/CrashGuard.cpp)
inline bool toldByLastStep (const std::vector<std::string>& steps)
{
    return ! steps.empty() && std::string_view (steps.back()).substr (0, 12) == "exit called ";
}

// What a crash file says of a driver's module that its frames name (platform/CrashGuard.cpp: "exception ... at <module>+0x<offset>",
// then "N: <module>+0x<offset>", the innermost first). The crash was in it only when its address lies there; the last call went into
// it when nothing but Windows' own libraries lies above it; else it only called what crashed, and the window doesn't name it
enum class DriverPart { none, address, lastCall };
inline DriverPart driverPart (std::string_view crashText, std::string_view driver)
{
    const auto moduleOf = [] (std::string_view text) {
        std::string name (text.substr (0, text.find ('+')));
        for (auto& c : name)
            c = c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
        return name;
    };
    const auto frames = crashText.find ("--- frames");
    auto rest = frames == std::string_view::npos ? std::string_view() : crashText.substr (frames);
    while (! rest.empty())
    {
        const auto end = rest.find ('\n');
        const auto line = rest.substr (0, end);
        rest = end == std::string_view::npos ? std::string_view() : rest.substr (end + 1);
        if (line.substr (0, 10) == "exception ")
        {
            if (const auto at = line.find (") at "); at != std::string_view::npos && moduleOf (line.substr (at + 5)) == driver)
                return DriverPart::address;
            continue;
        }
        const auto colon = line.find (": ");
        if (colon == std::string_view::npos || line[0] < '0' || line[0] > '9')
            continue;
        const auto module = moduleOf (line.substr (colon + 2));
        if (module == driver)
            return DriverPart::lastCall;
        bool windows = module.rfind ("vcruntime", 0) == 0 || module.rfind ("msvcp", 0) == 0;
        for (const auto* own : { "ntdll.dll", "kernelbase.dll", "kernel32.dll", "ucrtbase.dll", "msvcrt.dll", "win32u.dll" })
            windows = windows || module == own;
        if (! windows)
            return DriverPart::none;
    }
    return DriverPart::none;
}
} // namespace lynx::uncleansession
