#pragma once
#include <memory>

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
    // Round 190sv (issue #334): the replies that name the window the drag was sent to (GTK's and Qt's sources ignore any
    // other: a plugin's window answering the source itself is not heard), and what the last XdndFinished said
    int statusesFromTarget = 0, acceptedFromTarget = 0, finishedFromTarget = 0, repliesFromOthers = 0;
    long finishedFlags = -1, finishedAction = 0;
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

// Round 190sq (issue #347, JUCE fix 59): a ClientMessage sent to `window` from a connection of its own (flushed);
// then, on `display` (JUCE's), a round trip (XSync: Xlib reads what arrived into its queue, as any reply does) and the
// number of events Xlib now holds; and that number without reading. -1 when libX11 can't be used.
bool sendClientMessageFromOutside (unsigned long window);
int queuedAfterRoundTrip (void* display);
int queuedNow (void* display);

// Round 190sv (issue #334, JUCE fix 60): a plugin editor's own X window that takes file drops, on an X connection of
// its own (as a plugin's toolkit has), made inside `parent` (the host's window for the editor). Styles:
//  - juce: JUCE 8.0.4's drop target as a JUCE plugin has it: XdndAware 3; on every XdndPosition a status (accepted) and,
//          until the files came, a request for them with l[2] (the pointer's coordinates) as the time; at the drop a
//          request with the drop's time; XdndFinished with l[1] = 0.
//  - gtk:  GTK 3's: XdndAware 5; statuses accept; the files are asked for at the drop with its time; XdndFinished says
//          accepted, copy.
// Both read the source's XdndTypeList from the window in XdndEnter's l[0] (the source offers more than three types).
enum class TargetStyle { juce, gtk };
struct TargetLog
{
    int enters = 0, positions = 0, leaves = 0, drops = 0, statusesSent = 0, finishedSent = 0, requests = 0, answers = 0;
    int version = 0;              // XdndEnter's version
    bool typeListRead = false;    // text/uri-list found in the XdndTypeList of the window that sent XdndEnter
    unsigned long sourceSeen = 0; // XdndEnter's l[0]
    std::string files;            // the text/uri-list it got
    std::string error;
};
class DropTarget
{
public:
    DropTarget();
    ~DropTarget();
    // false when libX11 or the display can't be used; the window is mapped when this returns true (`parent` 0: a top-level
    // window, as another application's drop target)
    bool start (unsigned long parent, int x, int y, int w, int h, TargetStyle style);
    void stop();
    unsigned long window() const;
    TargetLog log() const;
    void reset(); // (a new drag: the log starts again)

private:
    struct Impl;
    Impl* impl = nullptr;
};

// Round 190sk (issue #337, JUCE fix 58): the pixel at (x, y) of `window` on `display` (JUCE's connection) as the X server
// holds it now, after an XSync (0xRRGGBB; -1 when it can't be read). Before the program paints, that is the window's
// background, or with none, what was on screen there.
long probePixel (void* display, unsigned long window, int x, int y);

// Round 190yh (audit L-selftest, the window-manager leg): waits up to `ms` until `window` is viewable (mapped with all its
// ancestors). Under a window manager a mapped window is shown only after the manager handled the map request (reparented
// it), so a probe straight after setVisible saw no window yet. Only the X server is asked (XSync + XGetWindowAttributes):
// no JUCE message is dispatched, so nothing gets painted while it waits. True when viewable.
bool waitViewable (void* display, unsigned long window, int ms);

// Round 190yh: true when a window manager runs on `display`'s default screen (_NET_SUPPORTING_WM_CHECK on the root).
bool windowManagerRunning (void* display);

// Round 193b2 (issue #415): what the screen itself shows in a small square, read by a thread on a connection of its own the
// whole time (a few thousand looks a second), so nothing LYNX's message thread does is missed.
class ScreenWatch
{
public:
    ScreenWatch (int x, int y, int w, int h); // screen pixels
    ~ScreenWatch();
    struct Look
    {
        double atMs = 0;  // since the start
        long colour = -1; // 0xRRGGBB when the whole square has it, else -1
    };
    std::vector<Look> stop(); // every change of what was shown, first to last
    int looks() const;        // after stop()
    long now() const;         // the last look's colour

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// Round 192a (issue #567): the whole screen as the X server shows it now (0xRRGGBB, row by row), over a connection of its
// own: what every program has on it, not only this one. Empty when it can't be read.
struct Screen
{
    int width = 0, height = 0;
    std::vector<unsigned int> pixels;
};
Screen readScreen();

// Round 192a (issue #567): the windows that change size on the whole screen, over a connection of its own.
class SizeWatch
{
public:
    SizeWatch();
    ~SizeWatch();
    SizeWatch (const SizeWatch&) = delete;
    SizeWatch& operator= (const SizeWatch&) = delete;
    // how many sizes the server has reported since the count began, and the most of one window (-1: it can't be read)
    struct Changes
    {
        int all = -1, most = -1;
    };
    Changes changes (bool countAgain);

    // the test plugins' view, by its name (tools/testplugin/lynx_test_view.h), and the program window it is in
    struct View
    {
        unsigned long window = 0, holder = 0;
        int width = 0, height = 0, holderWidth = 0, holderHeight = 0;
    };
    View find (const std::string& name);
    void rename (unsigned long window, const std::string& name);
    void resize (unsigned long window, int width, int height);

private:
    struct Impl;
    Impl* impl = nullptr;
};
} // namespace lynx::xdndtest
