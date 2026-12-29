#!/usr/bin/env python3
"""welcomequit193d.py <name> <app> <folder>: the first start's welcome card ("Where are you coming from?") and a user who wants
out (197d's Windows pictures, round 193d). A fresh profile, LYNX started as a user starts it (no --demo), the card up; then by
real X input (xdotool):
  altf4: Alt+F4                          -> LYNX ends (exit 0) within 15 s, no crash file
  close: a click on the window's close button (the title bar's right end, from the frame's extents) -> LYNX ends the same way
  esc:   Esc                             -> the card goes, LYNX runs on, the card counts as answered (onboarding.txt choice=skip)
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
               LYNX_OFFLINE="1", LYNX_NO_FL="1", LYNX_KEY_TRACE=str(folder / f"{case}-keys.txt"))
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
        g = dict(l.split("=", 1) for l in run("xdotool", "getwindowgeometry", "--shell", w).stdout.splitlines() if "=" in l)
        top = int(m.group(3)) if m else 20
        x, y = int(g["X"]) + int(g["WIDTH"]) - 10, int(g["Y"]) - top // 2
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
    kt = folder / f"{case}-keys.txt"
    row["keyTrace"] = kt.read_text(errors="replace").splitlines()[-12:] if kt.exists() else ["(no trace: this build does not write one)"]
    result["cases"][case] = row
    print(f"[{name}] {case}: {row}", flush=True)
(folder / "result.json").write_text(json.dumps(result, indent=1))
