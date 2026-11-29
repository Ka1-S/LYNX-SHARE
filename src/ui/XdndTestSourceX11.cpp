#include "ui/XdndTestSourceX11.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>

#include <chrono>
#include <cstring>
#include <dlfcn.h>
#include <functional>
#include <thread>
#include <type_traits>
#include <vector>

namespace lynx::xdndtest
{
namespace
{
struct Xlib
{
    decltype (&::XOpenDisplay) openDisplay = nullptr;
    decltype (&::XCloseDisplay) closeDisplay = nullptr;
    decltype (&::XInternAtom) internAtom = nullptr;
    decltype (&::XCreateSimpleWindow) createSimpleWindow = nullptr;
    decltype (&::XDestroyWindow) destroyWindow = nullptr;
    decltype (&::XSelectInput) selectInput = nullptr;
    decltype (&::XChangeProperty) changeProperty = nullptr;
    decltype (&::XSetSelectionOwner) setSelectionOwner = nullptr;
    decltype (&::XSendEvent) sendEvent = nullptr;
    decltype (&::XFlush) flush = nullptr;
    decltype (&::XPending) pending = nullptr;
    decltype (&::XNextEvent) nextEvent = nullptr;
    decltype (&::XDefaultRootWindow) defaultRootWindow = nullptr;

    bool load()
    {
        auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
        if (lib == nullptr)
            return false;
        const auto get = [lib] (auto& fn, const char* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype (fn)>> (dlsym (lib, name));
            return fn != nullptr;
        };
        return get (openDisplay, "XOpenDisplay") && get (closeDisplay, "XCloseDisplay") && get (internAtom, "XInternAtom")
               && get (createSimpleWindow, "XCreateSimpleWindow") && get (destroyWindow, "XDestroyWindow") && get (selectInput, "XSelectInput")
               && get (changeProperty, "XChangeProperty") && get (setSelectionOwner, "XSetSelectionOwner") && get (sendEvent, "XSendEvent")
               && get (flush, "XFlush") && get (pending, "XPending") && get (nextEvent, "XNextEvent") && get (defaultRootWindow, "XDefaultRootWindow");
    }
};
} // namespace

Result runSource (unsigned long targetWindow, int x, int y, const std::string& uri, bool qtStyle, int positions, bool drop, std::atomic<bool>* dropping)
{
    Result r;
    Xlib x11;
    if (! x11.load())
    {
        r.error = "libX11 not loaded";
        return r;
    }
    auto* d = x11.openDisplay (nullptr);
    if (d == nullptr)
    {
        r.error = "no X display";
        return r;
    }
    const auto atom = [&] (const char* n) { return x11.internAtom (d, n, False); };
    const auto src = x11.createSimpleWindow (d, x11.defaultRootWindow (d), -10, -10, 1, 1, 0, 0, 0);
    x11.selectInput (d, src, PropertyChangeMask);
    r.ran = true;

    std::vector<Time> sentTimes;
    // the server's time now (a property change on our window)
    const auto serverTime = [&]() -> Time {
        x11.changeProperty (d, src, atom ("LYNX_XDND_TS"), XA_STRING, 8, PropModeAppend, reinterpret_cast<const unsigned char*> (""), 0);
        x11.flush (d);
        for (int k = 0; k < 400; ++k)
        {
            while (x11.pending (d))
            {
                XEvent e;
                x11.nextEvent (d, &e);
                if (e.type == PropertyNotify && e.xproperty.window == src)
                    return e.xproperty.time;
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (5));
        }
        return CurrentTime;
    };
    const auto send = [&] (Atom type, long l1, long l2, long l3, long l4) {
        XEvent e;
        std::memset (&e, 0, sizeof (e));
        e.xclient.type = ClientMessage;
        e.xclient.display = d;
        e.xclient.window = (Window) targetWindow;
        e.xclient.message_type = type;
        e.xclient.format = 32;
        e.xclient.data.l[0] = (long) src;
        e.xclient.data.l[1] = l1;
        e.xclient.data.l[2] = l2;
        e.xclient.data.l[3] = l3;
        e.xclient.data.l[4] = l4;
        x11.sendEvent (d, (Window) targetWindow, False, NoEventMask, &e);
        x11.flush (d);
    };
    const auto pump = [&] (int ms) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms);
        while (std::chrono::steady_clock::now() < end)
        {
            while (x11.pending (d))
            {
                XEvent e;
                x11.nextEvent (d, &e);
                if (e.type == ClientMessage && e.xclient.message_type == atom ("XdndStatus"))
                {
                    ++r.statuses;
                    r.accepted += (e.xclient.data.l[1] & 1) != 0 ? 1 : 0;
                }
                else if (e.type == ClientMessage && e.xclient.message_type == atom ("XdndFinished"))
                    ++r.finished;
                else if (e.type == SelectionRequest)
                {
                    const auto& q = e.xselectionrequest;
                    ++r.requests;
                    bool ok = ! qtStyle || q.time == CurrentTime;
                    for (const auto t : sentTimes)
                        ok = ok || q.time == t;
                    XEvent n;
                    std::memset (&n, 0, sizeof (n));
                    n.xselection.type = SelectionNotify;
                    n.xselection.display = d;
                    n.xselection.requestor = q.requestor;
                    n.xselection.selection = q.selection;
                    n.xselection.target = q.target;
                    n.xselection.time = q.time;
                    n.xselection.property = None;
                    if (ok)
                    {
                        const auto text = uri + "\r\n";
                        x11.changeProperty (d, q.requestor, q.property, q.target, 8, PropModeReplace, reinterpret_cast<const unsigned char*> (text.data()), (int) text.size());
                        n.xselection.property = q.property;
                        ++r.answered;
                    }
                    x11.sendEvent (d, q.requestor, False, NoEventMask, &n);
                    x11.flush (d);
                }
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (5));
        }
    };

    // a file manager's type list (more than three: the target reads XdndTypeList)
    Atom types[] = { atom ("text/uri-list"), atom ("text/x-moz-url"), atom ("application/x-kde4-urilist"), atom ("text/plain;charset=utf-8"),
                     atom ("UTF8_STRING"), atom ("text/plain") };
    x11.changeProperty (d, src, atom ("XdndTypeList"), XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char*> (types), 6);
    x11.setSelectionOwner (d, atom ("XdndSelection"), src, serverTime());
    send (atom ("XdndEnter"), (5L << 24) | 1, (long) types[0], (long) types[1], (long) types[2]);
    pump (100);
    for (int i = 0; i < positions; ++i)
    {
        const auto t = serverTime();
        sentTimes.push_back (t);
        send (atom ("XdndPosition"), 0, ((long) (x + i * 3) << 16) | (long) (y + i * 2), (long) t, (long) atom ("XdndActionCopy"));
        pump (150);
    }
    if (drop)
    {
        const auto t = serverTime();
        sentTimes.push_back (t);
        if (dropping != nullptr)
            dropping->store (true);
        send (atom ("XdndDrop"), 0, (long) t, 0, 0);
        pump (1500);
    }
    else
    {
        send (atom ("XdndLeave"), 0, 0, 0, 0);
        pump (200);
    }
    x11.destroyWindow (d, src);
    x11.closeDisplay (d);
    return r;
}

PathResult runPath (unsigned long targetWindow, const std::vector<Step>& path, const std::string& uri, Style style, int dataDelayMs, bool drop,
                    std::atomic<int>* stepsDone, std::atomic<bool>* dropping)
{
    PathResult r;
    Xlib x11;
    if (path.empty())
    {
        r.error = "no path";
        return r;
    }
    if (! x11.load())
    {
        r.error = "libX11 not loaded";
        return r;
    }
    auto* d = x11.openDisplay (nullptr);
    if (d == nullptr)
    {
        r.error = "no X display";
        return r;
    }
    const auto atom = [&] (const char* n) { return x11.internAtom (d, n, False); };
    const auto src = x11.createSimpleWindow (d, x11.defaultRootWindow (d), -10, -10, 1, 1, 0, 0, 0);
    x11.selectInput (d, src, PropertyChangeMask);
    r.ran = true;
    const auto bridge = style == Style::xwayland || style == Style::xwaylandServerTime || style == Style::xwaylandOneTransfer;
    const auto bridgeNoTime = style != Style::xwaylandServerTime;
    int transfersServed = 0;
    using Clock = std::chrono::steady_clock;

    std::vector<Time> sentTimes;
    XSelectionRequestEvent pendingRequest {};
    bool requestPending = false;
    Clock::time_point requestDue;
    bool statusOwed = false, haveCached = false;
    Step cached;
    Time lastPropertyTime = CurrentTime;

    const auto send = [&] (Atom type, long l1, long l2, long l3, long l4) {
        XEvent e;
        std::memset (&e, 0, sizeof (e));
        e.xclient.type = ClientMessage;
        e.xclient.display = d;
        e.xclient.window = (Window) targetWindow;
        e.xclient.message_type = type;
        e.xclient.format = 32;
        e.xclient.data.l[0] = (long) src;
        e.xclient.data.l[1] = l1;
        e.xclient.data.l[2] = l2;
        e.xclient.data.l[3] = l3;
        e.xclient.data.l[4] = l4;
        x11.sendEvent (d, (Window) targetWindow, False, NoEventMask, &e);
        x11.flush (d);
    };
    const auto answer = [&] (const XSelectionRequestEvent& q, bool ok) {
        XEvent n;
        std::memset (&n, 0, sizeof (n));
        n.xselection.type = SelectionNotify;
        n.xselection.display = d;
        n.xselection.requestor = q.requestor;
        n.xselection.selection = q.selection;
        n.xselection.target = q.target;
        n.xselection.time = q.time;
        n.xselection.property = None;
        if (ok)
        {
            const auto text = uri + "\r\n";
            x11.changeProperty (d, q.requestor, q.property, q.target, 8, PropModeReplace, reinterpret_cast<const unsigned char*> (text.data()), (int) text.size());
            n.xselection.property = q.property;
            ++r.answered;
        }
        x11.sendEvent (d, q.requestor, False, NoEventMask, &n);
        x11.flush (d);
    };
    std::function<void (const Step&)> sendPosition;
    const auto handle = [&] (XEvent& e) {
        if (e.type == PropertyNotify && e.xproperty.window == src)
            lastPropertyTime = e.xproperty.time;
        else if (e.type == ClientMessage && e.xclient.message_type == atom ("XdndStatus"))
        {
            ++r.statuses;
            r.accepted += (e.xclient.data.l[1] & 1) != 0 ? 1 : 0;
            // (Smithay: only a status naming the window the offer went to clears the pending position)
            if (bridge && (unsigned long) e.xclient.data.l[0] == targetWindow)
            {
                statusOwed = false;
                if (haveCached)
                {
                    haveCached = false;
                    sendPosition (cached);
                }
            }
        }
        else if (e.type == ClientMessage && e.xclient.message_type == atom ("XdndFinished"))
            ++r.finished;
        else if (e.type == SelectionRequest)
        {
            const auto& q = e.xselectionrequest;
            ++r.requests;
            if (bridge)
            {
                if (requestPending) // (a stale transfer: failed before the new one starts)
                {
                    answer (pendingRequest, false);
                    ++r.staleFailed;
                }
                pendingRequest = q;
                requestPending = true;
                requestDue = Clock::now() + std::chrono::milliseconds (dataDelayMs);
                return;
            }
            bool ok = style != Style::qt || q.time == CurrentTime;
            for (const auto t : sentTimes)
                ok = ok || q.time == t;
            answer (q, ok);
        }
    };
    const auto pump = [&] (int ms) {
        const auto end = Clock::now() + std::chrono::milliseconds (ms);
        do
        {
            while (x11.pending (d))
            {
                XEvent e;
                x11.nextEvent (d, &e);
                handle (e);
            }
            if (requestPending && Clock::now() >= requestDue)
            {
                requestPending = false;
                const auto ok = style != Style::xwaylandOneTransfer || transfersServed == 0;
                answer (pendingRequest, ok);
                transfersServed += ok ? 1 : 0;
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (2));
        } while (Clock::now() < end);
    };
    // the server's time now (a property change on our window); the events that arrive meanwhile are handled
    const auto serverTime = [&]() -> Time {
        lastPropertyTime = CurrentTime;
        x11.changeProperty (d, src, atom ("LYNX_XDND_TS"), XA_STRING, 8, PropModeAppend, reinterpret_cast<const unsigned char*> (""), 0);
        x11.flush (d);
        for (int k = 0; k < 400 && lastPropertyTime == CurrentTime; ++k)
            pump (1);
        return lastPropertyTime;
    };
    sendPosition = [&] (const Step& s) {
        const auto t = bridgeNoTime ? (Time) CurrentTime : serverTime();
        sentTimes.push_back (t);
        send (atom ("XdndPosition"), 0, ((long) s.x << 16) | (long) s.y, (long) t, (long) atom ("XdndActionCopy"));
        ++r.positionsSent;
        statusOwed = bridge;
    };
    const auto move = [&] (const Step& s) {
        if (bridge && statusOwed)
        {
            cached = s; // (Smithay keeps the newest move until the status comes)
            haveCached = true;
        }
        else
            sendPosition (s);
    };

    Atom types[] = { atom ("text/uri-list"), atom ("text/x-moz-url"), atom ("application/x-kde4-urilist"), atom ("text/plain;charset=utf-8"),
                     atom ("UTF8_STRING"), atom ("text/plain") };
    x11.changeProperty (d, src, atom ("XdndTypeList"), XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char*> (types), 6);
    x11.setSelectionOwner (d, atom ("XdndSelection"), src, bridge ? (Time) CurrentTime : serverTime());
    send (atom ("XdndEnter"), (5L << 24) | 1, (long) types[0], (long) types[1], (long) types[2]);
    for (std::size_t i = 0; i < path.size(); ++i)
    {
        move (path[i]);
        if (stepsDone != nullptr)
            stepsDone->store ((int) i + 1); // (step i is under way)
        pump (path[i].waitMs);
    }
    for (int k = 0; k < 100 && (statusOwed || haveCached); ++k)
        pump (5);
    if (dropping != nullptr)
        dropping->store (true); // (the drop or the leave comes next)
    if (drop)
    {
        const auto t = bridgeNoTime ? (Time) CurrentTime : serverTime();
        sentTimes.push_back (t);
        send (atom ("XdndDrop"), 0, (long) t, 0, 0);
        pump (1500 + dataDelayMs);
    }
    else
    {
        send (atom ("XdndLeave"), 0, 0, 0, 0);
        pump (200 + dataDelayMs);
    }
    x11.destroyWindow (d, src);
    x11.closeDisplay (d);
    return r;
}

bool sendClientMessageFromOutside (unsigned long window)
{
    Xlib x11;
    if (! x11.load())
        return false;
    auto* d = x11.openDisplay (nullptr);
    if (d == nullptr)
        return false;
    XEvent e;
    std::memset (&e, 0, sizeof (e));
    e.xclient.type = ClientMessage;
    e.xclient.display = d;
    e.xclient.window = (Window) window;
    e.xclient.message_type = x11.internAtom (d, "LYNX_TEST_190SQ", False);
    e.xclient.format = 32;
    x11.sendEvent (d, (Window) window, False, NoEventMask, &e);
    x11.flush (d);
    x11.closeDisplay (d);
    return true;
}

namespace
{
template <typename Fn>
Fn x11Function (const char* name)
{
    auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
    return lib != nullptr ? reinterpret_cast<Fn> (dlsym (lib, name)) : nullptr;
}
} // namespace

int queuedAfterRoundTrip (void* display)
{
    auto* sync = x11Function<decltype (&::XSync)> ("XSync");
    auto* queued = x11Function<decltype (&::XEventsQueued)> ("XEventsQueued");
    auto* lock = x11Function<decltype (&::XLockDisplay)> ("XLockDisplay");
    auto* unlock = x11Function<decltype (&::XUnlockDisplay)> ("XUnlockDisplay");
    if (display == nullptr || sync == nullptr || queued == nullptr || lock == nullptr || unlock == nullptr)
        return -1;
    auto* d = static_cast<Display*> (display);
    lock (d);
    sync (d, False);
    const auto n = queued (d, QueuedAlready);
    unlock (d);
    return n;
}

int queuedNow (void* display)
{
    auto* queued = x11Function<decltype (&::XEventsQueued)> ("XEventsQueued");
    auto* lock = x11Function<decltype (&::XLockDisplay)> ("XLockDisplay");
    auto* unlock = x11Function<decltype (&::XUnlockDisplay)> ("XUnlockDisplay");
    if (display == nullptr || queued == nullptr || lock == nullptr || unlock == nullptr)
        return -1;
    auto* d = static_cast<Display*> (display);
    lock (d);
    const auto n = queued (d, QueuedAlready);
    unlock (d);
    return n;
}

long probePixel (void* display, unsigned long window, int x, int y)
{
    auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
    if (lib == nullptr || display == nullptr)
        return -1;
    auto* sync = reinterpret_cast<decltype (&::XSync)> (dlsym (lib, "XSync"));
    auto* getImage = reinterpret_cast<decltype (&::XGetImage)> (dlsym (lib, "XGetImage"));
    if (sync == nullptr || getImage == nullptr)
        return -1;
    auto* d = static_cast<Display*> (display);
    sync (d, False);
    auto* image = getImage (d, (Window) window, x, y, 1, 1, AllPlanes, ZPixmap);
    if (image == nullptr)
        return -1;
    const auto pixel = (long) (image->f.get_pixel (image, 0, 0) & 0xffffff);
    image->f.destroy_image (image);
    return pixel;
}
} // namespace lynx::xdndtest
