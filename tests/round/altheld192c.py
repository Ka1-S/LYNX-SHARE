#!/usr/bin/env python3
"""altheld192c.py <LYNX> <out folder>: LYNX's keys after a modifier key was let go where LYNX could not see it: a window of LYNX closed with Alt+F4 (the key's
release goes to the closing window or to the window manager), Alt+Tab to another program and back, Ctrl or Shift let go in another program. The next key in
the main window has to be that key alone, with no mouse in between. Then what must stay: keys with Alt, Ctrl and Shift really held.
Real program, window manager, xdotool's keys; nothing in LYNX is asked. After every step the X server's own focus and pressed keys are read too: they say
whether a dead key is LYNX's fault. Exit 1: a key did something else; 2: the check itself could not run."""
import ctypes, json, os, shutil, subprocess, sys, time
from pathlib import Path

if sys.argv[1] == "--another-program":  # a plain X window, nothing of LYNX in it
    x = ctypes.CDLL("libX11.so.6"); x.XOpenDisplay.restype = x.XDefaultRootWindow.restype = x.XCreateSimpleWindow.restype = ctypes.c_void_p
    d = ctypes.c_void_p(x.XOpenDisplay(None)); w = ctypes.c_void_p(x.XCreateSimpleWindow(d, ctypes.c_void_p(x.XDefaultRootWindow(d)), 20, 20, 300, 100, 1, 0, 0xffffff))
    x.XStoreName(d, w, b"another program"); x.XSelectInput(d, w, ctypes.c_long(3)); x.XMapWindow(d, w); x.XFlush(d); event = ctypes.create_string_buffer(192)
    while True:
        x.XNextEvent(d, event)

app, out = sys.argv[1], Path(sys.argv[2]).resolve()
shutil.rmtree(out, ignore_errors=True)
for d in ("profile/LYNX", "config", "data"):
    (out / d).mkdir(parents=True)
for name, text in (("setup-done.txt", "done\n"), ("onboarding.txt", "choice=skip\npending=0\ntipsOff=1\n"), ("language.txt", "en\n")):
    (out / "profile/LYNX" / name).write_text(text)
project = out / "keys.lynx"
json.dump({"format": "lynx-project", "version": 1, "bpm": 130.0, "channels": [{"name": "Kick", "instrument": "kick", "uid": "0000010000000001"}],
           "patterns": [{"name": "", "notes": [], "uid": "0000010000000004"}], "playlist": []}, open(project, "w"))
env = dict(os.environ, LYNX_OFFLINE="1", LYNX_PROFILE_DIR=str(out / "profile"), XDG_CONFIG_HOME=str(out / "config"), XDG_DATA_HOME=str(out / "data"))
env.pop("WAYLAND_DISPLAY", None)
for digits in ("291", "1921"):  # (opened by their names, typed on the numeric keypad)
    shutil.copy(project, out / f"{digits}.lynx")
F4, F7, F10 = 70, 73, 76; NUM_LOCK, KEYPAD = 77, {"1": 87, "2": 88, "9": 81}  # (by code: by its name xdotool holds Alt with some of them)
bad = []


def told(*args):
    return subprocess.run(["xdotool", *map(str, args)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout.strip()


def named(name):
    return (told("search", "--onlyvisible", "--name", name).split() or [None])[0]


def until(what, seconds):
    end = time.time() + seconds
    while time.time() < end:
        got = what()
        if got:
            return got
        time.sleep(0.2)
    return None


def shot(name):
    subprocess.run(["import", "-window", "root", str(out / f"{name}.png")], stderr=subprocess.DEVNULL)


x11 = ctypes.CDLL("libX11.so.6"); x11.XOpenDisplay.restype = ctypes.c_void_p; x11.XDefaultRootWindow.restype = ctypes.c_ulong
display = ctypes.c_void_p(x11.XOpenDisplay(None))


def down():
    keys = (ctypes.c_ubyte * 32)(); x11.XQueryKeymap(display, keys)
    return [i * 8 + b for i in range(32) for b in range(8) if keys[i] >> b & 1]


def num_lock():
    root, child, x, y, a, b, mask = ctypes.c_ulong(), ctypes.c_ulong(), ctypes.c_int(), ctypes.c_int(), ctypes.c_int(), ctypes.c_int(), ctypes.c_uint()
    x11.XQueryPointer(display, ctypes.c_ulong(x11.XDefaultRootWindow(display)), *map(ctypes.byref, (root, child, x, y, a, b, mask)))
    return bool(mask.value & 16)  # (Mod2)


def ready(step):
    """the main window is in front, X's focus is on it and no key is pressed: from here on a dead key is LYNX's own"""
    if not until(lambda: told("getactivewindow") == main and told("getwindowfocus") == main and not down(), 8):
        shot("not-ready"); print(f"FAIL {step}: the main window has not the focus (focus {told('getwindowfocus')}, active {told('getactivewindow')}, main {main}, keys {down()})"); sys.exit(2)


def check(what, ok, told_too=""):
    print(("ok   " if ok else "FAIL ") + what + (f"  [{told_too}]" if told_too else ""), flush=True)
    if not ok:
        bad.append(what); shot(f"bad-{len(bad)}")


def alt_tap():  # (what a user finds out: it makes the keys work again; so one red row doesn't make the next one red)
    told("keydown", "alt"); time.sleep(0.1); told("keyup", "alt"); time.sleep(0.4)


def settings_opens(what):
    """F10 alone opens Settings; closed again with Escape"""
    ready(what); told("key", F10); box = until(lambda: named("^Settings"), 5); check(what, bool(box))
    if not box:
        for key in ("ctrl", "shift"):
            told("keydown", key); time.sleep(0.1); told("keyup", key); time.sleep(0.2)
        alt_tap()
        return
    time.sleep(1); told("key", "Escape")
    if not until(lambda: not named("^Settings"), 5):
        shot("settings-stays"); print("FAIL Settings did not close with Escape"); sys.exit(2)
    time.sleep(0.8)


def open_settings():
    ready("before Settings"); told("key", F10); box = until(lambda: named("^Settings"), 6)
    if not box:
        shot("no-settings"); print("FAIL Settings did not open"); sys.exit(2)
    time.sleep(1.2); told("windowactivate", "--sync", box); time.sleep(0.4)


def closed_with(what, keys):
    open_settings(); keys()
    if not until(lambda: not named("^Settings"), 6):
        shot("still-open"); print(f"FAIL {what}: Settings is still open"); sys.exit(2)
    time.sleep(1.2); settings_opens(f"{what}: F10 opens Settings again")


def quick():
    told("key", "alt+F4")


def alt_first():
    told("keydown", "alt"); time.sleep(0.1); told("keydown", F4); time.sleep(0.1); told("keyup", "alt"); time.sleep(0.1); told("keyup", F4)


def alt_last():
    told("keydown", "alt"); time.sleep(0.15); told("key", F4); time.sleep(0.6); told("keyup", "alt")


def alt_tab():
    told("keydown", "alt"); time.sleep(0.15); told("key", "Tab"); time.sleep(0.3); told("keyup", "alt"); time.sleep(0.8)


def opened_by_keypad(what, digits):
    ready(what); told("key", "ctrl+o"); box = until(lambda: named("^Open project$"), 8)
    if box:
        time.sleep(0.8); place = dict(l.split("=") for l in told("getwindowgeometry", "--shell", box).split()); x, y, wide, high = (int(place[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
        told("mousemove", x + wide // 2, y + high - 63); told("click", 1); time.sleep(0.5)
        for digit in digits:
            told("key", KEYPAD[digit]); time.sleep(0.1)
        told("type", "--delay", 60, ".lynx"); time.sleep(0.5); shot("keypad-" + digits); told("key", "Return")
    check(what, bool(box) and bool(until(lambda: named(f"LYNX SHARE - {digits}"), 12)), "" if box else "File > Open did not open")
    time.sleep(3); told("mousemove", 960, 1070); told("windowactivate", "--sync", main); time.sleep(0.6)


log = open(out / "lynx.txt", "w")
other = subprocess.Popen([sys.executable, __file__, "--another-program"])
if not until(lambda: named("^another program$"), 10):
    other.kill(); print("FAIL the other program's window did not open"); sys.exit(2)
lynx = subprocess.Popen([app, str(project)], env=env, stdout=log, stderr=log)
try:
    main = until(lambda: named("LYNX SHARE - keys"), 60)
    if not main:
        shot("no-lynx"); print("FAIL LYNX did not open"); sys.exit(2)
    time.sleep(7); told("mousemove", 960, 1070); told("windowactivate", "--sync", main); time.sleep(0.6); stranger = named("^another program$")
    settings_opens("from the start: F10 opens Settings")
    closed_with("Settings closed with a quick Alt+F4", quick)
    closed_with("Settings closed with Alt+F4, Alt let go before F4", alt_first)
    closed_with("Settings closed with Alt+F4, Alt let go last", alt_last)
    alt_tab()
    if told("getactivewindow") != stranger:
        shot("no-alt-tab"); print("FAIL Alt+Tab did not go to the other program"); sys.exit(2)
    alt_tab(); settings_opens("Alt+Tab to another program and back: F10 opens Settings")
    for key in ("ctrl", "shift", "alt"):
        ready(key); told("keydown", key); time.sleep(0.2); told("windowactivate", "--sync", stranger); time.sleep(0.3); told("keyup", key); time.sleep(0.2)
        told("windowactivate", "--sync", main); time.sleep(0.8); settings_opens(f"{key} let go in another program: F10 opens Settings")
    print("-- keys with a modifier that is held", flush=True)
    ready("Ctrl+O"); told("key", "ctrl+o"); box = until(lambda: named("^Open project$"), 8); check("Ctrl+O opens File > Open", bool(box))
    if box:
        time.sleep(0.8); told("key", "Escape"); until(lambda: not named("^Open project$"), 5); time.sleep(0.8)
    told("windowactivate", "--sync", main); time.sleep(0.5); count = lambda: len(told("search", "--onlyvisible", "--pid", lynx.pid).split()); before = count()
    ready("Alt+F7"); told("keydown", "alt"); time.sleep(0.2); told("key", F7); time.sleep(0.2); told("keyup", "alt"); got = until(lambda: count() != before, 5); shot("alt-f7")
    check("Alt+F7 with Alt held opens the Touch keyboard", bool(got), f"windows {before} then {count()}")
    told("windowactivate", "--sync", main); time.sleep(0.5); told("keydown", "alt"); time.sleep(0.2); told("key", F7); time.sleep(0.2); told("keyup", "alt"); time.sleep(1)
    check("... and closes it", count() == before, f"windows {count()}")
    # Num Lock on: File > Open, the name typed on the numeric keypad: digits, not arrows; then the same after Alt+Tab. (Last: other projects are open then)
    if not num_lock():
        told("key", NUM_LOCK); time.sleep(0.3)
    if not num_lock():
        print("FAIL Num Lock did not go on"); sys.exit(2)
    opened_by_keypad("Num Lock on: Ctrl+O, and digits typed on the keypad open that project", "291")
    alt_tab(); alt_tab()
    opened_by_keypad("... and after Alt+Tab to another program and back", "1921")
finally:
    if num_lock():
        told("key", NUM_LOCK)
    lynx.kill(); other.kill()
print("FAILED: " + "; ".join(bad) if bad else "all as they should be", flush=True)
sys.exit(1 if bad else 0)
