#pragma once

// Round 190sk (issues #332 / #333, JUCE fix 57): an XDND drag source on its own X connection, for the self-test of LYNX
// as a drop target on Linux. It drags one file (a text/uri-list) over a window as Qt's and GTK's file managers do: Qt's
// way answers a request for the files only when it comes with the time the source sent (XdndPosition's l[3], XdndDrop's
// l[2]) or CurrentTime, GTK's way answers every request. Linux / BSD only; libX11 is loaded at run time, as JUCE does.

#include <atomic>
#include <string>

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

// Round 190sk (issue #337, JUCE fix 58): the pixel at (x, y) of `window` on `display` (JUCE's connection) as the X server
// holds it now, after an XSync (0xRRGGBB; -1 when it can't be read). Before the program paints, that is the window's
// background, or with none, what was on screen there.
long probePixel (void* display, unsigned long window, int x, int y);
} // namespace lynx::xdndtest
