#!/usr/bin/env python3
"""setwheel193d.py <name> <app> <folder>: where the mouse wheel scrolls Settings' pages (round 193d; a Mac run showed the
General page standing still under a real wheel at its middle, and scrolling at its left margin).

Set-up: a fresh profile of a user who has answered the first start (files). Real X input from outside LYNX (xdotool): Ctrl+,
opens Settings; then, for each point of a grid over the page, the page is brought back to its top (Home on the page? no: the
wheel up, ten turns, at the left margin), the mouse put on the point and the wheel turned down three times (button 5). The
page moved or not: the place of the "Layout style" row (ui.find, a read) before and after. Writes <folder>/result.json with
the grid, and a picture of the page with every point marked (green moved, red stood still)."""
import json
import os
from pathlib import Path
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))
from remote_control import Client  # noqa: E402

from PIL import Image, ImageDraw  # noqa: E402

name, app, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
folder.mkdir(parents=True, exist_ok=True)
result = {"name": name, "points": [], "errors": []}


def say(*parts):
    print(f"[{name}] " + " ".join(str(p) for p in parts), flush=True)


def run(*args):
    return subprocess.run([str(a) for a in args], capture_output=True, text=True)


def xdo(*args):
    return run("xdotool", *args).stdout.strip()


profile = folder / "profile"
settings = profile / "LYNX"
settings.mkdir(parents=True, exist_ok=True)
(folder / "home/.config").mkdir(parents=True, exist_ok=True)
(settings / "setup-done.txt").write_text("")
(settings / "onboarding.txt").write_text("choice=skip\npending=0\n")
(settings / "updates.txt").write_text("automatic=0\n")
(settings / "ui-options.txt").write_text("startPage=0\n")
discovery = profile / "control/connection.json"
env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), HOME=str(folder / "home"), XDG_CONFIG_HOME=str(folder / "home/.config"),
           LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(discovery), LYNX_OFFLINE="1", LYNX_NO_FL="1")
proc = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / "app.log", "wb"),
                        stderr=subprocess.STDOUT, cwd=str(folder))
client = None


def place(target):
    a = client.call("ui.find", {"target": target})
    return (a.get("control") or {}).get("screen") if a.get("found", True) else None


try:
    deadline = time.time() + 120
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f"LYNX ended at the start (exit {proc.returncode})")
        if discovery.exists():
            try:
                client = Client(discovery)
                client.call("ui.window")
                break
            except Exception:
                client = None
        time.sleep(0.5)
    if client is None:
        raise RuntimeError("no Remote Control answer in 120 s")
    time.sleep(3)
    try:
        client.call("ui.welcome", {"choice": "skip"})
    except Exception as e:
        say("ui.welcome:", e)
    for w in xdo("search", "--onlyvisible", "--name", "LYNX SHARE").split()[:1]:
        xdo("windowactivate", "--sync", w)  # (the main window has the keyboard, as after a click on its title)
    time.sleep(0.5)
    xdo("key", "ctrl+comma")
    time.sleep(3)
    s = place("settings")
    if not s:
        raise RuntimeError("Settings did not open with Ctrl+,")
    say("Settings at", s)
    anchor = "text:Layout style"
    a0 = place(anchor)
    if not a0:
        raise RuntimeError("no 'Layout style' row on the page Settings opened with")
    margin = (s["x"] + 30, s["y"] + s["height"] // 2)

    def top():
        xdo("mousemove", *margin)
        time.sleep(0.2)
        for _ in range(12):
            xdo("click", 4)
        time.sleep(0.6)

    # the page's area: below the tabs (about 40 px), above the search bar (about 50 px); 7 columns x 8 rows
    x0, x1 = s["x"] + 20, s["x"] + s["width"] - 30
    y0, y1 = s["y"] + 70, s["y"] + s["height"] - 70
    for j in range(8):
        for i in range(7):
            x = x0 + (x1 - x0) * i // 6
            y = y0 + (y1 - y0) * j // 7
            top()
            before = place(anchor)
            xdo("mousemove", x, y)
            time.sleep(0.3)
            for _ in range(3):
                xdo("click", 5)
            time.sleep(0.6)
            after = place(anchor)
            moved = bool(before and after and before["y"] != after["y"])
            result["points"].append({"x": x, "y": y, "moved": moved, "by": (before["y"] - after["y"]) if before and after else None})
    pic = folder / "page.png"
    top()
    run("import", "-window", "root", pic)
    img = Image.open(pic).convert("RGB")
    d = ImageDraw.Draw(img)
    for p in result["points"]:
        c = (40, 200, 80) if p["moved"] else (230, 40, 40)
        d.ellipse((p["x"] - 6, p["y"] - 6, p["x"] + 6, p["y"] + 6), outline=c, width=3)
    img.save(folder / "page-marked.png")
    still = [p for p in result["points"] if not p["moved"]]
    say(f"{len(result['points']) - len(still)} of {len(result['points'])} points scroll the page; still at {[(p['x'], p['y']) for p in still]}")
except Exception as e:
    result["errors"].append(repr(e))
    say("error:", repr(e))
finally:
    (folder / "result.json").write_text(json.dumps(result, indent=1))
    proc.terminate()
    try:
        proc.wait(10)
    except Exception:
        proc.kill()
