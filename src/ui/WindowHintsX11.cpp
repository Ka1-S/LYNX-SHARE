// Round 190xm (issues #487, #499): see ui/WindowHints.h and ui/WindowHintsX11.h. A file of its own: X11's headers define
// Status, None, Bool... as macros, which clash with LYNX's own names.
#define JUCE_GUI_BASICS_INCLUDE_XHEADERS 1
#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/WindowHintsX11.h"

#if JUCE_LINUX || JUCE_BSD
 #include <algorithm>
 #include <cstring>
 #include <map>
 #include <vector>

namespace lynx::windowhints::x11
{
namespace
{
::Display* display()
{
    auto* system = juce::XWindowSystem::getInstanceWithoutCreating();
    return system != nullptr ? system->getDisplay() : nullptr;
}

::Window idOf (void* handle) { return (::Window) (juce::pointer_sized_uint) handle; }

Atom atom (::Display* d, const char* name) { return juce::XWindowSystemUtilities::Atoms::getCreating (d, name); }

::Window rootOf (::Display* d)
{
    auto* x = juce::X11Symbols::getInstance();
    return x->xRootWindow (d, x->xDefaultScreen (d));
}

// the window manager lists _NET_REQUEST_FRAME_EXTENTS in the root's _NET_SUPPORTED (read once a second at most: a
// window manager may start or be replaced while LYNX runs)
bool answersFrameRequests (::Display* d)
{
    static bool answer = false;
    static juce::uint32 readAt = 0;
    const auto now = juce::Time::getMillisecondCounter();
    if (readAt != 0 && now - readAt < 1000)
        return answer;
    readAt = now == 0 ? 1 : now;
    answer = false;
    const auto wanted = atom (d, "_NET_REQUEST_FRAME_EXTENTS");
    juce::XWindowSystemUtilities::GetXProperty prop (d, rootOf (d), atom (d, "_NET_SUPPORTED"), 0, 4096, false, XA_ATOM);
    if (prop.success && prop.data != nullptr && prop.actualFormat == 32)
        for (unsigned long i = 0; i < prop.numItems && ! answer; ++i)
        {
            unsigned long a = 0;
            std::memcpy (&a, prop.data + i * sizeof (unsigned long), sizeof (a));
            answer = (Atom) a == wanted;
        }
    return answer;
}

bool readFrame (::Display* d, ::Window w, long (&extents)[4])
{
    juce::XWindowSystemUtilities::GetXProperty prop (d, w, atom (d, "_NET_FRAME_EXTENTS"), 0, 4, false, XA_CARDINAL);
    if (! prop.success || prop.data == nullptr || prop.actualFormat != 32 || prop.numItems != 4)
        return false;
    for (int i = 0; i < 4; ++i)
    {
        unsigned long v = 0;
        std::memcpy (&v, prop.data + (std::size_t) i * sizeof (unsigned long), sizeof (v));
        extents[i] = (long) v;
    }
    return true;
}
} // namespace

bool available()
{
    return display() != nullptr;
}

void withdraw (void* window)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto* x = juce::X11Symbols::getInstance();
    XWindowAttributes attributes {};
    if (x->xGetWindowAttributes (d, idOf (window), &attributes) == 0 || attributes.map_state == IsUnmapped)
        return; // (never mapped: nothing to take back)
    x->xUnmapWindow (d, idOf (window));
    // ICCCM 4.1.4: a synthetic UnmapNotify tells a window manager that may have the map request pending already
    XEvent ev {};
    ev.xunmap.type = UnmapNotify;
    ev.xunmap.display = d;
    ev.xunmap.event = rootOf (d);
    ev.xunmap.window = idOf (window);
    ev.xunmap.from_configure = False;
    x->xSendEvent (d, rootOf (d), False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
}

void setTransientDialog (void* window, void* parent, bool ownTitleBar)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto* x = juce::X11Symbols::getInstance();
    const auto w = idOf (window);
    if (parent != nullptr && parent != window)
    {
        const auto p = idOf (parent);
        x->xChangeProperty (d, w, XA_WM_TRANSIENT_FOR, XA_WINDOW, 32, PropModeReplace, (const unsigned char*) &p, 1);
    }
    // in order of preference: KWin's "no decorations" first for a window that draws its own title bar (as JUCE sets it)
    std::vector<Atom> types;
    if (ownTitleBar)
        if (const auto kde = juce::XWindowSystemUtilities::Atoms::getIfExists (d, "_KDE_NET_WM_WINDOW_TYPE_OVERRIDE"); kde != None)
            types.push_back (kde);
    types.push_back (atom (d, "_NET_WM_WINDOW_TYPE_DIALOG"));
    x->xChangeProperty (d, w, atom (d, "_NET_WM_WINDOW_TYPE"), XA_ATOM, 32, PropModeReplace, (const unsigned char*) types.data(), (int) types.size());
}

void setName (void* window, const juce::String& title)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto* x = juce::X11Symbols::getInstance();
    const auto* utf8 = title.toRawUTF8();
    x->xChangeProperty (d, idOf (window), atom (d, "_NET_WM_NAME"), atom (d, "UTF8_STRING"), 8, PropModeReplace, (const unsigned char*) utf8,
                        (int) std::strlen (utf8));
    x->xFlush (d);
}

void flush()
{
    if (auto* d = display())
    {
        juce::XWindowSystemUtilities::ScopedXLock lock;
        juce::X11Symbols::getInstance()->xFlush (d);
    }
}

juce::String readNames (void* window)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return {};
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto text = [d, window] (Atom property) {
        juce::XWindowSystemUtilities::GetXProperty prop (d, idOf (window), property, 0, 1024, false, AnyPropertyType);
        if (! prop.success || prop.data == nullptr || prop.actualFormat != 8)
            return juce::String ("<none>");
        return juce::String::fromUTF8 ((const char*) prop.data, (int) prop.numItems);
    };
    return "WM_NAME=" + text (XA_WM_NAME) + "|_NET_WM_NAME=" + text (atom (d, "_NET_WM_NAME"));
}

void setSizeHints (void* window, juce::Rectangle<int> bounds, juce::Point<int> minSize, juce::Point<int> maxSize)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto* x = juce::X11Symbols::getInstance();
    if (auto* hints = x->xAllocSizeHints())
    {
        hints->flags = USSize | USPosition | PMinSize | PMaxSize;
        hints->x = bounds.getX();
        hints->y = bounds.getY();
        hints->width = bounds.getWidth();
        hints->height = bounds.getHeight();
        hints->min_width = std::max (1, minSize.x);
        hints->min_height = std::max (1, minSize.y);
        hints->max_width = std::max (hints->min_width, maxSize.x);
        hints->max_height = std::max (hints->min_height, maxSize.y);
        x->xSetWMNormalHints (d, idOf (window), hints);
        x->xFree (hints);
    }
}

bool hasSizeLimits (void* window)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return true;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    juce::XWindowSystemUtilities::GetXProperty prop (d, idOf (window), XA_WM_NORMAL_HINTS, 0, 1, false, XA_WM_SIZE_HINTS);
    if (! prop.success || prop.data == nullptr || prop.actualFormat != 32 || prop.numItems < 1)
        return false;
    long flags = 0;
    std::memcpy (&flags, prop.data, sizeof (flags));
    return (flags & PMinSize) != 0 && (flags & PMaxSize) != 0;
}

void resize (void* window, juce::Point<int> size)
{
    auto* d = display();
    if (d == nullptr || window == nullptr || size.x < 1 || size.y < 1)
        return;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto* x = juce::X11Symbols::getInstance();
    ::Window root = 0;
    int left = 0, top = 0;
    unsigned int width = 0, height = 0, border = 0, depth = 0;
    if (x->xGetGeometry (d, idOf (window), &root, &left, &top, &width, &height, &border, &depth) == 0 || ((int) width == size.x && (int) height == size.y))
        return;
    x->xResizeWindow (d, idOf (window), (unsigned int) size.x, (unsigned int) size.y);
    x->xFlush (d);
}

bool isMaximised (void* window)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return false;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    juce::XWindowSystemUtilities::GetXProperty prop (d, idOf (window), atom (d, "_NET_WM_STATE"), 0, 64, false, XA_ATOM);
    if (! prop.success || prop.data == nullptr || prop.actualFormat != 32)
        return false;
    for (unsigned long i = 0; i < prop.numItems; ++i)
    {
        unsigned long state = 0;
        std::memcpy (&state, prop.data + (std::size_t) i * sizeof (state), sizeof (state));
        if (state == atom (d, "_NET_WM_STATE_MAXIMIZED_HORZ") || state == atom (d, "_NET_WM_STATE_MAXIMIZED_VERT"))
            return true;
    }
    return false;
}

bool requestFrame (void* window, int timeoutMs)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return false;
    auto* x = juce::X11Symbols::getInstance();
    const auto w = idOf (window);
    long extents[4] {};
    {
        juce::XWindowSystemUtilities::ScopedXLock lock;
        if (readFrame (d, w, extents))
            return true;
        if (! answersFrameRequests (d))
            return false;
        XEvent ev {};
        ev.xclient.type = ClientMessage;
        ev.xclient.display = d;
        ev.xclient.window = w;
        ev.xclient.message_type = atom (d, "_NET_REQUEST_FRAME_EXTENTS");
        ev.xclient.format = 32;
        x->xSendEvent (d, rootOf (d), False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
        x->xSync (d, False);
    }
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) std::max (0, timeoutMs);
    for (;;)
    {
        {
            juce::XWindowSystemUtilities::ScopedXLock lock;
            x->xSync (d, False);
            if (readFrame (d, w, extents))
                return true;
        }
        if (juce::Time::getMillisecondCounter() >= end)
            return false;
        juce::Thread::sleep (1);
    }
}

Read read (void* window, void* parent)
{
    Read r;
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return r;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    auto* x = juce::X11Symbols::getInstance();
    const auto w = idOf (window);
    {
        juce::XWindowSystemUtilities::GetXProperty prop (d, w, XA_WM_TRANSIENT_FOR, 0, 1, false, XA_WINDOW);
        if (prop.success && prop.data != nullptr && prop.actualFormat == 32 && prop.numItems == 1)
        {
            unsigned long p = 0;
            std::memcpy (&p, prop.data, sizeof (p));
            r.transientForParent = parent != nullptr && (::Window) p == idOf (parent);
        }
    }
    {
        const auto dialog = atom (d, "_NET_WM_WINDOW_TYPE_DIALOG");
        juce::XWindowSystemUtilities::GetXProperty prop (d, w, atom (d, "_NET_WM_WINDOW_TYPE"), 0, 16, false, XA_ATOM);
        if (prop.success && prop.data != nullptr && prop.actualFormat == 32)
            for (unsigned long i = 0; i < prop.numItems; ++i)
            {
                unsigned long a = 0;
                std::memcpy (&a, prop.data + i * sizeof (unsigned long), sizeof (a));
                r.dialogType = r.dialogType || (Atom) a == dialog;
            }
    }
    {
        // WM_NORMAL_HINTS read raw (XGetWMNormalHints isn't among JUCE's X11 symbols): flags, x, y, w, h, min w/h, max w/h
        juce::XWindowSystemUtilities::GetXProperty prop (d, w, XA_WM_NORMAL_HINTS, 0, 18, false, XA_WM_SIZE_HINTS);
        if (prop.success && prop.data != nullptr && prop.actualFormat == 32 && prop.numItems >= 9)
        {
            long v[9] {};
            for (int i = 0; i < 9; ++i)
                std::memcpy (&v[i], prop.data + (std::size_t) i * sizeof (long), sizeof (long));
            r.minMax = (v[0] & PMinSize) != 0 && (v[0] & PMaxSize) != 0;
            r.minW = (int) v[5];
            r.minH = (int) v[6];
            r.maxW = (int) v[7];
            r.maxH = (int) v[8];
            r.fixedSize = r.minMax && r.minW == r.maxW && r.minH == r.maxH;
        }
    }
    long extents[4] {};
    if (readFrame (d, w, extents))
    {
        r.hasFrame = true;
        r.frameLeft = (int) extents[0];
        r.frameRight = (int) extents[1];
        r.frameTop = (int) extents[2];
        r.frameBottom = (int) extents[3];
    }
    juce::ignoreUnused (x);
    return r;
}

namespace
{
struct Spy
{
    ::Display* display = nullptr;
    std::map<::Window, juce::Rectangle<int>> geometry;
    std::map<::Window, ::Window> clientOf; // a window manager's frame -> the window it holds
    std::vector<std::pair<::Window, Map>> maps; // (the window mapped: the client's frame under a reparenting window manager)
};
Spy& spy()
{
    static Spy s;
    return s;
}

void drainSpy()
{
    auto& s = spy();
    auto* x = juce::X11Symbols::getInstance();
    x->xSync (s.display, False);
    while (x->xPending (s.display) > 0)
    {
        XEvent e {};
        x->xNextEvent (s.display, &e);
        if (e.type == CreateNotify)
            s.geometry[e.xcreatewindow.window] = { e.xcreatewindow.x, e.xcreatewindow.y, e.xcreatewindow.width, e.xcreatewindow.height };
        else if (e.type == ConfigureNotify)
            s.geometry[e.xconfigure.window] = { e.xconfigure.x, e.xconfigure.y, e.xconfigure.width, e.xconfigure.height };
        else if (e.type == ReparentNotify && e.xreparent.parent != rootOf (s.display))
            s.clientOf[e.xreparent.parent] = e.xreparent.window;
        else if (e.type == MapNotify)
        {
            const auto client = s.clientOf.count (e.xmap.window) != 0 ? s.clientOf[e.xmap.window] : e.xmap.window;
            s.maps.push_back ({ e.xmap.window, { (juce::pointer_sized_uint) client, s.geometry[e.xmap.window], {} } });
        }
    }
}
} // namespace

bool startMapSpy()
{
    auto& s = spy();
    if (s.display != nullptr || display() == nullptr)
        return false;
    auto* x = juce::X11Symbols::getInstance();
    s.display = x->xOpenDisplay (nullptr);
    if (s.display == nullptr)
        return false;
    s.geometry.clear();
    s.maps.clear();
    x->xSelectInput (s.display, rootOf (s.display), SubstructureNotifyMask);
    x->xSync (s.display, False);
    return true;
}

std::vector<Map> stopMapSpy()
{
    auto& s = spy();
    if (s.display == nullptr)
        return {};
    if (auto* d = display())
    {
        juce::XWindowSystemUtilities::ScopedXLock lock;
        juce::X11Symbols::getInstance()->xSync (d, False); // (LYNX's own requests reach the server first)
    }
    drainSpy();
    juce::X11Symbols::getInstance()->xCloseDisplay (s.display);
    s.display = nullptr;
    std::vector<Map> out;
    for (auto& [mapped, m] : s.maps)
    {
        // (a frame made before the client was reparented into it: the client is known by now)
        if (s.clientOf.count (mapped) != 0)
            m.window = (juce::pointer_sized_uint) s.clientOf[mapped];
        m.last = s.geometry[mapped];
        out.push_back (m);
    }
    return out;
}
} // namespace lynx::windowhints::x11
#endif
