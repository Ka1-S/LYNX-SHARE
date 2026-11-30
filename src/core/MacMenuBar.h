#pragma once

// Issue #322 (stabbing-emoji, round 190sw): on macOS, LYNX's menus (File, Edit, Add, Patterns, View, Options, Tools,
// Window, Help) in the system menu bar at the top of the screen.
//
// FL Studio for Mac: since FL 2024.2 "Items from the Main Menu are added to the macOS Application Menu" (FL's online manual,
// "What's new" 2024.2; FL 2024 RC: "Added items from the Main Menu to the macOS Application Menu"), and FL keeps its own
// menus inside its window too (Image-Line forum 2025: "the Windows-style menus like File, Edit, Options inside the FL Studio
// GUI" next to "the native macOS menu bar"). So FL-exact on a Mac is both. Settings › General › "Menu bar (macOS)":
//   - systemBar (the default): the menus in the Mac menu bar only; the in-window row is hidden and its room goes to the
//     toolbar (what the issue asks: macOS's Human Interface Guidelines put an app's menus there);
//   - both: the Mac menu bar and the in-window row, as FL Studio for Mac;
//   - window: the in-window row only (LYNX before 0.1.33).
// On Windows and Linux there is no system menu bar: the in-window row always shows and the setting is not offered.
//
// No JUCE: tests in tests/Batch292Tests190sw.inc. The menu model is ui/MacMenuBar.h.

#include <string>

#include "core/ModifierMap.h"

namespace lynx::macmenu
{
enum class Mode : int
{
    systemBar = 0,
    both = 1,
    window = 2
};

inline Mode clamp (int v) noexcept { return v == 1 ? Mode::both : v == 2 ? Mode::window : Mode::systemBar; }

// the chosen mode (ui-options.txt "macMenuBar"; read on every platform, used on macOS only)
inline Mode& mode() noexcept
{
    static Mode m = Mode::systemBar;
    return m;
}

// Whether the menus go to the system menu bar / the in-window row shows, for `m` on `os`
constexpr bool systemBar (Mode m, modmap::Os os) noexcept { return os == modmap::Os::mac && m != Mode::window; }
constexpr bool windowRow (Mode m, modmap::Os os) noexcept { return os != modmap::Os::mac || m != Mode::systemBar; }

// A menu item's text as LYNX writes it: the title, then a tab and the shortcut's display string (MainComponent::
// shortcutText). The system menu bar shows the shortcut itself (macOS draws ⌘S right-aligned), so the text loses its tail.
struct Split
{
    std::string title, shortcut;
};
inline Split split (const std::string& text)
{
    const auto tab = text.find ('\t');
    if (tab == std::string::npos)
        return { text, {} };
    auto title = text.substr (0, tab);
    while (! title.empty() && title.back() == ' ')
        title.pop_back();
    auto shortcut = text.substr (tab + 1);
    while (! shortcut.empty() && shortcut.front() == ' ')
        shortcut.erase (shortcut.begin());
    return { title, shortcut };
}
} // namespace lynx::macmenu
