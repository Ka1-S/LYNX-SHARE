#!/usr/bin/env python3
"""Round 192b (#517): a plug-in that now and then crashes while it is being loaded, on a thread of its own (ZL Equalizer 2 as LV2 on Linux). A project with
twelve of it is opened again and again, a small one in between (--busy N: N loops beside it that keep a processor each busy; on GitHub only), as a user does it, until LYNX ends or the rounds are over.

  python3 zlload192b.py <repo> <LYNX> <out folder> <label> <folder with the .lv2> [--opens N] [--minutes N] [--busy N] [--own-process]

Inside LYNX (as it is set at first): how many opens until LYNX is gone, what its crash file blames, what the next start says, whether the plug-in is on
the list of those that run in a process of their own, and whether it does: the same opens again. --own-process: every plug-in in a process of its own from
the start. LYNX has to be there at the end. Only reports; ends with 0 unless nothing was measured."""
import json, os, subprocess, sys, time
from pathlib import Path

repo, app, out, label, plugins = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4], Path(sys.argv[5]).resolve()
given = sys.argv[:]  # (sys.argv is another one below)
option = lambda n, d: int(given[given.index(n) + 1]) if n in given else d  # noqa: E731
opens, minutes, own = option("--opens", 150), option("--minutes", 25), "--own-process" in sys.argv
sys.path.insert(0, str(repo / "tools"))
os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)
os.environ.update(LV2_PATH=str(plugins), LYNX_DOCKED_PLUGINS="0")
out.mkdir(parents=True, exist_ok=True)
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
import ui_monkey  # noqa: E402

small = repo / "resources/demos/LYNX Demo - Late Bus.lynx"
m = ui_monkey.Monkey(ui_monkey.parse())
settings = m.profile / "LYNX"
settings.mkdir(parents=True, exist_ok=True)
if own:
    (settings / "sandbox.txt").write_text("1")


def until(f, seconds, step=0.2):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


class Lynx:
    def __init__(self, name, *files):
        self.disc = out / f"{name}.json"
        self.disc.unlink(missing_ok=True)
        self.log = open(out / f"{name}.out", "ab")
        self.p = subprocess.Popen([app, "--demo", *map(str, files)], env={**m.env(), "LYNX_CONTROL_DISCOVERY": str(self.disc)}, stdin=subprocess.DEVNULL,
                                  stdout=self.log, stderr=subprocess.STDOUT)

        def up():
            try:
                m.client = ui_monkey.Client(self.disc)
                return bool(m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not until(lambda: self.p.poll() is not None or self.disc.exists() and up(), 120, 0.5) or self.p.poll() is not None:
            raise RuntimeError(f"{name}: LYNX did not start (exit {self.p.poll()})")

    def alive(self):
        return self.p.poll() is None

    def call(self, op, args=None):
        try:
            return m.call(op, args or {}, timeout_ok=True)
        except Exception:
            return None

    def children(self):
        found = subprocess.run(["ps", "-o", "pid=", "--ppid", str(self.p.pid)], capture_output=True, text=True).stdout.split()
        return len(found)

    def loaded(self):
        return json.dumps(self.call("plugin.inspect") or {}).count("ZL Equalizer 2")

    def end(self):
        if self.alive():
            self.p.kill()
        self.p.wait(30)
        self.log.close()


def picture(name):
    subprocess.run(["import", "-window", "root", str(out / f"{label}-{name}.png")], capture_output=True)


def project():
    """a project with twelve of the plug-in: loaded once, and LYNX's own timed backup of it taken"""
    (settings / "ui-options.txt").write_text("autosaveMinutes=1\nautosaveKeep=5\nbackupWaitsForQuiet=0\n")
    x = Lynx("make")
    x.call("ui.welcome", {"choice": "skip"})
    time.sleep(2)
    found = until(lambda: next((e for e in (x.call("effect.catalog", {"query": "ZL Equalizer 2"}) or {}).get("effects", []) if e["type"] == "hosted"), None), 5)
    asked = 0
    while not found and asked < 5:
        asked += 1
        x.call("plugin.scan", {"folders": [str(plugins)]})
        found = until(lambda: next((e for e in (x.call("effect.catalog", {"query": "ZL Equalizer 2"}) or {}).get("effects", []) if e["type"] == "hosted"), None), 25, 1)
    if not found:
        sys.exit(f"{label}: the scan did not find the plug-in")
    print(f"{label}: {json.dumps(found)[:200]}", flush=True)
    for insert in range(1, 13):
        s = x.call("session.inspect")
        r = x.call("effect.load", {"mixerIndex": insert, "effectId": found["effectId"], "expectedProjectId": s["project"]["id"], "expectedEpoch": s["controlEpoch"], "expectedRevision": s["revision"]})
        if not r:
            sys.exit(f"{label}: insert {insert} was not loaded (LYNX {'runs' if x.alive() else 'ended'})")
    whole = lambda: next((f for f in (settings / "autosave").glob("*.lynx") if f.read_text(errors="replace").count("ZL Equalizer 2") >= 12), None)  # noqa: E731
    file = until(whole, 200, 1)
    if not file:
        sys.exit(f"{label}: no backup of the project with twelve of it (LYNX {'runs' if x.alive() else 'ended'})")
    kept = out / "Twelve.lynx"
    kept.write_bytes(file.read_bytes())
    x.end()
    for f in [*settings.glob("autosave/*"), *settings.glob("sessions/*"), settings / "ui-options.txt", settings / "crash-history.log", settings / "crashed-plugins.txt"]:
        if f.is_file():
            f.unlink()
    return kept


def open_again(x, twelve, r):
    """opens until LYNX ends"""
    end, r["opens"], r["processes of its own, most"] = time.time() + minutes * 60, 0, 0
    while x.alive() and r["opens"] < opens and time.time() < end:
        x.call("ui.open", {"file": str(twelve)})
        until(lambda: not x.alive() or x.loaded() >= 12, 60, 0.3)
        r["opens"] += 1
        r["processes of its own, most"] = max(r["processes of its own, most"], x.children())
        time.sleep(0.5)
        if x.alive():
            x.call("ui.open", {"file": str(small)})
            until(lambda: not x.alive() or x.loaded() == 0, 30, 0.3)
    r.update({"LYNX": "runs" if x.alive() else f"ended ({x.p.poll()})", "answers": bool(x.call("ui.window"))})


def deaths(before=0):
    log = settings / "crash-history.log"
    lines = [t for t in (log.read_text(errors="replace").splitlines() if log.exists() else []) if "ZL" in t and ("separate process" in t or "stopped" in t or "crash" in t.lower())]
    return lines[before:]


busy = [subprocess.Popen(["sh", "-c", "while :; do :; done"]) for _ in range(option("--busy", 0))]
results = []
try:
    twelve = project()
    for turn in ("first", "after its crash"):
        r, seen = {"turn": turn, "own process from the start": own}, len(deaths())
        x = Lynx(turn.replace(" ", "-"))
        time.sleep(4)
        if turn != "first":
            picture("next-start")
            r["the next start says"] = [t for t in ("The crash was inside the plugin", "separate process") if (x.call("ui.find", {"target": f"text:{t}"}) or {}).get("found")]
        else:
            x.call("ui.welcome", {"choice": "skip"})
        for t in ("Don't send", "Ignore", "OK"):
            c = (x.call("ui.find", {"target": f"text:{t}"}) or {}).get("control")
            if c and turn != "first":
                subprocess.run(["xdotool", "mousemove", str(int(c["screen"]["x"] + c["screen"]["width"] / 2)), str(int(c["screen"]["y"] + c["screen"]["height"] / 2)), "click", "1"])
                time.sleep(1)
        open_again(x, twelve, r)
        picture(turn.replace(" ", "-"))
        r["told of the plug-in"] = deaths(seen)[-4:]
        r["times told"] = len(deaths(seen))
        x.end()
        files = sorted((settings / "autosave").glob("crash 2*.txt"), key=lambda f: f.stat().st_mtime)
        if files:
            r["crash file"] = [t for t in files[-1].read_text(errors="replace").splitlines() if t[:1].isdigit() and ": " in t][:6]
        crashed = settings / "crashed-plugins.txt"
        r["its list"] = crashed.read_text().split("\n") if crashed.exists() else []
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
        if "runs" in r["LYNX"]:
            break
finally:
    for b in busy:
        b.kill()
(out / f"zlload-{label}.json").write_text(json.dumps(results, indent=1))
sys.exit(0 if results and results[0]["opens"] else 1)
