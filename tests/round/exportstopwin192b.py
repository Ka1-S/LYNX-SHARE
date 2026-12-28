#!/usr/bin/env python3
"""Round 192b: Cancel and the main window's close button while LYNX exports, on Windows, with real mouse and keyboard input (SendInput); any build, the released ones too.
The Linux rows are in tests/round/exportfreeze192b.py.

  python exportstopwin192b.py <repo> <LYNX.exe> <out folder> <label> [--cancels N] [--quits N] [--report-only]

Only on a GitHub-hosted runner (tools/wininput.py refuses elsewhere: it takes over the screen).
Each round: the demo song at 10 BPM (a render of about half a minute), Ctrl+R, Export..., a typed file name, Return, and 1.5 s after the export's
window is up a click on its Cancel, or on the main window's close button (the question about unsaved work answered with "Discard"). Measured: when the
window is gone, the longest time LYNX gave no answer, whether JUCE killed the export's thread by force (it says so in the debug output, which is
recorded here), whether LYNX lives and exports again, the files left behind. Right: gone within 3 s, no kill, LYNX alive and the next export whole;
for the close button: LYNX ended by itself within 15 s with code 0 and no crash file."""
import ctypes as c, ctypes.wintypes as w, json, os, subprocess, sys, threading, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]


def option(name, default):
    return int(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else default


cancels, quits, report_only = option("--cancels", 10), option("--quits", 5), "--report-only" in sys.argv
sys.path.insert(0, str(repo / "tools"))
import ui_monkey, wininput  # noqa: E402,E401

out.mkdir(parents=True, exist_ok=True)
song = repo / "resources/demos/LYNX Demo - Late Bus.lynx"
u, k = c.WinDLL("user32", use_last_error=True), c.WinDLL("kernel32", use_last_error=True)
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
for lib, f, args, res in ((u, "EnumWindows", [Enum, w.LPARAM], w.BOOL), (u, "GetForegroundWindow", [], w.HWND), (u, "GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                          (u, "GetClassNameW", [w.HWND, w.LPWSTR, c.c_int], c.c_int), (u, "GetWindowRect", [w.HWND, c.POINTER(w.RECT)], w.BOOL),
                          (u, "IsWindowVisible", [w.HWND], w.BOOL), (u, "SetForegroundWindow", [w.HWND], w.BOOL),
                          (u, "GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD),
                          (k, "CreateFileMappingW", [w.HANDLE, c.c_void_p, w.DWORD, w.DWORD, w.DWORD, w.LPCWSTR], w.HANDLE),
                          (k, "MapViewOfFile", [w.HANDLE, w.DWORD, w.DWORD, w.DWORD, c.c_size_t], c.c_void_p),
                          (k, "CreateEventW", [c.c_void_p, w.BOOL, w.BOOL, w.LPCWSTR], w.HANDLE), (k, "SetEvent", [w.HANDLE], w.BOOL),
                          (k, "WaitForSingleObject", [w.HANDLE, w.DWORD], w.DWORD)):
    getattr(lib, f).argtypes, getattr(lib, f).restype = args, res


class DebugOutput(threading.Thread):
    """what programs write with OutputDebugString"""

    def __init__(self):
        super().__init__(daemon=True)
        self.lines = []
        self.view = k.MapViewOfFile(k.CreateFileMappingW(w.HANDLE(-1), None, 4, 0, 4096, "DBWIN_BUFFER"), 4, 0, 0, 0)
        self.ready, self.data = k.CreateEventW(None, False, False, "DBWIN_BUFFER_READY"), k.CreateEventW(None, False, False, "DBWIN_DATA_READY")
        if not self.view or not self.ready or not self.data:
            sys.exit("exportstopwin192b: no debug output")
        self.start()

    def run(self):
        k.SetEvent(self.ready)
        while True:
            if k.WaitForSingleObject(self.data, 1000) == 0:
                raw = c.string_at(self.view, 4096)
                self.lines.append((int.from_bytes(raw[:4], "little"), raw[4:].split(b"\0")[0].decode("latin-1").strip()))
                k.SetEvent(self.ready)

    def kills(self, pid):
        return sum(p == pid and "killing thread by force" in t for p, t in self.lines)


def text(h, f=u.GetWindowTextW):
    t = c.create_unicode_buffer(300)
    f(h, t, 300)
    return t.value


def rect(h):
    r = w.RECT()
    u.GetWindowRect(h, c.byref(r))
    return [r.left, r.top, r.right, r.bottom]


def until(f, seconds, step=0.05):
    end = time.time() + seconds
    while time.time() < end:
        v = f()
        if v:
            return v
        time.sleep(step)
    return None


class Lynx:
    runs = 0

    def __init__(self):
        Lynx.runs += 1
        self.out = out / f"run{Lynx.runs}"
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(self.out), "--windows"]
        self.m = ui_monkey.Monkey(ui_monkey.parse())
        self.log = open(self.out / "lynx.out", "ab")
        self.proc = subprocess.Popen([app, "--demo"], env=self.m.env(), stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT, cwd=str(self.m.out))
        disc = self.m.profile / "control/connection.json"

        def up():
            try:
                self.m.client = ui_monkey.Client(disc)
                self.m.call("ui.window", timeout_ok=True)
                return True
            except Exception:
                return False
        if not until(lambda: disc.exists() and up(), 120, 0.5):
            sys.exit(f"exportstopwin192b: LYNX did not start (exit {self.proc.poll()})")
        self.last = time.time()
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(2)
        self.m.call("ui.open", {"file": str(song)})
        time.sleep(6)
        x = self.m.call("session.inspect")
        r = self.m.call("tempo.set", {"bpm": 10, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})
        print(f"  LYNX {self.proc.pid} is up, tempo {r}", flush=True)
        self.end_watch = False
        threading.Thread(target=self.watch, args=(disc,), daemon=True).start()

    def watch(self, disc):
        client = None
        while not self.end_watch:
            try:
                client = client or ui_monkey.Client(disc)
                client.call("status", {})
                self.last = time.time()
            except Exception:
                client = None
            time.sleep(0.1)

    def windows(self, untitled=False):
        found = []

        def one(h, _):
            pid = w.DWORD()
            u.GetWindowThreadProcessId(h, c.byref(pid))
            if pid.value == self.proc.pid and u.IsWindowVisible(h) and (untitled or text(h) not in ("", "tooltip")):
                found.append(h)
            return True
        u.EnumWindows(Enum(one), 0)
        return found

    def named(self, start):
        return next((h for h in self.windows() if text(h).startswith(start)), None)

    def main(self):
        return next((h for h in self.windows() if "LYNX SHARE" in text(h)), None)

    def front(self, h):
        for _ in range(8):
            if u.GetForegroundWindow() == h:
                return
            u.SetForegroundWindow(h)
            time.sleep(0.25)

    def end(self):
        self.end_watch = True
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait(20)
        self.log.close()


def click(x, y):
    driver.move(int(x), int(y))
    time.sleep(0.1)
    driver.button(1, True, False)
    time.sleep(0.08)
    driver.button(1, False, True)
    time.sleep(0.3)


def chord(*names):
    driver.keys(list(names), True, False)
    time.sleep(0.08)
    driver.keys(list(reversed(names)), False, True)
    time.sleep(0.3)


def type_text(s):
    for ch in s:
        for up in (0, 2):
            i = wininput.INPUT()
            i.type = 1
            i.u.ki = wininput.KEYBDINPUT(0, ord(ch), 4 | up, 0, 0)
            driver._send(i)
        time.sleep(0.005)


def found(x, target):
    a = x.m.call("ui.find", {"target": target}, timeout_ok=False)
    return a if isinstance(a, dict) and a.get("found") else None


def menu_click(x, name):
    """a real click on the menu entry of that name (its place comes from Windows' UI Automation)"""
    import uiautomation as auto

    def look():
        for h in x.windows(untitled=True):
            for c, _ in auto.WalkControl(auto.ControlFromHandle(h), maxDepth=8):
                if c.ControlTypeName == "MenuItemControl" and c.Name.startswith(name):
                    q = c.BoundingRectangle
                    if q.width() > 0:
                        return (q.left + q.right) // 2, (q.top + q.bottom) // 2
        return None
    try:
        at = until(look, 8, 0.3)
    except Exception as e:
        return f"{name}: {e}"
    if at:
        click(*at)
        time.sleep(0.7)
    return bool(at)


def start_export(x, name):
    main = x.main()
    x.front(main)
    r = rect(main)
    click(max(r[0], 0) + 290, max(r[1], 0) + 137)  # (the Playlist's title: with the keys in the Browser or the Channel rack Ctrl+R is another command)
    chord("ctrl", "r")
    f = until(lambda: found(x, "text:Export..."), 8, 0.3)
    if not f:
        picture(x, f"{name}-no-export-window")
        print(f"  Ctrl+R opened nothing, foreground '{text(u.GetForegroundWindow())}': clicks on File, Export, Wave file...: {[menu_click(x, n) for n in ('File', 'Export', 'Wave file')]}", flush=True)
        f = until(lambda: found(x, "text:Export..."), 12, 0.3)
    if not f:
        return "no Export window"
    time.sleep(0.7)
    s, scale = f["control"]["screen"], (x.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    before = set(x.windows())
    click((s["x"] + s["width"] / 2) * scale, (s["y"] + s["height"] / 2) * scale)
    box = until(lambda: next((h for h in x.windows() if h not in before and text(h, u.GetClassNameW) == "#32770"), None), 20, 0.2)
    if not box:
        return f"no file dialog; {[text(h) for h in x.windows()]}"
    time.sleep(1.5)
    target = x.out / name
    type_text(str(target))
    time.sleep(0.3)
    chord("return")
    return target


def round_of(kind, x, n):
    r = {"row": kind, "round": n}
    target = start_export(x, f"{kind}{n}.wav")
    if isinstance(target, str):
        return {**r, "problem": target}
    if kind == "whole":
        until(lambda: target.exists() and not x.named("Exporting"), 240, 0.5)
        time.sleep(2)
        return {**r, "file": target.stat().st_size if target.exists() else 0}
    box = until(lambda: x.named("Exporting"), 20)
    if not box:
        return {**r, "problem": f"no export window; {[text(h) for h in x.windows()]}"}
    time.sleep(1.5)
    picture(x, f"{kind}{n}")
    q, t, worst = rect(box), time.time(), 0.0
    if kind == "cancel":
        click((q[0] + q[2]) // 2, q[3] - 23)
        gone = None
        while time.time() - t < 90 and gone is None and x.proc.poll() is None:
            worst = max(worst, time.time() - x.last)
            if not x.named("Exporting") and time.time() - x.last < 0.5:
                gone = time.time() - t
            time.sleep(0.05)
        time.sleep(4)  # (what a killed thread breaks shows a moment later)
        r.update({"window gone after s": gone and round(gone, 1), "longest without an answer s": round(worst, 1), "LYNX ended": x.proc.poll(),
                  "answers": time.time() - x.last < 1})
    else:
        a = rect(x.main())
        x.front(x.main())
        click(min(a[2], driver.w) - 24, max(a[1], 0) + 12)
        asked = False
        while time.time() - t < 90 and x.proc.poll() is None:
            if not asked and time.time() - x.last < 1:
                f = x.m.call("ui.find", {"target": "text:Discard"}, timeout_ok=True)
                if isinstance(f, dict) and f.get("found"):
                    s = f["control"]["screen"]
                    click(s["x"] + s["width"] / 2, s["y"] + s["height"] / 2)
                    asked = True
            time.sleep(0.2)
        r.update({"ended after s": round(time.time() - t, 1), "code": x.proc.poll(), "asked": asked, "windows left": [text(h) for h in x.windows()], "main at": a})
    r.update({"thread killed by force": debug.kills(x.proc.pid), "files left": [f"{p.name} {p.stat().st_size}" for p in x.out.glob(f"{kind}{n}*")],
              "crash files": [p.name for p in (x.m.profile / "LYNX/autosave").glob("crash 2*.txt")]})
    return r


def picture(x, name):
    try:
        from PIL import ImageGrab
        ImageGrab.grab().save(out / f"{label}-{name}.png")
    except Exception as e:
        print(f"  no picture: {e}", flush=True)


def right(r):
    if "problem" in r:
        return False
    if r["row"] == "whole":
        return r["file"] > 1000000
    if r["thread killed by force"] or r["crash files"]:
        return False
    if r["row"] == "cancel":
        return r["LYNX ended"] is None and r["answers"] and r["window gone after s"] is not None and r["window gone after s"] <= 3 and not r["files left"]
    return r["code"] == 0 and r["ended after s"] <= 15 and not r["files left"]


debug, results = DebugOutput(), []
driver = wininput.Driver("Default")
x = None
for kind, n in [("cancel", i + 1) for i in range(cancels)] + [("quit", i + 1) for i in range(quits)]:
    if x is None or x.proc.poll() is not None:
        if x:
            x.end()
        x = Lynx()
    r = round_of(kind, x, n)
    r["right"] = right(r)
    results.append(r)
    print(f"{label} {json.dumps(r)}", flush=True)
    if kind == "cancel" and x.proc.poll() is None:
        again = round_of("whole", x, n)
        again["right"] = right(again)
        results.append(again)
        print(f"{label} {json.dumps(again)}", flush=True)
    if "problem" in r or not r["right"]:
        picture(x, f"{kind}{n}-after")
        x.end()
        x = None
if x:
    x.end()
(out / f"exportstop-{label}.json").write_text(json.dumps(results, indent=1))
for row in ("cancel", "whole", "quit"):
    rs = [r for r in results if r["row"] == row]
    if rs:
        print(f"{label}: {row}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} not tried, "
              f"{sum(r.get('thread killed by force', 0) > 0 for r in rs)} with a thread killed by force", flush=True)
sys.exit(0 if report_only or all(r["right"] for r in results) else 1)
