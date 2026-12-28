// Round 190xm (issues #487, #499): see ui/WindowHints.h and ui/WindowHintsX11.h. A file of its own: X11's headers define
// Status, None, Bool... as macros, which clash with LYNX's own names.
#define JUCE_GUI_BASICS_INCLUDE_XHEADERS 1
#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/WindowHintsX11.h"

#if JUCE_LINUX || JUCE_BSD
 #include <algorithm>
 #include <cstdlib>
 #include <cstring>
 #include <map>
 #include <vector>

 #include <dirent.h>
 #include <unistd.h>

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

// the window manager lists _NET_REQUEST_FRAME_EXTENTS / _NET_FRAME_EXTENTS in the root's _NET_SUPPORTED (read once a
// second at most: a window manager may start or be replaced while LYNX runs)
struct Supported
{
    bool frameRequests = false, frames = false;
};
const Supported& supported (::Display* d)
{
    static Supported answer;
    static juce::uint32 readAt = 0;
    const auto now = juce::Time::getMillisecondCounter();
    if (readAt != 0 && now - readAt < 1000)
        return answer;
    readAt = now == 0 ? 1 : now;
    answer = {};
    const auto requests = atom (d, "_NET_REQUEST_FRAME_EXTENTS"), frames = atom (d, "_NET_FRAME_EXTENTS");
    juce::XWindowSystemUtilities::GetXProperty prop (d, rootOf (d), atom (d, "_NET_SUPPORTED"), 0, 4096, false, XA_ATOM);
    if (prop.success && prop.data != nullptr && prop.actualFormat == 32)
        for (unsigned long i = 0; i < prop.numItems; ++i)
        {
            unsigned long a = 0;
            std::memcpy (&a, prop.data + i * sizeof (unsigned long), sizeof (a));
            answer.frameRequests = answer.frameRequests || (Atom) a == requests;
            answer.frames = answer.frames || (Atom) a == frames;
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

juce::String windowManagerName()
{
    auto* d = display();
    if (d == nullptr)
        return {};
    static juce::String name;
    static juce::uint32 readAt = 0;
    const auto now = juce::Time::getMillisecondCounter();
    if (readAt != 0 && now - readAt < 1000)
        return name;
    readAt = now == 0 ? 1 : now;
    name = {};
    juce::XWindowSystemUtilities::ScopedXLock lock;
    const auto check = atom (d, "_NET_SUPPORTING_WM_CHECK");
    const auto checkWindow = [&] (::Window w) -> ::Window {
        juce::XWindowSystemUtilities::GetXProperty prop (d, w, check, 0, 1, false, XA_WINDOW);
        unsigned long id = 0;
        if (prop.success && prop.data != nullptr && prop.actualFormat == 32 && prop.numItems == 1)
            std::memcpy (&id, prop.data, sizeof (id));
        return (::Window) id;
    };
    // (EWMH: the root names a child window, which names itself; the property a closed window manager left behind names a
    // window that is gone, and reading that one gives nothing: JUCE's error handler ignores the X error)
    if (const auto w = checkWindow (rootOf (d)); w != 0 && checkWindow (w) == w)
    {
        juce::XWindowSystemUtilities::GetXProperty prop (d, w, atom (d, "_NET_WM_NAME"), 0, 256, false, AnyPropertyType);
        if (prop.success && prop.data != nullptr && prop.actualFormat == 8)
            name = juce::String::fromUTF8 ((const char*) prop.data, (int) prop.numItems);
    }
    return name;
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

namespace
{
// /proc/<pid>/stat: "<pid> (<name>) <state> <parent> ..."; empty: no such process
juce::String statOf (unsigned long pid) { return juce::File ("/proc/" + juce::String ((juce::int64) pid) + "/stat").loadFileAsString(); }
unsigned long parentIn (const juce::String& stat)
{
    return (unsigned long) stat.fromLastOccurrenceOf (") ", false, false).fromFirstOccurrenceOf (" ", false, false).getLargeIntValue();
}

// whether `pid` is zenity or kdialog, and one of `processes` or started by one of them (a wrapper script; up to three processes between)
bool isDialogProgram (unsigned long pid, const std::vector<unsigned long>& processes)
{
    auto stat = statOf (pid);
    const auto name = stat.fromFirstOccurrenceOf ("(", false, false).upToLastOccurrenceOf (")", false, false);
    if (! name.startsWith ("zenity") && ! name.startsWith ("kdialog"))
        return false;
    for (int k = 0; k < 4 && pid > 1; ++k)
    {
        if (std::find (processes.begin(), processes.end(), pid) != processes.end())
            return true;
        pid = parentIn (stat);
        stat = statOf (pid);
    }
    return false;
}
} // namespace

static void askOnTop (Display* d, ::Window w)
{
    XEvent ev {};
    ev.xclient.type = ClientMessage;
    ev.xclient.display = d;
    ev.xclient.window = w;
    ev.xclient.message_type = atom (d, "_NET_WM_STATE");
    ev.xclient.format = 32;
    ev.xclient.data.l[0] = 1; // (add)
    ev.xclient.data.l[1] = (long) atom (d, "_NET_WM_STATE_ABOVE");
    ev.xclient.data.l[3] = 1; // (an application asks)
    juce::X11Symbols::getInstance()->xSendEvent (d, rootOf (d), False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
}

static bool isOnTop (Display* d, ::Window w)
{
    const auto above = atom (d, "_NET_WM_STATE_ABOVE");
    juce::XWindowSystemUtilities::GetXProperty prop (d, w, atom (d, "_NET_WM_STATE"), 0, 64, false, XA_ATOM);
    if (prop.success && prop.data != nullptr && prop.actualFormat == 32)
        for (unsigned long i = 0; i < prop.numItems; ++i)
        {
            Atom state = None;
            std::memcpy (&state, prop.data + i * sizeof (Atom), sizeof (Atom));
            if (state == above)
                return true;
        }
    return false;
}

bool anyOnTop (const std::vector<void*>& windows)
{
    auto* d = display();
    if (d == nullptr)
        return false;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    return std::any_of (windows.begin(), windows.end(), [d] (void* w) { return w != nullptr && isOnTop (d, idOf (w)); });
}

void keepOnTop (void* window)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    askOnTop (d, idOf (window));
    juce::X11Symbols::getInstance()->xFlush (d);
}

std::vector<unsigned long> childProcesses()
{
    std::vector<unsigned long> found;
    // each thread's own list of what it started: some thirty short files. Without them (a kernel built without the option), every
    // process of the system is asked for its parent
    if (auto* threads = ::opendir ("/proc/self/task"))
    {
        auto listed = false;
        while (const auto* entry = ::readdir (threads))
            if (entry->d_name[0] != '.')
                if (const juce::File list ("/proc/self/task/" + juce::String (entry->d_name) + "/children"); list.existsAsFile())
                {
                    listed = true;
                    for (const auto& pid : juce::StringArray::fromTokens (list.loadFileAsString(), " ", {}))
                        if (const auto number = (unsigned long) pid.getLargeIntValue(); number > 1)
                            found.push_back (number);
                }
        ::closedir (threads);
        if (listed)
            return found;
    }
    const auto own = (unsigned long) ::getpid();
    if (auto* proc = ::opendir ("/proc"))
    {
        while (const auto* entry = ::readdir (proc))
            if (const auto pid = std::strtoul (entry->d_name, nullptr, 10); pid > 1 && parentIn (statOf (pid)) == own)
                found.push_back (pid);
        ::closedir (proc);
    }
    return found;
}

bool tieDialogProgram (void* parent, const std::vector<unsigned long>& processes, bool onTop)
{
    auto* d = display();
    if (d == nullptr || parent == nullptr || processes.empty())
        return false;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    const auto numbers = [d] (::Window w, const char* name, Atom type, long most) {
        std::vector<unsigned long> out;
        juce::XWindowSystemUtilities::GetXProperty prop (d, w, atom (d, name), 0, most, false, type);
        if (prop.success && prop.data != nullptr && prop.actualFormat == 32)
            for (unsigned long i = 0; i < prop.numItems; ++i)
            {
                out.push_back (0);
                std::memcpy (&out.back(), prop.data + i * sizeof (unsigned long), sizeof (unsigned long));
            }
        return out;
    };
    auto tied = false;
    for (const auto w : numbers (rootOf (d), "_NET_CLIENT_LIST", XA_WINDOW, 4096))
        if (const auto pid = numbers ((::Window) w, "_NET_WM_PID", XA_CARDINAL, 1); ! pid.empty() && isDialogProgram (pid.front(), processes))
        {
            const auto p = idOf (parent);
            juce::X11Symbols::getInstance()->xChangeProperty (d, (::Window) w, XA_WM_TRANSIENT_FOR, XA_WINDOW, 32, PropModeReplace, (const unsigned char*) &p, 1);
            if (onTop)
                askOnTop (d, (::Window) w);
            tied = true;
        }
    if (tied)
        juce::X11Symbols::getInstance()->xFlush (d);
    return tied;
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

bool reportsFrames()
{
    auto* d = display();
    if (d == nullptr)
        return false;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    return supported (d).frames;
}

bool frameReported (void* window, int waitMs, int& top, int& bottom)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return false;
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) std::max (0, reportsFrames() ? waitMs : 0);
    for (;;)
    {
        {
            juce::XWindowSystemUtilities::ScopedXLock lock;
            juce::X11Symbols::getInstance()->xSync (d, False);
            long extents[4] {};
            if (readFrame (d, idOf (window), extents))
            {
                top = (int) extents[2];
                bottom = (int) extents[3];
                return true;
            }
        }
        if (juce::Time::getMillisecondCounter() >= end)
            return false;
        juce::Thread::sleep (1);
    }
}

int motifItems (void* window)
{
    auto* d = display();
    if (d == nullptr || window == nullptr)
        return 0;
    juce::XWindowSystemUtilities::ScopedXLock lock;
    juce::XWindowSystemUtilities::GetXProperty prop (d, idOf (window), atom (d, "_MOTIF_WM_HINTS"), 0, 32, false, AnyPropertyType);
    return prop.success && prop.data != nullptr && prop.actualFormat == 32 ? (int) prop.numItems : 0;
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
        if (! supported (d).frameRequests)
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
