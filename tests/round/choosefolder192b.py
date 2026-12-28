#!/usr/bin/env python3
"""Round 192b (Discussion #601): in the New project window "Choose..." does not switch on "Save it there now" (Linux, on $DISPLAY with a window manager; any
build). The real program, real clicks, the folder typed into the file dialog (JUCE's own, LYNX_FILE_DIALOG=builtin).

  python3 choosefolder192b.py <repo> <LYNX> <out folder> <label> [--rounds N] [--report-only]

"off": the tick is off, as on a fresh profile. "Choose...", a folder: it is still off. Create: no project file in that folder. File > New project... again: still off.
"own": the user's own click on the tick, then "Choose...": it is on. Create: the project file is in the folder. File > New project... again: on, remembered.
"own, off again": the tick clicked off again before "Choose...": off, no file."""
import json, os, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
rounds, report_only = int(sys.argv[sys.argv.index("--rounds") + 1]) if "--rounds" in sys.argv else 3, "--report-only" in sys.argv
sys.path.insert(0, str(repo / "tools"))
os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)
os.environ["LYNX_FILE_DIALOG"] = "builtin"
import ui_monkey  # noqa: E402

TICK = "text:Save it there now"


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=60).stdout


def until(f, seconds, step=0.2):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


def windows():
    return {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}


class Lynx:
    def __init__(self, folder):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--display", os.environ["DISPLAY"]]
        self.m, self.folder = ui_monkey.Monkey(ui_monkey.parse()), folder
        disc = folder / "lynx.json"
        self.log = open(folder / "lynx.out", "ab")
        self.p = subprocess.Popen([app, "--demo"], env={**self.m.env(), "LYNX_CONTROL_DISCOVERY": str(disc)}, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)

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

    def control(self, target):
        r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
        return r["control"] if isinstance(r, dict) and r.get("found") else None

    def press(self, target, wait=10):
        c = until(lambda: self.control(target), wait, 0.3)
        if not c:
            raise RuntimeError(f"no {target}; windows {list(windows().values())}")
        s, k = c["screen"], (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((s["x"] + s["width"] / 2) * k), int((s["y"] + s["height"] / 2) * k))
        time.sleep(0.15)
        sh("xdotool", "click", 1)
        time.sleep(0.7)

    def picture(self, name):
        sh("import", "-window", "root", self.folder / f"{name}.png")

    def new_project(self):
        self.press("menu:File")
        self.press("menu:New project...")
        if not until(lambda: self.control(TICK), 10):
            raise RuntimeError("the New project window did not come up")

    def tick(self):
        return bool(self.control(TICK)["on"])

    def choose(self, folder):
        before = windows()
        self.press("text:Choose...")
        box = until(lambda: next((i for i, t in windows().items() if i not in before and t), None), 12)
        if not box:
            raise RuntimeError("no folder dialog")
        time.sleep(1)
        g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in v)
        left, top, wide, high = (int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
        for do in (("mousemove", left + wide * 6 // 10, top + high - 61), ("click", 1), ("key", "ctrl+a"), ("type", "--delay", "15", str(folder)), ("key", "Return")):
            sh("xdotool", *do)
            time.sleep(0.5)
        self.picture("folder-dialog")
        sh("xdotool", "mousemove", left + wide - 45, top + high - 24, "click", 1)
        if not until(lambda: box not in windows(), 8):
            self.picture("dialog-stays")
            raise RuntimeError("the folder dialog stayed open")
        time.sleep(0.7)

    def end(self):
        if self.p.poll() is None:
            self.p.kill()
        self.p.wait(30)
        self.log.close()


def row(kind, n):
    folder = out / f"{kind.replace(', ', '-').replace(' ', '-')}{n}"
    place = folder / "My songs"
    place.mkdir(parents=True)
    x, r = Lynx(folder), {}
    try:
        x.new_project()
        r["at first"] = x.tick()
        for _ in range({"off": 0, "own": 1, "own, off again": 2}[kind]):
            x.press(TICK)
        r["before Choose"] = x.tick()
        x.choose(place)
        r["after Choose"] = x.tick()
        x.picture("chosen")
        x.press("text:Create")
        time.sleep(3)
        r["files"] = sorted(str(p.relative_to(place)) for p in place.rglob("*.lynx"))
        x.new_project()
        r["next time"] = x.tick()
        x.picture("next-time")
    finally:
        x.end()
    on = kind == "own"
    return {**r, "right": not r["at first"] and r["before Choose"] == on and r["after Choose"] == on and bool(r["files"]) == on and r["next time"] == on}


results = []
for kind in ("off", "own", "own, off again"):
    for n in range(1, rounds + 1):
        try:
            r = row(kind, n)
        except Exception as e:
            r = {"problem": f"{type(e).__name__}: {e}"}
        r = {"case": kind, "round": n, "right": False, **r}
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
    rs = [r for r in results if r["case"] == kind]
    print(f"{label}: {kind}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} did not come about", flush=True)
(out / f"choosefolder-{label}.json").write_text(json.dumps(results, indent=1))
sys.exit(0 if report_only else 1 if any("problem" in r for r in results) else 3 if not all(r["right"] for r in results) else 0)
