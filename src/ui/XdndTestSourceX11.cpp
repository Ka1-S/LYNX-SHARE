#include "ui/XdndTestSourceX11.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h> // (USPosition, USSize)

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <dlfcn.h>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <tuple>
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

// (round 190sv) a reply that names the window the drag was sent to, or another one (which GTK and Qt ignore)
void noteReply (Result& r, const XEvent& e, unsigned long targetWindow, bool finished)
{
    if ((unsigned long) e.xclient.data.l[0] != targetWindow)
    {
        ++r.repliesFromOthers;
        return;
    }
    if (finished)
    {
        ++r.finishedFromTarget;
        r.finishedFlags = e.xclient.data.l[1];
        r.finishedAction = e.xclient.data.l[2];
        return;
    }
    ++r.statusesFromTarget;
    r.acceptedFromTarget += (e.xclient.data.l[1] & 1) != 0 ? 1 : 0;
}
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
                    noteReply (r, e, targetWindow, false);
                }
                else if (e.type == ClientMessage && e.xclient.message_type == atom ("XdndFinished"))
                {
                    ++r.finished;
                    noteReply (r, e, targetWindow, true);
                }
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
            noteReply (r, e, targetWindow, false);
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
        {
            ++r.finished;
            noteReply (r, e, targetWindow, true);
        }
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

// ---- round 190sv (issue #334): a plugin editor's drop target ------------------------------------------------------
struct DropTarget::Impl
{
    struct Fns
    {
        decltype (&::XOpenDisplay) openDisplay = nullptr;
        decltype (&::XCloseDisplay) closeDisplay = nullptr;
        decltype (&::XInternAtom) internAtom = nullptr;
        decltype (&::XCreateSimpleWindow) createSimpleWindow = nullptr;
        decltype (&::XDestroyWindow) destroyWindow = nullptr;
        decltype (&::XSelectInput) selectInput = nullptr;
        decltype (&::XChangeProperty) changeProperty = nullptr;
        decltype (&::XGetWindowProperty) getWindowProperty = nullptr;
        decltype (&::XConvertSelection) convertSelection = nullptr;
        decltype (&::XMapWindow) mapWindow = nullptr;
        decltype (&::XSendEvent) sendEvent = nullptr;
        decltype (&::XFlush) flush = nullptr;
        decltype (&::XSync) sync = nullptr;
        decltype (&::XFree) free = nullptr;
        decltype (&::XPending) pending = nullptr;
        decltype (&::XNextEvent) nextEvent = nullptr;
        bool load()
        {
            auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
            if (lib == nullptr)
                return false;
            bool ok = true;
            const auto get = [lib, &ok] (auto& fn, const char* name) {
                fn = reinterpret_cast<std::remove_reference_t<decltype (fn)>> (dlsym (lib, name));
                ok = ok && fn != nullptr;
            };
            get (openDisplay, "XOpenDisplay");
            get (closeDisplay, "XCloseDisplay");
            get (internAtom, "XInternAtom");
            get (createSimpleWindow, "XCreateSimpleWindow");
            get (destroyWindow, "XDestroyWindow");
            get (selectInput, "XSelectInput");
            get (changeProperty, "XChangeProperty");
            get (getWindowProperty, "XGetWindowProperty");
            get (convertSelection, "XConvertSelection");
            get (mapWindow, "XMapWindow");
            get (sendEvent, "XSendEvent");
            get (flush, "XFlush");
            get (sync, "XSync");
            get (free, "XFree");
            get (pending, "XPending");
            get (nextEvent, "XNextEvent");
            return ok;
        }
    } x;
    Display* d = nullptr;
    Window w = 0, source = 0;
    TargetStyle style = TargetStyle::gtk;
    std::thread thread;
    std::atomic<bool> running { false };
    mutable std::mutex lock;
    TargetLog log;
    bool finishAfterData = false;

    Atom atom (const char* n) { return x.internAtom (d, n, False); }
    void sendToSource (Atom type, long l1, long l4, long l2 = 0)
    {
        XEvent e;
        std::memset (&e, 0, sizeof (e));
        e.xclient.type = ClientMessage;
        e.xclient.display = d;
        e.xclient.window = source;
        e.xclient.message_type = type;
        e.xclient.format = 32;
        e.xclient.data.l[0] = (long) w;
        e.xclient.data.l[1] = l1;
        e.xclient.data.l[2] = l2;
        e.xclient.data.l[4] = l4;
        x.sendEvent (d, source, False, NoEventMask, &e);
        x.flush (d);
    }
    void request (Time t)
    {
        x.convertSelection (d, atom ("XdndSelection"), atom ("text/uri-list"), atom ("LYNX_TEST_DROP"), w, t);
        x.flush (d);
        ++log.requests;
    }
    void finish()
    {
        finishAfterData = false;
        if (style == TargetStyle::gtk)
            sendToSource (atom ("XdndFinished"), 1, 0, (long) atom ("XdndActionCopy"));
        else
            sendToSource (atom ("XdndFinished"), 0, 0);
        ++log.finishedSent;
    }
    void handle (XEvent& e)
    {
        std::lock_guard<std::mutex> g (lock);
        if (e.type == ClientMessage)
        {
            const auto type = e.xclient.message_type;
            const auto* l = e.xclient.data.l;
            if (type == atom ("XdndEnter"))
            {
                ++log.enters;
                source = (Window) l[0];
                log.sourceSeen = (unsigned long) l[0];
                log.version = (int) (((unsigned long) l[1] >> 24) & 0xff);
                log.typeListRead = false;
                Atom actual = None;
                int format = 0;
                unsigned long n = 0, left = 0;
                unsigned char* data = nullptr;
                if ((l[1] & 1) != 0
                    && x.getWindowProperty (d, source, atom ("XdndTypeList"), 0, 1024, False, XA_ATOM, &actual, &format, &n, &left, &data) == Success
                    && data != nullptr)
                {
                    for (unsigned long i = 0; i < n; ++i)
                        log.typeListRead = log.typeListRead || reinterpret_cast<const unsigned long*> (data)[i] == (unsigned long) atom ("text/uri-list");
                }
                if (data != nullptr)
                    x.free (data);
            }
            else if (type == atom ("XdndPosition"))
            {
                ++log.positions;
                source = (Window) l[0];
                sendToSource (atom ("XdndStatus"), 1 | 2, (long) atom ("XdndActionCopy"));
                ++log.statusesSent;
                if (style == TargetStyle::juce && log.files.empty())
                    request ((Time) l[2]); // (JUCE 8.0.4: the pointer's coordinates as the time)
            }
            else if (type == atom ("XdndLeave"))
                ++log.leaves;
            else if (type == atom ("XdndDrop"))
            {
                ++log.drops;
                source = (Window) l[0];
                if (! log.files.empty())
                    finish();
                else
                {
                    finishAfterData = true;
                    request ((Time) l[2]);
                }
            }
        }
        else if (e.type == SelectionNotify && e.xselection.requestor == w)
        {
            if (e.xselection.property == None)
                return; // (JUCE 8.0.4 waits on; GTK would give up later)
            Atom actual = None;
            int format = 0;
            unsigned long n = 0, left = 0;
            unsigned char* data = nullptr;
            if (x.getWindowProperty (d, w, e.xselection.property, 0, 65536, False, AnyPropertyType, &actual, &format, &n, &left, &data) == Success
                && data != nullptr)
            {
                log.files.assign (reinterpret_cast<const char*> (data), n);
                ++log.answers;
            }
            if (data != nullptr)
                x.free (data);
            if (finishAfterData && ! log.files.empty())
                finish();
        }
    }
};

DropTarget::DropTarget() = default;
DropTarget::~DropTarget() { stop(); }

bool DropTarget::start (unsigned long parent, int x, int y, int w, int h, TargetStyle style)
{
    stop();
    impl = new Impl();
    auto& m = *impl;
    m.style = style;
    if (! m.x.load() || (m.d = m.x.openDisplay (nullptr)) == nullptr)
    {
        m.log.error = "no X display";
        return false;
    }
    if (parent == 0) // (a top-level window of its own, as another application's)
        parent = (unsigned long) RootWindow (m.d, DefaultScreen (m.d));
    m.w = m.x.createSimpleWindow (m.d, (Window) parent, x, y, (unsigned) w, (unsigned) h, 0, 0, style == TargetStyle::juce ? 0x3060a0 : 0x60a030);
    const unsigned long version = style == TargetStyle::juce ? 3 : 5;
    m.x.changeProperty (m.d, m.w, m.atom ("XdndAware"), XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char*> (&version), 1);
    const unsigned long xembedInfo[2] = { 0, 1 }; // (as a plugin's window has it: XEmbed version 0, mapped)
    m.x.changeProperty (m.d, m.w, m.atom ("_XEMBED_INFO"), m.atom ("_XEMBED_INFO"), 32, PropModeReplace, reinterpret_cast<const unsigned char*> (xembedInfo), 2);
    // round 192d: a window manager puts a top-level window where it likes unless the window asks for its place (openbox did, and
    // the check's drop missed it): WM_NORMAL_HINTS with the user's position and size
    const long sizeHints[18] = { USPosition | USSize, x, y, w, h };
    m.x.changeProperty (m.d, m.w, XA_WM_NORMAL_HINTS, XA_WM_SIZE_HINTS, 32, PropModeReplace, reinterpret_cast<const unsigned char*> (sizeHints), 18);
    m.x.selectInput (m.d, m.w, ExposureMask | StructureNotifyMask);
    m.x.mapWindow (m.d, m.w);
    m.x.sync (m.d, False);
    m.running = true;
    m.thread = std::thread ([&m] {
        while (m.running.load())
        {
            while (m.x.pending (m.d))
            {
                XEvent e;
                m.x.nextEvent (m.d, &e);
                m.handle (e);
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (2));
        }
    });
    return true;
}

void DropTarget::stop()
{
    if (impl == nullptr)
        return;
    impl->running = false;
    if (impl->thread.joinable())
        impl->thread.join();
    if (impl->d != nullptr)
    {
        if (impl->w != 0)
            impl->x.destroyWindow (impl->d, impl->w);
        impl->x.closeDisplay (impl->d);
    }
    delete impl;
    impl = nullptr;
}

unsigned long DropTarget::window() const { return impl != nullptr ? (unsigned long) impl->w : 0ul; }

TargetLog DropTarget::log() const
{
    if (impl == nullptr)
        return {};
    std::lock_guard<std::mutex> g (impl->lock);
    return impl->log;
}

void DropTarget::reset()
{
    if (impl == nullptr)
        return;
    std::lock_guard<std::mutex> g (impl->lock);
    impl->log = {};
    impl->finishAfterData = false;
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
    // (round 190yi, notes B21: under a window manager the map request goes to the WM, which maps the window a moment
    // later, so the read waits, without painting anything, until the window is viewable; on a bare X server it is at once)
    if (auto* attributes = reinterpret_cast<decltype (&::XGetWindowAttributes)> (dlsym (lib, "XGetWindowAttributes")))
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds (3);
        XWindowAttributes a {};
        while (attributes (d, (Window) window, &a) != 0 && a.map_state != IsViewable && std::chrono::steady_clock::now() < until)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (5));
            sync (d, False);
        }
    }
    auto* image = getImage (d, (Window) window, x, y, 1, 1, AllPlanes, ZPixmap);
    if (image == nullptr)
        return -1;
    const auto pixel = (long) (image->f.get_pixel (image, 0, 0) & 0xffffff);
    image->f.destroy_image (image);
    return pixel;
}

bool waitViewable (void* display, unsigned long window, int ms)
{
    auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
    if (lib == nullptr || display == nullptr)
        return false;
    auto* sync = reinterpret_cast<decltype (&::XSync)> (dlsym (lib, "XSync"));
    auto* attributes = reinterpret_cast<decltype (&::XGetWindowAttributes)> (dlsym (lib, "XGetWindowAttributes"));
    if (sync == nullptr || attributes == nullptr)
        return false;
    auto* d = static_cast<Display*> (display);
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms);
    for (;;)
    {
        sync (d, False);
        XWindowAttributes a {};
        if (attributes (d, (Window) window, &a) != 0 && a.map_state == IsViewable)
            return true;
        if (std::chrono::steady_clock::now() >= end)
            return false;
        std::this_thread::sleep_for (std::chrono::milliseconds (10));
    }
}

bool windowManagerRunning (void* display)
{
    auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
    if (lib == nullptr || display == nullptr)
        return false;
    auto* internAtom = reinterpret_cast<decltype (&::XInternAtom)> (dlsym (lib, "XInternAtom"));
    auto* getProperty = reinterpret_cast<decltype (&::XGetWindowProperty)> (dlsym (lib, "XGetWindowProperty"));
    auto* freeData = reinterpret_cast<decltype (&::XFree)> (dlsym (lib, "XFree"));
    auto* rootOf = reinterpret_cast<decltype (&::XDefaultRootWindow)> (dlsym (lib, "XDefaultRootWindow"));
    if (internAtom == nullptr || getProperty == nullptr || freeData == nullptr || rootOf == nullptr)
        return false;
    auto* d = static_cast<Display*> (display);
    const auto check = internAtom (d, "_NET_SUPPORTING_WM_CHECK", True);
    if (check == None)
        return false;
    Atom type = None;
    int format = 0;
    unsigned long items = 0, after = 0;
    unsigned char* data = nullptr;
    const auto found = getProperty (d, rootOf (d), check, 0, 1, False, XA_WINDOW, &type, &format, &items, &after, &data) == Success
                       && type == XA_WINDOW && items == 1 && data != nullptr;
    if (data != nullptr)
        freeData (data);
    return found;
}

struct ScreenWatch::Impl
{
    std::atomic<bool> running { true };
    std::atomic<long> last { -2 };
    std::atomic<int> count { 0 };
    std::vector<Look> seen;
    std::thread thread;
};

ScreenWatch::ScreenWatch (int x, int y, int w, int h) : impl (std::make_unique<Impl>())
{
    impl->thread = std::thread ([this, x, y, w, h] {
        auto* open = x11Function<decltype (&::XOpenDisplay)> ("XOpenDisplay");
        auto* close = x11Function<decltype (&::XCloseDisplay)> ("XCloseDisplay");
        auto* rootOf = x11Function<decltype (&::XDefaultRootWindow)> ("XDefaultRootWindow");
        auto* getImage = x11Function<decltype (&::XGetImage)> ("XGetImage");
        auto* d = open != nullptr && close != nullptr && rootOf != nullptr && getImage != nullptr ? open (nullptr) : nullptr;
        if (d == nullptr)
            return;
        const auto start = std::chrono::steady_clock::now();
        while (impl->running)
        {
            if (auto* image = getImage (d, rootOf (d), x, y, (unsigned int) w, (unsigned int) h, AllPlanes, ZPixmap))
            {
                auto colour = (long) (image->f.get_pixel (image, 0, 0) & 0xffffff);
                for (int row = 0; row < h && colour >= 0; ++row)
                    for (int column = 0; column < w && colour >= 0; ++column)
                        if ((long) (image->f.get_pixel (image, column, row) & 0xffffff) != colour)
                            colour = -1;
                image->f.destroy_image (image);
                if (impl->seen.empty() || impl->seen.back().colour != colour)
                    impl->seen.push_back ({ std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count(), colour });
                impl->last = colour;
                ++impl->count;
            }
            std::this_thread::sleep_for (std::chrono::microseconds (100));
        }
        close (d);
    });
}
ScreenWatch::~ScreenWatch() { stop(); }
std::vector<ScreenWatch::Look> ScreenWatch::stop()
{
    impl->running = false;
    if (impl->thread.joinable())
        impl->thread.join();
    return impl->seen;
}
int ScreenWatch::looks() const { return impl->count; }
long ScreenWatch::now() const { return impl->last; }

Screen readScreen()
{
    Screen out;
    Xlib x;
    auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
    if (lib == nullptr || ! x.load())
        return out;
    auto* attributes = reinterpret_cast<decltype (&::XGetWindowAttributes)> (dlsym (lib, "XGetWindowAttributes"));
    auto* getImage = reinterpret_cast<decltype (&::XGetImage)> (dlsym (lib, "XGetImage"));
    if (attributes == nullptr || getImage == nullptr)
        return out;
    auto* d = x.openDisplay (nullptr);
    if (d == nullptr)
        return out;
    const auto root = x.defaultRootWindow (d);
    XWindowAttributes a {};
    if (attributes (d, root, &a) != 0)
        if (auto* image = getImage (d, root, 0, 0, (unsigned) a.width, (unsigned) a.height, AllPlanes, ZPixmap))
        {
            out.width = a.width;
            out.height = a.height;
            out.pixels.reserve ((std::size_t) a.width * (std::size_t) a.height);
            for (int py = 0; py < a.height; ++py)
                for (int px = 0; px < a.width; ++px)
                    out.pixels.push_back ((unsigned int) (image->f.get_pixel (image, px, py) & 0xffffff));
            image->f.destroy_image (image);
        }
    x.closeDisplay (d);
    return out;
}

struct SizeWatch::Impl
{
    Xlib x;
    Display* d = nullptr;
    decltype (&::XQueryTree) queryTree = nullptr;
    decltype (&::XGetWMName) getName = nullptr;
    decltype (&::XStoreName) storeName = nullptr;
    decltype (&::XGetGeometry) getGeometry = nullptr;
    decltype (&::XResizeWindow) resizeWindow = nullptr;
    decltype (&::XFree) freeData = nullptr;
    decltype (&::XSync) sync = nullptr;
    std::map<Window, std::pair<int, int>> sizes; // (a move is no change of size)
    std::map<Window, int> counts;

    void open()
    {
        auto* lib = dlopen ("libX11.so.6", RTLD_NOW | RTLD_GLOBAL);
        if (lib == nullptr || ! x.load())
            return;
        const auto get = [lib] (auto& fn, const char* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype (fn)>> (dlsym (lib, name));
            return fn != nullptr;
        };
        if (! get (queryTree, "XQueryTree") || ! get (getName, "XGetWMName") || ! get (storeName, "XStoreName") || ! get (getGeometry, "XGetGeometry")
            || ! get (resizeWindow, "XResizeWindow") || ! get (freeData, "XFree") || ! get (sync, "XSync"))
            return;
        if (d = x.openDisplay (nullptr); d != nullptr)
            watch (x.defaultRootWindow (d));
    }
    // (a window that is gone meanwhile is an X error, which JUCE's handler ignores)
    std::vector<Window> childrenOf (Window w)
    {
        Window root = 0, parent = 0, *list = nullptr;
        unsigned count = 0;
        std::vector<Window> out;
        if (queryTree (d, w, &root, &parent, &list, &count) != 0 && list != nullptr)
            out.assign (list, list + count);
        if (list != nullptr)
            freeData (list);
        return out;
    }
    std::pair<int, int> sizeOf (Window w)
    {
        Window root = 0;
        int px = 0, py = 0;
        unsigned width = 0, height = 0, border = 0, depth = 0;
        return getGeometry (d, w, &root, &px, &py, &width, &height, &border, &depth) != 0 ? std::pair { (int) width, (int) height } : std::pair { 0, 0 };
    }
    std::string nameOf (Window w)
    {
        XTextProperty text {};
        std::string out;
        if (getName (d, w, &text) != 0 && text.value != nullptr)
            out = reinterpret_cast<const char*> (text.value);
        if (text.value != nullptr)
            freeData (text.value);
        return out;
    }
    void watch (Window w)
    {
        x.selectInput (d, w, SubstructureNotifyMask);
        for (const auto child : childrenOf (w))
        {
            sizes.try_emplace (child, sizeOf (child));
            watch (child);
        }
    }
    bool find (Window w, Window holder, const std::string& name, View& out)
    {
        for (const auto child : childrenOf (w))
        {
            const auto named = nameOf (child);
            if (named == name)
            {
                std::tie (out.width, out.height) = sizeOf (child);
                std::tie (out.holderWidth, out.holderHeight) = sizeOf (holder);
                out.window = child;
                out.holder = holder;
                return true;
            }
            if (find (child, holder == 0 && ! named.empty() ? child : holder, name, out))
                return true;
        }
        return false;
    }
};

SizeWatch::SizeWatch() : impl (new Impl)
{
    impl->open();
}

SizeWatch::~SizeWatch()
{
    if (impl->d != nullptr)
        impl->x.closeDisplay (impl->d);
    delete impl;
}

SizeWatch::Changes SizeWatch::changes (bool countAgain)
{
    if (impl->d == nullptr)
        return {};
    impl->sync (impl->d, 0);
    for (auto left = impl->x.pending (impl->d); left > 0; --left) // (what has come by now: a window that never rests sends more meanwhile)
    {
        XEvent e {};
        impl->x.nextEvent (impl->d, &e);
        if (e.type == CreateNotify)
        {
            impl->sizes[e.xcreatewindow.window] = { e.xcreatewindow.width, e.xcreatewindow.height };
            impl->watch (e.xcreatewindow.window);
        }
        if (e.type != ConfigureNotify)
            continue;
        const std::pair<int, int> size { e.xconfigure.width, e.xconfigure.height };
        const auto known = impl->sizes.find (e.xconfigure.window);
        if (known != impl->sizes.end() && known->second != size)
            ++impl->counts[e.xconfigure.window];
        impl->sizes[e.xconfigure.window] = size;
    }
    impl->sync (impl->d, 0);
    Changes out { 0, 0 };
    for (const auto& [window, count] : impl->counts)
    {
        out.all += count;
        out.most = std::max (out.most, count);
    }
    if (countAgain)
        impl->counts.clear();
    return out;
}

SizeWatch::View SizeWatch::find (const std::string& name)
{
    View out;
    if (impl->d != nullptr)
        impl->find (impl->x.defaultRootWindow (impl->d), 0, name, out);
    return out;
}

void SizeWatch::rename (unsigned long window, const std::string& name)
{
    if (impl->d == nullptr || window == 0)
        return;
    impl->storeName (impl->d, window, name.c_str());
    impl->sync (impl->d, 0);
}

void SizeWatch::resize (unsigned long window, int width, int height)
{
    if (impl->d == nullptr || window == 0)
        return;
    impl->resizeWindow (impl->d, window, (unsigned) width, (unsigned) height);
    impl->sync (impl->d, 0);
}
} // namespace lynx::xdndtest
