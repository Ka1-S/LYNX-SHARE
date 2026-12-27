# x11undecorate.py <report> <words>: every new top-level window of LYNX gets _MOTIF_WM_HINTS "border, no title bar" as soon as its own
# are written, so before it is on the screen where possible (round 193b, issue #582, tests/round/193b-i582.sh). A line per window:
# <words> <window> <on the screen by then or not>. Runs until it is ended.
import ctypes as C, sys
X = C.CDLL("libX11.so.6"); P, L, I, U = C.c_void_p, C.c_ulong, C.c_int, C.c_uint
def f(name, result, *args): g = getattr(X, name); g.restype = result; g.argtypes = list(args); return g
display = f("XOpenDisplay", P, C.c_char_p)(None); root = f("XDefaultRootWindow", L, P)(display)
intern, select, sync, nextEvent = f("XInternAtom", L, P, C.c_char_p, I), f("XSelectInput", I, P, L, C.c_long), f("XSync", I, P, I), f("XNextEvent", I, P, P)
read = f("XGetWindowProperty", I, P, L, L, C.c_long, C.c_long, I, L, P, P, P, P, P); free = f("XFree", I, P)
change = f("XChangeProperty", I, P, L, L, L, I, I, P, I); attributes = f("XGetWindowAttributes", I, P, L, P)
class Attributes(C.Structure):
    _fields_ = [("x", I), ("y", I), ("w", I), ("h", I), ("border", I), ("depth", I), ("visual", P), ("root", L), ("cls", I), ("bg", I), ("wg", I), ("bs", I),
                ("planes", L), ("pixel", L), ("under", I), ("cmap", L), ("cmapin", I), ("map", I), ("rest", C.c_long * 8)]
class Created(C.Structure): # XCreateWindowEvent
    _fields_ = [("type", I), ("serial", L), ("sent", I), ("display", P), ("parent", L), ("window", L), ("x", I), ("y", I), ("w", I), ("h", I), ("border", I), ("override", I)]
class Changed(C.Structure): # XPropertyEvent
    _fields_ = [("type", I), ("serial", L), ("sent", I), ("display", P), ("window", L), ("atom", L), ("time", L), ("state", I)]
class Event(C.Union):
    _fields_ = [("type", I), ("created", Created), ("changed", Changed), ("pad", C.c_long * 24)]
quiet = C.CFUNCTYPE(I, P, P)(lambda d, e: 0); f("XSetErrorHandler", P, P)(C.cast(quiet, P)) # (a window may be gone again)
hints, classOf = intern(display, b"_MOTIF_WM_HINTS", 0), intern(display, b"WM_CLASS", 0)
def prop(window, atom, size):
    kind, form, count, left, data = L(), I(), L(), L(), P()
    if read(display, window, atom, 0, 32, 0, 0, C.byref(kind), C.byref(form), C.byref(count), C.byref(left), C.byref(data)) != 0 or not data.value: return None
    out = C.string_at(data.value, count.value * size); free(data); return out
bare = (C.c_long * 5)(2, 0, 2, 0, 0); done = set()
def strip(window):
    old = prop(window, hints, C.sizeof(C.c_long))
    if old is None or old == bytes(bare) or b"lynx" not in (prop(window, classOf, 1) or b"").lower(): return
    a = Attributes(); there = attributes(display, window, C.byref(a)) != 0 and a.map != 0
    change(display, window, hints, hints, 32, 0, C.cast(bare, P), 5); sync(display, 0)
    if window not in done:
        done.add(window)
        with open(sys.argv[1], "a") as out: out.write(" ".join(sys.argv[2:]) + f" {window:#x} {'on the screen' if there else 'not yet'}\n")
select(display, root, 1 << 19); sync(display, 0); event = Event() # SubstructureNotify
while True:
    nextEvent(display, C.byref(event))
    if event.type == 16 and not event.created.override:
        select(display, event.created.window, 1 << 22); sync(display, 0); strip(event.created.window) # PropertyChange
    elif event.type == 28 and event.changed.atom in (hints, classOf):
        strip(event.changed.window)
