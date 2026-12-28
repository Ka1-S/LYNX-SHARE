#!/usr/bin/env python3
"""Round 192b (Discussion #601), Windows: the first File > Save of a new project gives the system's own file dialog a start folder only when one was chosen in the New
project window. Real mouse and keys (tools/wininput.py: only on a GitHub-hosted runner), the Save as window switched off (askSaveWindow=0), LYNX_TEST_MODE=1, in
which LYNX writes the start folder it gives to each file dialog into test-mode.log.

  python choosefolderwin192b.py <repo> <LYNX.exe> <out folder> <label> [--rounds N]

"start-up project": Ctrl+S right after the start: the system's dialog comes up, LYNX gave it no folder. Escape closes it.
"chosen folder": File > New project..., Choose..., a folder typed into the system's folder dialog, Create, Ctrl+S: LYNX gave it that folder. Escape.
"typed path": a whole path typed as the Name, "Save it there now" clicked on, Create: the project is there under that name, in a folder of its own."""
import ctypes as c, ctypes.wintypes as w, json, os, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
rounds = int(sys.argv[sys.argv.index("--rounds") + 1]) if "--rounds" in sys.argv else 3
sys.path.insert(0, str(repo / "tools"))
import ui_monkey, wininput  # noqa: E402,E401

os.environ["LYNX_TEST_MODE"] = "1"
u = c.WinDLL("user32", use_last_error=True)
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
for f, args, res in (("EnumWindows", [Enum, w.LPARAM], w.BOOL), ("GetForegroundWindow", [], w.HWND), ("GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                     ("GetClassNameW", [w.HWND, w.LPWSTR, c.c_int], c.c_int), ("GetWindowRect", [w.HWND, c.POINTER(w.RECT)], w.BOOL), ("IsWindowVisible", [w.HWND], w.BOOL),
                     ("SetForegroundWindow", [w.HWND], w.BOOL), ("GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD)):
    getattr(u, f).argtypes, getattr(u, f).restype = args, res


def text(h, f=u.GetWindowTextW):
    t = c.create_unicode_buffer(300)
    f(h, t, 300)
    return t.value


def rect(h):
    r = w.RECT()
    u.GetWindowRect(h, c.byref(r))
    return r.left, r.top, r.right, r.bottom


def until(f, seconds, step=0.2):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


def click(x, y):
    driver.move(int(x), int(y))
    time.sleep(0.1)
    driver.button(1, True, False)
    time.sleep(0.08)
    driver.button(1, False, True)
    time.sleep(0.4)


def type_text(s):
    for ch in s:
        for up in (0, 2):
            i = wininput.INPUT()
            i.type = 1
            i.u.ki = wininput.KEYBDINPUT(0, ord(ch), 4 | up, 0, 0)
            driver._send(i)
        time.sleep(0.02)


def picture(name):
    try:
        from PIL import ImageGrab
        ImageGrab.grab().save(out / f"{label}-{name}.png")
    except Exception as e:
        print(f"  no picture: {e}", flush=True)


class Lynx:
    def __init__(self, folder):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--windows"]
        self.m = ui_monkey.Monkey(ui_monkey.parse())
        self.settings = self.m.profile / "LYNX"
        self.settings.mkdir(parents=True, exist_ok=True)
        (self.settings / "ui-options.txt").write_text("askSaveWindow=0\n")
        self.log = open(folder / "lynx.out", "ab")
        disc = self.m.profile / "control/connection.json"
        disc.unlink(missing_ok=True)
        self.p = subprocess.Popen([app, "--demo"], env=self.m.env(), stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT, cwd=str(self.m.out))

        def up():
            try:
                self.m.client = ui_monkey.Client(disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not until(lambda: disc.exists() and up(), 120, 0.5):
            raise RuntimeError(f"LYNX did not start (exit {self.p.poll()})")
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(2)

    def windows(self):
        found = []

        def one(h, _):
            pid = w.DWORD()
            u.GetWindowThreadProcessId(h, c.byref(pid))
            if pid.value == self.p.pid and u.IsWindowVisible(h):
                found.append(h)
            return True
        u.EnumWindows(Enum(one), 0)
        return found

    def dialog(self):
        return next((h for h in self.windows() if text(h, u.GetClassNameW) == "#32770"), None)

    def press(self, target, wait=12):
        def look():
            r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
            return r["control"] if isinstance(r, dict) and r.get("found") else None
        f = until(look, wait, 0.3)
        if not f:
            raise RuntimeError(f"no {target}; windows {[text(h) for h in self.windows()]}")
        s, k = f["screen"], (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        click((s["x"] + s["width"] / 2) * k, (s["y"] + s["height"] / 2) * k)
        time.sleep(0.6)

    def given(self):
        """the start folders LYNX gave to its Save project dialogs"""
        log = self.settings / "test-mode.log"
        lines = log.read_text(encoding="utf-8", errors="replace").splitlines() if log.exists() else []
        return [t.split("start folder: ", 1)[1] for t in lines if "file dialog" in t and "Save project" in t]

    def save_dialog(self, name):
        """Ctrl+S in the main window; the system's dialog; Escape"""
        main = next(h for h in self.windows() if "LYNX SHARE" in text(h))
        for _ in range(8):
            if u.GetForegroundWindow() == main:
                break
            u.SetForegroundWindow(main)
            time.sleep(0.25)
        r = rect(main)
        click(max(r[0], 0) + 290, max(r[1], 0) + 137)  # (the Playlist's title: LYNX has the keyboard then)
        driver.press("ctrl", "s")
        d = until(self.dialog, 15)
        time.sleep(1.5)
        picture(name)
        title = text(d) if d else None
        if d:
            driver.press("escape")
        return title, bool(d) and bool(until(lambda: self.dialog() is None, 8))

    def choose(self, folder):
        self.press("text:Choose...")
        if not until(self.dialog, 15):
            raise RuntimeError("no folder dialog")
        time.sleep(1.5)
        type_text(str(folder))
        time.sleep(0.4)
        picture("folder-dialog")
        for _ in range(3):
            driver.press("return")
            if until(lambda: self.dialog() is None, 4):
                time.sleep(0.7)
                return
        picture("folder-dialog-stays")
        raise RuntimeError("the folder dialog stayed open")

    def type_name(self, name):
        """the Name field, right of its label"""
        r = until(lambda: (lambda a: a["control"] if isinstance(a, dict) and a.get("found") else None)(self.m.call("ui.find", {"target": "text:Name"}, timeout_ok=True)), 12, 0.3)
        s, k = r["screen"], (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        click((s["x"] + s["width"] + 80) * k, (s["y"] + s["height"] / 2) * k)
        driver.press("ctrl", "a")
        time.sleep(0.4)
        type_text(name)
        time.sleep(0.7)

    def end(self):
        if self.p.poll() is None:
            self.p.kill()
        self.p.wait(30)
        self.log.close()


def typed_path(n):
    folder = out / f"typed-path{n}"
    place = folder / "My songs"
    place.mkdir(parents=True)
    x, r = Lynx(folder), {}
    try:
        x.press("menu:File")
        x.press("menu:New project...")
        x.type_name(str(place / "Track"))
        x.press("text:Save it there now")
        picture(f"typed-path{n}-window")
        x.press("text:Create")
        time.sleep(4)
        r["saved files"] = [str(p.relative_to(folder)) for p in folder.rglob("*.lynx") if "autosave" not in str(p)]
        r["LYNX runs"] = x.p.poll() is None
    finally:
        x.end()
    return {**r, "right": r["saved files"] == [str(Path("My songs/Track/Track.lynx"))] and r["LYNX runs"]}


def row(kind, n):
    folder = out / f"{kind.replace(' ', '-')}{n}"
    place = folder / "My songs"
    place.mkdir(parents=True)
    x, r = Lynx(folder), {}
    try:
        if kind == "chosen folder":
            x.press("menu:File")
            x.press("menu:New project...")
            x.choose(place)
            picture(f"{kind.replace(' ', '-')}{n}-window")
            x.press("text:Create")
            time.sleep(3)
        r["the dialog"], r["Escape closed it"] = x.save_dialog(f"{kind.replace(' ', '-')}{n}-save")
        r["LYNX gave it"] = x.given()
        r["LYNX runs"] = x.p.poll() is None
        r["saved files"] = [str(p) for p in folder.rglob("*.lynx") if "autosave" not in str(p)]
    finally:
        x.end()
    want = "system's, none" if kind == "start-up project" else f"system's, {place}"
    return {**r, "right": bool(r["the dialog"]) and r["Escape closed it"] and [t.lower() for t in r["LYNX gave it"]] == [want.lower()] and r["LYNX runs"] and not r["saved files"]}


out.mkdir(parents=True, exist_ok=True)
driver, results = wininput.Driver("Default"), []
for kind in ("start-up project", "chosen folder", "typed path"):
    for n in range(1, rounds + 1):
        try:
            r = typed_path(n) if kind == "typed path" else row(kind, n)
        except Exception as e:
            picture(f"{kind.replace(' ', '-')}{n}-problem")
            r = {"problem": f"{type(e).__name__}: {e}"}
        r = {"case": kind, "round": n, "right": False, **r}
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
    rs = [r for r in results if r["case"] == kind]
    print(f"{label}: {kind}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} did not come about", flush=True)
(out / f"choosefolderwin-{label}.json").write_text(json.dumps(results, indent=1))
sys.exit(1 if any("problem" in r for r in results) else 3 if not all(r["right"] for r in results) else 0)
