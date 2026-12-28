"""grow192c.py's window and input functions for Windows: real mouse and keyboard (tools/wininput.py: only on a GitHub-hosted runner)"""
import ctypes as c, ctypes.wintypes as w, re, sys, time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import wininput  # noqa: E402

u = c.WinDLL("user32", use_last_error=True)
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
u.EnumWindows.argtypes = [Enum, w.LPARAM]
u.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
u.GetClientRect.argtypes = u.GetWindowRect.argtypes = [w.HWND, c.POINTER(w.RECT)]
u.ClientToScreen.argtypes = [w.HWND, c.POINTER(w.POINT)]
u.MoveWindow.argtypes = [w.HWND, c.c_int, c.c_int, c.c_int, c.c_int, w.BOOL]
u.ShowWindow.argtypes = [w.HWND, c.c_int]
u.IsWindowVisible.argtypes = u.SetForegroundWindow.argtypes = [w.HWND]
u.GetForegroundWindow.restype = w.HWND


def screen(width, height):
    """the runner's screen, 1024 x 768 as it comes, at the size the Linux run has"""
    class Mode(c.Structure):
        _fields_ = [("name", c.c_wchar * 32), ("v", w.WORD), ("dv", w.WORD), ("size", w.WORD), ("extra", w.WORD), ("fields", w.DWORD), ("union", c.c_byte * 16), ("s", c.c_short * 5),
                    ("form", c.c_wchar * 32), ("log", w.WORD), ("bits", w.DWORD), ("wide", w.DWORD), ("high", w.DWORD), ("rest", w.DWORD * 10)]
    m = Mode()
    m.size = c.sizeof(Mode)
    u.EnumDisplaySettingsW(None, -1, c.byref(m))
    m.wide, m.high, m.fields = width, height, 0x80000 | 0x100000
    print("screen:", "changed" if u.ChangeDisplaySettingsW(c.byref(m), 0) == 0 else "NOT changed", u.GetSystemMetrics(0), "x", u.GetSystemMetrics(1), flush=True)
    time.sleep(3)


screen(1920, 1080)
driver = wininput.Driver("Default")


def place(h):
    r, p = w.RECT(), w.POINT()
    if not u.GetClientRect(h, c.byref(r)) or not u.ClientToScreen(h, c.byref(p)):
        return 0, 0, 0, 0
    return p.x, p.y, r.right, r.bottom


def named(what):
    found = []

    def one(h, _):
        t = c.create_unicode_buffer(300)
        u.GetWindowTextW(h, t, 300)
        if u.IsWindowVisible(h) and re.search(what, t.value) and place(h)[2] > 100:
            found.append((h, *place(h)))
        return True
    u.EnumWindows(Enum(one), 0)
    return found[0] if found else None


def told(*a):
    if a[0] == "windowactivate":
        for _ in range(8):
            if u.GetForegroundWindow() == a[-1]:
                break
            u.SetForegroundWindow(a[-1])
            time.sleep(0.25)
    elif a[0] == "key" and "+" in a[-1]:  # (held as a hand holds it: sent in one go, LYNX saw F4 without its Alt)
        *mods, last = a[-1].split("+")
        for m in mods:
            driver.run(["keydown", m]); time.sleep(0.12)
        driver.run(["key", last]); time.sleep(0.12)
        for m in reversed(mods):
            driver.run(["keyup", m])
    elif a[0] in ("mousemove", "click", "mousedown", "mouseup", "keydown", "keyup", "key"):
        driver.run(a)
    return ""


def main_size(h):
    """the main window as large as the Linux run has it: the Channel rack's first channel is at the same place"""
    u.ShowWindow(h, 9)
    time.sleep(1)
    r, (_, _, wide, high) = w.RECT(), place(h)
    u.GetWindowRect(h, c.byref(r))
    u.MoveWindow(h, 100, 40, 1689 + r.right - r.left - wide, 950 + r.bottom - r.top - high, True)
    time.sleep(2)


def shot(path):
    from PIL import ImageGrab
    ImageGrab.grab().save(path)
