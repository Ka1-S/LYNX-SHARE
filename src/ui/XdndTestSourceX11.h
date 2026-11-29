#pragma once

// Round 190sk (issues #332 / #333, JUCE fix 57): an XDND drag source on its own X connection, for the self-test of LYNX
// as a drop target on Linux. It drags one file (a text/uri-list) over a window as Qt's and GTK's file managers do: Qt's
// way answers a request for the files only when it comes with the time the source sent (XdndPosition's l[3], XdndDrop's
// l[2]) or CurrentTime, GTK's way answers every request. Linux / BSD only; libX11 is loaded at run time, as JUCE does.

#include <atomic>
#include <string>
#include <vector>

namespace lynx::xdndtest
{
struct Result
{
    bool ran = false;               // the X connection and the window were made
    int requests = 0, answered = 0; // selection requests for the files, and the ones answered
    int statuses = 0, accepted = 0; // XdndStatus replies, and the ones that accepted the drag
    int finished = 0;               // XdndFinished replies
    std::string error;
};

// Blocking (run it on a thread of its own while the message thread runs). `target`: the X window under the drag;
// `x`, `y`: root coordinates of the first position; `positions`: how many XdndPosition messages, ~150 ms apart; then
// XdndDrop (with `drop`) or XdndLeave. `dropping` is set just before the drop is sent.
Result runSource (unsigned long target, int x, int y, const std::string& uri, bool qtStyle, int positions, bool drop,
                  std::atomic<bool>* dropping = nullptr);

// Round 190sq (issue #347): a drag along a path, the way a given source sends it.
//  - gtk:      GTK's X11 drag source: an XdndPosition for each pointer move (server times), files served at once.
//  - qt:       the same, but a request for the files is answered only with a time the source sent (or CurrentTime).
//  - xwayland: a Wayland file manager (Nautilus) through the compositor's XWayland bridge, as Smithay's (COSMIC's)
//              xwm/dnd.rs sends it: XdndEnter then at once an XdndPosition; the next XdndPosition only after an XdndStatus
//              for this window (later moves are kept and the newest is sent then); every time is CurrentTime; the files
//              come from the Wayland client through a pipe, so each request is answered after `dataDelayMs`, and a new
//              request from the same window first fails the one still pending (Smithay's "stale transfer").
//  - xwaylandServerTime: the same bridge, its XdndPosition / XdndDrop stamped with the X server's time (a bridge that
//              forwards the data-device motion with the server time, as Mutter's does) instead of CurrentTime.
//  - xwaylandOneTransfer: the Smithay bridge, but the Wayland file manager gives its data once per drag; a later
//              transfer fails (its pipe closes empty: Smithay's "File descriptor closed, aborting transfer").
enum class Style { gtk, qt, xwayland, xwaylandServerTime, xwaylandOneTransfer };
struct Step
{
    int x = 0, y = 0; // root coordinates
    int waitMs = 16;  // after the move (a pointer moves every ~16 ms)
};
struct PathResult : Result
{
    int positionsSent = 0, staleFailed = 0;
};
// `stepsDone`: the steps sent so far (set as each one goes out); `dropping`: set just before the drop or the leave.
PathResult runPath (unsigned long target, const std::vector<Step>& path, const std::string& uri, Style style, int dataDelayMs, bool drop,
                    std::atomic<int>* stepsDone = nullptr, std::atomic<bool>* dropping = nullptr);

// Round 190sq (issue #347, JUCE fix 190sq): a ClientMessage sent to `window` from a connection of its own (flushed);
// then, on `display` (JUCE's), a round trip (XSync: Xlib reads what arrived into its queue, as any reply does) and the
// number of events Xlib now holds; and that number without reading. -1 when libX11 can't be used.
bool sendClientMessageFromOutside (unsigned long window);
int queuedAfterRoundTrip (void* display);
int queuedNow (void* display);

// Round 190sk (issue #337, JUCE fix 58): the pixel at (x, y) of `window` on `display` (JUCE's connection) as the X server
// holds it now, after an XSync (0xRRGGBB; -1 when it can't be read). Before the program paints, that is the window's
// background, or with none, what was on screen there.
long probePixel (void* display, unsigned long window, int x, int y);
} // namespace lynx::xdndtest
