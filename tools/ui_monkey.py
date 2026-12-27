#!/usr/bin/env python3
"""Seeded UI monkey test of the real LYNX window (round 190rb, the 0.1.32 quality release).

Starts `LYNX --demo [project]` on an X display (a private Xvfb), then drives it for a while with a seeded random mix of
real X input (xdotool: clicks, right-clicks, drags, wheel, keys) and structured Remote Control / --demo operations
(docs/DEMO_MODE.md: click a random showing control, run a random key-map action, switch layouts, open panels and
editors, undo / redo, save and reload). Every action is written to <out>/actions.jsonl *before* it runs, fully resolved
(coordinates, control IDs), so `--replay <actions.jsonl>` repeats a run without the random generator.

It stops at the first crash (the process died: its exit code and the sanitizer reports in <out>/san.*), a hang (the
API stopped answering for --hang-seconds: SIGABRT, so ASan prints the main thread's stack) or the time limit.
<out>/result.json says which. Run it inside a sandbox where the files that matter are read-only
(scripts/ui-monkey.sh does): random clicks reach Save as..., the file browser and every other menu item.

  ui_monkey.py --app LYNX --display :190 --seed 7 --minutes 5 --layout pattern --project song.flp --out runs/s7
  ui_monkey.py --app LYNX --display :190 --replay runs/s7/actions.jsonl --out runs/s7-replay

Hover-dwell sweep (round 190xq, the 0.1.33 bubble crash class: QUALITY-SCORECARD gap 1, NOTES-SWEEP A7 / C11):
`--hover-sweep` rests the real X pointer on every showing control that has a component ID (Remote Control `ui.list`), in
each layout and with each main panel shown, for --dwell seconds (1.6 s: past the hint bubble's delay), then, when a new
LYNX window (a bubble, a tooltip) came up, moves onto that window and rests there too. After each point it times an API
round trip (a stall: more than --stall-seconds) and checks LYNX is alive. <out>/hover.json lists the points, the ones
that brought a window, the stalls and the end; every point is in actions.jsonl as an x_hover action, so --replay repeats
it. LYNX's own hang watch samples (ui_stalls) and crash files end up in result.json as for the monkey.

  ui_monkey.py --app LYNX --display :190 --hover-sweep --out runs/hover

Windows (round 190rf): `--windows` (with the embeddable Python for Windows; --display is then unused) starts LYNX.exe on
a desktop of its own that is never shown, as a low-integrity process that can write only to the run folder
(tools/winsandbox.py), and drives it with the Remote Control / --demo operations only (no operating-system input at
all: --api-only, which Linux runs may use too). A hang is ended by the harness after LYNX's own hang watch has written
the main thread's stack to <out>/profile/.../autosave/hang *.txt.

Windows with operating-system input (round 191h-C, audit L-uiMonkey ba7bad): `--windows --os-input` adds the real-input
actions (x_click, x_drag, x_wheel, x_key, Escape) to the same sandbox: tools/wininput.py plays them through SendInput on
the run's hidden desktop, which it makes the input desktop for the run. GitHub-hosted runners only (it takes the screen,
mouse and keyboard over): refused anywhere else. result.json then has "os_input": the events sent and refused.

Slow answers, counted so that two builds can be compared (round 192b): a faster build gets further in the same minutes, and
the late actions (more menus open) are the slow ones, so "stalls in five minutes" makes the faster build look worse. Each run
ends with one line: the actions done and the gaps of more than 2 s within the first 1000 actions (--first). For two builds
run with the same seed and layout, --compare reads their recordings and counts over the actions all of them did:

  ui_monkey.py --compare before/actions.jsonl after/actions.jsonl
"""
import argparse
import json
import os
from pathlib import Path
import random
import signal
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "examples"))
sys.path.insert(0, str(Path(__file__).resolve().parent))  # (tools/winsandbox.py; the embeddable Python adds no script folder)
from remote_control import Client  # noqa: E402  (the repo's standard-library client)

LAYOUTS = ["pattern", "clipLaunch", "simple"]
PANELS = ["channelRack", "pianoRoll", "playlist", "mixer", "browser", "loops", "dock", "pluginManager", "versions"]
# keys a user presses (FL's and LYNX's shortcuts among them); no Alt+F4 (it would only end the run early).
# Round 190yn: F4 stays in the list (so every seed draws the same actions as before) but is never sent: Alt+F4 is
# File > Exit since #378 (190uk), and a plain F4 after a modifier action ended runs with a clean quit (190yj's gate,
# seeds 3212 / 3214). key_not_sent() is checked at send time, replays included.
KEYS = ["Escape", "Escape", "Return", "space", "Tab", "Delete", "BackSpace", "Left", "Right", "Up", "Down", "Home", "End",
        "Prior", "Next", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
        "ctrl+z", "ctrl+y", "ctrl+shift+z", "alt+z", "ctrl+c", "ctrl+v", "ctrl+x", "ctrl+a", "ctrl+d", "ctrl+b",
        "ctrl+l", "ctrl+n", "ctrl+o", "ctrl+s", "ctrl+shift+s", "ctrl+t", "ctrl+f", "ctrl+e", "ctrl+r", "ctrl+i",
        "shift+Delete", "shift+Left", "shift+Right", "ctrl+Left", "ctrl+Right", "ctrl+Up", "ctrl+Down", "ctrl+Insert",
        "ctrl+alt+Insert", "shift+Insert", "Insert", "plus", "minus", "ctrl+plus", "ctrl+minus", "Menu",
        "a", "b", "c", "d", "e", "g", "l", "m", "n", "p", "q", "r", "s", "t", "u", "w", "x", "y", "z",
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "alt+1", "alt+2", "alt+3", "ctrl+1", "ctrl+2", "shift+1"]
def key_not_sent(key):
    """F4 alone or in any chord (Alt+F4 = File > Exit; the window manager's close)."""
    k = str(key).lower()
    return k == "f4" or k.endswith("+f4")


GAP_SECONDS = 2.0  # (as LYNX's own hang watch: a message thread that does not answer for about 2 s)


def read_actions(path):
    with open(path, encoding="utf-8") as f:
        return [json.loads(line) for line in f if line.strip()]


def same_action(a, b):
    """The same step of two runs: all but its time and number; of a file only the name (each run has its own folder)."""
    def key(act):
        return {k: str(v).replace("\\", "/").rsplit("/", 1)[-1] if k in ("path", "file") else v
                for k, v in act.items() if k not in ("t", "n")}
    return key(a) == key(b)


def gaps(actions):
    """The places (from 0) of the actions after which the next one, or the quit, started more than GAP_SECONDS later."""
    return [i for i in range(len(actions) - 1) if actions[i + 1].get("t", 0) - actions[i].get("t", 0) > GAP_SECONDS]


def done(actions):
    return sum(1 for a in actions if a.get("k") != "quit")


def gap_line(actions, first, what="actions"):
    slow, n = gaps(actions), done(actions)
    within = f"{sum(1 for i in slow if i < first)} within the first {first} {what}"
    if n < first:
        within = f"only {n} of the first {first} {what} done, not comparable"
    return f"{n} actions done, gaps over {GAP_SECONDS:g} s: {within}, {len(slow)} in all"


def compare(paths):
    """One line per recording, counted over the actions all of them did in the same order."""
    runs = [read_actions(p) for p in paths]
    # (the last common action is left out: only a recording that goes on says how long it took)
    limit = min(len(r) for r in runs) - 1
    common = next((i for i in range(limit) if not all(same_action(runs[0][i], r[i]) for r in runs[1:])), max(limit, 0))
    for path, run in zip(paths, runs):
        print(f"{path}: {gap_line(run, common, 'common actions')}")
    if common < limit:
        print(f"the runs differ from action {common} on")
    return 0 if common else 1


WEIGHTS = {
    "api_click": 22, "x_click": 16, "x_drag": 8, "x_wheel": 7, "x_key": 13, "action": 10, "escape": 6, "show": 5,
    "undo_redo": 5, "editor": 3, "api_drag": 3, "layout": 2, "save_reload": 1, "open": 1, "repaint": 1,
}


class Monkey:
    def __init__(self, a):
        self.a = a
        self.out = Path(a.out).resolve()
        self.out.mkdir(parents=True, exist_ok=True)
        self.profile = self.out / "profile"
        self.profile.mkdir(exist_ok=True)
        if not a.windows:  # (Windows: LYNX makes it with its private, protected access list itself)
            (self.profile / "control").mkdir(mode=0o700, exist_ok=True)  # (the discovery folder must be private)
            os.chmod(self.profile / "control", 0o700)
        self.log = open(self.out / "actions.jsonl", "a", buffering=1)
        self.proc = None
        self.client = None
        self.controls = []
        self.controls_at = -99
        self.window = None
        self.actions = self.load_actions()
        self.saves = 0
        self.slow = []
        self.count = 0
        self.input = None  # (round 191h-C: tools/wininput.py's SendInput driver with --windows --os-input)
        self.input_stats = None

    # --- process ---------------------------------------------------------------------------------------------------
    def env(self):
        e = dict(os.environ)
        e["LYNX_OFFLINE"] = "1"  # (no update check, no crash report upload, no live session: nothing leaves the machine)
        if self.a.windows:
            tmp = self.out / "tmp"
            tmp.mkdir(exist_ok=True)
            # no audio device (the real one would sound on the user's speakers): a saved setup that names none
            dev = self.profile / "LYNX/audio-device.xml"
            dev.parent.mkdir(parents=True, exist_ok=True)
            if not dev.exists():
                dev.write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="Windows Audio" audioOutputDeviceName=""'
                               ' audioInputDeviceName="" audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n')
            # the plugin scan looks in an empty folder: no installed plugin is loaded (licence windows on a desktop nobody sees)
            empty = self.out / "no-plugins"
            empty.mkdir(exist_ok=True)
            folders = dev.parent / "plugin-folders.txt"
            if not folders.exists():
                folders.write_text(str(empty) + "\n")
            e.update({"LYNX_PROFILE_DIR": str(self.profile), "LYNX_CONTROL_ENABLED": "1",
                      "LYNX_CONTROL_DISCOVERY": str(self.profile / "control/connection.json"), "TEMP": str(tmp), "TMP": str(tmp)})
            return e
        san = str(self.out / "san")
        e.update({
            "DISPLAY": self.a.display, "LYNX_PROFILE_DIR": str(self.profile), "XDG_CONFIG_HOME": str(self.profile / "config"),
            "XDG_DATA_HOME": str(self.profile / "data"), "XDG_CACHE_HOME": str(self.profile / "cache"),
            "LYNX_CONTROL_ENABLED": "1", "LYNX_CONTROL_DISCOVERY": str(self.profile / "control/connection.json"),
            "ASAN_OPTIONS": e.get("ASAN_OPTIONS", "") + f":log_path={san}.asan:handle_abort=1:detect_leaks=0",
            "UBSAN_OPTIONS": e.get("UBSAN_OPTIONS", "print_stacktrace=1:halt_on_error=0") + f":log_path={san}.ubsan",
        })
        e.pop("WAYLAND_DISPLAY", None)
        return e

    def start(self, project):
        args = [self.a.app, "--demo"] + ([project] if project else [])
        if self.a.windows:
            import winsandbox
            winsandbox.label_low(self.out)
            self.desktop = f"lynx-monkey-{os.getpid()}"
            self.proc = winsandbox.start_sandboxed(args, self.env(), self.out, self.desktop, self.out / "lynx.out")
        else:
            self.stdout = open(self.out / "lynx.out", "ab")
            self.proc = subprocess.Popen(args, env=self.env(), stdin=subprocess.DEVNULL, stdout=self.stdout, stderr=subprocess.STDOUT,
                                         cwd=str(self.out))
        disc = self.profile / "control/connection.json"
        deadline = time.time() + self.a.start_seconds
        while time.time() < deadline:
            if self.proc.poll() is not None:
                return False
            if disc.exists():
                try:
                    self.client = Client(disc)
                    self.call("ui.window", timeout_ok=True)
                    if self.a.windows and self.a.os_input and self.input is None:
                        import wininput
                        self.input = wininput.Driver(self.desktop)
                    return True
                except Exception:
                    pass
            time.sleep(0.5)
        return False

    def alive(self):
        return self.proc is not None and self.proc.poll() is None

    def call(self, op, args=None, timeout_ok=False):
        try:
            return self.client.call(op, args or {})
        except RuntimeError as e:  # an error answer: a refused operation is fine for a monkey
            return {"error": str(e)[:200]}
        except OSError as e:
            if timeout_ok:
                raise
            return {"oserror": str(e)[:200]}

    # --- helpers ---------------------------------------------------------------------------------------------------
    def load_actions(self):
        f = Path(__file__).resolve().parent.parent / "src/core/KeyMap.cpp"
        import re
        ids = sorted(set(re.findall(r'\{\s*"([a-z]+\.[A-Za-z0-9.]+)"', f.read_text(errors="replace")))) if f.exists() else []
        # (round 190wq: actions that end the session on purpose are not drawn at random: a W3 run "crashed" on file.exit,
        # which only quit; closing / quitting stays covered by save_reload and the harness's own app.quit)
        quits = {"file.exit", "file.quit", "app.quit", "file.close", "window.close"}
        ids = [i for i in ids if i not in quits]
        return ids or ["edit.undo", "edit.redo"]

    def xdo(self, *args):
        if self.a.windows:  # (round 191h-C: SendInput on the hidden desktop; an API-only run sends no OS input at all)
            if self.input is not None:
                self.input.run(args)
            return
        subprocess.run([self.a.xdotool] + [str(x) for x in args], env={**os.environ, "DISPLAY": self.a.display},
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=20)

    def win(self, rng):
        if self.window is None or rng.random() < 0.05:
            r = self.call("ui.window")
            s = r.get("screen") if isinstance(r, dict) else None
            if isinstance(s, dict):
                self.window = (s.get("x", 0), s.get("y", 0), max(200, s.get("width", 1600)), max(200, s.get("height", 900)))
            elif isinstance(s, list) and len(s) == 4:
                self.window = tuple(s)
        return self.window or (0, 0, 1600, 900)

    def point(self, rng):
        x, y, w, h = self.win(rng)
        return int(x + rng.random() * w), int(y + rng.random() * h)

    def control(self, rng):
        if self.count - self.controls_at > 8 or not self.controls:
            r = self.call("ui.list", {"limit": 2000})
            self.controls = [c for c in (r.get("controls") or []) if isinstance(c, dict) and c.get("id")] if isinstance(r, dict) else []
            self.controls_at = self.count
        return rng.choice(self.controls) if self.controls else None

    # --- one random action, resolved to a replayable record --------------------------------------------------------
    def plan(self, rng):
        skip = set(self.a.skip or [])  # (round 190wq: --skip layout keeps a known crash from ending every run)
        weights = {k: (0 if k in skip or (self.a.api_only and (k.startswith("x_") or k == "escape")) else v) for k, v in WEIGHTS.items()}
        kind = rng.choices(list(weights), weights=list(weights.values()))[0]
        if kind == "api_click":
            c = self.control(rng)
            if c is None:
                return {"k": "escape"}
            return {"k": kind, "target": c["id"], "right": rng.random() < 0.2, "double": rng.random() < 0.1,
                    "at": {"x": round(rng.random(), 3), "y": round(rng.random(), 3)}}
        if kind == "api_drag":
            c1, c2 = self.control(rng), self.control(rng)
            if c1 is None or c2 is None:
                return {"k": "escape"}
            return {"k": kind, "from": c1["id"], "to": c2["id"], "dx": rng.randint(-80, 80), "dy": rng.randint(-40, 40),
                    "mods": rng.choice([[], [], ["ctrl"], ["shift"], ["alt"]])}
        if kind == "x_click":
            x, y = self.point(rng)
            return {"k": kind, "x": x, "y": y, "button": rng.choice([1, 1, 1, 3]), "repeat": rng.choice([1, 1, 1, 2]),
                    "mod": rng.choice(["", "", "", "ctrl", "shift", "alt"])}
        if kind == "x_drag":
            x, y = self.point(rng)
            return {"k": kind, "x": x, "y": y, "x2": x + rng.randint(-400, 400), "y2": y + rng.randint(-250, 250),
                    "button": rng.choice([1, 1, 3]), "mod": rng.choice(["", "", "ctrl", "shift", "alt"]), "steps": rng.randint(2, 12)}
        if kind == "x_wheel":
            x, y = self.point(rng)
            return {"k": kind, "x": x, "y": y, "button": rng.choice([4, 5, 6, 7]), "clicks": rng.randint(1, 8),
                    "mod": rng.choice(["", "", "ctrl", "shift", "alt"])}
        if kind == "x_key":
            return {"k": kind, "key": rng.choice(KEYS)}
        if kind == "action":
            return {"k": kind, "id": rng.choice(self.actions)}
        if kind == "show":
            return {"k": kind, "panel": rng.choice(PANELS)}
        if kind == "undo_redo":
            return {"k": kind, "seq": [rng.choice(["edit.undo", "edit.undo", "edit.redo"]) for _ in range(rng.randint(1, 6))]}
        if kind == "editor":
            return {"k": kind, "channel": rng.randint(0, 20)}
        if kind == "layout":
            return {"k": kind, "style": rng.choice(LAYOUTS)}
        if kind == "save_reload":
            self.saves += 1
            return {"k": kind, "path": str(self.out / f"save{self.saves}.lynx")}
        if kind == "open":
            return {"k": kind, "file": rng.choice(self.a.projects)} if self.a.projects else {"k": "escape"}
        return {"k": kind}

    def run_action(self, act):
        k = act["k"]
        if k == "api_click":
            self.call("ui.click", {"target": act["target"], "right": act["right"], "double": act["double"], "at": act["at"]})
        elif k == "api_drag":
            self.call("ui.drag", {"from": {"target": act["from"]}, "to": {"target": act["to"], "dx": act["dx"], "dy": act["dy"]},
                                  "mods": act["mods"], "seconds": 0.3})
            time.sleep(0.35)
        elif k == "x_click":
            self.xdo("mousemove", act["x"], act["y"])
            if act["mod"]:
                self.xdo("keydown", act["mod"])
            self.xdo("click", "--repeat", act["repeat"], "--delay", 60, act["button"])
            if act["mod"]:
                self.xdo("keyup", act["mod"])
        elif k == "x_drag":
            self.xdo("mousemove", act["x"], act["y"])
            if act["mod"]:
                self.xdo("keydown", act["mod"])
            self.xdo("mousedown", act["button"])
            for i in range(1, act["steps"] + 1):
                t = i / act["steps"]
                self.xdo("mousemove", int(act["x"] + (act["x2"] - act["x"]) * t), int(act["y"] + (act["y2"] - act["y"]) * t))
            self.xdo("mouseup", act["button"])
            if act["mod"]:
                self.xdo("keyup", act["mod"])
        elif k == "x_wheel":
            self.xdo("mousemove", act["x"], act["y"])
            if act["mod"]:
                self.xdo("keydown", act["mod"])
            # (round 190wq: the wheel count was logged as "n", which is also the action's index: results named the wrong
            # action; older logs still replay, their "n" is the count)
            self.xdo("click", "--repeat", act.get("clicks", act.get("n", 1)), "--delay", 30, act["button"])
            if act["mod"]:
                self.xdo("keyup", act["mod"])
        elif k == "x_key":
            if key_not_sent(act["key"]):
                return  # (round 190yn: F4 / Alt+F4 quit LYNX on purpose; the seed's sequence stays the same)
            self.xdo("key", "--clearmodifiers", act["key"])
        elif k == "x_hover":  # (round 190xq: the hover-dwell sweep's points, replayable)
            self.xdo("mousemove", act["x"], act["y"])
            time.sleep(act.get("dwell", 1.6))
        elif k == "escape":
            if self.a.api_only:
                self.call("ui.window")  # (no operating-system input in an API-only run)
            else:
                self.xdo("key", "Escape")
        elif k == "action":
            self.call("ui.action", {"id": act["id"]})
        elif k == "show":
            self.call("ui.show", {"panel": act["panel"]})
        elif k == "undo_redo":
            for a in act["seq"]:
                self.call("ui.action", {"id": a})
        elif k == "editor":
            self.call("ui.editor", {"channel": act["channel"]})
        elif k == "layout":
            self.call("ui.layout", {"style": act["style"]})
            self.controls = []
        elif k == "save_reload":
            r = self.call("file.save", {"path": act["path"]})
            if Path(act["path"]).exists():
                self.call("ui.open", {"file": act["path"]})
        elif k == "open":
            self.call("ui.open", {"file": act["file"]})
            self.controls = []
        elif k == "repaint":
            self.call("ui.repaint")
        elif k == "welcome":
            self.call("ui.welcome", {"choice": act["choice"]})
        elif k == "start_layout":
            self.call("ui.layout", {"style": act["style"]})

    def close_menus(self, act):
        """Before an action of an API-only run: a real click outside an open menu closes it, ui.click does not (round 192d: menus
        piled up, and each new one made Windows bring all of them to the front). Logs how many were open."""
        r = self.call("ui.menus", {"close": not self.a.keep_menus})
        if isinstance(r, dict) and "menus" in r:
            act["menus"], act["modal"] = r["menus"], r["modal"]

    # --- the run ---------------------------------------------------------------------------------------------------
    def responsive(self):
        t0 = time.time()
        while time.time() - t0 < self.a.hang_seconds:
            if not self.alive():
                return True  # (dead, not hung: the caller sees it)
            try:
                self.client.call("ui.window", {})
                return True
            except RuntimeError:
                return True
            except OSError:
                time.sleep(1)
        return False

    def finish(self, status, detail=""):
        rc = self.proc.poll() if self.proc else None
        if status == "hang" and self.alive() and self.a.windows:
            time.sleep(15)  # (LYNX's hang watch writes the main thread's stack to its autosave folder)
            self.proc.kill()
            rc = self.proc.poll()
        elif status == "hang" and self.alive():
            os.kill(self.proc.pid, signal.SIGABRT)  # ASan (handle_abort=1) prints where the main thread is
            try:
                self.proc.wait(30)
            except subprocess.TimeoutExpired:
                self.proc.kill()
            rc = self.proc.poll()
        elif status == "timeout" and not self.alive():
            status, detail = "crash", "died before quitting (after the last action)"
        elif status == "timeout" and self.alive():
            # the app's own shutdown (engine, plugins, windows torn down in order) is part of the test
            self.log.write(json.dumps({"k": "quit", "n": self.count, "t": round(time.time() - self.t0, 2)}) + "\n")
            answer = self.call("app.quit", {"discard": True})
            terminated = not (isinstance(answer, dict) and answer.get("quitting"))
            if terminated and isinstance(answer, dict) and "oserror" in answer:
                try:
                    self.proc.wait(10)  # (a crash closes the connection a moment before the process is gone)
                    status, detail = "crash", "died while asked to quit"
                except subprocess.TimeoutExpired:
                    pass
            if terminated:
                self.proc.terminate()  # (an older build without app.quit)
            try:
                rc = self.proc.wait(self.a.quit_seconds)
                if rc != 0 and not terminated:
                    status, detail = "quit-crash", f"exit code {rc} on quit"
            except subprocess.TimeoutExpired:
                status, detail = "exit-hang", f"did not quit within {self.a.quit_seconds} s of app.quit"
                if self.a.windows:
                    self.proc.kill()
                else:
                    os.kill(self.proc.pid, signal.SIGABRT)
                try:
                    self.proc.wait(30)
                except subprocess.TimeoutExpired:
                    self.proc.kill()
                rc = self.proc.poll()
        if self.input is not None:
            self.input_stats = self.input.close()
            self.input = None
        reports = sorted(p.name for p in self.out.glob("san.*"))
        if self.a.windows:  # LYNX's own crash and hang files (its crash guard; no sanitizer there)
            reports += sorted(str(p.relative_to(self.out)) for p in self.profile.rglob("crash *.txt"))
            if hasattr(self.proc, "close"):
                self.proc.close()
        # (round 190wq: LYNX's own crash report and its hang watch's samples, on Linux too: a release build has no sanitizer
        # report, and a message-thread stall of more than ~2 s that recovers is no "hang" for the harness but a finding)
        own_crashes = sorted(str(p.relative_to(self.out)) for p in self.profile.rglob("crash *.txt"))
        stalls = sorted(str(p.relative_to(self.out)) for p in self.profile.rglob("hang *.txt"))
        if not self.a.windows:
            reports += own_crashes
        result = {"status": status, "detail": detail, "actions": self.count, "rc": rc, "seed": self.a.seed,
                  "layout": self.a.layout, "project": self.a.project, "sanitizer_reports": reports,
                  "ui_stalls": stalls, "slow_actions": self.slow, "seconds": round(time.time() - self.t0, 1)}
        if not self.a.hover_sweep:  # (the sweep rests on each point for about 2 s: no gap)
            actions = read_actions(self.out / "actions.jsonl")
            result["gaps_after"] = gaps(actions)  # (the numbers of the actions that took more than 2 s)
        if self.input_stats is not None:
            result["os_input"] = self.input_stats
        (self.out / "result.json").write_text(json.dumps(result, indent=1))
        if self.a.windows:  # (the run's caches, hundreds of MB on the system drive: the logs and crash files stay)
            import shutil
            shutil.rmtree(self.profile / "cache", ignore_errors=True)
        print(json.dumps(result))
        if not self.a.hover_sweep:
            print(f"monkey: {gap_line(actions, self.a.first)}")
        return 0 if status == "timeout" and not reports else 1  # (a quit that crashed or hung is a failure too)

    # --- the hover-dwell sweep (round 190xq) --------------------------------------------------------------------------
    def lynx_windows(self):
        """The ids of LYNX's mapped X windows (JUCE sets _NET_WM_PID on each)."""
        try:
            r = subprocess.run([self.a.xdotool, "search", "--onlyvisible", "--pid", str(self.proc.pid)],
                               env={**os.environ, "DISPLAY": self.a.display}, capture_output=True, text=True, timeout=20)
            return set(r.stdout.split())
        except (subprocess.TimeoutExpired, OSError):
            return set()

    def geometry(self, wid):
        try:
            r = subprocess.run([self.a.xdotool, "getwindowgeometry", "--shell", wid], env={**os.environ, "DISPLAY": self.a.display},
                               capture_output=True, text=True, timeout=20)
            g = dict(l.split("=", 1) for l in r.stdout.split() if "=" in l)
            return int(g["X"]), int(g["Y"]), int(g["WIDTH"]), int(g["HEIGHT"])
        except (subprocess.TimeoutExpired, OSError, KeyError, ValueError):
            return None

    def round_trip(self):
        """Seconds for one API answer (the message thread's latency); None when LYNX did not answer at all."""
        t = time.time()
        try:
            self.client.call("ui.window", {})
        except RuntimeError:
            pass
        except OSError:
            return None
        return time.time() - t

    def hover_point(self, x, y, info, report):
        act = {"k": "x_hover", "x": x, "y": y, "dwell": self.a.dwell, "n": self.count, "t": round(time.time() - self.t0, 2), **info}
        self.log.write(json.dumps(act) + "\n")
        self.count += 1
        before = self.lynx_windows()
        self.run_action(act)
        lat = self.round_trip()
        point = {"x": x, "y": y, **info, "latency": round(lat, 3) if lat is not None else None}
        new = sorted(self.lynx_windows() - before)
        if new and self.alive():
            point["window"] = True
            g = self.geometry(new[0])
            if g:  # onto the bubble, as a user moving towards it does (the 0.1.33 crash class)
                bx, by = g[0] + g[2] // 2, g[1] + g[3] // 2
                on = {"k": "x_hover", "x": bx, "y": by, "dwell": 0.5, "n": self.count, "t": round(time.time() - self.t0, 2), "onto": info.get("id", "")}
                self.log.write(json.dumps(on) + "\n")
                self.count += 1
                self.run_action(on)
                lat2 = self.round_trip()
                point["onto_latency"] = round(lat2, 3) if lat2 is not None else None
                lat = None if lat is None or lat2 is None else max(lat, lat2)  # (no answer at either point: a stall)
        report["points"].append(point)
        if lat is None or lat > self.a.stall_seconds:
            report["stalls"].append(point)
        # away from every control before the next point (a hint bubble closes when the pointer leaves)
        self.xdo("mousemove", 0, 0)
        time.sleep(0.15)

    def hover_main(self):
        report = {"points": [], "stalls": [], "layouts": self.a.sweep_layouts, "dwell": self.a.dwell}
        out = self.out / "hover.json"
        self.call("ui.welcome", {"choice": "skip"})
        panels = {"pattern": [None, "channelRack", "pianoRoll", "playlist", "mixer", "browser"],
                  "clipLaunch": [None, "mixer", "browser"], "simple": [None, "dock", "loops"]}
        seen = set()
        status = "timeout"
        end = self.t0 + self.a.minutes * 60
        for layout in self.a.sweep_layouts:
            self.call("ui.layout", {"style": layout})
            time.sleep(0.8)
            for panel in panels.get(layout, [None]):
                if panel:
                    self.call("ui.show", {"panel": panel})
                    time.sleep(0.6)
                scale = (self.call("ui.window") or {}).get("scale", 1.0) or 1.0
                r = self.call("ui.list", {"limit": 2000})
                controls = [c for c in (r.get("controls") or []) if isinstance(c, dict) and c.get("id") and c.get("showing", True) and c.get("enabled", True)] if isinstance(r, dict) else []
                for c in controls:
                    key = (layout, c["id"])
                    sc = c.get("screen") or {}
                    w, h = sc.get("width", 0), sc.get("height", 0)
                    if key in seen or w < 4 or h < 4:
                        continue
                    seen.add(key)
                    x, y = int((sc.get("x", 0) + w / 2) * scale), int((sc.get("y", 0) + h / 2) * scale)
                    self.hover_point(x, y, {"id": c["id"], "layout": layout, "panel": panel or ""}, report)
                    if not self.alive():
                        status = "crash"
                        break
                    if self.a.max_points and len(report["points"]) >= self.a.max_points or time.time() > end:
                        break
                    if len(report["points"]) % 25 == 0:
                        out.write_text(json.dumps(report, indent=1))
                if status != "timeout" or (self.a.max_points and len(report["points"]) >= self.a.max_points) or time.time() > end:
                    break
            if status != "timeout" or (self.a.max_points and len(report["points"]) >= self.a.max_points) or time.time() > end:
                break
        report["windows"] = sum(1 for p in report["points"] if p.get("window"))
        report["status"] = status
        out.write_text(json.dumps(report, indent=1))
        print(f"hover sweep: {len(report['points'])} points, {report['windows']} brought a window, {len(report['stalls'])} stalls")
        if status == "crash":
            last = report["points"][-1] if report["points"] else {}
            return self.finish("crash", f"died while hovering {last.get('id', '?')} ({last.get('layout', '?')})")
        rc = self.finish("timeout", "hover sweep done")
        return 1 if report["stalls"] else rc

    def main(self):
        self.t0 = time.time()
        if not self.start(self.a.project):
            if self.alive():
                self.proc.kill()  # (a start that never answered: ended, its files kept)
                return self.finish("start-failed", "no API answer after start")
            return self.finish("crash", "no API answer after start")
        if self.a.hover_sweep and not self.a.replay:
            return self.hover_main()
        replay = None
        if self.a.replay:
            replay = [json.loads(l) for l in open(self.a.replay) if l.strip()]
        else:
            first = [{"k": "welcome", "choice": "skip"}, {"k": "start_layout", "style": self.a.layout}]
            replay_head = first
        rng = random.Random(self.a.seed)
        end = self.t0 + self.a.minutes * 60
        queue = list(replay) if replay is not None else list(replay_head)
        while True:
            if replay is not None and (not queue or queue[0].get("k") == "quit"):
                return self.finish("timeout", "replay finished")
            if replay is None and time.time() > end:
                return self.finish("timeout")
            act = queue.pop(0) if queue else self.plan(rng)
            act.setdefault("n", self.count)
            act["t"] = round(time.time() - self.t0, 2)
            began = time.time()
            if self.a.api_only:
                self.close_menus(act)
            waited = round(time.time() - began, 2)  # (what the action before left LYNX busy with)
            self.log.write(json.dumps(act) + "\n")
            self.count += 1
            try:
                self.run_action(act)
            except subprocess.TimeoutExpired:
                # (round 190yn: a click or drag that timed out between its modifier's keydown and keyup left the modifier
                # held, so every later key was chorded with it: release them)
                if act["k"].startswith("x_") and not self.a.api_only:
                    try:
                        self.xdo("keyup", "ctrl", "shift", "alt")
                    except (subprocess.TimeoutExpired, OSError):
                        pass
            if time.time() - began > self.a.slow_seconds:  # (what was open when LYNX took long: a pause with many menus or with one?)
                after = self.call("ui.menus")
                self.slow.append({"n": act["n"], "t": act["t"], "k": act["k"], "target": act.get("target", act.get("id", "")), "seconds": round(time.time() - began, 2), "waited_first": waited,
                                  "menus_before": act.get("menus"), "modal_before": act.get("modal"),
                                  "menus_after": after.get("menus") if isinstance(after, dict) else None})
            time.sleep(self.a.delay)
            if not self.alive():
                # (round 190wq: a process that exited with code 0 quit through the UI, e.g. a random menu click on Exit or a key
                # chord bound to it: report it as "quit", not as a crash; a signal or a non-zero code stays a crash)
                rc = self.proc.poll() if self.proc is not None else None
                if rc == 0:
                    # (round 190yn: a quit right after an F4 / Alt+F4 key (File > Exit) is no finding: "quit-f4", which the
                    # monkey gate accepts; F4 is no longer sent, so only an old replay could still end this way)
                    if act["k"] == "x_key" and key_not_sent(act.get("key", "")):
                        return self.finish("quit-f4", f"quit with code 0 after action {act['n']} (x_key {act['key']}, File > Exit)")
                    return self.finish("quit", f"quit with code 0 after action {act['n']} ({act['k']})")
                return self.finish("crash", f"died after action {act['n']} ({act['k']})")
            if self.count % 10 == 0 and not self.responsive():
                return self.finish("hang", f"no API answer for {self.a.hang_seconds} s after action {act['n']}")


def parse():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--app", default="")
    p.add_argument("--compare", nargs="+", default=[], metavar="actions.jsonl",
                   help="start nothing: count the gaps of these recordings over the actions all of them did")
    p.add_argument("--first", type=int, default=1000, help="the summary line counts the gaps within this many actions")
    p.add_argument("--display", default="")
    p.add_argument("--windows", action="store_true", help="LYNX.exe on a hidden desktop, low integrity (tools/winsandbox.py)")
    p.add_argument("--api-only", action="store_true", help="Remote Control / --demo operations only, no OS input")
    p.add_argument("--os-input", action="store_true",
                   help="with --windows: real input too (SendInput on the hidden desktop, tools/wininput.py; GitHub-hosted runners only)")
    p.add_argument("--out", default="")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--minutes", type=float, default=5)
    p.add_argument("--layout", default="pattern", choices=LAYOUTS)
    p.add_argument("--project", default="")
    p.add_argument("--projects", nargs="*", default=[], help="files the 'open' action picks from")
    p.add_argument("--replay", default="")
    p.add_argument("--skip", nargs="*", default=[], choices=sorted(WEIGHTS),
                   help="action kinds never drawn (e.g. layout while a known layout-switch crash is open)")
    p.add_argument("--delay", type=float, default=0.08, help="seconds after each action")
    p.add_argument("--keep-menus", action="store_true", help="API-only: leave open menus open (as before round 192d)")
    p.add_argument("--slow-seconds", type=float, default=1.0, help="actions slower than this go to result.json with the number of open menus")
    p.add_argument("--hang-seconds", type=float, default=45)
    p.add_argument("--start-seconds", type=float, default=240)
    p.add_argument("--quit-seconds", type=float, default=120)
    p.add_argument("--xdotool", default="xdotool")
    p.add_argument("--hover-sweep", action="store_true", help="round 190xq: rest the pointer on every control (see above)")
    p.add_argument("--dwell", type=float, default=1.6, help="hover sweep: seconds on each control")
    p.add_argument("--stall-seconds", type=float, default=2.0, help="hover sweep: an API answer slower than this is a stall")
    p.add_argument("--sweep-layouts", nargs="*", default=LAYOUTS, choices=LAYOUTS)
    p.add_argument("--max-points", type=int, default=0, help="hover sweep: stop after this many points (0: all)")
    a = p.parse_args()
    if a.compare:
        if len(a.compare) < 2:
            p.error("--compare needs two recordings or more")
        return a
    if not a.app or not a.out:
        p.error("--app and --out are needed (or --compare)")
    if a.os_input and (not a.windows or a.api_only):
        p.error("--os-input goes with --windows (and not with --api-only)")
    if a.os_input:
        import wininput
        if not wininput.allowed():
            p.error("--os-input takes over the screen, mouse and keyboard: only on a GitHub-hosted runner")
    a.api_only = a.api_only or (a.windows and not a.os_input)
    if not a.windows and not a.display:
        p.error("--display is needed (or --windows)")
    if a.hover_sweep and (a.windows or a.api_only):
        p.error("--hover-sweep moves the X pointer: Linux / X11 only")
    if a.hover_sweep and a.minutes == 5:
        a.minutes = 60  # (the sweep ends when every control was visited; the time limit is a safety net)
    return a


if __name__ == "__main__":
    arguments = parse()
    sys.exit(compare(arguments.compare) if arguments.compare else Monkey(arguments).main())
