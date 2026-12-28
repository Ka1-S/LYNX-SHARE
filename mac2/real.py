#!/usr/bin/env python3
"""What drive.py and the cases of swapsafe.sh do as a user: real key presses and mouse clicks (CGEventPost, mac2/box.c, $BOX).
LYNX's --demo operations only say where a button is (ui.find, ui.window) and whether it is there yet.
real.py click <text> [seconds]   a real click on the control with that text; exit 0 = clicked
real.py shown <text> [seconds]   exit 0 = LYNX shows a control with that text"""
import os, re, subprocess, sys, time
from pathlib import Path
import remote_control as rc

shots = Path(".")


def say(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def call(op, **args):
    try:
        return rc.Client(rc.default_discovery()).call(op, args)
    except Exception as e:  # (the window is busy, or not there yet)
        return {"ok": False, "error": repr(e)}


def shot(name):
    if sys.platform == "darwin":
        subprocess.run(["/usr/sbin/screencapture", "-x", str(Path(shots) / (name + ".png"))], check=False)


def good(answer):
    # (ui.find answers found: false without an error)
    return isinstance(answer, dict) and answer.get("ok", True) and "error" not in answer and answer.get("found", True)


def until(what, op, seconds, every=1.0, **args):
    end = time.time() + seconds
    while time.time() < end:
        answer = call(op, **args)
        if good(answer):
            say(what, "ok")
            return answer
        time.sleep(every)
    say(what, "NOT:", answer)
    return None


BOX = os.environ.get("BOX", "")


def box(*args):
    return subprocess.run([BOX] + [str(a) for a in args], capture_output=True, text=True).stdout


def to_screen(x, y):
    """LYNX's screen coordinates (JUCE: divided by its own UI scale) to the Mac's: the main window as macOS has it (box list) against
    the main window as LYNX has it (ui.window), lined up at the bottom (the title bar is at the top) and at the left"""
    win = call("ui.window").get("screen") or {}
    found = [tuple(map(int, m)) for m in re.findall(r'layer 0 on screen +(-?\d+),(-?\d+) (\d+)x(\d+) "LYNX SHARE', box("list"))]
    if not found or not win.get("width"):
        return None
    cx, cy, cw, ch = max(found, key=lambda w: w[2] * w[3])  # (the main window: the largest; Settings may have a name like it)
    k = cw / win["width"]
    return round(cx + (x - win["x"]) * k), round(cy + ch - (win["y"] + win["height"] - y) * k)


def settings_window():
    """Settings' window as macOS has it (x, y, width, height), when it is on screen"""
    found = [tuple(map(int, m)) for m in re.findall(r'layer 0 on screen +(-?\d+),(-?\d+) (\d+)x(\d+) "Settings"', box("list"))]
    return found[0] if found else None


def place(text):
    answer = call("ui.find", target="text:" + text)
    r = (answer.get("control") or {}).get("screen") if good(answer) else None
    p = to_screen(r["x"] + r["width"] / 2, r["y"] + r["height"] / 2) if r and r.get("width") else None
    return answer, r, p


def into_view(text, p):
    """a control further down a Settings page (Check now) is outside the window: the wheel turned over the page, as a user scrolls,
    until it is inside (below the tabs, above the search bar)"""
    s = settings_window()
    if not s or not p or not (s[0] <= p[0] <= s[0] + s[2]):
        return p
    top, bottom = s[1] + 90, s[1] + s[3] - 60
    step = -5 if p[1] > bottom else 5
    for k in range(80):
        if top <= p[1] <= bottom:
            say("scrolled to " + text, "ok:", k, "turns")
            return p
        before = p[1]
        box("scroll", s[0] + s[2] // 2, s[1] + s[3] // 2, step)
        time.sleep(0.2)
        p = place(text)[2]
        if not p:
            return None
        if (p[1] - before) * (1 if step < 0 else -1) > 0:  # (it went the other way: the wheel is the other way round here)
            step = -step
    say("scrolled to " + text, "NOT:", p, "Settings at", s)
    return None


def click(text, seconds=30):
    """a real mouse click on the control with this text, once it is there (scrolled into view first when it is not)"""
    end = time.time() + seconds
    answer = None
    while time.time() < end:
        answer, r, p = place(text)
        if p:
            p = into_view(text, p)
            if p:
                box("click", *p)
                say("click " + text, "ok: a real click at", p, "(LYNX's place", r, ")")
                return answer
        time.sleep(1)
    say("click " + text, "NOT:", answer)
    return None


def settings():
    """command + comma, as a user opens and closes Settings (press again to close)"""
    box("key", 43, "cmd")
    say("command + comma pressed")




if __name__ == "__main__":
    what, text = sys.argv[1], sys.argv[2]
    seconds = float(sys.argv[3]) if len(sys.argv) > 3 else 20
    if what == "click":
        sys.exit(0 if click(text, seconds) else 1)
    sys.exit(0 if until("shown: " + text, "ui.find", seconds, target="text:" + text) else 1)
