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
        found.append({"id": int(w["kCGWindowNumber"]), "title": title, "rect": [x, y + (0 if "LYNX SHARE" in title else TITLE), x + wide, y + high]})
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


def click(x, y):
    move(x, y)
    time.sleep(0.1)
    for kind in (Q.kCGEventLeftMouseDown, Q.kCGEventLeftMouseUp):
        post(Q.CGEventCreateMouseEvent(None, kind, (x, y), Q.kCGMouseButtonLeft))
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
