#!/usr/bin/env python3
"""Round 192b: how long a user waits for a real-time export to start, and for the Export window to open (Linux, on $DISPLAY with a window manager and a running
jackd, its dummy backend will do; any build, the released ones too). Real keys and mouse.

  python3 exportstart192b.py <repo> <LYNX> <out folder> <label> --project <file.lynx> [--rounds N]

A hardware insert is put on the last insert that has no effects (nothing plays through it), for the window's switch. Each round: Ctrl+R: until the Export window can be
used; "Render through the hardware in real time" clicked; Export..., a path typed, Return: until LYNX plays; Cancel. In every second round the song plays when Ctrl+R is
pressed; in every third one Return follows as fast as a hand can (the switch, Export..., Return, with the name the dialog offers): the time from the click on the
switch. While the window is open the control interface is asked all the time: the longest time without an answer; again from Return until three seconds after the start (a pause of the windows). LYNX's peak memory from the window's opening until
three seconds after the start.
Then four times ("window only", every second time while the song plays): the Export window open for four seconds without the switch, closed with Escape: LYNX's peak
memory from its opening until four seconds after it has gone, what it holds then, and its processor time in those eight seconds (0.1.35.1 makes nothing for it).
At the end: LYNX quits, and is ended as at a log-out, while the Export window is open with the switch on: code 0, no crash file."""
import json, os, subprocess, sys, threading, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
project = Path(sys.argv[sys.argv.index("--project") + 1]).resolve()
rounds = int(sys.argv[sys.argv.index("--rounds") + 1]) if "--rounds" in sys.argv else 6
sys.path.insert(0, str(repo / "tools"))
os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)
os.environ["LYNX_FILE_DIALOG"] = "builtin"
import ui_monkey  # noqa: E402

SWITCH = "text:Render through the hardware in real time"
out.mkdir(parents=True, exist_ok=True)


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=60).stdout


def until(f, seconds, step=0.01):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


def windows():
    return {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}


class Watch(threading.Thread):
    """asks for the transport all the time: when it plays, and the longest wait for an answer"""

    def __init__(self):
        super().__init__(daemon=True)
        self.client, self.playing, self.at, self.since, self.worst, self.stop = ui_monkey.Client(disc), False, 0.0, 0.0, 0.0, False
        self.start()

    def run(self):
        while not self.stop:
            t = time.time()
            try:
                x = self.client.call("status", {})
                p, at = bool(x["playing"]), float(x["positionTicks"])
            except Exception:
                p, at = self.playing, self.at
            now = time.time()
            self.worst = max(self.worst, now - t)
            if p and (not self.playing or at < self.at):  # (it begins, or begins again from the song's start)
                self.since = now
            self.playing, self.at = p, at
            time.sleep(0.005)


sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
m = ui_monkey.Monkey(ui_monkey.parse())
(m.profile / "LYNX").mkdir(parents=True, exist_ok=True)
(m.profile / "LYNX/audio-device.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="JACK" audioOutputDeviceName="system"'
                                                 ' audioInputDeviceName="system" audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n')
disc = m.profile / "control/connection.json"


def edit(op, args):
    x = m.call("session.inspect")
    return m.call(op, {**args, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})


def control(target):
    r = m.call("ui.find", {"target": target}, timeout_ok=True)
    return r["control"] if isinstance(r, dict) and r.get("found") else None


def press(target):
    c = until(lambda: control(target), 10, 0.1)
    if not c:
        raise RuntimeError(f"no {target}; windows {list(windows().values())}")
    s, k = c["screen"], (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    sh("xdotool", "mousemove", int((s["x"] + s["width"] / 2) * k), int((s["y"] + s["height"] / 2) * k))
    time.sleep(0.1)
    sh("xdotool", "click", 1)


def memory(what):
    return next(int(x.split()[1]) / 1024 for x in Path(f"/proc/{m.proc.pid}/status").read_text().splitlines() if x.startswith(what))


mixer = json.loads(project.read_text())["mixer"]
free = min(range(len(mixer) - 1, 0, -1), key=lambda t: len(mixer[t].get("effects") or []))  # (the insert with the fewest effects: a big song has none without)


def begin():
    """a LYNX of its own for each round, with the project open and a hardware insert in it (0.1.35.1 crashes after its first cancelled real-time export); its main window"""
    if m.alive():
        m.proc.kill()
        m.proc.wait(20)
    disc.unlink(missing_ok=True)
    if not m.start(""):
        raise RuntimeError("LYNX did not start")
    m.call("ui.welcome", {"choice": "skip"})
    time.sleep(2)
    press("text:Don't send") if control("text:Don't send") else None
    press("text:Ignore") if control("text:Ignore") else None
    m.call("ui.open", {"file": str(project)})
    time.sleep(10)
    h = (m.call("effect.catalog", {"query": "Hardware insert"}) or {}).get("effects", [])
    done = edit("effect.load", {"mixerIndex": free, "effectId": h[0]["effectId"]})
    if not (isinstance(done, dict) and done.get("loaded")):
        raise RuntimeError(f"no hardware insert on insert {free}: {json.dumps(done)[:160]}")
    time.sleep(3)
    return next(i for i, t in windows().items() if "LYNX SHARE" in t)


results = []
for n in range(1, rounds + 1):  # (--rounds 0: only LYNX's end below)
    r, quick = {"round": n, "playing before": n % 2 == 0}, n % 3 == 0
    try:
        main = begin()
        sh("xdotool", "windowactivate", "--sync", main)
        c, k = control("panelmenu:playlist"), (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2 + 45) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k), "click", 1)
        time.sleep(0.4)
        if n % 2 == 0:
            m.call("ui.action", {"id": "transport.playStop"})
            time.sleep(1.5)
        Path(f"/proc/{m.proc.pid}/clear_refs").write_text("5")  # (the peak begins here)
        r["memory before, MB"] = round(memory("VmRSS"), 1)
        before = windows()
        sh("xdotool", "keydown", "ctrl", "keydown", "r")
        t = time.time()
        r["the window opens after s"] = round(time.time() - t, 3) if until(lambda: control(SWITCH), 20, 0.005) else None
        sh("xdotool", "keyup", "r", "keyup", "ctrl")
        w = Watch()
        time.sleep(0.5)
        press(SWITCH)
        clicked = time.time()
        if not quick:
            time.sleep(1)
        r["on"] = bool((control(SWITCH) or {}).get("on"))
        there = windows()
        press("text:Export...")
        box = until(lambda: next((i for i, x in windows().items() if i not in there and x and x != "menu"), None), 10, 0.1)
        if not box:
            raise RuntimeError(f"no file dialog: {windows()}")
        time.sleep(0.15 if quick else 0.8)
        g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in v)
        left, top, wide, high = (int(g[x]) for x in ("X", "Y", "WIDTH", "HEIGHT"))
        if not quick:
            sh("xdotool", "mousemove", left + wide * 6 // 10, top + high - 61, "click", 1, "key", "ctrl+a")
            sh("xdotool", "type", "--delay", "8", out / f"{label}-{n}.wav")
            sh("xdotool", "key", "Return")  # (goes to the folder)
            time.sleep(0.8)
            sh("import", "-window", "root", out / f"{label}-{n}.png")
        r["longest without an answer, the window open, s"] = round(w.worst, 3)
        w.since = w.worst = 0.0
        t = time.time()
        sh("xdotool", "key", "Return")
        r["Return came after the switch by s"] = round(t - clicked, 2)
        r["Return at once: it plays after s" if quick else "it plays after s"] = round(w.since - t, 3) if until(lambda: w.since > t, 60, 0.002) else None
        time.sleep(3)
        r["longest without an answer, the start, s"] = round(w.worst, 3)
        r["peak memory, MB"] = round(memory("VmHWM"), 1)
        r["title"] = next((x for x in windows().values() if x.startswith("Exporting")), None)
        w.stop = True
        sh("xdotool", "key", "Escape")  # (the export's box: Cancel)
        until(lambda: not any(x.startswith("Exporting") for x in windows().values()), 15, 0.1)
    except Exception as e:
        r["problem"] = f"{type(e).__name__}: {e}"
        sh("import", "-window", "root", out / f"{label}-{n}-problem.png")
        for _ in range(4):
            sh("xdotool", "key", "Escape")
            time.sleep(0.4)
    results.append(r)
    print(f"{label} {json.dumps(r)}", flush=True)
    time.sleep(1)
# the window is opened and closed again, the switch untouched
def cpu():
    a = Path(f"/proc/{m.proc.pid}/stat").read_text().rsplit(")", 1)[1].split()
    return (int(a[11]) + int(a[12])) / os.sysconf("SC_CLK_TCK")


for n in range(1, 5 if rounds else 1):
    r = {"round": f"window only {n}", "playing before": n % 2 == 0}
    try:
        main = begin()
        sh("xdotool", "windowactivate", "--sync", main)
        c, k = control("panelmenu:playlist"), (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2 + 45) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k), "click", 1)
        time.sleep(0.4)
        if n % 2 == 0:
            m.call("ui.action", {"id": "transport.playStop"})
        time.sleep(3)
        Path(f"/proc/{m.proc.pid}/clear_refs").write_text("5")
        r["memory before, MB"], used = round(memory("VmRSS"), 1), cpu()
        sh("xdotool", "key", "ctrl+r")
        if not until(lambda: control(SWITCH), 20, 0.05):
            raise RuntimeError("no Export window with the switch")
        time.sleep(4)
        r["on"] = bool((control(SWITCH) or {}).get("on"))
        sh("xdotool", "key", "Escape")
        r["the window is gone"] = bool(until(lambda: not control(SWITCH), 5, 0.05))
        time.sleep(4)
        how = "playing" if n % 2 == 0 else "stopped"
        r[f"window only, {how}: peak memory, MB"] = round(memory("VmHWM"), 1)
        r[f"window only, {how}: memory after, MB"] = round(memory("VmRSS"), 1)
        r[f"window only, {how}: processor, s"] = round(cpu() - used, 2)
        r["ends right"] = r["the window is gone"] and not r["on"]
    except Exception as e:
        r["problem"] = f"{type(e).__name__}: {e}"
        sh("import", "-window", "root", out / f"{label}-window{n}-problem.png")
    results.append(r)
    print(f"{label} {json.dumps(r)}", flush=True)
# LYNX ends while the Export window is open with the switch on (the units are made, the rack is held): by its own quit, and as the system ends it at a log-out
import signal  # noqa: E402
for how in ("quit", "log-out"):
    r = {"round": how}
    try:
        main = begin()
        sh("xdotool", "windowactivate", "--sync", main)
        c, k = control("panelmenu:playlist"), (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2 + 45) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k), "click", 1)
        time.sleep(0.4)
        sh("xdotool", "key", "ctrl+r")
        press(SWITCH)
        time.sleep(float(os.environ.get("HELD_S", "5")))
        r["on"] = bool((control(SWITCH) or {}).get("on"))
        t = time.time()
        if how == "quit":
            m.call("app.quit", {"discard": True}, timeout_ok=True)
        else:
            m.proc.send_signal(signal.SIGTERM)
        until(lambda: m.proc.poll() is not None, 60, 0.05)
        r["ended after s"], r["exit code"] = round(time.time() - t, 2) if m.proc.poll() is not None else None, m.proc.poll()
        r["crash files"] = [p.name for p in (m.profile / "LYNX").rglob("*") if p.name.startswith(("crash 2", "hang"))]
        r["ends right"] = r["on"] and r["exit code"] == 0 and r["ended after s"] <= 15 and not r["crash files"]
    except Exception as e:
        r["problem"] = f"{type(e).__name__}: {e}"
    results.append(r)
    print(f"{label} {json.dumps(r)}", flush=True)
(out / f"exportstart-{label}.json").write_text(json.dumps(results, indent=1))
if m.alive():
    m.proc.kill()
sys.exit(1 if any("problem" in r or r.get("ends right") is False or "ends right" not in r and (r.get("it plays after s") or r.get("Return at once: it plays after s")) is None for r in results) else 0)
