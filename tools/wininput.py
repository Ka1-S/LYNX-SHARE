"""Real operating-system input for the Windows UI monkey (round 191h-C, audit L-uiMonkey ba7bad): the xdotool commands
tools/ui_monkey.py sends on Linux (mousemove, click, mousedown / mouseup, keydown / keyup, key), played through
SendInput on the hidden desktop LYNX.exe runs on (tools/winsandbox.py), so clicks, drags, the wheel and keys go through
Windows' own input queue and JUCE's window procedure, as a user's do; the actions.jsonl records stay the same on both
systems (a Linux run replays on Windows and back).

SendInput reaches only the input desktop, so the driver makes the run's hidden desktop the input desktop (SwitchDesktop)
for the run and switches back to "Default" when it ends. That takes the screen and the real mouse and keyboard away from
whoever sits at the machine, so it refuses to start anywhere but a GitHub-hosted runner (GITHUB_ACTIONS=true and
RUNNER_ENVIRONMENT=github-hosted): never on a developer's desktop.

Standard library only (ctypes), so it runs under the embeddable Python for Windows.
"""
import ctypes as c
import os
import time
from ctypes import wintypes as w


def allowed():
    """Only on GitHub's own throw-away Windows runners."""
    return os.environ.get("GITHUB_ACTIONS") == "true" and os.environ.get("RUNNER_ENVIRONMENT") == "github-hosted"


INPUT_MOUSE, INPUT_KEYBOARD = 0, 1
MOUSEEVENTF_MOVE, MOUSEEVENTF_ABSOLUTE, MOUSEEVENTF_WHEEL, MOUSEEVENTF_HWHEEL = 0x1, 0x8000, 0x800, 0x1000
BUTTONS = {1: (0x2, 0x4), 2: (0x20, 0x40), 3: (0x8, 0x10)}  # (xdotool's button numbers: left, middle, right)
WHEEL = {4: (MOUSEEVENTF_WHEEL, 120), 5: (MOUSEEVENTF_WHEEL, -120), 6: (MOUSEEVENTF_HWHEEL, -120), 7: (MOUSEEVENTF_HWHEEL, 120)}
KEYEVENTF_EXTENDEDKEY, KEYEVENTF_KEYUP = 0x1, 0x2
DESKTOP_ALL = 0x01FF  # (DESKTOP_* rights, DESKTOP_SWITCHDESKTOP among them)
SM_CXSCREEN, SM_CYSCREEN = 0, 1

# xdotool key names (tools/ui_monkey.py KEYS) -> (virtual key, extended)
VK = {"escape": (0x1B, False), "return": (0x0D, False), "space": (0x20, False), "tab": (0x09, False), "backspace": (0x08, False),
      "delete": (0x2E, True), "insert": (0x2D, True), "home": (0x24, True), "end": (0x23, True), "prior": (0x21, True),
      "next": (0x22, True), "left": (0x25, True), "up": (0x26, True), "right": (0x27, True), "down": (0x28, True),
      "plus": (0xBB, False), "minus": (0xBD, False), "menu": (0x5D, True),
      "ctrl": (0x11, False), "control": (0x11, False), "shift": (0x10, False), "alt": (0x12, False)}
VK.update({"f%d" % n: (0x6F + n, False) for n in range(1, 13)})
VK.update({ch: (ord(ch.upper()), False) for ch in "abcdefghijklmnopqrstuvwxyz0123456789"})


class MOUSEINPUT(c.Structure):
    _fields_ = [("dx", w.LONG), ("dy", w.LONG), ("mouseData", w.DWORD), ("dwFlags", w.DWORD), ("time", w.DWORD),
                ("dwExtraInfo", c.c_size_t)]


class KEYBDINPUT(c.Structure):
    _fields_ = [("wVk", w.WORD), ("wScan", w.WORD), ("dwFlags", w.DWORD), ("time", w.DWORD), ("dwExtraInfo", c.c_size_t)]


class HARDWAREINPUT(c.Structure):
    _fields_ = [("uMsg", w.DWORD), ("wParamL", w.WORD), ("wParamH", w.WORD)]


class _U(c.Union):
    _fields_ = [("mi", MOUSEINPUT), ("ki", KEYBDINPUT), ("hi", HARDWAREINPUT)]


class INPUT(c.Structure):
    _fields_ = [("type", w.DWORD), ("u", _U)]


class Driver:
    """xdotool-like commands on a hidden desktop: Driver(desktop).run(["mousemove", 10, 20]); close() at the end."""

    def __init__(self, desktop):
        if not allowed():
            raise PermissionError("OS input takes over the screen: only on a GitHub-hosted runner (GITHUB_ACTIONS, RUNNER_ENVIRONMENT)")
        self.user = c.WinDLL("user32", use_last_error=True)
        u = self.user
        u.OpenDesktopW.argtypes = [w.LPCWSTR, w.DWORD, w.BOOL, w.DWORD]
        u.OpenDesktopW.restype = w.HANDLE
        u.SetThreadDesktop.argtypes = [w.HANDLE]
        u.SwitchDesktop.argtypes = [w.HANDLE]
        u.CloseDesktop.argtypes = [w.HANDLE]
        u.SendInput.argtypes = [w.UINT, c.POINTER(INPUT), c.c_int]
        u.SendInput.restype = w.UINT
        u.GetSystemMetrics.argtypes = [c.c_int]
        u.MapVirtualKeyW.argtypes = [w.UINT, w.UINT]
        u.MapVirtualKeyW.restype = w.UINT
        self.desk = u.OpenDesktopW(desktop, 0, False, DESKTOP_ALL)
        if not self.desk:
            raise OSError(c.get_last_error(), "OpenDesktop " + desktop)
        # (this thread has no window or hook, so it may move to the desktop; SendInput reaches the input desktop only)
        if not u.SetThreadDesktop(self.desk):
            raise OSError(c.get_last_error(), "SetThreadDesktop")
        if not u.SwitchDesktop(self.desk):
            raise OSError(c.get_last_error(), "SwitchDesktop")
        self.w = max(2, u.GetSystemMetrics(SM_CXSCREEN))
        self.h = max(2, u.GetSystemMetrics(SM_CYSCREEN))
        self.held = set()
        self.sent = 0
        self.failed = 0

    def _send(self, *inputs):
        arr = (INPUT * len(inputs))(*inputs)
        n = self.user.SendInput(len(inputs), arr, c.sizeof(INPUT))
        self.sent += n
        if n != len(inputs):
            self.failed += len(inputs) - n
            # (UIPI or a desktop that is not the input one any more: make it the input desktop again)
            self.user.SwitchDesktop(self.desk)

    def _mouse(self, flags, dx=0, dy=0, data=0):
        i = INPUT(type=INPUT_MOUSE)
        i.u.mi = MOUSEINPUT(dx, dy, data & 0xFFFFFFFF, flags, 0, 0)
        return i

    def _key(self, name, up):
        vk, ext = VK.get(name.lower(), (0, False))
        if not vk:
            return None
        i = INPUT(type=INPUT_KEYBOARD)
        # (the scan code with it, as a keyboard sends it: round 193c's way, whose shortcuts reached LYNX)
        i.u.ki = KEYBDINPUT(vk, self.user.MapVirtualKeyW(vk, 0), (KEYEVENTF_EXTENDEDKEY if ext else 0) | (KEYEVENTF_KEYUP if up else 0), 0, 0)
        return i

    def move(self, x, y):
        x = min(max(int(x), 0), self.w - 1)
        y = min(max(int(y), 0), self.h - 1)
        self._send(self._mouse(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, round(x * 65535 / (self.w - 1)), round(y * 65535 / (self.h - 1))))

    def button(self, b, down=True, up=True):
        b = int(b)
        if b in WHEEL:
            flag, delta = WHEEL[b]
            self._send(self._mouse(flag, data=delta))
            return
        d, u = BUTTONS.get(b, BUTTONS[1])
        if down:
            self._send(self._mouse(d))
        if up:
            self._send(self._mouse(u))

    def keys(self, names, down=True, up=True):
        events = [self._key(n, False) for n in names] if down else []
        events += [self._key(n, True) for n in reversed(names)] if up else []
        events = [e for e in events if e is not None]
        if events:
            self._send(*events)
        if down and not up:
            self.held.update(names)
        if up:
            self.held.difference_update(names)

    def press(self, *names):
        """One shortcut as round 193c sends it: each modifier down, 0.12 s, the key down and up, 0.25 s, the modifiers up; a key alone is down for 0.08 s."""
        *mods, last = names
        for n in mods:
            self.keys([n], up=False)
        if mods:
            time.sleep(0.12)
            self.keys([last])
            time.sleep(0.25)
        else:
            self.keys([last], up=False)
            time.sleep(0.08)
            self.keys([last], down=False)
        for n in reversed(mods):
            self.keys([n], down=False)

    def run(self, args):
        """One xdotool command line (strings or numbers), as ui_monkey.py builds it."""
        a = [str(x) for x in args]
        cmd, rest = a[0], a[1:]
        if cmd == "mousemove":
            self.move(rest[0], rest[1])
        elif cmd in ("mousedown", "mouseup"):
            self.button(rest[-1], down=cmd == "mousedown", up=cmd == "mouseup")
        elif cmd == "click":
            repeat, delay, i = 1, 0.0, 0
            while i < len(rest) - 1:
                if rest[i] == "--repeat":
                    repeat, i = int(rest[i + 1]), i + 2
                elif rest[i] == "--delay":
                    delay, i = int(rest[i + 1]) / 1000.0, i + 2
                else:
                    i += 1
            for k in range(repeat):
                self.button(rest[-1])
                if delay and k + 1 < repeat:
                    time.sleep(delay)
        elif cmd in ("keydown", "keyup"):
            self.keys([n for n in rest if not n.startswith("--")], down=cmd == "keydown", up=cmd == "keyup")
        elif cmd == "key":
            for chord in (n for n in rest if not n.startswith("--")):
                if "--clearmodifiers" in rest and self.held:
                    self.keys(sorted(self.held), down=False)
                names = chord.split("+")
                if len(names) > 1:  # (in one batch LYNX's window looks for Ctrl when it is up again: 0 of 3 shortcuts came through)
                    self.press(*names)
                else:
                    self.keys(names)
        time.sleep(0.01)

    def close(self):
        if self.held:
            self.keys(sorted(self.held), down=False)
        default = self.user.OpenDesktopW("Default", 0, False, DESKTOP_ALL)
        if default:
            self.user.SwitchDesktop(default)
            self.user.SetThreadDesktop(default)
            self.user.CloseDesktop(default)
        self.user.CloseDesktop(self.desk)
        return {"sent": self.sent, "failed": self.failed, "screen": [self.w, self.h]}
