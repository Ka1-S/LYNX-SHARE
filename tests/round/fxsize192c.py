#!/usr/bin/env python3
"""fxsize192c.py <LYNX> <out folder>: the window of an effect as a user has it, under the window manager that runs: two effects on the Master, each opened
with a click in the Mixer and closed (Alt+F4); "Move down" in the slot's menu; each opened again where the other one was; the corner of one drawn with the
mouse, closed and opened; the project saved, the window drawn to another size after that, and the project opened again with File > Open's window: the
saved size has to come back, not the last one; then moved once more. The end: "own sizes" when each window kept its own. Nothing in LYNX is asked: 0.1.35.1 and this build are used alike."""
import ctypes, json, os, shutil, subprocess, sys, time
from pathlib import Path

app, out = sys.argv[1], Path(sys.argv[2]).resolve()
shutil.rmtree(out, ignore_errors=True)
(out / "profile/LYNX").mkdir(parents=True)
(out / "profile/LYNX/setup-done.txt").write_text("done\n")
(out / "profile/LYNX/onboarding.txt").write_text("choice=skip\npending=0\ntipsOff=1\n")
(out / "profile/LYNX/language.txt").write_text("en\n")
project = out / "effects.lynx"
# OLD=1: only this: a project as 0.1.35.1 saved it: Fruity Delay 3 in slot 1 with a size of its own remembered (whose, it does not say), Edison in slot 2,
# drawn with the mouse, closed, opened, LYNX started again. Prints each size: they have to be those of 0.1.35.1
old = os.environ.get("OLD") == "1"
json.dump({"format": "lynx-project", "version": 1, "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0, "mode": "song", "automations": [], "playlist": [],
           **({"windowPlaces": [["fx:0:0", 420, 260, 1030, 361, False]]} if old else {}),
           "channels": [{"name": "Kick", "instrument": "kick", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 1, "uid": "0000010000000001"}],
           "patterns": [{"name": "", "length": 3840, "notes": [], "uid": "0000010000000004"}],
           "mixer": [{"name": "Master", "volume": 0.8, "pan": 0.0, "effects": [{"kind": k, "on": True} for k in (("fruityDelay3", "edison") if old else ("fruityBalance", "fruityDelay3"))]},
                     {"name": "Insert 1", "volume": 0.8, "pan": 0.0, "effects": []}]}, open(project, "w"))
env = dict(os.environ, LYNX_OFFLINE="1", LYNX_DOCKED_PLUGINS="0", LYNX_PROFILE_DIR=str(out / "profile"), XDG_CONFIG_HOME=str(out / "config"), XDG_DATA_HOME=str(out / "data"))
env.pop("WAYLAND_DISPLAY", None)
# in a main window of 1689 x 950: the Master's strip, the names and arrows of its first two slots; "Move down" from the menu's lower edge
MASTER, NAMES, ARROW, MOVE_DOWN = (377, 635), ((1443, 644), (1443, 668)), (1393, 644), (65, 307)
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


def shot(n):
    subprocess.run(["import", "-window", "root", str(out / f"{n}.png")], check=False)


X = ctypes.CDLL("libX11.so.6")
X.XOpenDisplay.restype = ctypes.c_void_p
display = X.XOpenDisplay(None)
handler = ctypes.CFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p)(lambda *_: 0)  # (a window that closed meanwhile is no end)
X.XSetErrorHandler(handler)


def place(w):
    """x, y, width, height of the page itself on the screen (xdotool counts the title bar twice)"""
    d, i, u = ctypes.c_void_p(display), ctypes.c_int, ctypes.c_uint
    root, child, x, y, wide, high, border, depth = ctypes.c_ulong(), ctypes.c_ulong(), i(), i(), u(), u(), u(), u()
    b = ctypes.byref
    if not X.XGetGeometry(d, ctypes.c_ulong(int(w)), b(root), b(x), b(y), b(wide), b(high), b(border), b(depth)):
        return 0, 0, 0, 0
    X.XTranslateCoordinates(d, ctypes.c_ulong(int(w)), root, 0, 0, b(x), b(y), b(child))
    return x.value, y.value, wide.value, high.value


def allow_resize(w):
    """RESIZE_BIT=1: JUCE leaves "may be resized" out of Motif's hint, and openbox and Xfce obey it: set from outside for them"""
    if os.environ.get("RESIZE_BIT") != "1":
        return
    X.XInternAtom.restype = ctypes.c_ulong
    d, atom = ctypes.c_void_p(display), ctypes.c_ulong(X.XInternAtom(ctypes.c_void_p(display), b"_MOTIF_WM_HINTS", 0))
    bits = (ctypes.c_ulong * 5)(3, 4 | 8 | 16 | 32 | 2, 2 | 8 | 16 | 32 | 64 | 4, 0, 0)
    X.XChangeProperty(d, ctypes.c_ulong(int(w)), atom, atom, 32, 0, bits, 5); X.XSync(d, 0); time.sleep(0.6)


def named(what, wide=100):
    for w in told("search", "--onlyvisible", "--name", what).split():
        r = place(w)
        if r[2] > wide:
            return (w, *r)
    return None


def click(x, y):
    told("mousemove", x, y); time.sleep(0.5); told("click", 1); time.sleep(1.2)


def on_main(at):
    _, x, y, _, _ = named("LYNX SHARE - effects")
    click(x + at[0], y + at[1])


def opened(slot, effect, picture, draw=None):
    """a click on the slot's name; the size of the window that came, before the corner is drawn by `draw`"""
    on_main(NAMES[slot])
    title = f"^{effect} - Master .slot {slot + 1}"
    if not until(lambda: named(title)):
        shot(picture); print(f"FAIL {effect} did not open in slot {slot + 1}"); sys.exit(2)
    time.sleep(2.5)
    w, x, y, wide, high = named(title); shot(picture); size = (wide, high)
    if draw:
        allow_resize(w); _, x, y, wide, high = named(title)
        told("mousemove", x + wide - 6, y + high + 3); time.sleep(0.4); told("mousedown", 1); time.sleep(0.2)
        for k in range(1, 17):
            told("mousemove", x + wide - 6 + draw[0] * k // 16, y + high + 3 + draw[1] * k // 16); time.sleep(0.04)
        told("mouseup", 1); time.sleep(2)
        _, _, _, wide, high = named(title); shot(picture + "-drawn")
        if (wide, high) == size:
            print("FAIL the corner could not be drawn"); sys.exit(2)
        size = (wide, high)
    told("mousemove", 1919, 1079)
    told("keydown", "alt"); time.sleep(0.2); told("key", 70); time.sleep(0.5); told("keyup", "alt")  # (F4. Alt let go at once: LYNX kept it as pressed, 12-27)
    if not until(lambda: not named(title)):
        print(f"FAIL {effect} did not close"); sys.exit(2)
    time.sleep(0.8)
    return size


def check(what, now, wanted):
    ok = now == wanted
    print(("ok   " if ok else "FAIL ") + f"{what}: {now[0]} x {now[1]}" + ("" if ok else f" for {wanted[0]} x {wanted[1]}"), flush=True)
    if not ok:
        bad.append(what)


def move_first_down(picture):
    on_main(ARROW)
    menu = until(lambda: named("^menu$"), 5)
    if not menu:
        shot(picture + "-no-menu"); print("FAIL the slot's menu did not open"); sys.exit(2)
    shot(picture); click(menu[1] + MOVE_DOWN[0], menu[2] + menu[4] - MOVE_DOWN[1])


def save():
    before = project.stat().st_mtime_ns; main = named("LYNX SHARE - effects")[0]
    told("windowactivate", "--sync", main); time.sleep(0.5); told("key", "ctrl+s")
    if not until(lambda: project.stat().st_mtime_ns != before, 15):
        shot("8-not-saved"); print("FAIL the project was not saved"); sys.exit(2)
    time.sleep(1.5)


def open_again():
    """Ctrl+O, the file's name typed into the window, Enter"""
    told("windowactivate", "--sync", named("LYNX SHARE - effects")[0]); time.sleep(0.5); told("key", "ctrl+o"); box = until(lambda: named("^Open project$"), 10)
    if not box:
        shot("8-no-box"); print("FAIL File > Open's window did not open"); sys.exit(2)
    time.sleep(0.8); _, x, y, wide, high = named("^Open project$"); click(x + wide // 2, y + high - 63)
    told("type", "--delay", 60, project.name); time.sleep(0.8); shot("8-open"); told("key", "Return")
    if not until(lambda: not named("^Open project$"), 10):
        shot("8-still"); print("FAIL the file was not opened"); sys.exit(2)
    time.sleep(6); on_main(MASTER); shot("9-opened")


log = open(out / "lynx.txt", "w")
lynx = subprocess.Popen([app, str(project)], env=env, stdout=log, stderr=log)
try:
    if not until(lambda: named("LYNX SHARE - effects", 800), 60):
        print("FAIL LYNX did not open"); sys.exit(2)
    time.sleep(8)
    told("key", 75); time.sleep(1.5)  # (F9, the Mixer; by its name xdotool holds Alt with it)
    on_main(MASTER)
    if old:
        print("old: Fruity Delay 3 with 1030 x 361 remembered opens at %d x %d" % opened(0, "Fruity Delay 3", "old-delay"), flush=True)
        print("old: Edison opens at %d x %d" % opened(1, "Edison", "old-edison"), flush=True)
        print("old: Edison drawn to %d x %d" % opened(1, "Edison", "old-edison-2", draw=(120, 70)), flush=True)
        print("old: Edison opened again at %d x %d" % opened(1, "Edison", "old-edison-3"), flush=True)
        save(); told("windowactivate", "--sync", named("LYNX SHARE - effects")[0]); time.sleep(0.5)  # (closed as a user does: ended from outside, it asks about that at the next start)
        told("keydown", "alt"); time.sleep(0.2); told("key", 70); time.sleep(0.5); told("keyup", "alt"); lynx.wait(120)
        lynx = subprocess.Popen([app, str(project)], env=env, stdout=log, stderr=log)
        until(lambda: named("LYNX SHARE - effects", 800), 60); time.sleep(8); on_main(MASTER)
        print("old: LYNX started again: Fruity Delay 3 at %d x %d" % opened(0, "Fruity Delay 3", "old-delay-4"), flush=True)
        print("old: LYNX started again: Edison at %d x %d" % opened(1, "Edison", "old-edison-4"), flush=True)
        sys.exit(0)
    delay, balance = opened(1, "Fruity Delay 3", "1-delay-alone"), opened(0, "Fruity Balance", "2-balance-alone")
    print(f"     alone: Fruity Balance {balance[0]} x {balance[1]}, Fruity Delay 3 {delay[0]} x {delay[1]}", flush=True)
    if delay == balance:
        print("FAIL both have one size: nothing can be told"); sys.exit(2)
    move_first_down("3-menu")
    check("Fruity Delay 3, moved to where Fruity Balance was", opened(0, "Fruity Delay 3", "4-delay-moved"), delay)
    check("Fruity Balance, moved to where Fruity Delay 3 was", opened(1, "Fruity Balance", "5-balance-moved"), balance)
    drawn = opened(0, "Fruity Delay 3", "6-delay", draw=(90, 60))
    print(f"     drawn by hand to {drawn[0]} x {drawn[1]}", flush=True)
    for k in range(3):
        check(f"Fruity Delay 3 drawn by hand, opening {k + 1}", opened(0, "Fruity Delay 3", f"7-again-{k + 1}"), drawn)
    save()
    later = opened(0, "Fruity Delay 3", "8-later", draw=(-120, -40))
    print(f"     drawn to {later[0]} x {later[1]} after saving: not to come back", flush=True)
    open_again()
    check("saved and opened again: Fruity Delay 3 as it was saved", opened(0, "Fruity Delay 3", "9-delay"), drawn)
    check("saved and opened again: Fruity Balance", opened(1, "Fruity Balance", "9-balance"), balance)
    save(); open_again(); move_first_down("10-menu")
    check("... then moved: Fruity Balance where the drawn window was", opened(0, "Fruity Balance", "10-balance"), balance)
    check("... then moved: Fruity Delay 3 where Fruity Balance was", opened(1, "Fruity Delay 3", "10-delay"), delay)
    if os.environ.get("SWITCH") == "1":  # "Remember drawn plugin window sizes" off: the usual size each time; nothing drawn meanwhile is in the project
        from extras192c import switch
        flip = lambda on: switch("click", on, out, told, until, named, shot, named("LYNX SHARE - effects")[0])
        flip(False)
        larger = opened(1, "Fruity Delay 3", "11-off", draw=(100, 50)); print(f"     switch off, drawn to {larger[0]} x {larger[1]}", flush=True)
        check("switch off: Fruity Delay 3 opened again at its usual size", opened(1, "Fruity Delay 3", "11-off-again"), delay)
        save(); open_again()
        check("... out of the project too", opened(1, "Fruity Delay 3", "11-off-project"), delay)
        flip(True); open_again()
        check("switch on again: not as it was drawn meanwhile", opened(1, "Fruity Delay 3", "11-on"), delay)
        larger = opened(1, "Fruity Delay 3", "12-on", draw=(70, 40))
        check("... and a size drawn now stays", opened(1, "Fruity Delay 3", "12-on-again"), larger)
finally:
    lynx.terminate()
    try:
        lynx.wait(90)
    except subprocess.TimeoutExpired:
        lynx.kill(); print("LYNX did not end by itself in 90 s")
print("own sizes" if not bad else "ANOTHER EFFECT'S SIZE: " + "; ".join(bad))
sys.exit(1 if bad else 0)
