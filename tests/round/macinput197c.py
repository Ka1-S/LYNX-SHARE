"""Round 197c: what tests/round/cloud197c.py asks of xdotool and import, on a Mac: real mouse and key events (CGEventPost),
the system's window list and screencapture. The same way as round 192a's Mac rows (a GitHub Mac's shell may post events).
Needs pyobjc-framework-Quartz."""
import subprocess, time
import Quartz as Q

KEYS = {"a": 0, "s": 1, "q": 12, "comma": 43, "Return": 36, "Escape": 53}
# (a Mac's Ctrl shortcuts are Cmd ones)
MODIFIERS = {"ctrl": Q.kCGEventFlagMaskCommand, "shift": Q.kCGEventFlagMaskShift, "alt": Q.kCGEventFlagMaskAlternate}


def _post(event):
    Q.CGEventPost(Q.kCGHIDEventTap, event)
    time.sleep(0.03)


def key(combo):
    """'ctrl+s', 'Escape', 'ctrl+comma'..."""
    names = combo.split("+")
    flags = 0
    for n in names[:-1]:
        flags |= MODIFIERS[n]
    for down in (True, False):
        e = Q.CGEventCreateKeyboardEvent(None, KEYS[names[-1]], down)
        Q.CGEventSetFlags(e, flags)
        _post(e)
        time.sleep(0.05)


def move(x, y):
    _post(Q.CGEventCreateMouseEvent(None, Q.kCGEventMouseMoved, (x, y), Q.kCGMouseButtonLeft))


def click(x, y):
    move(x, y)
    time.sleep(0.1)
    for kind in (Q.kCGEventLeftMouseDown, Q.kCGEventLeftMouseUp):
        _post(Q.CGEventCreateMouseEvent(None, kind, (x, y), Q.kCGMouseButtonLeft))
        time.sleep(0.06)


def type_text(s):
    for ch in s:
        for down in (True, False):
            e = Q.CGEventCreateKeyboardEvent(None, 0, down)
            Q.CGEventSetFlags(e, 0)
            Q.CGEventKeyboardSetUnicodeString(e, 1, ch)
            Q.CGEventPost(Q.kCGHIDEventTap, e)
        time.sleep(0.04)


def has_window(pid):
    """Whether the process shows a window on the screen"""
    for w in Q.CGWindowListCopyWindowInfo(Q.kCGWindowListOptionOnScreenOnly | Q.kCGWindowListExcludeDesktopElements, Q.kCGNullWindowID) or []:
        if int(w.get("kCGWindowOwnerPID", -1)) == pid and w.get("kCGWindowLayer", -1) == 0:
            return True
    return False


def picture(path):
    subprocess.run(["screencapture", "-x", str(path)], capture_output=True, timeout=30)


def title_bar_point(pid):
    """A point on the title bar of the process's largest window (kCGWindowBounds include the title bar), or None"""
    best = None
    for w in Q.CGWindowListCopyWindowInfo(Q.kCGWindowListOptionOnScreenOnly | Q.kCGWindowListExcludeDesktopElements, Q.kCGNullWindowID) or []:
        if int(w.get("kCGWindowOwnerPID", -1)) != pid or w.get("kCGWindowLayer", -1) != 0:
            continue
        b = w["kCGWindowBounds"]
        area = float(b["Width"]) * float(b["Height"])
        if best is None or area > best[0]:
            best = (area, int(b["X"] + b["Width"] / 2), int(b["Y"]) + 12)
    return (best[1], best[2]) if best else None
