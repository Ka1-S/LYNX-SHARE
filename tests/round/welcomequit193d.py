#!/usr/bin/env python3
"""welcomequit193d.py <name> <app> <folder>: the first start's welcome card ("Where are you coming from?") and a user who wants
out (197d's Windows pictures, round 193d). A fresh profile, LYNX started as a user starts it (no --demo), the card up; then by
real X input (xdotool):
  altf4: Alt+F4                          -> LYNX ends (exit 0) within 15 s, no crash file
  close: a click on the window's close button (the title bar's right end, from the frame's extents) -> LYNX ends the same way
  esc:   Esc                             -> the card goes, LYNX runs on, the card counts as answered (onboarding.txt choice=skip)
  second (192d): without the card, Alt+F4 still quits once. The first start's card answered with Esc, then Alt+F4 (no change:
         exit 0); the second start (--demo only to make a change, tempo.set 97, and to see the question's Discard button):
         Alt+F4 -> one save question, LYNX still running; Esc -> the question goes, LYNX runs on, no second question; Alt+F4
         again -> the question; a real click on Discard -> exit 0. On X11 the window manager's close and the key's route
         could both fire: two questions, or a quit without one.
Writes <folder>/result.json and a picture per case."""
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

name, app, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
folder.mkdir(parents=True, exist_ok=True)
result = {"name": name, "cases": {}}


def run(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True)


def xdo(*a):
    return run("xdotool", *a).stdout.strip()


def start(case):
    d = folder / case
    for sub in ("home/.config", "profile", "tmp"):
        (d / sub).mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, HOME=str(d / "home"), XDG_CONFIG_HOME=str(d / "home/.config"), LYNX_PROFILE_DIR=str(d / "profile"), TMPDIR=str(d / "tmp"),
               LYNX_OFFLINE="1", LYNX_NO_FL="1")
    p = subprocess.Popen([app], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / f"{case}.log", "wb"), stderr=subprocess.STDOUT, cwd=str(d))
    time.sleep(28)
    run("import", "-window", "root", folder / f"{case}-1-card.png")
    trace = "".join(t.read_text(errors="replace") for t in (d / "profile").rglob("startup.log"))
    return p, d, "welcome card shown" in trace


def ended(p, seconds=15):
    for _ in range(seconds * 5):
        if p.poll() is not None:
            return p.returncode
        time.sleep(0.2)
    return None


def main_window():
    ids = [w for w in xdo("search", "--onlyvisible", "--name", "LYNX SHARE").split() if w]
    return ids[0] if ids else None


for case in ("altf4", "close", "esc"):
    p, d, card = start(case)
    row = {"cardShown": card}
    w = main_window()
    if w:
        xdo("windowactivate", "--sync", w)
        time.sleep(0.5)
    if case == "altf4":
        xdo("key", "alt+F4")
    elif case == "close" and w:
        # the frame's extents (left, right, top, bottom) from the window manager; the close button is the title bar's right end
        ext = run("xprop", "-id", w, "_NET_FRAME_EXTENTS").stdout
        m = re.search(r"=\s*(\d+),\s*(\d+),\s*(\d+),\s*(\d+)", ext)
        # (run 52463138858: xdotool's geometry of a reparented window was off by the frame, the click landed in LYNX's
        # toolbar) the client's absolute place from xwininfo; the close button sits in the frame's title bar above it
        info = run("xwininfo", "-id", w).stdout
        num = lambda label: int((re.search(label + r":\s*(-?\d+)", info) or [0, "0"])[1])  # noqa: E731
        ax, ay, width = num("Absolute upper-left X"), num("Absolute upper-left Y"), num("Width")
        top = int(m.group(3)) if m else 20
        right = int(m.group(2)) if m else 0
        x, y = ax + width + right - 10, ay - top // 2
        row["frame"] = {"client": [ax, ay, width], "extents": m.groups() if m else None}
        row["closeAt"] = [x, y]
        xdo("mousemove", x, y)
        time.sleep(0.4)
        xdo("click", 1)
    elif case == "esc":
        xdo("key", "Escape")
    time.sleep(2)
    run("import", "-window", "root", folder / f"{case}-2-after.png")
    rc = ended(p, 1 if case == "esc" else 15)
    row["exit"] = rc
    row["crashFiles"] = len(list((d / "profile").rglob("crash *.txt")))
    if case == "esc":
        onb = "".join(t.read_text(errors="replace") for t in (d / "profile").rglob("onboarding.txt"))
        row["running"] = p.poll() is None
        row["choice"] = (re.search(r"choice=(\S*)", onb) or [None, ""])[1]
        run("import", "-window", "root", folder / "esc-3-later.png")
    if p.poll() is None:
        p.terminate()
        try:
            p.wait(10)
        except Exception:
            p.kill()
    result["cases"][case] = row
    print(f"[{name}] {case}: {row}", flush=True)
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))


def client_for(d):
    import remote_control as rc
    for disc in (d / "profile/control/connection.json", d / "profile/LYNX/control/connection.json"):
        if disc.exists():
            try:
                c = rc.Client(disc)
                c.call("ui.window")
                return c
            except Exception:
                pass
    return None


def question(c):
    try:
        f = c.call("ui.find", {"target": "text:Discard"})
        return f.get("control") if isinstance(f, dict) and f.get("found") else None
    except Exception:
        return None


def windows_of(p):
    return [w for w in xdo("search", "--onlyvisible", "--pid", p.pid).split() if w]


row = {}
p, d, card = start("second")
row["cardShown"] = card
w = main_window()
if w:
    xdo("windowactivate", "--sync", w)
    time.sleep(0.5)
xdo("key", "Escape")
time.sleep(1.5)
xdo("key", "alt+F4")
row["noChangeExit"] = ended(p, 15)
if p.poll() is None:
    p.terminate()
    p.wait(10)
time.sleep(1)
env = dict(os.environ, HOME=str(d / "home"), XDG_CONFIG_HOME=str(d / "home/.config"), LYNX_PROFILE_DIR=str(d / "profile"), TMPDIR=str(d / "tmp"),
           LYNX_OFFLINE="1", LYNX_NO_FL="1")
p = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / "second-2.log", "wb"), stderr=subprocess.STDOUT, cwd=str(d))
c = None
for _ in range(240):
    c = client_for(d)
    if c or p.poll() is not None:
        break
    time.sleep(0.5)
row["remote"] = c is not None
if c:
    try:
        c.call("ui.welcome", {"choice": "skip"})  # (none should show: the card was answered at the first start)
    except Exception:
        pass
    time.sleep(1.5)
    try:
        i = c.call("session.inspect")
        c.call("tempo.set", {"bpm": 97, "expectedProjectId": i["project"]["id"], "expectedEpoch": i["controlEpoch"], "expectedRevision": i["revision"]}, write=True)
        row["changed"] = True
    except Exception as e:
        row["changed"] = repr(e)[:120]
    time.sleep(0.8)
    w = main_window()
    if w:
        xdo("windowactivate", "--sync", w)
        time.sleep(0.5)
    before = len(windows_of(p))
    xdo("key", "alt+F4")
    time.sleep(2.5)
    run("import", "-window", "root", folder / "second-1-question.png")
    row["alive1"] = p.poll() is None
    row["asked1"] = question(c) is not None if row["alive1"] else False
    row["windowsBefore"], row["windowsAsked"] = before, len(windows_of(p)) if row["alive1"] else 0
    xdo("key", "Escape")
    time.sleep(1.5)
    run("import", "-window", "root", folder / "second-2-cancelled.png")
    row["aliveAfterCancel"] = p.poll() is None
    row["askedAfterCancel"] = question(c) is not None if row["aliveAfterCancel"] else False
    if row["aliveAfterCancel"]:
        w = main_window()
        if w:
            xdo("windowactivate", "--sync", w)
            time.sleep(0.5)
        xdo("key", "alt+F4")
        time.sleep(2.5)
        q = question(c)
        row["asked2"] = q is not None
        if q:
            r = q["screen"]
            xdo("mousemove", r["x"] + r["width"] // 2, r["y"] + r["height"] // 2)
            time.sleep(0.4)
            xdo("click", 1)
        row["exit"] = ended(p, 15)
row["crashFiles"] = len(list((d / "profile").rglob("crash *.txt")))
if p.poll() is None:
    p.terminate()
    try:
        p.wait(10)
    except Exception:
        p.kill()
result["cases"]["second"] = row
print(f"[{name}] second: {row}", flush=True)
(folder / "result.json").write_text(json.dumps(result, indent=1))
