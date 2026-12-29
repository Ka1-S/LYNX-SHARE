#!/usr/bin/env python3
"""Round 192b, for JUCE fix 711 (round 192c): a window's X, maximise and minimise button act only when they were pressed there. Real mouse (and touch)
input through SendInput / InjectTouchInput, seen from outside, so it runs on any Windows build, the released ones too.

  python titlebuttons192b.py <repo> <LYNX.exe> <out folder> <label> [--report-only] [--plugins <folder with editorplug192b.c's LYNX Test SC.dll>]

Only on a GitHub-hosted Windows runner (tools/wininput.py refuses elsewhere: it takes over the screen).

Must do nothing: "pull" (the UI monkey's seed 3403, run 52122637015: the Plugin manager pressed on its title a few pixels below its
top edge, pulled up and to the right in one go and let go in the corner, on the main window's X), "pull slowly" (the first moves are
still on the title: Windows takes the move over), "slide" (pressed on one button, let go on another one of the same window), "across"
(pressed on the Plugin manager's button or title, let go on a button of the main window), "slide off" (pressed on a button, let go
beside it).
Must work: a click on each button of both windows held for 80 ms, tapped (press and release in one SendInput call, as a touchpad's
tap arrives) and touched; "back again" (pressed on the X, slid off, back on it and let go); Alt+F4.
The same as before, whatever that is: a double click on maximise and on the title.

With --plugins, a plugin's window too, and presses LYNX never sees ("plugin" is a press inside the plugin's own editor, which does not
capture the mouse): dragged onto the main window's X it must do nothing; nor after a stale press (192d's finding): the main window's X
pressed, slid over the content or outside LYNX and let go there, then that drag. And with an unsaved change: X asks once, also double
clicked, a pull onto X asks nothing."""
import ctypes as c, ctypes.wintypes as w, hashlib, json, os, shutil, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
report_only = "--report-only" in sys.argv
plugins = str(Path(sys.argv[sys.argv.index("--plugins") + 1]).resolve()) if "--plugins" in sys.argv else None
os.environ["LYNX_DOCKED_PLUGINS"] = "0"  # (a plugin's window of its own, not docked in the main one)
sys.path.insert(0, str(repo / "tools"))
import ui_monkey, wininput  # noqa: E402,E401

u = c.WinDLL("user32", use_last_error=True)
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
for f, args, res in (("EnumWindows", [Enum, w.LPARAM], w.BOOL), ("GetForegroundWindow", [], w.HWND), ("GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                     ("GetWindowRect", [w.HWND, c.POINTER(w.RECT)], w.BOOL), ("IsWindowVisible", [w.HWND], w.BOOL), ("IsZoomed", [w.HWND], w.BOOL),
                     ("IsIconic", [w.HWND], w.BOOL), ("EnumChildWindows", [w.HWND, Enum, w.LPARAM], w.BOOL), ("GetClassNameW", [w.HWND, w.LPWSTR, c.c_int], c.c_int), ("ShowWindow", [w.HWND, c.c_int], w.BOOL), ("SetForegroundWindow", [w.HWND], w.BOOL),
                     ("GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD), ("GetWindowLongW", [w.HWND, c.c_int], w.LONG),
                     ("WindowFromPoint", [w.POINT], w.HWND), ("GetAncestor", [w.HWND, w.UINT], w.HWND),
                     ("SetWindowPos", [w.HWND, w.HWND, c.c_int, c.c_int, c.c_int, c.c_int, w.UINT], w.BOOL),
                     ("SendMessageTimeoutW", [w.HWND, w.UINT, w.WPARAM, w.LPARAM, w.UINT, w.UINT, c.POINTER(c.c_size_t)], c.c_ssize_t)):
    getattr(u, f).argtypes, getattr(u, f).restype = args, res
CAPTION, MINIMISE, MAXIMISE, CLOSE = 2, 8, 9, 20
NAME = {CAPTION: "title", MINIMISE: "minimise", MAXIMISE: "maximise", CLOSE: "X"}
out.mkdir(parents=True, exist_ok=True)
pictures = out / "pictures"
pictures.mkdir(exist_ok=True)
runs, results, places = 0, [], {}
dwm = c.WinDLL("dwmapi")
dwm.DwmGetWindowAttribute.argtypes = [w.HWND, w.DWORD, c.c_void_p, w.DWORD]


class Lynx:
    def __init__(self):
        global runs
        runs += 1
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out / f"run{runs}"), "--windows"]
        self.m = ui_monkey.Monkey(ui_monkey.parse())
        self.log = open(out / f"run{runs}" / "lynx.out", "ab")
        env = self.m.env()
        self.proc = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT, cwd=str(self.m.out))
        disc, end, up = self.m.profile / "control/connection.json", time.time() + 120, False
        while time.time() < end and self.proc.poll() is None and not up:
            time.sleep(0.5)
            if disc.exists():
                try:
                    self.m.client = ui_monkey.Client(disc)
                    self.m.call("ui.window", timeout_ok=True)
                    up = True
                except Exception:
                    pass
        if not up:
            sys.exit(f"titlebuttons192b: LYNX did not start (exit {self.proc.poll()})")
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(2)
        self.main = max(self.windows(), key=lambda h: area(rect(h)))

    def edit(self, op, args):
        i = self.m.call("session.inspect")
        return self.m.call(op, {**args, "expectedProjectId": i["project"]["id"], "expectedEpoch": i["controlEpoch"], "expectedRevision": i["revision"]})

    def plugin(self):
        """the test plugin's window at the screen's lower left, and a point in the plugin's own view"""
        def view():
            for h in self.windows():
                seen = []
                u.EnumChildWindows(h, Enum(lambda k, _: seen.append(k) or True), 0)
                for k in seen:
                    if kind(k) == "PlainView192b" and u.IsWindowVisible(k):
                        return h, k
            return None
        if not view():
            asked, effect, end = 0, None, time.time() + 120
            while time.time() < end and not effect:
                if time.time() - asked > 25:
                    self.m.call("plugin.scan", {"folders": [plugins]})
                    asked = time.time()
                time.sleep(1)
                effect = next((e for e in (self.m.call("effect.catalog", {"query": "LYNX Test SC"}) or {}).get("effects", []) if e["type"] == "hosted"), None)
            if not effect:
                raise Problem("the scan did not find the test plugin")
            self.edit("effect.load", {"mixerIndex": 1, "effectId": effect["effectId"]})
            time.sleep(1)
            self.m.call("ui.editor", {"insert": 1, "slot": 0})
            end = time.time() + 20
            while time.time() < end and not view():
                time.sleep(0.3)
        if not view():
            raise Problem(f"the plugin's editor did not open; {[title(h) for h in self.windows()]}")
        h, k = view()
        if h == self.main:
            raise Problem("the plugin's window is docked in the main window")
        u.SetWindowPos(h, None, 60, 380, 0, 0, 0x1 | 0x4)
        time.sleep(0.4)
        self.front(h)
        r = rect(k)
        at = lambda q: u.WindowFromPoint(w.POINT(*q))
        points = [(r[0] + (r[2] - r[0]) * i // 8, r[1] + (r[3] - r[1]) * j // 8) for j in (4, 2, 6, 1, 7) for i in (4, 2, 6, 1, 7)]
        p = next((q for q in points if at(q) == k), None)
        if p is None:
            over = at(points[0])
            raise Problem(f"the plugin's view {r} (its window {rect(h)}) is covered at {points[0]} by {kind(over)} '{title(u.GetAncestor(over, 2))}' {rect(over)}; windows {[(title(x), rect(x)) for x in self.windows()]}")
        self.plugin_window = h
        return h, p

    plugin_window = None

    def windows(self):
        found = []

        def one(h, _):
            pid = w.DWORD()
            u.GetWindowThreadProcessId(h, c.byref(pid))
            if pid.value == self.proc.pid and u.IsWindowVisible(h) and area(rect(h)) > 4 and title(h) not in ("", "tooltip"):
                found.append(h)
            return True
        u.EnumWindows(Enum(one), 0)
        return found

    def alive(self, wait=0.0):
        end = time.time() + wait
        while self.proc.poll() is None and time.time() < end:
            time.sleep(0.1)
        return self.proc.poll() is None

    def manager(self):
        """the Plugin manager, open, not maximised, its top edge 34 px below the screen's as in the replay, in front"""
        there = [h for h in self.windows() if title(h).startswith("Plugin manager")]
        if not there:
            self.m.call("ui.show", {"panel": "pluginManager"})
            end = time.time() + 15
            while time.time() < end and not there:
                time.sleep(0.3)
                there = [h for h in self.windows() if title(h).startswith("Plugin manager")]
        if not there:
            raise Problem("the Plugin manager did not open")
        h = there[0]
        if u.IsZoomed(h) or u.IsIconic(h):
            u.ShowWindow(h, 9)
            time.sleep(0.6)
        r = rect(h)
        u.SetWindowPos(h, None, min(120, max(0, screen[0] - (r[2] - r[0]))), 34, 0, 0, 0x1 | 0x4)
        self.front(h)
        return h

    def aside(self, manager):
        """the main window in front, the Plugin manager (always above it) further down, off its buttons"""
        u.SetWindowPos(manager, None, rect(manager)[0], 300, 0, 0, 0x1 | 0x4)
        time.sleep(0.3)
        self.front(self.main)

    def front(self, h):
        if u.IsIconic(h):
            u.ShowWindow(h, 9)
            time.sleep(0.6)
        for _ in range(5):
            if u.GetForegroundWindow() == h:
                break
            u.SetForegroundWindow(h)
            time.sleep(0.3)
        time.sleep(0.3)

    def maximised(self, on):
        if bool(u.IsZoomed(self.main)) != on or u.IsIconic(self.main):
            u.ShowWindow(self.main, 3 if on else 9)
            time.sleep(1.0)

    def state(self):
        """what a title bar button could have changed"""
        if self.proc.poll() is not None:
            return {"LYNX": f"ended, code {self.proc.poll()}"}
        return {title(h).split(" - ")[0] + (" (main)" if h == self.main else ""): "minimised" if u.IsIconic(h) else "maximised" if u.IsZoomed(h) else "normal"
                for h in sorted(self.windows())}

    def end(self):
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait(20)
        self.log.close()


class Problem(Exception):
    pass


class Missing(Exception):
    """a button the window does not have: told, not judged"""


def kind(h):
    t = c.create_unicode_buffer(200)
    u.GetClassNameW(h, t, 200)
    return t.value


def title(h):
    t = c.create_unicode_buffer(200)
    u.GetWindowTextW(h, t, 200)
    return t.value


def rect(h):
    r = w.RECT()
    u.GetWindowRect(h, c.byref(r))
    return [r.left, r.top, r.right, r.bottom]


def area(r):
    return max(0, r[2] - r[0]) * max(0, r[3] - r[1])


def hit(h, x, y):
    a = c.c_size_t()
    u.SendMessageTimeoutW(h, 0x84, 0, ((y & 0xFFFF) << 16) | (x & 0xFFFF), 2, 2000, c.byref(a))
    return a.value


def on_top(h, x, y):
    return u.GetAncestor(u.WindowFromPoint(w.POINT(x, y)), 2) == h


def find(h, code):
    """the middle of the window's button as Windows draws it (DWM's rectangle of all of them; only X without a minimise and a maximise box)"""
    if code == CAPTION:
        r = rect(h)
        for x in range(r[0] + 120, r[2] - 200, 8):
            if hit(h, x, r[1] + 12) == CAPTION and on_top(h, x, r[1] + 12):
                return x, r[1] + 12
        raise Missing(f"no title to be reached on '{title(h)}'")
    b, r, style = w.RECT(), rect(h), u.GetWindowLongW(h, -16)
    if dwm.DwmGetWindowAttribute(h, 5, c.byref(b), c.sizeof(b)) != 0 or b.right <= b.left:
        raise Problem(f"Windows names no buttons for '{title(h)}'")
    many = [MINIMISE, MAXIMISE, CLOSE] if style & 0x30000 else [CLOSE]
    if code not in many:
        raise Missing(f"no {NAME[code]} on '{title(h)}'")
    wide, top = (b.right - b.left) / len(many), max(r[1] + b.top, 0)
    p = int(r[0] + b.left + wide * (many.index(code) + 0.5)), (top + r[1] + b.bottom) // 2
    if not on_top(h, *p):
        raise Problem(f"the {NAME[code]} of '{title(h)}' is covered at {p}")
    places[f"{title(h).split(' - ')[0]}: {NAME[code]}"] = [*p, hit(h, *p)]
    return p


# --- input ---------------------------------------------------------------------------------------------------------------------------
mouse = wininput.Driver("Default")
screen = (mouse.w, mouse.h)


def glide(a, b, steps, pause=0.01):
    for i in range(1, steps + 1):
        mouse.move(a[0] + (b[0] - a[0]) * i / steps, a[1] + (b[1] - a[1]) * i / steps)
        time.sleep(pause)


def press(p):
    mouse.move(*p)
    time.sleep(0.15)
    mouse.button(1, up=False)
    time.sleep(0.05)


def release():
    mouse.button(1, down=False)


def held(p):
    press(p)
    time.sleep(0.03)
    release()


def tapped(p):
    mouse.move(*p)
    time.sleep(0.15)
    down, up = wininput.BUTTONS[1]
    mouse._send(mouse._mouse(down), mouse._mouse(up))  # (one call: both are in the queue before LYNX sees the first)


class POINTER(c.Structure):
    _fields_ = [("type", c.c_uint32), ("id", c.c_uint32), ("frame", c.c_uint32), ("flags", c.c_uint32), ("device", w.HANDLE), ("window", w.HWND),
                ("at", w.POINT), ("himetric", w.POINT), ("raw", w.POINT), ("rawHimetric", w.POINT), ("time", w.DWORD), ("history", c.c_uint32),
                ("data", c.c_int32), ("keys", w.DWORD), ("count", c.c_uint64), ("change", c.c_int32)]


class TOUCH(c.Structure):
    _fields_ = [("pointer", POINTER), ("flags", c.c_uint32), ("mask", c.c_uint32), ("contact", w.RECT), ("contactRaw", w.RECT),
                ("orientation", c.c_uint32), ("pressure", c.c_uint32)]


touch_ready = None


def touched(p):
    global touch_ready
    if touch_ready is None:
        touch_ready = bool(u.InitializeTouchInjection(1, 3))
    t = TOUCH()
    t.pointer.type, t.pointer.at = 2, w.POINT(*p)
    t.mask, t.orientation, t.pressure = 7, 90, 32000
    t.contact = w.RECT(p[0] - 2, p[1] - 2, p[0] + 2, p[1] + 2)
    for flags in (0x10000 | 2 | 4, 0x20000 | 2 | 4, 0x40000):  # (down, still there, up)
        t.pointer.flags = flags
        if not u.InjectTouchInput(1, c.byref(t)):
            raise Problem(f"no touch input on this machine (error {c.get_last_error()})")
        time.sleep(0.04)


# --- cases ---------------------------------------------------------------------------------------------------------------------------
lynx = None


def fresh():
    """a running LYNX with nothing left over from the last try"""
    global lynx
    if lynx is None or not lynx.alive() or any(h not in (lynx.main, lynx.plugin_window) and not title(h).startswith("Plugin manager") for h in lynx.windows()):
        if lynx is not None:
            lynx.end()
        lynx = Lynx()
    return lynx


def note(case, ok, **more):
    r = {"case": case, "ok": ok, **more}
    results.append(r)
    print(f"{label} {case}: {'ok' if ok else 'not judged' if ok is None else 'BAD'} {json.dumps(more)}", flush=True)


def attempt(case, times, do):
    for i in range(times):
        try:
            ok, more = do()
        except Problem as e:
            ok, more = False, {"problem": str(e)}
        except Missing as e:
            ok, more = None, {"not tried": str(e)}
        if ok is False:
            subprocess.run(["powershell", "-NoProfile", "-Command", "Add-Type -AssemblyName System.Windows.Forms,System.Drawing; $b=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds;"
                            f"$i=New-Object System.Drawing.Bitmap $b.Width,$b.Height; [System.Drawing.Graphics]::FromImage($i).CopyFromScreen(0,0,0,0,$i.Size); $i.Save('{pictures / (case.replace(' ', '_').replace(':', '').replace('>', '') + str(i) + '.png')}')"],
                           capture_output=True, timeout=60)
        note(case, ok, **{"try": i + 1}, **more)


def nothing(act):
    """`act` must change nothing: LYNX runs on, no window opens, closes, is maximised or minimised"""
    before = lynx.state()
    act()
    lynx.alive(2.5)
    time.sleep(0.5)
    after = lynx.state()
    return after == before, {} if after == before else {"before": before, "after": after}


def pull(slowly, shift):
    def do():
        x = fresh()
        x.maximised(True)
        h = x.manager()
        r = rect(h)
        from_ = next(((a, r[1] + 9) for a in range(r[0] + (r[2] - r[0]) * 6 // 10, r[0] + 20, -8) if hit(h, a, r[1] + 9) == CAPTION and on_top(h, a, r[1] + 9)), None)
        if from_ is None:
            raise Problem("no title to press 9 px below the Plugin manager's top edge")
        corner = (screen[0] - 1, 0)
        if hit(x.main, *corner) != CLOSE:
            raise Problem(f"the main window's X is not in the corner ({hit(x.main, *corner)})")

        def act():
            mouse.move(*from_)
            time.sleep(0.15)
            if shift:
                mouse.keys(["shift"], up=False)
            mouse.button(1, up=False)
            time.sleep(0.02)
            if slowly:
                glide(from_, (from_[0] + 20, from_[1] + 5), 10, 0.02)
                glide((from_[0] + 20, from_[1] + 5), corner, 40, 0.01)
            else:
                glide(from_, (screen[0] + 16, -92), 9)
            time.sleep(0.05)
            release()
            if shift:
                mouse.keys(["shift"], down=False)
        ok, more = nothing(act)
        return ok, {**more, "pressed": from_, "window before": r, "window after": rect(h) if x.alive() else "gone"}
    return do


def slide(which, a, b):
    def do():
        x = fresh()
        x.maximised(False)
        h = x.manager()
        if which == "main":
            x.aside(h)
        p, q = find(h if which == "manager" else x.main, a), find(h if which == "manager" else x.main, b)
        ok, more = nothing(lambda: (press(p), glide(p, q, 6), time.sleep(0.05), release()))
        return ok, more
    return do


def across(a, b):
    def do():
        x = fresh()
        x.maximised(True)
        h = x.manager()
        p, q = find(h, a), find(x.main, b)
        return nothing(lambda: (press(p), mouse.move(*q), time.sleep(0.05), release()))
    return do


def slide_off(which, a):
    def do():
        x = fresh()
        x.maximised(False)
        h = x.manager()
        if which == "main":
            x.aside(h)
            h = x.main
        p = find(h, a)
        return nothing(lambda: (press(p), glide(p, (p[0], p[1] + 120), 6), time.sleep(0.05), release()))
    return do


def works(which, button, how, again=False):
    def do():
        x = fresh()
        x.maximised(False)
        h = x.manager()
        if which == "main":
            x.aside(h)
            h = x.main
        before = "maximised" if u.IsZoomed(h) else "normal"
        p = find(h, button)
        if again:
            press(p), glide(p, (p[0], p[1] + 90), 6), glide((p[0], p[1] + 90), p, 6), time.sleep(0.05), release()
        else:
            how(p)
        if button == CLOSE:
            end = time.time() + 12
            while time.time() < end and x.alive() and (which == "main" or h in x.windows()):
                time.sleep(0.1)
            gone = not x.alive() if which == "main" else x.alive() and h not in x.windows()
            return gone, {} if gone else {"after": x.state()}
        time.sleep(1.2)
        now = "minimised" if u.IsIconic(h) else "maximised" if u.IsZoomed(h) else "normal"
        want = "minimised" if button == MINIMISE else "maximised"
        if now != want or button == MINIMISE:
            return now == want, {"before": before, "after": now}
        how(find(h, MAXIMISE))  # (and back)
        time.sleep(1.2)
        return not u.IsZoomed(h) and not u.IsIconic(h), {"before": before, "after": now, "after the second": "maximised" if u.IsZoomed(h) else "normal"}
    return do


def double(where):
    def do():
        x = fresh()
        x.maximised(False)
        x.aside(x.manager())
        p = find(x.main, where)
        mouse.move(*p)
        time.sleep(0.15)
        mouse.button(1), time.sleep(0.06), mouse.button(1)
        time.sleep(1.5)
        return None, {"after": x.state()}
    return do


def drag_from_plugin(stale=None, by_hand=False):
    """a press LYNX never sees, let go on the main window's X; before it, with `stale`, that X pressed and let go elsewhere"""
    def do():
        x = fresh()
        x.maximised(stale != "outside")
        h, view = x.plugin()
        if stale == "outside" and rect(x.main)[3] > screen[1] - 90:  # (room for the desktop below LYNX)
            r = rect(x.main)
            u.SetWindowPos(x.main, None, r[0], max(0, r[1]), r[2] - r[0], screen[1] - 100 - max(0, r[1]), 0x4)
            time.sleep(0.5)
        q = find(x.main, CLOSE)
        more = {"plugin's view": view, "main's X": q}
        if stale:
            to = ((screen[0] * 2) // 3, screen[1] - 15) if stale == "outside" else (q[0] - 120, q[1] + 260)
            owner = u.GetAncestor(u.WindowFromPoint(w.POINT(*to)), 2)
            if (owner == x.main) == (stale == "outside"):
                raise Problem(f"{to} belongs to '{title(owner)}'")
            press(q), glide(q, to, 12), time.sleep(0.05), release(), time.sleep(0.3)
            if by_hand:  # (the pointer goes to the plugin over LYNX's windows, as a hand moves it; without it the pointer is there at once, as a finger or a pen is)
                glide(to, view, 30)
            if not x.alive() or h not in x.windows():
                return False, {**more, "after the first press": x.state()}
        ok, end = nothing(lambda: (press(view), glide(view, q, 12), time.sleep(0.05), release()))
        return ok, {**more, **end}
    return do


def across_plugin(pressed, a, over, b):
    def do():
        x = fresh()
        x.maximised(True)
        h, _ = x.plugin()
        x.front(h)
        at = {"plugin": h, "main": x.main}
        p, q = find(at[pressed], a), find(at[over], b)
        return nothing(lambda: (press(p), mouse.move(*q), time.sleep(0.05), release()))
    return do


def plugin_x():
    x = fresh()
    x.maximised(True)
    h, _ = x.plugin()
    held(find(h, CLOSE))
    time.sleep(1.5)
    return x.alive() and h not in x.windows(), {"after": x.state()}


def unsaved(act):
    """a change, then X: the question comes once and is gone for good after its Cancel; a pull onto X asks nothing"""
    def do():
        if os.environ.get("LYNX_TEST_MODE") == "1":
            raise Missing("test mode asks nothing")
        x = fresh()
        x.maximised(True)
        h = x.manager()
        x.edit("tempo.set", {"bpm": 97})
        time.sleep(0.5)

        def question():
            f = x.m.call("ui.find", {"target": "text:Discard"}, timeout_ok=True)
            return isinstance(f, dict) and bool(f.get("found"))
        q = find(x.main, CLOSE)
        if act == "pull":
            p = find(h, CAPTION)
            press(p), mouse.move(*q), time.sleep(0.05), release()
        else:
            x.aside(h)
            held(q)
            if act == "double":
                time.sleep(0.03)
                held(q)
        time.sleep(2)
        if not x.alive():
            return False, {"after": x.state()}
        asked = question()
        if act == "pull" or not asked:
            return not asked if act == "pull" else False, {"asked": asked}
        mouse.keys(["escape"])
        time.sleep(1.5)
        again = x.alive() and question()
        return x.alive() and not again, {"asked": asked, "asked again": again, "after": x.state()}
    return do


def alt_f4():
    x = fresh()
    h = x.manager()
    mouse.keys(["alt"], up=False)
    mouse.keys(["f4"], up=False)
    time.sleep(0.08)  # (as a hand does: a press without length looks like F4 alone)
    mouse.keys(["f4"], down=False)
    mouse.keys(["alt"], down=False)
    time.sleep(1.5)
    return x.alive() and h not in x.windows(), {"after": x.state()}


me = Path(__file__).resolve()
print(f"{label}: test script sha256 {hashlib.sha256(me.read_bytes().replace(bytes([13, 10]), bytes([10]))).hexdigest()}, LYNX.exe sha256 "
      f"{hashlib.sha256(Path(app).read_bytes()).hexdigest()}, LYNX_FIX711={os.environ.get('LYNX_FIX711', '(not set)')}, screen {screen}", flush=True)
def style(name, h):
    # (JUCE's two code paths: with the system's title bar the window is no WS_POPUP; one that JUCE draws is)
    v = u.GetWindowLongW(h, -16) & 0xFFFFFFFF
    print(f"{label}: window style of {name}: {v:08x} ({'JUCE draws the title bar' if v & 0x80000000 else 'the title bar is the system one'})", flush=True)


x = fresh()
h = x.manager()
style("the main window", x.main)
style("the Plugin manager", h)
print(f"{label}: title bars drawn by Windows: main {bool(u.GetWindowLongW(x.main, -16) & 0xC00000 == 0xC00000)}, Plugin manager {bool(u.GetWindowLongW(h, -16) & 0xC00000 == 0xC00000)}", flush=True)
attempt("pull", 5, pull(False, True))
attempt("pull without shift", 3, pull(False, False))
attempt("pull slowly", 3, pull(True, False))
for a in (MINIMISE, MAXIMISE, CLOSE):
    for b in (MINIMISE, MAXIMISE, CLOSE):
        if a != b:
            attempt(f"slide: main, {NAME[a]} > {NAME[b]}", 2, slide("main", a, b))
for a, b in ((CLOSE, CLOSE), (CAPTION, CLOSE), (CAPTION, MAXIMISE), (CAPTION, MINIMISE)):
    attempt(f"across: manager's {NAME[a]} > main's {NAME[b]}", 2, across(a, b))
for which, a in (("main", MINIMISE), ("main", MAXIMISE), ("main", CLOSE), ("manager", CLOSE)):
    attempt(f"slide off: {which}'s {NAME[a]}", 2, slide_off(which, a))
for how in (held, tapped, touched):
    for which in ("manager", "main"):
        for button in (MINIMISE, MAXIMISE, CLOSE) if which == "main" else (CLOSE,):
            attempt(f"works: {which}'s {NAME[button]}, {how.__name__}", 3, works(which, button, how))
attempt("works: X, slid off and back again", 3, works("manager", CLOSE, held, again=True))
attempt("works: Alt+F4", 2, alt_f4)
attempt("double click: main's maximise", 2, double(MAXIMISE))
attempt("double click: main's title", 2, double(CAPTION))
if plugins:
    lynx.end()  # (without the Plugin manager, which stays above the other windows)
    try:
        style("the plugin's window", fresh().plugin()[0])
    except Problem as e:
        print(f"{label}: {e}", flush=True)
    attempt("plugin's editor > main's X", 3, drag_from_plugin())
    attempt("stale, main's X let go over the content; plugin's editor > main's X", 5, drag_from_plugin("content"))
    attempt("stale, main's X let go outside LYNX, moved by hand; plugin's editor > main's X", 5, drag_from_plugin("outside", True))
    attempt("stale, main's X let go outside LYNX; plugin's editor > main's X", 5, drag_from_plugin("outside"))
    for a, b in ((CAPTION, CLOSE), (CAPTION, MAXIMISE), (CLOSE, CLOSE)):
        attempt(f"across: plugin window's {NAME[a]} > main's {NAME[b]}", 2, across_plugin("plugin", a, "main", b))
    attempt("across: main's X > plugin window's X", 2, across_plugin("main", CLOSE, "plugin", CLOSE))
    attempt("works: plugin window's X, held", 3, plugin_x)
    lynx.end()  # (without the plugin's window from here on)
    attempt("unsaved: X asks once", 2, unsaved("click"))
    attempt("unsaved: X double clicked asks once", 2, unsaved("double"))
    attempt("unsaved: pull onto X asks nothing", 2, unsaved("pull"))
print(f"{label}: the buttons' places, and what Windows calls them there (8 minimise, 9 maximise, 20 X): {json.dumps(places)}", flush=True)
lynx.end()
mouse.close()
broken = sum("problem" in r for r in results)  # (the try itself did not come about: no result)
bad = sum(r["ok"] is False for r in results) - broken
(out / f"titlebuttons-{label}.json").write_text(json.dumps(results, indent=1))
print(f"{label}: {bad} of {len(results)} tries wrong, {broken} did not come about", flush=True)
for i in range(1, runs + 1):  # (profiles are not part of the result)
    shutil.rmtree(out / f"run{i}" / "profile", ignore_errors=True)
sys.exit(0 if report_only else 1 if broken else 3 if bad else 0)  # (3: tries wrong; 1: the script or a try broke, so nothing is proven)
