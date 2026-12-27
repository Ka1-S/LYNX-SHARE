#!/usr/bin/env python3
"""Clicks LYNX through its own update as a user does: Settings (command + comma) > Check now > Update > Restart now (> Discard or Save).
Every one of these is a real key press or mouse click (CGEventPost, mac2/box.c, $BOX); LYNX's --demo operations only say where a
button is (ui.find, ui.window) and whether it is there yet.
drive.py <shots folder> [dirty]   Exit 0 = Restart now was clicked; dirty: the project is changed first, and saved in the prompt."""
import subprocess, sys, time
from pathlib import Path
import real
from real import say, call, good, until, click, settings, shot

real.shots = Path(sys.argv[1])
dirty = len(sys.argv) > 2 and sys.argv[2] == 'dirty'


if until("LYNX answers", "status", 120) is None:
    sys.exit(2)
say("welcome", call("ui.welcome", choice="skip"))
time.sleep(2)
shot("1-open")
found = False
for attempt in range(2):  # (GitHub's anonymous limit is shared by all machines behind the runner's address)
    if not good(call("ui.find", target="text:Check now")):
        settings()
        if not until("Settings is open", "ui.find", 8, target="text:Check now"):
            subprocess.run(["/usr/bin/osascript", "-e", 'tell application id "com.ka1-s.lynx" to activate'], check=False)  # (as a click in the Dock)
            say("LYNX brought to the front"); time.sleep(1); settings()
    if click("Check now") is None:
        shot("x-no-check")
        sys.exit(3)
    if until("the bar", "ui.find", 25, target="text:Skip this version"):
        found = True
        break
    shot(f"2-check-{attempt}")
    for button in ("OK",):
        click(button, 3)
    time.sleep(20)
if not found:
    sys.exit(4)
settings()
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
    click("Discard", 4)  # (only when the project counts as changed)
sys.exit(0)
