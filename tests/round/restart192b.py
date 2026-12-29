#!/usr/bin/env python3
"""Round 192b: "Restart now" (Settings, General: a text setting changed) on a slow disk. The real program, real mouse and keys (Linux, on $DISPLAY with a window manager).

  python3 restart192b.py <repo> <LYNX> <out folder> <label> --slow <slowfsync192a.so> --writes <writes192b.so> [--ms 1500] [--rounds N] [--report-only]

The main window is moved; from then on each sync of a file takes --ms longer; "Condensed labels" is ticked, then "Restart now" pressed. Right: the old window is gone within a
second, no hang file, the old LYNX ends with code 0, one new LYNX starts, and it starts with what the old one had: the window's new place and the ticked setting; and once the new one runs, the old process changes no file in
the settings folder any more."""
import json, os, subprocess, sys, time
from pathlib import Path

given = sys.argv[:]
option = lambda n, d=None: given[given.index(n) + 1] if n in given else d  # noqa: E731
repo, app, out, label = Path(given[1]).resolve(), str(Path(given[2]).resolve()), Path(given[3]).resolve(), given[4]
slow, ms, rounds, report_only = f"{Path(option('--slow')).resolve()}:{Path(option('--writes')).resolve()}", option("--ms", "1500"), int(option("--rounds", "3")), "--report-only" in given
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
import ui_monkey  # noqa: E402

os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)
sh = lambda *a: subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=30).stdout  # noqa: E731


def until(f, seconds, step=0.05):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


def programs(folder):
    """the LYNX processes of this round (its home folder) that were started without arguments: the new one, not the first (--demo: only so can it be asked where a
    control is) nor LYNX's own helpers; pid -> start"""
    found = {}
    for d in Path("/proc").iterdir():
        if d.name.isdigit():
            try:
                args = (d / "cmdline").read_bytes().split(b"\0")
                if args[0].decode() == app and args[1:2] in ([b""], []) and str(folder).encode() in (d / "environ").read_bytes():
                    state = (d / "stat").read_text().rsplit(")", 1)[1].split()
                    if state[0] != "Z":
                        found[int(d.name)] = int(state[19])
            except (OSError, IndexError, UnicodeDecodeError):
                pass
    return found


def shown(pid):
    return [w for w in sh("xdotool", "search", "--onlyvisible", "--pid", pid, "--name", "LYNX SHARE").split()]


def place(window):
    g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", window).split() if "=" in v)
    return tuple(int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT")) if len(g) > 4 else None


class Control:
    def __init__(self, folder):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--display", os.environ["DISPLAY"]]
        self.m, self.disc = ui_monkey.Monkey(ui_monkey.parse()), folder / "lynx.json"

    def connect(self, not_pid=None):
        def up():
            try:
                if not_pid and json.loads(self.disc.read_text()).get("pid") == not_pid:
                    return False
                self.m.client = ui_monkey.Client(self.disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        return until(lambda: self.disc.exists() and up(), 120, 0.3)

    def shows(self, target):
        r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
        return r["control"] if isinstance(r, dict) and r.get("found") else None

    def press(self, target, wait=8):
        c = until(lambda: self.shows(target), wait, 0.2)
        if not c:
            return False
        k = (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k))
        time.sleep(0.15)
        sh("xdotool", "click", 1)
        time.sleep(0.4)
        return True

    def first_start(self):
        self.m.call("ui.welcome", {"choice": "skip"}, timeout_ok=True)
        time.sleep(2)
        if until(lambda: self.shows("text:Show the start page when LYNX starts"), 8, 0.3):
            sh("xdotool", "key", "Escape")
            time.sleep(1)


def one(n):
    folder = out / f"restart{n}"
    folder.mkdir(parents=True)
    start, r = folder / "slow-from-now", {}
    c = Control(folder)
    env = {**c.m.env(), "LYNX_CONTROL_ENABLED": "1", "LYNX_CONTROL_DISCOVERY": str(c.disc), "LYNX_NO_FL": "1", "LD_PRELOAD": slow, "SLOWFSYNC_MS": ms, "SLOWFSYNC_FROM": str(start),
           "SLOWFSYNC_LOG": str(folder / "fsync.txt"), "WRITES192B": "/LYNX/", "WRITES192B_LOG": str(folder / "writes.txt")}
    env.pop("LYNX_TEST_MODE", None)
    settings = Path(env["LYNX_PROFILE_DIR"]) / "LYNX"
    settings.mkdir(parents=True, exist_ok=True)
    (settings / "setup-done.txt").write_text("1")  # (a computer LYNX has been started on before)
    p = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / "lynx.out", "ab"), stderr=subprocess.STDOUT)
    picture = lambda name: sh("import", "-window", "root", folder / f"{name}.png")  # noqa: E731
    try:
        if not c.connect():
            return {"problem": f"LYNX did not start (exit {p.poll()})"}
        c.first_start()
        main = max(shown(p.pid), key=lambda w: (place(w) or (0, 0, 0, 0))[2], default=None)
        if not main:
            return {"problem": "no main window"}
        profile = next(q.parent for q in folder.rglob("autosave") if q.is_dir())
        c.press("menu:Options")
        c.press("menu:General settings...")
        time.sleep(1.5)
        box = next((w for w in sh("xdotool", "search", "--onlyvisible", "--name", "Settings").split()), None)
        if not box:
            picture("no-settings")
            return {"problem": "no Settings window"}
        # (a place of its own for the main window, the size as it is; the Settings window beside its edge stays in reach)
        sh("xdotool", "windowsize", main, 1300, 820)
        sh("xdotool", "windowmove", main, 90 + 20 * n, 70 + 10 * n)
        sh("xdotool", "windowactivate", "--sync", box)
        time.sleep(1)
        x, y, wide, high = place(box)
        sh("xdotool", "mousemove", x + wide * 3 // 5, y + high // 2)
        tick = next((t for t in ("text:Condensed labels (FL style)", "text:Condensed labels") if c.shows(t)), None)
        if not tick:
            return {"problem": "no Condensed labels in the settings"}
        for turn in range(160):  # (the page is longer than the window)
            q = c.shows(tick)["screen"]
            if y + 80 < q["y"] < y + high - 160:
                break
            sh("xdotool", "click", 5 if q["y"] >= y + high - 160 else 4)
            time.sleep(0.08)
        start.write_text("")
        c.press(tick)
        if not until(lambda: c.shows("settings.textRestart"), 5, 0.1):
            picture("no-offer")
            return {"problem": "no Restart now after the tick"}
        r["place"] = place(main)
        picture("before")
        q, k = c.shows("settings.textRestart")["screen"], (c.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((q["x"] + q["width"] / 2) * k), int((q["y"] + q["height"] / 2) * k))
        t = time.time()
        sh("xdotool", "click", 1)
        r["window gone after, s"] = round(time.time() - t, 2) if until(lambda: not shown(p.pid), 90, 0.02) is not None else None
        ended = until(lambda: p.poll() is not None, 100, 0.05)
        r["old LYNX ended after, s"], r["exit code"] = round(time.time() - t, 1) if ended else None, p.poll()
        fresh = until(lambda: {i: s for i, s in programs(folder).items() if i != p.pid}, 30, 0.05) or {}
        r["new LYNX"] = len(fresh)
        start.unlink()
        r["hang or crash files"] = sorted(q.name[:5] for q in (profile / "autosave").iterdir() if q.name.startswith(("hang", "crash")))
        if len(fresh) != 1:
            return {**r, "right": False}
        pid = next(iter(fresh))
        began = time.time() - (float(Path("/proc/uptime").read_text().split()[0]) - fresh[pid] / os.sysconf("SC_CLK_TCK"))
        lines = [q.split(" ", 3) for q in (folder / "writes.txt").read_text(errors="replace").splitlines() if q.count(" ") >= 3]
        late = [q for q in lines if int(q[1]) == p.pid and float(q[0]) > began]
        r["old LYNX's writes, before and after the new one began"] = [sum(int(q[1]) == p.pid for q in lines) - len(late), len(late)]
        r["late"] = sorted({Path(q[3]).name for q in late})[:6]
        r["new window after, s"] = round(time.time() - t, 1) if until(lambda: shown(pid), 60, 0.1) else None
        time.sleep(3)
        now = max(shown(pid), key=lambda w: (place(w) or (0, 0, 0, 0))[2], default=None)
        r["new place"] = place(now) if now else None
        saved = profile / "ui-condensed-labels.txt"
        r["ticked in the new one"] = saved.exists() and saved.read_text().strip() == "1"
        picture("after")
        os.kill(pid, 15)
        until(lambda: pid not in programs(folder), 20, 0.2)
        same = r["new place"] and all(abs(a - b) <= 30 for a, b in zip(r["place"], r["new place"]))
        return {**r, "right": bool(same) and r["ticked in the new one"] and not late and (r["window gone after, s"] or 99) <= 1 and not r["hang or crash files"] and r["exit code"] == 0}
    finally:
        start.unlink(missing_ok=True)
        for i in (*programs(folder), p.pid):
            if i != p.pid or p.poll() is None:
                try:
                    os.kill(i, 9)
                except OSError:
                    pass


results = []
for n in range(1, rounds + 1):
    try:
        r = one(n)
    except Exception as e:
        r = {"problem": f"{type(e).__name__}: {e}"}
    results.append({"round": n, "right": False, **r})
    print(f"{label} {json.dumps(results[-1])}", flush=True)
(out / f"restart-{label}.json").write_text(json.dumps(results, indent=1))
broken = sum("problem" in r for r in results)
print(f"{label}: {sum(r['right'] for r in results)} of {len(results)} right, {broken} did not come about", flush=True)
sys.exit(0 if report_only else 1 if broken else 3 if not all(r["right"] for r in results) else 0)
