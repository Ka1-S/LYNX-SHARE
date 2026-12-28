"""the Windows runner's screen at 1920 x 1080 (throwaway)"""
import ctypes as c, ctypes.wintypes as w, sys, time

u = c.WinDLL("user32")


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
sys.exit(0 if (u.GetSystemMetrics(0), u.GetSystemMetrics(1)) == (1920, 1080) else 1)
