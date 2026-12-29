#!/usr/bin/env python3
"""Round 192f (#577): the Export window offers no rate above 192 kHz, by real input in LYNX's own window (--demo only reads).
    norates192f.py <shots folder> <saved>    LYNX runs already; saved = "fresh" (no saved settings) or "384" (export-settings.txt
                                              saved with 384 kHz, as a build that offered it left them)
Ctrl+R (File > Export > Wave file) is a key press of the X server; the rate box is opened by a real click of the X server at the
place the window shows it. The open list and the box's text are read back through --demo's ui.find (it reads, it clicks nothing).
"ok" / "FAIL" lines, exit 1 with a FAIL."""
import os, shutil, subprocess, sys, time
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

bad = 0


def main(shots, saved):
    import remote_control as rc
    shots = Path(shots); shots.mkdir(parents=True, exist_ok=True)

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
        out = str(shots / (name + ".png"))
        if shutil.which("import"):
            subprocess.run(["import", "-window", "root", out], stdin=subprocess.DEVNULL, check=False)

    xdo = lambda *a: subprocess.run(["xdotool", *map(str, a)], check=True, timeout=20)

    def find(target, tries=2):
        f = call("ui.find", tries, target=target)
        return f.get("control") if isinstance(f, dict) and f.get("found") else None

    call("status", 120)
    call("ui.welcome", choice="skip"); time.sleep(1.5)
    window = call("ui.window").get("screen")
    check("LYNX's main window is there", isinstance(window, dict), window)
    if not isinstance(window, dict):
        return
    # the main window gets the keys from the window manager (as a click on its task bar entry), then Ctrl+R
    ids = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "^LYNX SHARE"], capture_output=True, text=True, timeout=20).stdout.split()
    if ids:
        subprocess.run(["xdotool", "windowactivate", "--sync", ids[-1]], check=False, timeout=20); time.sleep(0.8)
    xdo("key", "ctrl+r")
    panel = None
    for _ in range(30):
        time.sleep(0.5)
        panel = find("export.window", 1)
        if panel:
            break
    shot(f"{saved}-1-window")
    if not check("Ctrl+R opens the Export window", panel is not None):
        return
    box = find("row:Sample rate")
    if not check("the window has its Sample rate box", box is not None and box.get("kind") == "combo", box):
        return
    shown = box.get("text", "")
    print(f"     the box shows {shown!r}")
    if saved == "384":
        check("settings saved with 384 kHz open at 192 kHz (the highest rate the window offers)", shown == "192000 Hz", shown)
    else:
        check("a fresh profile opens at 44.1 kHz", shown == "44100 Hz", shown)
    r = box["screen"]
    xdo("mousemove", r["x"] + r["width"] // 2, r["y"] + r["height"] // 2); time.sleep(0.3); xdo("click", 1); time.sleep(1.2)
    shot(f"{saved}-2-rates")
    listed = {rate: find(f"menu:{rate} Hz", 1) is not None for rate in (44100, 96000, 176400, 192000, 352800, 384000)}
    print("     the open list: " + ", ".join(f"{k} {'yes' if v else 'no'}" for k, v in listed.items()))
    check("the click opens the list (44100 and 192000 Hz in it)", listed[44100] and listed[192000], listed)
    check("no 352800 Hz in the list", not listed[352800])
    check("no 384000 Hz in the list", not listed[384000])
    xdo("key", "Escape"); time.sleep(0.5)
    call("ui.menus", close=True); time.sleep(0.3)
    cancel = find("export.cancel")
    if cancel:
        c = cancel["screen"]; xdo("mousemove", c["x"] + c["width"] // 2, c["y"] + c["height"] // 2); time.sleep(0.2); xdo("click", 1); time.sleep(1.0)
    check("Cancel closes the window", find("export.window", 1) is None)
    shot(f"{saved}-3-closed")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
    sys.exit(1 if bad else 0)
