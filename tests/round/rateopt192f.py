#!/usr/bin/env python3
"""Round 192f (Q73): Settings > Project > "Same sound at every sample rate", switched on by real input and saved.
    rateopt192f.py <shots folder> <song.lynx>     LYNX runs already with the song (first argument)
Options > Project settings (real clicks), the switch (scrolled to by the mouse wheel and clicked), Escape, Ctrl+S; then the
saved file must hold "sameSoundAtEveryRate": true. --demo only reads where the controls are. "ok" / "FAIL" lines, exit 1 with
a FAIL."""
import json, shutil, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

bad = 0


def main(shots, song):
    import remote_control as rc
    shots, song = Path(shots), Path(song)
    shots.mkdir(parents=True, exist_ok=True)

    def call(op, _tries=12, **args):
        last = None
        for _ in range(_tries):
            try:
                return rc.Client(rc.default_discovery()).call(op, args)
            except Exception as e:
                last = e; time.sleep(0.5)
        return {"error": repr(last)}

    def check(what, good, detail=""):
        global bad
        print(("ok   " if good else "FAIL ") + what + (f"  ({detail})" if detail != "" else ""), flush=True)
        bad += not good
        return good

    def shot(name):
        time.sleep(0.3)
        if shutil.which("import"):
            subprocess.run(["import", "-window", "root", str(shots / (name + ".png"))], stdin=subprocess.DEVNULL, check=False)
        elif shutil.which("xwd") and shutil.which("ffmpeg"):
            subprocess.run(["xwd", "-root", "-silent", "-out", str(shots / (name + ".xwd"))], check=False)
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(shots / (name + ".xwd")), str(shots / (name + ".png"))], check=False)

    xdo = lambda *a: subprocess.run(["xdotool", *map(str, a)], check=True, timeout=20)

    def find(target_id, tries=2):
        f = call("ui.find", tries, target=target_id)
        return f.get("control") if isinstance(f, dict) and f.get("found") else None

    def wait_for(target_id, seconds=15):
        for _ in range(int(seconds * 2)):
            c = find(target_id, 1)
            if c:
                return c
            time.sleep(0.5)
        return None

    def centre(control):
        r = control["screen"]
        return r["x"] + r["width"] // 2, r["y"] + r["height"] // 2

    def click(control):
        x, y = centre(control)
        xdo("mousemove", x, y); time.sleep(0.3); xdo("click", 1); time.sleep(0.8)

    call("status", 120)
    time.sleep(2)
    call("ui.welcome", choice="skip"); time.sleep(1.5)
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^LYNX SHARE"], capture_output=True, text=True, timeout=20).stdout.split()
    if ids:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids[-1]], check=False, timeout=20); time.sleep(0.8)
    options = find("menu:Options")
    if not check("the menu bar has Options", options is not None):
        return
    click(options)
    item = wait_for("menu:Project settings (tempo, time signature)...", 5)
    if not check("Options has Project settings", item is not None):
        return
    click(item)
    window = wait_for("settings", 10)
    if not check("Settings opens", window is not None):
        return
    time.sleep(1)
    switch = find("text:Same sound at every sample rate (LYNX)", 3)
    if not check("Settings > Project has \"Same sound at every sample rate (LYNX)\"", switch is not None):
        shot("rateopt-1-settings")
        return
    # scrolled into view by the mouse wheel over the page
    win = window["screen"]
    for _ in range(30):
        s = switch["screen"]
        # (in the page's view: below the tabs, above the window's find bar at its foot)
        if s["y"] >= win["y"] + 90 and s["y"] + s["height"] <= win["y"] + win["height"] - 90:
            break
        xdo("mousemove", win["x"] + 30, win["y"] + win["height"] // 2)  # (the page's left margin: no slider there takes the wheel)
        xdo("click", 5 if s["y"] + s["height"] > win["y"] + win["height"] - 90 else 4); time.sleep(0.3)
        switch = find("text:Same sound at every sample rate (LYNX)", 2) or switch
    shot("rateopt-1-settings")
    print(f"     the switch at {switch['screen']}, the window at {win}")
    x, y = centre(switch)
    xdo("mousemove", switch["screen"]["x"] + 12, y); time.sleep(0.3); xdo("click", 1); time.sleep(1.0)
    shot("rateopt-2-switched")
    ticked = (find("text:Same sound at every sample rate (LYNX)", 2) or {}).get("state")
    print(f"     the switch after the click: {ticked}")
    xdo("key", "Escape"); time.sleep(1.0)
    if ids:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids[-1]], check=False, timeout=20); time.sleep(0.5)
    before = song.stat().st_mtime
    xdo("key", "ctrl+s")
    for _ in range(30):
        time.sleep(0.5)
        if song.stat().st_mtime != before:
            break
    time.sleep(1.0)
    try:
        saved = json.loads(song.read_text())
    except Exception as e:
        saved = {}
        print(f"     the saved file does not read: {e!r}")
    check("the saved project holds the switch (\"sameSoundAtEveryRate\": true)", saved.get("sameSoundAtEveryRate") is True,
          saved.get("sameSoundAtEveryRate"))


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
    sys.exit(1 if bad else 0)
