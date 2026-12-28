#!/usr/bin/env python3
"""Round 192b: Cancel and the main window's close button while LYNX exports, on Windows, with real mouse and keyboard input (SendInput); any build, the released ones too.
The Linux rows are in tests/round/exportfreeze192b.py.

  python exportstopwin192b.py <repo> <LYNX.exe> <out folder> <label> [--cancels N] [--quits N] [--altf4 N] [--stuck N --plugins <folder>] [--realtime] [--report-only]

Only on a GitHub-hosted runner (tools/wininput.py refuses elsewhere: it takes over the screen).
Each round: the demo song at 10 BPM (a render of about half a minute), Ctrl+R, Export..., a typed file name, Return, and 1.5 s after the export's
window is up a click on its Cancel, on the main window's close button, or Alt+F4. After a Cancel that LYNX survives, a second export runs to its end
("whole"). Measured: when the
window is gone, the longest time LYNX gave no answer, whether JUCE killed the export's thread by force (it says so in the debug output, which is
recorded here), whether LYNX lives and exports again, the files left behind. Right: gone within 3 s, no kill, LYNX alive and the next export whole;
for the close button: it does nothing while the export's window is there (as in every version), so the export has to end whole, and the same button and
"Discard" then end LYNX with code 0. For Alt+F4: as for Cancel, or the export unharmed, or LYNX ended with code 0 and no file left.
--realtime: a hardware insert on insert 2 and "Render through the hardware in real time" clicked (needs a sound card: VB-CABLE); the whole export at 240 BPM.
--stuck N: N rounds each with the plugin of stuckclap192b.c ("Never Returns", in <folder>) on insert 1. Cancel: half a minute later the box has to offer
"Keep waiting" (clicked in every second round, then half a minute more) and "Save a copy and quit" (clicked): code 0, no crash file, the plugin's name in
the log, and the next start offers the copy, which has the tempo and the plugin, and deletes the half-written file."""
import ctypes as c, ctypes.wintypes as w, json, os, subprocess, sys, threading, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]


def option(name, default):
    return int(sys.argv[sys.argv.index(name) + 1]) if name in sys.argv else default


cancels, quits, stuck, report_only = option("--cancels", 10), option("--quits", 5), option("--stuck", 0), "--report-only" in sys.argv
altf4, realtime = option("--altf4", 0), "--realtime" in sys.argv
plugins = str(Path(sys.argv[sys.argv.index("--plugins") + 1]).resolve()) if stuck else ""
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

    def __init__(self, plugin=False):
        Lynx.runs += 1
        self.out = out / f"run{Lynx.runs}"
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(self.out), "--windows"]
        self.m = ui_monkey.Monkey(ui_monkey.parse())
        self.log = open(self.out / "lynx.out", "ab")
        if realtime:
            names = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-PnpDevice -Class AudioEndpoint -Status OK | ForEach-Object FriendlyName"], capture_output=True, text=True).stdout.splitlines()
            cable = lambda what: next((n.strip() for n in names if n.startswith(what)), "")
            (self.m.profile / "LYNX").mkdir(parents=True, exist_ok=True)
            (self.m.profile / "LYNX/audio-device.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="Windows Audio"'
                                                                  f' audioOutputDeviceName="{cable("CABLE Input")}" audioInputDeviceName="{cable("CABLE Output")}" audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n')
            print(f"  sound cards: {names}", flush=True)
        self.realtime_on = False
        self.launch()
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(2)
        effect = None
        if plugin:
            asked = 0
            end = time.time() + 120
            while time.time() < end and not effect:
                if time.time() - asked > 25:
                    self.m.call("plugin.scan", {"folders": [plugins]})
                    asked = time.time()
                time.sleep(1)
                effect = next((e for e in (self.m.call("effect.catalog", {"query": "Never Returns"}) or {}).get("effects", []) if e["type"] == "hosted"), None)
        self.m.call("ui.open", {"file": str(song)})
        time.sleep(6)
        r = self.edit("tempo.set", {"bpm": 10})
        print(f"  LYNX {self.proc.pid} is up, bpm {r.get('bpm', r)}", flush=True)
        if realtime:
            h = (self.m.call("effect.catalog", {"query": "Hardware insert"}) or {}).get("effects", [])
            print(f"  hardware insert {json.dumps(self.edit('effect.load', {'mixerIndex': 2, 'effectId': h[0]['effectId']}))[:200]}", flush=True)
        if plugin:
            print(f"  {json.dumps(self.edit('effect.load', {'mixerIndex': 1, 'effectId': effect['effectId']}) if effect else 'plugin not found')[:200]}", flush=True)

    def edit(self, op, args):
        x = self.m.call("session.inspect")
        return self.m.call(op, {**args, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})

    def launch(self):
        (self.m.profile / "control/connection.json").unlink(missing_ok=True)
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
        time.sleep(0.02)  # (at 5 ms the file dialog's completion lost a letter once in 40 names)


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
    for again in (True, False):  # (UI Automation fails now and then: "unable to invoke any of the subscribers")
        try:
            at = until(look, 8, 0.3)
            break
        except Exception as e:
            if not again:
                return f"{name}: {e}"
            time.sleep(1)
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
    if realtime and not x.realtime_on:
        if not press(x, "text:Render through the hardware in real time"):
            return "no real-time switch"
        x.realtime_on = True
        time.sleep(0.4)
        picture(x, f"{name}-real-time")
    f = found(x, "text:Export...")
    s, scale = f["control"]["screen"], (x.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    before = set(x.windows())
    click((s["x"] + s["width"] / 2) * scale, (s["y"] + s["height"] / 2) * scale)
    box = until(lambda: next((h for h in x.windows() if h not in before and text(h, u.GetClassNameW) == "#32770"), None), 20, 0.2)
    if not box:
        return f"no file dialog; {[text(h) for h in x.windows()]}"
    time.sleep(1.5)
    target = x.out / name
    chord("alt", "n")  # (the file name's field, and all of it: after the first export it holds the project's name, not selected)
    chord("ctrl", "a")
    type_text(str(target))
    time.sleep(0.3)
    chord("return")
    time.sleep(0.7)
    if len([h for h in x.windows() if text(h, u.GetClassNameW) == "#32770"]) > 1:  # (a box over the file dialog: the name came out wrong)
        picture(x, f"{name}-typed-again")
        for keys in (("return",), ("alt", "n"), ("ctrl", "a")):
            chord(*keys)
        type_text(str(target))
        time.sleep(0.3)
        chord("return")
    return target


def round_of(kind, x, n):
    r = {"row": kind, "round": n}
    if kind == "whole" and realtime:  # (in real time the song at 10 BPM takes six minutes)
        x.edit("tempo.set", {"bpm": 240})
    target = start_export(x, f"{kind}{n}.wav")
    if isinstance(target, str):
        return {**r, "problem": target}
    if kind == "whole":
        until(lambda: target.exists() and not x.named("Exporting"), 240, 0.5)
        time.sleep(2)
        if realtime:
            x.edit("tempo.set", {"bpm": 10})
        return {**r, "file": target.stat().st_size if target.exists() else 0, "answers": time.time() - x.last < 1}
    box = until(lambda: x.named("Exporting"), 20)
    if not box:
        return {**r, "problem": f"no export window; {[text(h) for h in x.windows()]}"}
    time.sleep(1.5)
    picture(x, f"{kind}{n}")
    q, t, worst = rect(box), time.time(), 0.0
    end = lambda: [f"{p.name} {p.stat().st_size}" for p in x.out.glob(f"{kind}{n}*")]
    if kind in ("cancel", "altf4"):
        if kind == "cancel":
            click((q[0] + q[2]) // 2, q[3] - 23)
        else:
            r["to"] = text(u.GetForegroundWindow())
            chord("alt", "f4")
        gone = None
        while time.time() - t < (20 if kind == "altf4" and realtime else 90) and gone is None and x.proc.poll() is None:
            worst = max(worst, time.time() - x.last)
            if not x.named("Exporting") and time.time() - x.last < 0.5:
                gone = time.time() - t
            time.sleep(0.05)
        time.sleep(4)  # (what a killed thread breaks shows a moment later)
        r.update({"window gone after s": gone and round(gone, 1), "longest without an answer s": round(worst, 1), "LYNX ended": x.proc.poll(),
                  "answers": time.time() - x.last < 1})
    else:
        a = rect(x.main())
        corner = min(a[2], driver.w) - 24, max(a[1], 0) + 12
        click(*corner)
        time.sleep(2)
        r["2 s later"] = "LYNX ended" if x.proc.poll() is not None else "a question" if found(x, "text:Discard") else "the export goes on" if x.named("Exporting") else "the export stopped"
        picture(x, f"{kind}{n}-clicked")
        until(lambda: x.proc.poll() is not None or not x.named("Exporting"), 600 if realtime else 120, 0.5)
        time.sleep(2)
        r.update({"exported after s": round(time.time() - t, 1), "file": target.stat().st_size if target.exists() else 0})
        if x.proc.poll() is None:  # (the export is over: the same button, as anyone would then)
            x.front(x.main())
            t = time.time()
            click(*corner)
            r["asked"] = bool(until(lambda: press(x, "text:Discard"), 15))
        until(lambda: x.proc.poll() is not None, 60)
        r.update({"ended after s": round(time.time() - t, 1), "code": x.proc.poll()})
    r.update({"thread killed by force": debug.kills(x.proc.pid), "files left": end(),
              "crash files": [p.name for p in (x.m.profile / "LYNX/autosave").glob("crash 2*.txt")]})
    return r


def stuck_round(kind, n):
    x = Lynx(plugin=True)
    r = {"row": kind, "round": n}
    target = start_export(x, f"{kind}{n}.wav")
    box = None if isinstance(target, str) else until(lambda: x.named("Exporting"), 20)
    if not box:
        r["problem"] = target if isinstance(target, str) else "no export window"
        x.end()
        return r
    time.sleep(6)
    q, t = rect(box), time.time()
    click((q[0] + q[2]) // 2, q[3] - 23)
    until(lambda: x.proc.poll() is not None or found(x, "text:Save a copy and quit"), 60)
    r["asked after s"] = round(time.time() - t, 1) if x.proc.poll() is None and found(x, "text:Save a copy and quit") else None
    picture(x, f"{kind}{n}-asked")
    if r["asked after s"] and n % 2 == 0:
        r["Keep waiting clicked"] = press(x, "text:Keep waiting")
        time.sleep(33)
        r["still there"] = bool(x.proc.poll() is None and found(x, "text:Save a copy and quit") and time.time() - x.last < 1)
    t = time.time()
    if r["asked after s"]:
        press(x, "text:Save a copy and quit")
    until(lambda: x.proc.poll() is not None, 90)
    profile = x.m.profile / "LYNX"
    log = profile / "crash-history.log"
    lines = lambda: log.read_text(errors="replace").splitlines() if log.exists() else []
    left = lambda: [f"{p.name} {p.stat().st_size}" for p in x.out.glob(f"{kind}{n}*.wav")]
    r.update({"ended after s": round(time.time() - t, 1), "code": x.proc.poll(), "thread killed by force": debug.kills(x.proc.pid),
              "crash files": [p.name for p in (profile / "autosave").glob("crash 2*.txt")], "files left": left(), "log": lines()[-1:]})
    if x.proc.poll() is not None:
        x.launch()
        offered = until(lambda: found(x, "text:Open backup"), 20)
        r["next start"] = "offers the copy" if offered else "offers nothing"
        r["files left after the next start"] = left()
        r["log then"] = lines()[-1:]
        picture(x, f"{kind}{n}-next-start")
        if offered and press(x, "text:Open backup"):
            time.sleep(6)
            p = (x.m.call("session.inspect") or {}).get("project", {})
            r["the copy"] = {"bpm": p.get("bpm"), "plugin": "Never Returns" in json.dumps(p.get("mixer"))}
    x.end()
    return r


def press(x, target):
    f = found(x, target)
    if not f:
        return False
    s, scale = f["control"]["screen"], (x.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    click((s["x"] + s["width"] / 2) * scale, (s["y"] + s["height"] / 2) * scale)
    return True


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
    if r["row"].startswith("stuck"):
        ok = r["code"] == 0 and "Never Returns" in " ".join(r["log"]) and r.get("files left after the next start") == []
        return bool(ok and r["ended after s"] <= 20 and r["asked after s"] and r.get("still there", True) and r.get("the copy") == {"bpm": 10, "plugin": True})
    if r["row"] in ("cancel", "altf4"):
        if r["row"] == "altf4" and r["LYNX ended"] is None and r["window gone after s"] is None:  # (nothing happened: the export goes on)
            return r["answers"] and r["longest without an answer s"] < 3
        if r["row"] == "altf4" and (r["LYNX ended"] == 0 or r["window gone after s"] and r["window gone after s"] > 3 and r["answers"]):
            return len(r["files left"]) == (0 if r["LYNX ended"] == 0 else 1) and not any("_temp" in f for f in r["files left"])
        return r["LYNX ended"] is None and r["answers"] and r["window gone after s"] is not None and r["window gone after s"] <= 3 and not r["files left"]
    return r["code"] == 0 and r["ended after s"] <= 15 and (r["file"] > 1000000 or not r["files left"]) and not any("_temp" in f for f in r["files left"])


debug, results = DebugOutput(), []
driver = wininput.Driver("Default")
x = None
for kind, n in [("cancel", i + 1) for i in range(cancels)] + [("altf4", i + 1) for i in range(altf4)] + [("quit", i + 1) for i in range(quits)]:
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
for n in range(1, stuck + 1):
    for kind in ("stuck-cancel",):
        r = stuck_round(kind, n)
        r["right"] = right(r)
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
(out / f"exportstop-{label}.json").write_text(json.dumps(results, indent=1))
for row in ("cancel", "whole", "altf4", "quit", "stuck-cancel"):
    rs = [r for r in results if r["row"] == row]
    if rs:
        print(f"{label}: {row}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} not tried, "
              f"{sum(r.get('thread killed by force', 0) > 0 for r in rs)} with a thread killed by force", flush=True)
sys.exit(0 if report_only or all(r["right"] for r in results) else 1)
