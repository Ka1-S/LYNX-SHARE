#pragma once

// Round 190xm (issues #487, #499): the X11 calls of ui/WindowHints.cpp, in a file of their own (X11's headers define
// None, Status, Bool... as macros, which clash with LYNX's own names). Linux / BSD only; `window` / `parent` are X11
// Window ids (a peer's native handle). Physical pixels.
#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

#if JUCE_LINUX || JUCE_BSD
namespace lynx::windowhints::x11
{
bool available();
// EWMH's name of the running window manager ("Smithay X WM", "wlroots wm", "KWin"...; "" without one), read once a second
// at most (issue #562)
juce::String windowManagerName();
// takes back a map JUCE made while the window's component was hidden (LinuxComponentPeer::toFront (true))
void withdraw (void* window);
// WM_TRANSIENT_FOR `parent` (none: 0) and the dialog window type (after KWin's "no decorations" type when the window
// draws its own title bar)
void setTransientDialog (void* window, void* parent, bool ownTitleBar);
// Round 192b: the window of the dialog program (zenity, kdialog) that is one of `processes`, or was started by one, gets
// WM_TRANSIENT_FOR `parent`; false: no such window yet (or a dialog that is no X11 window)
// (`onTop`: and the window manager's "always on top", see keepOnTop)
bool tieDialogProgram (void* parent, const std::vector<unsigned long>& processes, bool onTop);
// Round 192b: whether one of `windows` is "always on top" (_NET_WM_STATE_ABOVE), and that state asked for a window that is shown
bool anyOnTop (const std::vector<void*>& windows);
void keepOnTop (void* window);
// the processes LYNX has started that run now (from /proc; empty on a system without it)
std::vector<unsigned long> childProcesses();
// WM_NORMAL_HINTS as JUCE writes them (position, size) plus the minimum and maximum sizes
void setSizeHints (void* window, juce::Rectangle<int> bounds, juce::Point<int> minSize, juce::Point<int> maxSize);
// whether WM_NORMAL_HINTS carry the size limits now (JUCE writes them again without, see ui/WindowHints.cpp)
bool hasSizeLimits (void* window);
// asks the window manager for the frame it will give the window (EWMH _NET_REQUEST_FRAME_EXTENTS) and waits up to
// `timeoutMs` for its answer; false when the window manager doesn't do that or didn't answer
bool requestFrame (void* window, int timeoutMs);
// Round 190zs (issue #521): the title as EWMH's _NET_WM_NAME (UTF-8; JUCE writes only WM_NAME), written again even when
// unchanged so the window manager gets a PropertyNotify for it; and both names as the X server has them (checks)
void setName (void* window, const juce::String& title);
juce::String readNames (void* window);
// Issue #562 (round 193b): whether the window manager says it reports its frames (_NET_FRAME_EXTENTS in _NET_SUPPORTED), and
// the frame of a shown window, waiting up to `waitMs` for it when it does; false: nothing reported
bool reportsFrames();
bool frameReported (void* window, int waitMs, int& top, int& bottom);
int motifItems (void* window); // (checks) the items of its _MOTIF_WM_HINTS, 0: none (round 193b, issue #562)
// Round 190zy-C: what JUCE has drawn so far goes to the X server now (XFlush), before the message thread is busy for long
// (a plugin's editor being made under its "Loading" frame)
void flush();

struct Read
{
    bool transientForParent = false, dialogType = false, minMax = false, fixedSize = false, hasFrame = false;
    int minW = 0, minH = 0, maxW = 0, maxH = 0;
    int frameLeft = 0, frameRight = 0, frameTop = 0, frameBottom = 0;
};
Read read (void* window, void* parent);

// (checks) the maps of top-level windows as the X server saw them, on a connection of its own: start, then stop gives
// each MapNotify of a child of the root (a client, or the frame a window manager made for it) with that window's
// geometry (physical px) at that moment and when the spy stopped, in order
struct Map
{
    juce::pointer_sized_uint window = 0; // the client (under a reparenting window manager, the map is its frame's)
    juce::Rectangle<int> bounds, last;   // what was mapped (the frame, if any) at the map and when the spy stopped
};
bool startMapSpy();
std::vector<Map> stopMapSpy();
} // namespace lynx::windowhints::x11
#endif
