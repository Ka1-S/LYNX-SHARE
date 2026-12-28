#!/usr/bin/env python3
"""Round 192a, throw-away: what a GitHub Mac lets a check do to LYNX as a user does it. macprobe192a.py <LYNX.app> <out folder>
Permissions, the windows with their titles, a real click on File, Cmd+R, the Export window, a picture after each step; the sound devices."""
import json, os, subprocess, sys, time
from pathlib import Path
import Quartz as Q
app, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(); out.mkdir(parents=True, exist_ok=True)
said = {}
def say(k, v): said[k] = v; print(f"{k}: {json.dumps(v, default=str)}", flush=True)
def shot(n): return subprocess.run(["screencapture", "-x", str(out / f"{n}.png")], capture_output=True, text=True).returncode
say("may post events", bool(Q.CGPreflightPostEventAccess()) if hasattr(Q, "CGPreflightPostEventAccess") else "unknown")
say("may record the screen", bool(Q.CGPreflightScreenCaptureAccess()) if hasattr(Q, "CGPreflightScreenCaptureAccess") else "unknown")
try:
    import ApplicationServices as A; say("may use accessibility", bool(A.AXIsProcessTrusted()))
except Exception as e: say("may use accessibility", repr(e))
say("sound devices", [l.strip() for l in subprocess.run(["system_profiler", "SPAudioDataType"], capture_output=True, text=True).stdout.splitlines() if l.strip()][:40])
prof = out / "profile"; (prof / "LYNX").mkdir(parents=True, exist_ok=True); (prof / "control").mkdir(mode=0o700, exist_ok=True)
for f, t in (("setup-done.txt", "1"), ("language.txt", "en"), ("support-note.txt", "next=1000\nshow=0\n")): (prof / "LYNX" / f).write_text(t)
env = dict(os.environ, LYNX_PROFILE_DIR=str(prof), LYNX_OFFLINE="1", LYNX_NO_FL="1", LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(prof / "control/connection.json"), LYNX_FILE_DIALOG="builtin")
p = subprocess.Popen([str(app / "Contents/MacOS/LYNX"), "--demo"], env=env, stdout=open(out / "lynx.out", "w"), stderr=subprocess.STDOUT)
def wins():
    o = []
    for w in Q.CGWindowListCopyWindowInfo(Q.kCGWindowListOptionOnScreenOnly | Q.kCGWindowListExcludeDesktopElements, Q.kCGNullWindowID) or []:
        if w.get("kCGWindowOwnerPID") == p.pid:
            b = w["kCGWindowBounds"]; o.append(dict(id=int(w["kCGWindowNumber"]), title=w.get("kCGWindowName"), layer=int(w["kCGWindowLayer"]), rect=[int(b[k]) for k in ("X", "Y", "Width", "Height")]))
    return o
def post(e): Q.CGEventPost(Q.kCGHIDEventTap, e); time.sleep(.05)
def click(x, y):
    for kind in (Q.kCGEventMouseMoved, Q.kCGEventLeftMouseDown, Q.kCGEventLeftMouseUp): post(Q.CGEventCreateMouseEvent(None, kind, (x, y), Q.kCGMouseButtonLeft)); time.sleep(.1)
def key(code, flags=0):
    for down in (True, False): e = Q.CGEventCreateKeyboardEvent(None, code, down); Q.CGEventSetFlags(e, flags); post(e)
end = time.time() + 120
while time.time() < end and not any(w["rect"][2] > 700 for w in wins()) and p.poll() is None: time.sleep(.5)
time.sleep(8); say("LYNX", "runs" if p.poll() is None else f"ended {p.poll()}"); say("windows", wins()); say("picture", shot("1-start"))
main = max(wins(), key=lambda w: w["rect"][2] * w["rect"][3], default=None)
if main:
    sys.path.insert(0, "tools"); import ui_monkey
    client = ui_monkey.Client(prof / "control/connection.json")
    def call(op, a={}):
        try: return client.call(op, a)
        except Exception as e: return {"error": repr(e)[:200]}
    say("ui.window", call("ui.window")); call("ui.welcome", {"choice": "skip"}); time.sleep(2)
    x, y, w, h = main["rect"]; click(x + w // 2, y + 12); time.sleep(.5)
    at = call("ui.find", {"target": "text:File"}); say("File is at", at)
    say("in front", str(__import__("AppKit").NSWorkspace.sharedWorkspace().frontmostApplication().localizedName()))
    before = {q["id"] for q in wins()}; key(15, Q.kCGEventFlagMaskCommand); time.sleep(3)  # Cmd+R
    say("after Cmd+R, new windows", [q for q in wins() if q["id"] not in before]); f = call("ui.find", {"target": "text:Export..."}); say("the Export button", f); shot("2-cmd-r")
    c = (f or {}).get("control", {}).get("screen") if isinstance(f, dict) else None
    if c:
        before = {q["id"] for q in wins()}; k = (call("ui.window") or {}).get("scale", 1.0) or 1.0
        for name, s in (("as given", 1.0), ("times the scale", k)):
            click((c["x"] + c["width"] / 2) * s, (c["y"] + c["height"] / 2) * s); time.sleep(3); new = [q for q in wins() if q["id"] not in before]
            say(f"after the click on Export... ({name})", new); shot("3-export-" + name.replace(" ", "-"))
            if new: break
    key(53); time.sleep(1); key(53); time.sleep(1); shot("4-escape"); say("windows at the end", wins())
if p.poll() is None:
    key(12, Q.kCGEventFlagMaskCommand); time.sleep(4); shot("5-cmd-q"); say("after Cmd+Q", "runs" if p.poll() is None else f"ended {p.poll()}")
if p.poll() is None: p.kill(); p.wait()
(out / "probe.json").write_text(json.dumps(said, indent=1, default=str))
