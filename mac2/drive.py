#!/usr/bin/env python3
"""Clicks the released LYNX through its own update, by its --demo operations: Settings > Check now > Update > Restart now.
drive.py <shots folder> [dirty]   Exit 0 = Restart now was clicked; dirty: the project is changed first, and saved in the prompt."""
import subprocess, sys, time
from pathlib import Path
import remote_control as rc

shots = Path(sys.argv[1])
dirty = len(sys.argv) > 2 and sys.argv[2] == 'dirty'


def say(*a):
    print(time.strftime("%H:%M:%S"), *a, flush=True)


def call(op, **args):
    try:
        return rc.Client(rc.default_discovery()).call(op, args)
    except Exception as e:  # (the window is busy, or not there yet)
        return {"ok": False, "error": repr(e)}


def shot(name):
    if sys.platform == "darwin":
        subprocess.run(["/usr/sbin/screencapture", "-x", str(shots / (name + ".png"))], check=False)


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


def click(text, seconds=30):
    return until("click " + text, "ui.click", seconds, target="text:" + text)


if until("LYNX answers", "status", 120) is None:
    sys.exit(2)
say("welcome", call("ui.welcome", choice="skip"))
time.sleep(2)
shot("1-open")
found = False
for attempt in range(2):  # (GitHub's anonymous limit is shared by all machines behind the runner's address)
    if not good(call("ui.find", target="text:Check now")):
        say("settings", call("ui.action", id="view.settings"))
    if click("Check now") is None:
        shot("x-no-check")
        sys.exit(3)
    if until("the bar", "ui.find", 25, target="text:Skip this version"):
        found = True
        break
    shot(f"2-check-{attempt}")
    for button in ("OK",):
        say(button, call("ui.click", target="text:" + button))
    time.sleep(20)
if not found:
    sys.exit(4)
call("ui.action", id="view.settings")
time.sleep(1)
shot("3-bar")
if dirty:
    now = call("session.inspect")
    keys = {k: v for k, v in {"expectedProjectId": now.get("projectId"), "expectedRevision": now.get("revision"), "expectedEpoch": now.get("controlEpoch")}.items() if v is not None}
    answer = call("tempo.set", bpm=97, **keys)
    say("tempo 97", answer)
    if not good(answer):
        sys.exit(8)
if click("Update") is None:
    sys.exit(5)
if until("Restart now is there", "ui.find", 600, 2.0, target="text:Restart now") is None:
    shot("x-not-ready")
    sys.exit(6)
shot("4-ready")
if len(sys.argv) > 3:  # (what happens to the staged app before the click)
    say("before the click:", subprocess.run(["/bin/bash", sys.argv[3]]).returncode)
if click("Restart now") is None:
    sys.exit(7)
time.sleep(1)
shot("5-clicked")
if dirty:
    if click("Save") is None:
        shot("x-no-question")
        sys.exit(9)
else:
    say("Discard", call("ui.click", target="text:Discard"))  # (only when the project counts as changed)
sys.exit(0)
