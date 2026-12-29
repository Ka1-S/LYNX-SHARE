#!/usr/bin/env python3
"""grow192c.py <LYNX> <out folder> [rounds]: an instrument's window as a user has it, under the window manager that runs: opened with a click in the
Channel rack, its corner drawn with the mouse, its Envelope tab and back, saved and started again, then closed (Alt+F4) and opened again `rounds` times. Prints each size the X server tells.
The end: "same" when every one is the drawn size to the pixel. Nothing in LYNX is asked: 0.1.35.1 and this build are used alike."""
import ctypes, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

app, out, rounds = sys.argv[1], Path(sys.argv[2]).resolve(), int(sys.argv[3]) if len(sys.argv) > 3 else 10
kind, name = os.environ.get("KIND", "kick"), "Drawn"
shutil.rmtree(out, ignore_errors=True)
out.mkdir(parents=True)
(out / "profile/LYNX").mkdir(parents=True, exist_ok=True)
(out / "profile/LYNX/setup-done.txt").write_text("done\n")
(out / "profile/LYNX/onboarding.txt").write_text("choice=skip\npending=0\ntipsOff=1\n")
(out / "profile/LYNX/language.txt").write_text("en\n")
project = out / "song.lynx"
# SWITCH_OFF=click / exact (Linux): "Remember drawn plugin window sizes" turned off with the mouse in Settings > LYNX extras, by its box or by the FL-exact button.
# Drawn larger, saved and started again, the window is where it was, at the size it had before; with the switch on again the project opens at that size too: nothing
# that was drawn meanwhile is in it
switched_off = os.environ.get("SWITCH_OFF", "")
# OLD_PLACE=491x182: only this: a project as 0.1.35.1 saved it, the channel's window open with that size (whose, it does not say)
old = os.environ.get("OLD_PLACE", "")
# the instrument with its state, from the project that 0.1.35.1 itself saved (src/Round192cPlaceCheck.inc): without it Sytrus shows an empty page
real = json.loads(re.search(r'R"json\((.*?)\)json"', (Path(__file__).resolve().parents[2] / "src/Round192cPlaceCheck.inc").read_text(encoding="utf-8"), re.S)[1], strict=False)
channel = next((c for c in real["channels"] if c["instrument"] == kind), None)
if channel is None:
    print("the real project has no", kind); sys.exit(2)
channel = {**channel, "name": name, "mixer": 0, "uid": "0000010000000001"}
json.dump({"format": "lynx-project", "version": 1, "bpm": 130.0, "beatsPerBar": 4, "currentPattern": 0, "mode": "pattern",
           "channels": [channel],
           "patterns": [{"name": "", "notes": [], "uid": "0000010000000004"}], "playlist": [],
           "nextUid": "0000000000000018", "arrangementUids": ["0000010000000009"],
           **({"windowPlaces": [["ch:1099511627777", 300, 200, *map(int, old.split("x")), True]]} if old else {})}, open(project, "w"))
env = dict(os.environ, LYNX_OFFLINE="1", LYNX_DOCKED_PLUGINS="0", LYNX_PROFILE_DIR=str(out / "profile"), XDG_CONFIG_HOME=str(out / "config"),
           XDG_DATA_HOME=str(out / "data"))
env.pop("WAYLAND_DISPLAY", None)
(out / "config").mkdir(); (out / "data").mkdir()


def told(*a):
    return subprocess.run(["xdotool", *map(str, a)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout


windows = os.name == "nt"  # (the same steps there, with grow192c_win.py's functions)
if not windows:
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


def hints(w):
    """what the window tells the window manager: its smallest and largest size, and what Motif's hint allows"""
    class Size(ctypes.Structure):
        _fields_ = [("flags", ctypes.c_long)] + [(n, ctypes.c_int) for n in "x y w h minw minh maxw maxh incw inch ax ay bx by bw bh g".split()]
    d, win, b, h, got = ctypes.c_void_p(display), ctypes.c_ulong(int(w)), ctypes.byref, Size(), ctypes.c_long()
    X.XGetWMNormalHints(d, win, b(h), b(got))
    X.XInternAtom.restype = ctypes.c_ulong
    atom = ctypes.c_ulong(X.XInternAtom(d, b"_MOTIF_WM_HINTS", 0))
    kind, fmt, n, more, data = ctypes.c_ulong(), ctypes.c_int(), ctypes.c_ulong(), ctypes.c_ulong(), ctypes.POINTER(ctypes.c_ulong)()
    X.XGetWindowProperty(d, win, atom, ctypes.c_long(0), ctypes.c_long(5), 0, atom, b(kind), b(fmt), b(n), b(more), b(data))
    motif = [data[k] for k in range(n.value)]
    can = "no hint" if not motif or not motif[0] & 1 else ", ".join(name for bit, name in ((1, "all"), (2, "resize"), (4, "move"), (8, "minimise"), (16, "maximise"), (32, "close")) if motif[1] & bit)
    return f"smallest {h.minw} x {h.minh}, largest {h.maxw} x {h.maxh}; Motif: may {can}; {motif}"


def allow_resize(w):
    """RESIZE_BIT=1: JUCE leaves "may be resized" out of Motif's hint, and openbox and Xfce obey it: set from outside for them"""
    if os.environ.get("RESIZE_BIT") != "1":
        return
    X.XInternAtom.restype = ctypes.c_ulong
    d, atom = ctypes.c_void_p(display), ctypes.c_ulong(X.XInternAtom(ctypes.c_void_p(display), b"_MOTIF_WM_HINTS", 0))
    bits = (ctypes.c_ulong * 5)(3, 4 | 8 | 16 | 32 | 2, 2 | 8 | 16 | 32 | 64 | 4, 0, 0)
    X.XChangeProperty(d, ctypes.c_ulong(int(w)), atom, atom, 32, 0, bits, 5); X.XSync(d, 0); time.sleep(0.6)


def named(what):
    for w in told("search", "--onlyvisible", "--name", what).split():
        r = place(w)
        if r[2] > 100:
            return (w, *r)
    return None


def window():
    """LYNX's own window (id, x, y, width, height), not the window manager's around it"""
    return named("^" + name)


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


if windows:
    import grow192c_win as win
    told, named, place, hints, allow_resize = win.told, win.named, win.place, lambda w: "", lambda w: None

    def shot(n):
        win.shot(out / f"{n}.png")


def open_it():
    m = main_window()
    told("windowactivate", "--sync", m[0]); told("mousemove", m[1] + 713, m[2] + 164); time.sleep(0.3); told("click", 1)  # (the rack's first channel)
    if not until(window):
        return None
    time.sleep(float(os.environ.get("REST", "2.5")))
    return window()


def close_it():
    w = window()
    told("windowactivate", "--sync", w[0]); time.sleep(0.3); told("key", "alt+F4")
    return until(lambda: window() is None, 10)


def start():
    return subprocess.Popen([app, str(project)], env=env, stdout=open(out / "app.log", "a"), stderr=subprocess.STDOUT)


def switch(way, on):
    """the extra's box in Settings (F10) > LYNX extras, found with the page's own search, which frames it; or the FL-exact button above the list"""
    from PIL import Image
    m = main_window(); told("windowactivate", "--sync", m[0]); time.sleep(0.5); told("key", "76")  # (F10 by its code: xdotool holds Alt with a function key's name)
    s = until(lambda: named("^Settings"), 15); time.sleep(1.5); s = named("^Settings")
    if not s:
        print("FAIL Settings did not open"); shot("no-settings"); raise SystemExit(2)
    def at(x, y):
        told("mousemove", s[1] + x, s[2] + y); time.sleep(0.4); told("click", 1); time.sleep(1.2)
    at(595, 15)  # (the tab "LYNX extras")
    if way == "exact":
        at(119, 142)
    else:
        at(190, 639); told("type", "--delay", 40, "Remember drawn plugin"); time.sleep(1.5); shot("switch-found")
        page = Image.open(out / "switch-found.png").convert("RGB").crop((s[1], s[2] + 166, s[1] + s[3], s[2] + s[4] - 50))
        lines = [y for y in range(page.height) if sum(1 for x in range(page.width) if page.getpixel((x, y))[0] > 170 and page.getpixel((x, y))[1] < 110) > page.width // 2]
        if not lines:
            print("FAIL the switch is not in Settings > LYNX extras"); raise SystemExit(2)
        at(30, 166 + (lines[0] + lines[-1]) // 2)
    shot(f"switch-{'on' if on else 'off'}")
    told("windowactivate", "--sync", s[0]); time.sleep(0.3); told("key", "alt+F4"); until(lambda: named("^Settings") is None, 10); time.sleep(1.5)
    options = out / "profile/LYNX/ui-options.txt"
    has = options.exists() and "rememberDrawnSizes=0" in options.read_text(encoding="utf-8").split()
    print("ok  " if has != on else "FAIL", "the switch turned", "on" if on else "off", "with", "the FL-exact button" if way == "exact" else "its box", "- ui-options.txt", "has" if has else "has not", "rememberDrawnSizes=0", flush=True)
    if has == on:
        raise SystemExit(1)


proc = start()
code = 2
try:
    main_window = lambda: named("LYNX SHARE")
    until(main_window, 90); time.sleep(5)
    if windows:
        win.main_size(main_window()[0])
    shot("start")
    if old:
        w = until(window, 30); time.sleep(3); w = window(); shot("old-place")
        print("saved by 0.1.35.1 with", old, "- opens at", *((w[3], "x", w[4]) if w else ("no window",)), flush=True)
        raise SystemExit(0 if w else 2)
    if switched_off:
        switch(switched_off, False)
    first = open_it()
    if not first:
        print("the window did not open; main window", main_window()); shot("not-open"); raise SystemExit(2)
    print("opened", first[3], "x", first[4], "-", hints(first[0]), flush=True); shot("opened")
    allow_resize(first[0]); first = window()
    x, y = first[1] + first[3], first[2] + first[4]
    grabbed, not_drawn = None, False
    # the frame's edge where the window manager's theme gives one to take, else its own gesture (Alt and the right button)
    for how, dx, dy in (("corner", -6, 3), ("corner", 0, 0), ("right edge", 0, -40), ("alt and the right button", -30, -20), ("super and the right button", -30, -20)):
        key = how.split()[0] if "button" in how else ""
        told("mousemove", x + dx, y + dy); time.sleep(0.4)
        if key:
            told("keydown", key)
        told("mousedown", 3 if key else 1); time.sleep(0.3)
        for k in range(1, 21):
            told("mousemove", x + dx + 12 * k, y + dy + 5 * k); time.sleep(0.04)
        time.sleep(0.3); told("mouseup", 3 if key else 1)
        if key:
            told("keyup", key)
        time.sleep(2.5)
        w = window(); print("   tried the", how, "- now", w[3] if w else 0, "x", w[4] if w else 0, flush=True)
        if w and w[3] > first[3] + 100:
            grabbed = w; print("drawn by the", how, flush=True); break
    if not grabbed:
        # (0.1.35.1 on Windows: no edge can be drawn there. The rows that need no drawn size are run all the same, the end is red)
        print("FAIL the mouse did not make the window larger:", window(), "- the rest with the size it has"); shot("not-drawn"); not_drawn = True; grabbed = window()
    print("drawn", grabbed[3], "x", grabbed[4], flush=True); shot("drawn")
    # its second tab and the first again, five times: clicked where a page not scaled has them (0.1.35.1; on a scaled one that is the first
    # tab, or the second one already), then at the scale of the window's smaller side
    def other_tab():
        w = window()
        for s in (1, min(w[3] / first[3], w[4] / first[4])):
            told("mousemove", int(w[1] + 87 * s), int(w[2] + 22 * s)); time.sleep(0.4); told("click", 1); time.sleep(2)
            t = window()
            if t[3:] != w[3:]:
                return t
        print("FAIL the click on the second tab changed no page"); raise SystemExit(2)

    def first_tab():
        w = window()
        told("mousemove", w[1] + 42, w[2] + 22); time.sleep(0.4); told("click", 1); time.sleep(2)
        return window()

    tabs = []
    for k in range(5):
        there = other_tab(); shot("other-tab"); back = first_tab(); tabs.append((there, back))
        print("drawn at", *grabbed[1:3], "- another tab", there[3], "x", there[4], "at", *there[1:3], "- and back", back[3], "x", back[4], "at", *back[1:3], flush=True)
    shot("tab-back")
    # the project saved with the window open, LYNX closed and started again
    m = main_window()
    unsaved = project.stat().st_mtime_ns
    told("windowactivate", "--sync", m[0]); time.sleep(0.5); told("key", "ctrl+s")
    if not until(lambda: project.stat().st_mtime_ns != unsaved, 15):
        print("FAIL Ctrl+S did not write the project: nothing after this is tested"); shot("not-saved"); raise SystemExit(2)
    time.sleep(2); print("saved with its windows", json.load(open(project, encoding="utf-8")).get("windowPlaces"), flush=True)
    told("windowactivate", "--sync", m[0]); time.sleep(0.5); told("key", "alt+F4")
    try:
        proc.wait(90)  # (it waits for its last files to be on the disk: long on a busy one)
    except subprocess.TimeoutExpired:
        ticks = lambda: 0 if windows else sum(map(int, open(f"/proc/{proc.pid}/stat").read().split()[13:15]))
        before = ticks(); time.sleep(2)
        print("FAIL LYNX did not close: busy", (ticks() - before) / 2, "% of a core; active window", told("getactivewindow").strip(), "focus", told("getwindowfocus").strip(),
              "main window", main_window(), "instrument", window(), "all", [(w, told("getwindowname", w).strip()) for w in told("search", "--onlyvisible", "--name", ".").split()])
        shot("not-closed")
        told("windowactivate", "--sync", m[0]); time.sleep(0.5); told("key", "alt+F4")
        try:
            proc.wait(20); print("a second Alt+F4 closed it")
        except subprocess.TimeoutExpired:
            print("a second one neither")
        raise SystemExit(2)
    proc = start(); until(main_window, 90); w = until(window, 30); time.sleep(5)
    if windows:
        win.main_size(main_window()[0])
    w = window()
    print("project saved, LYNX started again:", f"{w[3]} x {w[4]}" if w else "no window", flush=True); shot("restarted")
    if not w:
        raise SystemExit(2)
    restarted = w[3:]
    if switched_off:
        close_it(); time.sleep(0.8); again = open_it(); shot("opened-again")
        there = lambda v: v is not None and v[3:] == first[3:] and max(abs(v[1] - grabbed[1]), abs(v[2] - grabbed[2])) <= 2
        good = not not_drawn and there(w) and there(again)
        print("ok  " if good else "FAIL", "switch off: drawn", grabbed[1:], "- started again", w[1:], "- opened again", again[1:], "- before it was drawn", first[1:], flush=True)
        switch("click", True)
        proc.terminate(); proc.wait(30)  # (nothing is saved: the project is the one saved with the switch off)
        proc = start(); until(main_window, 90); w = until(window, 30); time.sleep(5); w = window(); shot("switched-on")
        fine = there(w)
        print("ok  " if fine else "FAIL", "switch on again, that project opened: the window at", w[1:] if w else None, "- not as it was drawn meanwhile", flush=True)
        raise SystemExit(0 if good and fine else 1)
    sizes, tops = [], []
    for k in range(rounds):
        if not close_it():
            print("it did not close"); raise SystemExit(2)
        time.sleep(0.6); w = open_it()
        if not w:
            print("it did not open again"); raise SystemExit(2)
        sizes.append(w[3:]); tops.append(w[1:3]); print("opened again", k + 1, ":", w[3], "x", w[4], "at", w[1], w[2], flush=True)
    shot("last")
    moved = any(max(abs(b[1] - grabbed[1]), abs(b[2] - grabbed[2])) > 2 for _, b in tabs)
    after = other_tab()[3:]; first_tab()
    others = {t[3:] for t, _ in tabs} | {after}
    print("the other tab's size, each time and after the new start:", *sorted(others))
    code = 0 if not not_drawn and not moved and len(others) == 1 and all(s == grabbed[3:] for s in [*(b[3:] for _, b in tabs), restarted, *sizes]) else 1
    print("the window is", "NOT where it was" if moved else "where it was", "after the other tab")
    print("same" if code == 0 else "DIFFERENT", "- drawn", grabbed[3:], "another tab and back", sorted({b[3:] for _, b in tabs}), "restarted", restarted, "then", sorted(set(sizes)))
    # KWin, in 0.1.35.1 too: each opening is a title bar lower than the one before, wherever the window is. A known fail until JUCE fix 730 (193b) is in this
    # tree; from then on these rows are red like any other. Measured away from the edges first; at an edge only this very drift is the known one
    pending = "fix 730" not in (Path(__file__).resolve().parents[2] / "cmake/LynxPatchJuce.cmake").read_text(encoding="utf-8", errors="replace")
    down = tops[1][1] - tops[0][1] if len(tops) > 1 and tops[1][0] == tops[0][0] else 0
    drift = down if 0 < down < 80 else 0
    cause = "KNOWN FAIL (KWin reopen drift, 0.1.35.1 too, JUCE fix 730 pending)"
    if drift:
        print(cause if pending else "FAIL", f"each opening is {drift} px lower than the one before, away from the edges too: {tops}", flush=True)
        code = code if pending else 1
    # flush with the screen's left edge, then its lower one: closed and opened twice, it is at the same place (0.1.35.1 kept it there; the
    # frame beside the page, 8 px that nobody sees on Windows, was counted for a while and moved it in by them)
    def to(x, y):
        w = window()
        if windows:  # (by its title, as a hand does it; the move begins with the mouse's first step, which the window does not go along with)
            for _ in range(3):
                w = window()
                if w[1:3] == (x, y):
                    break
                a, b = w[1] + 200, w[2] - 15
                told("mousemove", a, b); time.sleep(0.4); told("mousedown", 1); time.sleep(0.2); told("mousemove", a + 6, b); time.sleep(0.3)
                for k in range(1, 21):
                    told("mousemove", a + 6 + (x - w[1]) * k // 20, b + (y - w[2]) * k // 20); time.sleep(0.04)
                time.sleep(0.3); told("mouseup", 1); time.sleep(1)
        else:
            dx = dy = 0  # (the window manager puts the frame's corner there: how far the page is from it is seen after the first move)
            for _ in range(3):
                told("windowmove", w[0], x + dx, y + dy); time.sleep(0.8); at = window()
                if at[1:3] == (x, y):
                    break
                dx, dy = dx + x - at[1], dy + y - at[2]
        time.sleep(1.5); return window()[1:]
    lower = win.lower_edge() if windows else 1080
    for edge in ("left", "lower"):
        w = window(); there = to(0, 300 if w[4] < 700 else w[2]) if edge == "left" else to(400, lower - w[4])
        flush = there[0] == 0 if edge == "left" else there[1] + there[3] in (lower, lower - 1)
        if there[0] < 0 or there[1] + there[3] > lower:  # (a frame of another width: the page itself is not on the screen, it may be moved)
            print(f"{edge} edge: put at {there}, past the screen: nothing told", flush=True); continue
        if not flush:  # (the rows below would be green without a word about the edge)
            code = 1; print(f"FAIL the window could not be put at the {edge} edge: {there}", flush=True)
        for k in range(int(os.environ.get("EDGE_OPENS", "2"))):
            close_it(); time.sleep(0.8); open_it(); now = window()[1:]
            same = now == there
            far = max(abs(now[0] - there[0]), abs(now[1] - there[1])) > 80
            print("move:", edge, "edge,", "none" if same else "another size" if now[2:] != there[2:] else f"to {now[0]} {now[1]}" if far or now[:2] == (0, 40) else f"by {now[0] - there[0]} {now[1] - there[1]}", flush=True)
            known = not same and pending and drift > 0 and now == (there[0], there[1] + drift, *there[2:])
            print(f"{edge} edge: closed at {there}, opened at {now} -", "same place" if same else cause if known else "MOVED", flush=True)
            code = code if same or known else 1
            there = now  # (the next one is closed there)
finally:
    proc.terminate()
    try:
        proc.wait(8)
    except subprocess.TimeoutExpired:
        proc.kill()
sys.exit(code)
