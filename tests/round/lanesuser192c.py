#!/usr/bin/env python3
"""lanesuser192c.py <LYNX> <out folder>: the Piano roll's clip lane as a user has it: the real program with a window manager, the mouse and the
keys of the X server (xdotool). Nothing in LYNX is asked; places are counted from the main window. After each step the project is saved with Ctrl+S,
rendered by the same program, and the level of every kick is measured: what is drawn in the lane has to be what is heard.
ALT_TAKEN=1: the window manager keeps Alt + the mouse for itself (openbox as it comes, KDE): only how a point is deleted then."""
import ctypes, json, os, shutil, struct, subprocess, sys, time
from pathlib import Path

app, out = sys.argv[1], Path(sys.argv[2]).resolve()
shutil.rmtree(out, ignore_errors=True)
(out / "profile/LYNX").mkdir(parents=True)
(out / "profile/LYNX/setup-done.txt").write_text("done\n")
(out / "profile/LYNX/onboarding.txt").write_text("choice=skip\npending=0\ntipsOff=1\n")
(out / "profile/LYNX/language.txt").write_text("en\n")
PPQ, BEATS = 960, 8
project = out / "lanes.lynx"
bad = []
# in a main window of 1690 x 950 (pictures 0-roll and 1-chooser): the grid's left edge, the lane's floor, the width of the pattern's
# eight beats and the height from 0 to 1; the lane's chooser; its entry "Kick volume"; "Delete" in a point's menu, from the menu's corner
ROLL, CHOOSER, ENTRY, DELETE = (368, 527, 1273, 55), (335, 480), (361, 837), (40, 40)


def check(what, ok, told=""):
    print(("ok   " if ok else "FAIL ") + what + (f"  [{told}]" if told else ""), flush=True)
    if not ok:
        bad.append(what)


def uid(i):
    return "%016x" % (0x10000000000 + i)


def write_project():
    kick = {"instrument": "kick", "mixer": 0, "muted": False, "name": "Kick", "pan": 0.0, "uid": uid(1), "volume": 0.6}
    level = lambda points: [[t, v, 0.0] for t, v in points]
    json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "mode": "song", "currentPattern": 0, "channels": [kick],
               # two automations of one knob, as "Create automation clip" twice makes them; the second plays over beats 5 and 6 (from a little before: a level moves to a new value, it doesn't jump)
               "automations": [{"name": "Kick volume", "target": ["channelVolume", 0, 0, 0], "points": level([(0, 0.5), (4 * PPQ, 0.5), (8 * PPQ, 0.5)]), "uid": uid(30)},
                               {"name": "Second volume", "target": ["channelVolume", 0, 0, 0], "points": level([(0, 0.3), (2 * PPQ, 0.3)]), "uid": uid(31)}],
               # (a clip: pattern, track, start, length, offset, its kind, 2 = automation, and which)
               "playlist": [[0, 0, 0, BEATS * PPQ, 0, 0, 0], [0, 1, 0, BEATS * PPQ, 0, 2, 0], [0, 2, 4 * PPQ - 240, 2 * PPQ, 0, 2, 1]],
               "patterns": [{"name": "Kicks", "length": BEATS * PPQ, "notes": [[b * PPQ, 240, 0, 60, 0.78] for b in range(BEATS)], "uid": uid(20)}]}, open(project, "w"))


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


def xdo(*a):
    subprocess.run(["xdotool", *map(str, a)], check=True, stdout=subprocess.DEVNULL)


def shot(name):
    subprocess.run(["import", "-window", "root", str(out / f"{name}.png")], check=False)


def click(x, y, button=1, key=None):
    drag([(x, y)], button, key)


def drag(way, button=1, key=None):
    xdo("mousemove", *map(int, way[0])); time.sleep(0.3)
    if key:
        xdo("keydown", key)
    xdo("mousedown", button); time.sleep(0.15)
    for (x0, y0), (x1, y1) in zip(way, way[1:]):
        for k in range(1, 9):
            xdo("mousemove", int(x0 + (x1 - x0) * k / 8), int(y0 + (y1 - y0) * k / 8)); time.sleep(0.03)
    time.sleep(0.1); xdo("mouseup", button)
    if key:
        xdo("keyup", key)
    time.sleep(0.6)


def points(which=0):
    return [(p[0], round(p[1], 3)) for p in json.load(open(project))["automations"][which]["points"]]


def save():
    """Ctrl+S; the lane keeps the keyboard. The project is written behind the window: on a disk that stands still for a while that takes as long, and
    without the file nothing can be said about what was drawn"""
    before = project.stat().st_mtime_ns
    xdo("key", "ctrl+s")
    for _ in range(480):
        time.sleep(0.25)
        if project.stat().st_mtime_ns != before:
            time.sleep(0.5)
            return
    shot("not-saved"); print("FAIL the project was not written within 2 minutes: nothing after this is tested", flush=True); raise SystemExit(2)


def levels(name, of=None):
    """the loudest sample of each beat's kick, in the program's own render of the project"""
    wav = out / f"{name}.wav"
    subprocess.run([app, "--render", str(of or project), str(wav), "4.0"], env=env, timeout=120, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    data = wav.read_bytes(); at = data.index(b"fmt "); kind, ch, rate = struct.unpack("<HHI", data[at + 8:at + 16]); bits = struct.unpack("<H", data[at + 22:at + 24])[0]
    body = data[data.index(b"data", at) + 8:]; step = ch * bits // 8
    def value(i):
        b = body[i * step:i * step + bits // 8]
        return abs(struct.unpack("<f", b)[0]) if kind == 3 or (kind == 0xfffe and bits == 32) else abs(int.from_bytes(b, "little", signed=True)) / (1 << (bits - 1))
    beat = rate // 2; n = len(body) // step
    return [max((value(i) for i in range(b * beat, min(n, b * beat + beat // 2))), default=0.0) for b in range(BEATS)]


def curve(at, tick):
    """the value the points hold at `tick`: a point's own, or that of two equal ones beside it (None: on a curve between two)"""
    before = [p for p in at if p[0] <= tick]; after = [p for p in at if p[0] > tick]
    if not before or not after or before[-1][0] == tick:
        return (before[-1] if before else after[0])[1]
    return before[-1][1] if before[-1][1] == after[0][1] else None


def drawn():
    """what the two curves in the saved project say each beat has to have: the second automation decides on beats 5 and 6"""
    return [curve(points(1), 0) if b in (4, 5) else curve(points(0), b * PPQ) for b in range(BEATS)]


def heard(what, name):
    """the saved project's render against one whose only automation holds the drawn values, a step at each beat"""
    known = drawn(); want = [0.5 if v is None else v for v in known]; s = json.load(open(project)); steps = []
    for b, v in enumerate(want):
        if b:
            steps.append([b * PPQ - 60, want[b - 1], 0.0])
        steps.append([b * PPQ if b == 0 else b * PPQ - 59, v, 0.0])
    s["automations"] = [dict(s["automations"][0], points=steps)]
    s["playlist"] = [c for c in s["playlist"] if c[5] != 2] + [[0, 1, 0, BEATS * PPQ, 0, 2, 0]]; told = out / f"{name}-told.lynx"; json.dump(s, open(told, "w"))
    is_, should = levels(name), levels(name + "-told", told)
    off = max(abs(a - b) / max(b, 1e-6) for a, b, v in zip(is_, should, known) if v is not None)
    check(what, min(is_) > 0.001 and off < 0.02, " ".join(f"{a:.3f}" for a in is_) + "; drawn " + " ".join("curve" if v is None else f"{v:.2f}" for v in known) + f"; {100 * off:.1f} % off at most")
    return is_


env = dict(os.environ, LYNX_OFFLINE="1", LYNX_PROFILE_DIR=str(out / "profile"), XDG_CONFIG_HOME=str(out / "config"), XDG_DATA_HOME=str(out / "data"))
env.pop("WAYLAND_DISPLAY", None)


def main_window():
    for w in subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "LYNX SHARE"], stdout=subprocess.PIPE, text=True).stdout.split():
        r = place(w)
        if r[2] > 600:
            return w, *r
    return None


def named(what):
    for w in subprocess.run(["xdotool", "search", "--onlyvisible", "--name", what], stdout=subprocess.PIPE, text=True).stdout.split():
        r = place(w)
        if r[2] > 60:
            return w, *r
    return None


write_project()
proc = subprocess.Popen([app, str(project)], env=env, stdout=open(out / "app.log", "w"), stderr=subprocess.STDOUT)
try:
    for _ in range(180):
        time.sleep(0.5)
        if main_window():
            break
    else:
        print("LYNX did not start"); raise SystemExit(2)
    time.sleep(5)
    w = main_window()[0]
    xdo("windowmove", w, 60, 40); xdo("windowsize", w, 1690, 950); time.sleep(1.5); xdo("windowactivate", "--sync", w)
    _, mx, my, mw, mh = main_window()
    xdo("mousemove", mx + 1500, my + 800); time.sleep(0.3)
    xdo("key", "73"); time.sleep(2); shot("0-roll")  # F7, by its key code (xdotool holds Alt with a function key's name)
    x = lambda beat: mx + ROLL[0] + 3 + beat * ROLL[2] / BEATS
    y = lambda value: my + ROLL[1] - value * ROLL[3]
    click(mx + CHOOSER[0], my + CHOOSER[1]); time.sleep(0.8); shot("1-chooser")
    click(mx + ENTRY[0], my + ENTRY[1]); time.sleep(0.8); shot("2-lane")
    save(); start = points(); heard("as opened: each beat sounds as drawn", "render-start")

    if os.environ.get("ALT_TAKEN") == "1":
        drag([(x(1), y(0.5)), (x(1), y(0.9))]); save(); one = points()
        check("a press and a drag on the second beat: one point there", len(one) == len(start) + 1, one)
        click(x(1), y(dict(one).get(PPQ, 0.9)), key="alt"); save()
        check("the window manager keeps the Alt+click: the point is still there", points() == one, points())
        click(x(1), y(dict(one).get(PPQ, 0.9)), button=3); time.sleep(0.8); shot("6-menu")
        menu = named("^menu$")
        check("a right-click on the point opens its menu", menu is not None)
        if menu:
            click(menu[1] + DELETE[0], menu[2] + DELETE[1]); shot("7-deleted"); save()
        check("Delete in that menu takes the point away", points() == start, points())
        heard("...and it is heard", "render-deleted")
        raise SystemExit(1 if bad else 0)
    drag([(x(1), y(0.5)), (x(1), y(0.9))]); shot("3-drawn"); save(); one = points()
    check("a press and a drag on the second beat: one point there", len(one) == len(start) + 1 and sum(t == PPQ for t, _ in one) == 1 and dict(one).get(PPQ, 0) > 0.7, one)
    heard("...and it is heard", "render-drawn")

    xdo("mousemove", int(x(3)), int(y(0.5))); time.sleep(0.4); xdo("mousemove", int(x(1)), int(y(dict(one).get(PPQ, 0.9)))); time.sleep(0.8); shot("3-hint-on-the-point")  # (how to delete it, whole)

    click(x(1), y(0.2)); save(); two = points()
    check("a press far below on the same beat moves that point", len(two) == len(one) and dict(two).get(PPQ, 1) < 0.4, two)
    heard("...and it is heard", "render-moved")

    before = (points(0), points(1))
    drag([(x(4.75), y(0.5)), (x(5.25), y(0.9))]); shot("4-covered"); save()
    check("a press where the other automation decides changes neither", (points(0), points(1)) == before, points(0))
    heard("...and the sound is as before", "render-covered")

    last = one if points() == two else two  # (the state before the last change; a build that draws here made one more)
    xdo("key", "ctrl+z"); time.sleep(0.8); save()
    there = points(); check("Ctrl+Z takes the last change back", there == last, there)
    click(x(1), y(dict(there).get(PPQ, 0.9)), key="alt"); shot("5-alt"); save(); gone = points()
    check("Alt+click takes the point away", gone in [there[:i] + there[i + 1:] for i, p in enumerate(there) if p[0] == PPQ], gone)
    heard("...and it is heard", "render-gone")
finally:
    proc.terminate()
    try:
        proc.wait(8)
    except subprocess.TimeoutExpired:
        proc.kill()
print("FAILED: " + "; ".join(bad) if bad else "all ok")
sys.exit(1 if bad else 0)
