#!/usr/bin/env python3
"""header192c.py <LYNX> <out folder>: the header of a narrow effect window as a user has it: Fruity Balance and Filter opened with a click in the Mixer at
their own size. LYNX's mark has to be at the header's left, and a click on A→B has to copy the setting: saved, the project then has the other one
("abOther"). Pocket Gate: no empty row between its card and the help line. Nothing in LYNX is asked: 0.1.35.1 and this build are used alike."""
import ctypes, json, os, shutil, subprocess, sys, time
from pathlib import Path
from PIL import Image

app, out = sys.argv[1], Path(sys.argv[2]).resolve()
shutil.rmtree(out, ignore_errors=True)
(out / "profile/LYNX").mkdir(parents=True)
(out / "config").mkdir(); (out / "data").mkdir()
(out / "profile/LYNX/setup-done.txt").write_text("done\n")
(out / "profile/LYNX/onboarding.txt").write_text("choice=skip\npending=0\ntipsOff=1\n")
(out / "profile/LYNX/language.txt").write_text("en\n")
project = out / "header.lynx"
EFFECTS = (("fruityBalance", "Fruity Balance"), ("filter", "Filter"), ("pocketGate", "Pocket Gate"))
# OLD=1: only this: a project as 0.1.35.1 saved it, Pocket Gate's window remembered with its old height; its size and a picture
old = os.environ.get("OLD") == "1"
json.dump({**({"windowPlaces": [["fx:0:2", 420, 260, 674, 314, False]]} if old else {}), "format": "lynx-project", "version": 1, "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0, "mode": "song", "automations": [], "playlist": [],
           "channels": [{"name": "Kick", "instrument": "kick", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 1, "uid": "0000010000000001"}],
           "patterns": [{"name": "", "length": 3840, "notes": [], "uid": "0000010000000004"}],
           "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "effects": [{"kind": k, "on": True} for k, _ in EFFECTS]},
                     {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "effects": []}]}, open(project, "w"))
env = dict(os.environ, LYNX_OFFLINE="1", LYNX_DOCKED_PLUGINS="0", LYNX_PROFILE_DIR=str(out / "profile"), XDG_CONFIG_HOME=str(out / "config"), XDG_DATA_HOME=str(out / "data"))
env.pop("WAYLAND_DISPLAY", None)
MASTER, NAME = (377, 635), (1443, 644)  # (in a main window of 1689 x 950: the Master's strip, the first slot's name; 24 px a slot)
bad = []


def told(*a):
    return subprocess.run(["xdotool", *map(str, a)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout


def until(what, seconds=20):
    end = time.time() + seconds
    while time.time() < end:
        r = what()
        if r:
            return r
        time.sleep(0.2)
    return None


X = ctypes.CDLL("libX11.so.6")
X.XOpenDisplay.restype = ctypes.c_void_p
display = X.XOpenDisplay(None)
handler = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)(lambda *_: 0)
X.XSetErrorHandler(handler)


def place(w):
    d, i, u, b = ctypes.c_void_p(display), ctypes.c_int, ctypes.c_uint, ctypes.byref
    root, child, x, y, wide, high, border, depth = ctypes.c_ulong(), ctypes.c_ulong(), i(), i(), u(), u(), u(), u()
    if not X.XGetGeometry(d, ctypes.c_ulong(int(w)), b(root), b(x), b(y), b(wide), b(high), b(border), b(depth)):
        return 0, 0, 0, 0
    X.XTranslateCoordinates(d, ctypes.c_ulong(int(w)), root, 0, 0, b(x), b(y), b(child))
    return x.value, y.value, wide.value, high.value


def named(what, wide=100):
    for w in told("search", "--onlyvisible", "--name", what).split():
        r = place(w)
        if r[2] > wide:
            return (w, *r)
    return None


def click(x, y):
    told("mousemove", x, y); time.sleep(0.5); told("click", 1); time.sleep(1.2)


def picture(name, x, y, wide, high):
    subprocess.run(["import", "-window", "root", str(out / f"{name}.png")], check=False)
    p = Image.open(out / f"{name}.png").convert("RGB").crop((x, y, x + wide, y + high)); p.save(out / f"{name}-window.png")
    return p


def check(what, ok, detail):
    print(("ok   " if ok else "FAIL ") + f"{what}  [{detail}]", flush=True)
    if not ok:
        bad.append(what)


def open_slot(k):
    main = named("LYNX SHARE - header"); click(main[1] + NAME[0], main[2] + NAME[1] + 24 * k)
    title = f"^{EFFECTS[k][1]} - Master .slot {k + 1}"
    if not until(lambda: named(title)):
        subprocess.run(["import", "-window", "root", str(out / "not-open.png")]); print(f"FAIL {EFFECTS[k][1]} did not open"); sys.exit(2)
    time.sleep(2.5); told("mousemove", 1919, 1079); time.sleep(0.6)
    return named(title)


def close_it(w):
    told("windowactivate", "--sync", w); time.sleep(0.3); told("keydown", "alt"); time.sleep(0.2); told("key", 70); time.sleep(0.5); told("keyup", "alt"); time.sleep(1.5)


log = open(out / "lynx.txt", "w")
lynx = subprocess.Popen([app, str(project)], env=env, stdout=log, stderr=log)
try:
    if not until(lambda: named("LYNX SHARE - header", 800), 60):
        print("FAIL LYNX did not open"); sys.exit(2)
    time.sleep(8)
    told("key", 75); time.sleep(1.5)  # (F9, the Mixer)
    main = named("LYNX SHARE - header"); click(main[1] + MASTER[0], main[2] + MASTER[1])
    if old:
        w, x, y, wide, high = open_slot(2); picture("old-Pocket-Gate", x, y, wide, high)
        print(f"old: Pocket Gate remembered at 674 x 314 opens at {wide} x {high}", flush=True); close_it(w); sys.exit(0)
    for k in (0, 1):
        w, x, y, wide, high = open_slot(k)
        p = picture(EFFECTS[k][1].replace(" ", "-"), x, y, wide, high)
        red = sum(r > 140 and r > 2.5 * g and r > 1.8 * b for r, g, b in p.crop((18, 0, 42, 28)).getdata())
        check(f"{EFFECTS[k][1]} at {wide} x {high}: LYNX's mark in the header", red >= 40, f"{red} red pixels")
        # A→B: right of B, left of the preset box, which is 30 px wide there (Filter: its width as an argument)
        box = 30 if k == 0 else int(os.environ.get("FILTER_BOX", "160"))
        click(x + wide - 51 - box, y + 14); picture(EFFECTS[k][1].replace(" ", "-") + "-clicked", x, y, wide, high); close_it(w)
    w, x, y, wide, high = open_slot(2); p = picture("Pocket-Gate", x, y, wide, high)
    # from the card's lower edge (its orange line) to the window's: the help line's 18 px and the card's margin
    edge = max(r for r in range(high) if sum(a > 180 and 70 < b < 160 and c < 120 for a, b, c in (p.getpixel((q, r)) for q in range(wide // 4, wide // 2, 4))) > 20)
    check(f"Pocket Gate at {wide} x {high}: nothing empty between its card and the help line", high - edge <= 36, f"{high - edge} px below the card")
    close_it(w)
    before = project.stat().st_mtime_ns
    told("windowactivate", "--sync", named("LYNX SHARE - header")[0]); time.sleep(0.5); told("key", "ctrl+s")
    if not until(lambda: project.stat().st_mtime_ns != before, 120):
        print("FAIL the project was not saved"); sys.exit(2)
    time.sleep(1.5); saved = json.load(open(project))["mixer"][0]["effects"]
    for k in (0, 1):
        check(f"{EFFECTS[k][1]}: a click on A→B gave B this setting", bool(saved[k].get("abOther")), "other setting " + ("saved" if saved[k].get("abOther") else "none"))
finally:
    lynx.terminate()
    try:
        lynx.wait(90)
    except subprocess.TimeoutExpired:
        lynx.kill(); print("LYNX did not end by itself in 90 s")
print("all ok" if not bad else "FAILED: " + "; ".join(bad))
sys.exit(1 if bad else 0)
