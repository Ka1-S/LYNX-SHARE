"""Round 192a: what tests/round/exportfreeze192b.py asks of xdotool, xprop, xwininfo and import, on a Mac: real mouse and key events (CGEventPost) and the window list
of the system. Needs pyobjc-framework-Quartz, and a machine whose shell may post events and record the screen (GitHub's Macs, shown by their probe 52360824496)."""
import subprocess, time
import Quartz as Q

KEYS = {"r": 15, "a": 0, "q": 12, "Return": 36, "Escape": 53}
MODIFIERS = {"ctrl": Q.kCGEventFlagMaskCommand, "shift": Q.kCGEventFlagMaskShift, "alt": Q.kCGEventFlagMaskAlternate}
TITLE = 28  # a dialog's title bar


def windows():
    """LYNX's windows, the front one first; `rect` is without the title bar, as X11 tells it (the main window fills the screen and has none)"""
    found = []
    for w in Q.CGWindowListCopyWindowInfo(Q.kCGWindowListOptionOnScreenOnly | Q.kCGWindowListExcludeDesktopElements, Q.kCGNullWindowID) or []:
        title = w.get("kCGWindowName") or ""
        if w.get("kCGWindowOwnerName") not in ("LYNX", "LYNX SHARE") or not title or w["kCGWindowLayer"] < 0:
            continue
        b = w["kCGWindowBounds"]
        x, y, wide, high = (int(b[k]) for k in ("X", "Y", "Width", "Height"))
        found.append({"id": int(w["kCGWindowNumber"]), "pid": int(w["kCGWindowOwnerPID"]), "title": title, "rect": [x, y + (0 if "LYNX SHARE" in title else TITLE), x + wide, y + high]})
    return found


def post(event):
    Q.CGEventPost(Q.kCGHIDEventTap, event)
    time.sleep(0.03)


def key(*names):
    if names == ("alt", "F4"):  # (a Mac's way to end a program)
        names = ("ctrl", "q")
    flags = 0
    for n in names[:-1]:
        flags |= MODIFIERS[n]
    for down in (True, False):
        e = Q.CGEventCreateKeyboardEvent(None, KEYS[names[-1]], down)
        Q.CGEventSetFlags(e, flags)
        post(e)
        time.sleep(0.05)
    time.sleep(0.3)


def move(x, y):
    post(Q.CGEventCreateMouseEvent(None, Q.kCGEventMouseMoved, (x, y), Q.kCGMouseButtonLeft))


clicked = []  # (when the button went down and up)


def click(x, y):
    move(x, y)
    time.sleep(0.1)
    for kind in (Q.kCGEventLeftMouseDown, Q.kCGEventLeftMouseUp):
        post(Q.CGEventCreateMouseEvent(None, kind, (x, y), Q.kCGMouseButtonLeft))
        clicked.append(time.time())
        time.sleep(0.06)
    time.sleep(0.4)


def type_text(s):
    for ch in s:
        for down in (True, False):
            e = Q.CGEventCreateKeyboardEvent(None, 0, down)
            Q.CGEventSetFlags(e, 0)
            Q.CGEventKeyboardSetUnicodeString(e, 1, ch)
            Q.CGEventPost(Q.kCGHIDEventTap, e)
        time.sleep(0.02)


def picture(path):
    subprocess.run(["screencapture", "-x", str(path)], capture_output=True, timeout=30)


def in_dock(pid):
    """whether the Dock shows this process as an open program (its icon, with the dot)"""
    from AppKit import NSRunningApplication
    a = NSRunningApplication.runningApplicationWithProcessIdentifier_(pid)
    return a is not None and not a.isTerminated() and a.activationPolicy() == 0


def open_again(app, env):
    """as a click on LYNX's icon in the Dock or the Finder does it: the system starts it, or brings a LYNX that runs to the front"""
    args = ["open"] + [x for k, v in env.items() for x in ("--env", f"{k}={v}")] + [str(app)]
    r = subprocess.run(args, capture_output=True, text=True, timeout=60)
    return r.returncode, (r.stdout + r.stderr).strip()[-300:]


def processes(program):
    """the ids of all running processes of this very program file (LYNX's own, not its plug-in hosts)"""
    out = subprocess.run(["ps", "-axo", "pid=,command="], capture_output=True, text=True).stdout
    return sorted(int(x.split(None, 1)[0]) for x in out.splitlines() if x.split(None, 1)[1].startswith(str(program)) and "lynx-plugin-host" not in x)
