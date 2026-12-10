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
// takes back a map JUCE made while the window's component was hidden (LinuxComponentPeer::toFront (true))
void withdraw (void* window);
// WM_TRANSIENT_FOR `parent` (none: 0) and the dialog window type (after KWin's "no decorations" type when the window
// draws its own title bar)
void setTransientDialog (void* window, void* parent, bool ownTitleBar);
// WM_NORMAL_HINTS as JUCE writes them (position, size) plus the minimum and maximum sizes
void setSizeHints (void* window, juce::Rectangle<int> bounds, juce::Point<int> minSize, juce::Point<int> maxSize);
// asks the window manager for the frame it will give the window (EWMH _NET_REQUEST_FRAME_EXTENTS) and waits up to
// `timeoutMs` for its answer; false when the window manager doesn't do that or didn't answer
bool requestFrame (void* window, int timeoutMs);

struct Read
{
    bool transientForParent = false, dialogType = false, minMax = false, fixedSize = false, hasFrame = false;
    int minW = 0, minH = 0, maxW = 0, maxH = 0;
    int frameLeft = 0, frameRight = 0, frameTop = 0, frameBottom = 0;
};
Read read (void* window, void* parent);

// (checks) the maps of top-level windows as the X server saw them, on a connection of its own: start, then stop gives
// each MapNotify of a child of the root with the window's geometry (physical px) at that moment, in order
struct Map
{
    juce::pointer_sized_uint window = 0;
    juce::Rectangle<int> bounds;
};
bool startMapSpy();
std::vector<Map> stopMapSpy();
} // namespace lynx::windowhints::x11
#endif
