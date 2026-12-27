#pragma once

// Round 190xm: how LYNX's secondary windows (plugin windows, LYNX's own effect / channel editors, tool windows, dialogs)
// are put on the screen on Linux (X11, also XWayland). Windows and macOS: unchanged (nothing here does anything there).
//
// Issue #487 (Debian 13, X11): a plugin window flashed as a dark rectangle at the screen's top-left, then appeared in the
// centre a little too high, moved down when the editor loaded, and opened lower each time it was opened again.
//  - The flash: JUCE's X11 peer maps a window from toFront (true) even while its component is hidden, and
//    TopLevelWindow::recreateDesktopWindow calls that whenever a window on the desktop changes its style (the
//    window's setUsingNativeTitleBar / setResizable in its constructor). The window was made on the desktop at (0, 0)
//    by DocumentWindow's constructor, so it was mapped there, sized to its content, then moved to the centre. Now the
//    window is made off the desktop (`addToDesktopLater`) and put on it, placed and sized, right before it is shown.
//  - The drift: JUCE asks for an X position that is the client area's, minus the window manager's frame when it knows
//    the frame. A new window doesn't know it until the window manager has framed it, so the first requests (the place
//    the window opens at, the remembered place, the editor's size) put the frame where the client area should be: the
//    window opened a title bar lower than asked, and its remembered place, read back from the client area, was a title
//    bar lower each time. Before the window is shown, the window manager is asked for the frame it will give it
//    (EWMH _NET_REQUEST_FRAME_EXTENTS) and JUCE learns it, so every request is right from the start.
//
// Issue #499 (Hyprland / Sway / i3): secondary windows say what they are, so a tiling window manager floats them at their
// own size instead of tiling them: transient for the main window (WM_TRANSIENT_FOR), the dialog window type
// (_NET_WM_WINDOW_TYPE_DIALOG) and, for a window that can't be resized, equal minimum and maximum sizes (WM_NORMAL_HINTS;
// JUCE sets them but its next move or resize wrote the hints again without them). Also on stacking window managers this
// keeps them above the main window and minimised with it, as their owner does on Windows.

#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx::windowhints
{
#if JUCE_LINUX || JUCE_BSD
inline constexpr bool addToDesktopLater = true;
#else
inline constexpr bool addToDesktopLater = false;
#endif

// For a TopLevelWindow's constructor's `addToDesktop` argument: false on Linux (prepare / show put it on the desktop).
inline constexpr bool addToDesktopNow = ! addToDesktopLater;

// Linux: puts `window` on the desktop when it isn't yet (it is hidden), takes back a map JUCE made while it was hidden,
// gives it the window hints above, moves it to the place kept for `placeKey` (ui/WindowPlaces.h; a window of its own)
// and teaches JUCE the frame it will have. Call it right before the window is first shown. Elsewhere: nothing.
void prepare (juce::Component& window, const juce::String& placeKey = {});

// prepare, then setVisible (true)
void show (juce::Component& window, const juce::String& placeKey = {});

// juce::DialogWindow::LaunchOptions::launchAsync with prepare between making the dialog and showing it
juce::DialogWindow* launchAsync (juce::DialogWindow::LaunchOptions& options);

// Linux: the window hints alone, for a window already on the desktop (also once it is shown: window managers that read
// them at the time of mapping need prepare). Once per native window; the size hints follow the window from then on.
void markSecondaryWindow (juce::Component& window);

// Round 190zs (issue #521: a plugin window's title bar sometimes stayed empty on Linux until the window was used again):
// names the window (JUCE writes the X11 WM_NAME) and, on Linux, writes EWMH's _NET_WM_NAME too, which window managers
// read first. `again`: written even when the name is the same, so the window manager gets a property change for it (a
// window manager that read the title before it was there catches up). Elsewhere: setName.
void setTitle (juce::Component& window, const juce::String& title, bool again = false);
// (checks) "WM_NAME=...|_NET_WM_NAME=..." as the X server has them for the window (Linux; empty elsewhere)
juce::String titleSeenForTest (juce::Component& window);
// (checks, Linux) how many items of _MOTIF_WM_HINTS the window carries (0: none; round 193b, issue #562)
int motifItemsForTest (juce::Component& window);

// Issue #562 (round 193b; COSMIC): whether LYNX's dialogs take the system's title bar instead of their own title row. LYNX's
// dialogs draw their own title and ask for no title bar (Motif's "no decorations"); COSMIC's compositor (Smithay) read that
// hint only in its full length and drew a title bar as well, so the name was there twice. There the title bar stays, since a
// window without one can't be moved with the mouse, and the dialog leaves its own title out. False everywhere else.
bool systemBarOnDialogs();
bool wantsSystemBar (const juce::String& windowManagerName); // (the name rule alone, for the checks)
inline int systemBarForTest = -1;                            // (checks) 0 / 1: the answer, -1: as the window manager says

// The rule for every desktop: a dialog leaves its own title out when the window has one above it, whether it asked for the
// system's title bar or the window manager put one there although it asked for none (its _NET_FRAME_EXTENTS; COSMIC and
// wlroots don't report a frame, hence systemBarOnDialogs above). The answer stays for the window until checkFrame changes
// it, so its layout and its painting agree.
bool namedBySystem (const juce::Component& window);
// Reads the frame the window really got, right after it is shown: `waitMs` for a window manager that reports frames (it
// answers before the window's first paint, so nothing jumps), then a few looks more for a late one. The window lays itself
// out again (lookAndFeelChanged) when its title comes or goes; the next windows start with what was seen.
void checkFrame (juce::Component& window, int waitMs = 120);
constexpr bool isTitleBar (int top, int bottom) noexcept { return top >= 12 && top > bottom; } // (a thin border is none)

// tests: the hints a window's native window carries (Linux; empty elsewhere)
struct Seen
{
    bool transientForMain = false, dialogType = false, fixedSize = false, sizeHintsMatch = false, frameKnown = false;
    int mayResize = -1;         // what the window manager is told: the user may resize it (1), may not (0), nothing (-1)
    juce::Rectangle<int> frame; // left, top, right, bottom in x, y, width, height
    juce::String detail;        // the size limits read and wanted
    juce::int64 largest = 0;    // the larger of the two maximum sizes, each with the frame at its two sides (issue #581)
};
Seen seenForTest (juce::Component& window);
// (checks, Linux) the maps of top-level windows the X server saw between start and stop, in order: the native window
// (a peer's handle) and the mapped window's bounds at that moment and at the stop (the window manager's frame when
// there is one), physical px. False / empty elsewhere.
struct MapSeen
{
    void* window = nullptr;
    juce::Rectangle<int> bounds, last; // (under a reparenting window manager: its frame's)
};
bool startMapSpyForTest();
// (checks, #487) false: the window manager didn't say the frame of LYNX's last window before it was shown (GNOME); and that frame
bool frameAnnouncedForTest();
juce::String frameNoteForTest();
// (checks, #487) physical pixels, from the drawn frame's corner to the window's own; none while no frame was seen. And how LYNX put its
// last window right after it was shown (the first one, when the frame drawn isn't the one announced): by how much, when
std::optional<juce::Point<int>> frameCornerForTest();
struct PutRight
{
    juce::Point<int> by; // (physical pixels: the frame announced less the one drawn)
    int ms = 0;          // (after it was shown)
};
std::optional<PutRight> putRightForTest();
// (check, #487) moves the native window behind LYNX's back, as a window manager does that hands a closed window back
void moveNativeForTest (juce::Component& window, int dy);
// (checks, #582) the title bar taken away or given back from outside, as the Cinnamon extension "Cinnamon Maximus" does
void setTitleBarForTest (juce::Component& window, bool shown);
// (check, #582) how often the window got a new picture: JUCE drops it after 3 s without a paint. 0 elsewhere.
int picturesMadeForTest (juce::Component& window);
std::vector<MapSeen> stopMapSpyForTest();
} // namespace lynx::windowhints
