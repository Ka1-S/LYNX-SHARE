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

// Round 192a, Linux: the size limits again, for a window on the screen that can be resized now and could not before, or the other
// way round (they follow its moves and sizes, and this is neither). Elsewhere: nothing.
void resizableChanged (juce::Component& window);

// Round 192a: `window` is maximised, full screen or minimised, or its frame reaches from one end of its screen to the other (a
// window put on one half of it, a zoomed one on macOS): its size is not LYNX's to change.
bool fillsItsScreen (juce::Component& window);

// Round 190zs (issue #521: a plugin window's title bar sometimes stayed empty on Linux until the window was used again):
// names the window (JUCE writes the X11 WM_NAME) and, on Linux, writes EWMH's _NET_WM_NAME too, which window managers
// read first. `again`: written even when the name is the same, so the window manager gets a property change for it (a
// window manager that read the title before it was there catches up). Elsewhere: setName.
void setTitle (juce::Component& window, const juce::String& title, bool again = false);
// (checks) "WM_NAME=...|_NET_WM_NAME=..." as the X server has them for the window (Linux; empty elsewhere)
juce::String titleSeenForTest (juce::Component& window);

// tests: the hints a window's native window carries (Linux; empty elsewhere)
struct Seen
{
    bool transientForMain = false, dialogType = false, fixedSize = false, sizeHintsMatch = false, frameKnown = false;
    juce::Rectangle<int> frame; // left, top, right, bottom in x, y, width, height
    juce::String detail;        // the size limits read and wanted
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
std::vector<MapSeen> stopMapSpyForTest();
} // namespace lynx::windowhints
