#!/usr/bin/env python3
"""welcomefile193d.py <name> <app> <folder>: the first run's welcome card ("Where are you coming from?") and a project given
to open at the start (195o's find, round 193d). No --demo (a file after --demo is not opened): LYNX starts as a user starts it,
by its program with or without a project, on a fresh profile. What each start showed: LYNX's own start-up trace (the profile's
startup.log, emptied before each start: "after the window: welcome card shown" / "... waits ..."), checked by OCR of the
screen's picture ("Where are you coming from?").
  A (195o): 1. a plain start; the card is left unanswered and LYNX is ended (SIGTERM, as in 195o's run). 2. a start with a
     project. 3. a plain start.
  B: 1. the very first start with a project (a double click on a .lynx before LYNX was ever opened). 2. a plain start.
Writes <folder>/result.json and a picture per start."""
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time

from PIL import Image, ImageOps

name, app, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
folder.mkdir(parents=True, exist_ok=True)
result = {"name": name, "starts": {}, "errors": []}
project = folder / "song193d.lynx"
project.write_text(json.dumps({"format": "lynx-project", "version": 1, "bpm": 124}))


def say(*parts):
    print(f"[{name}] " + " ".join(str(p) for p in parts), flush=True)


def ocr(path):
    g = ImageOps.grayscale(Image.open(path))
    if sum(g.resize((1, 1)).getdata()) < 128:
        g = ImageOps.invert(g)
    g = ImageOps.autocontrast(g).resize((g.width * 2, g.height * 2))
    tmp = folder / "ocr.png"
    g.save(tmp)
    return subprocess.run(["tesseract", str(tmp), "stdout", "--psm", "11"], capture_output=True, text=True).stdout


def start(tag, profile, with_file):
    for t in profile.rglob("startup.log") if profile.exists() else []:
        t.write_text("")  # (emptied: what it says afterwards is this start's)
    env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), HOME=str(profile / "home"), XDG_CONFIG_HOME=str(profile / "home/.config"),
               LYNX_OFFLINE="1", LYNX_NO_FL="1")
    (profile / "home/.config").mkdir(parents=True, exist_ok=True)
    args = [app] + ([str(project)] if with_file else [])
    proc = subprocess.Popen(args, env=env, stdin=subprocess.DEVNULL, stdout=open(folder / f"{tag}.log", "wb"), stderr=subprocess.STDOUT,
                            cwd=str(folder))
    time.sleep(28)
    pic = folder / f"{tag}.png"
    subprocess.run(["import", "-window", "root", str(pic)])
    text = "".join(t.read_text(errors="replace") for t in profile.rglob("startup.log"))
    marks = re.findall(r"after the window: (welcome card[^\n\r]*|card asked again|setup wizard shown)", text)
    seen = "comingfrom" in re.sub(r"[^a-z]", "", ocr(pic).lower())
    title = subprocess.run(["xdotool", "search", "--onlyvisible", "--name", "LYNX SHARE", "getwindowname"], capture_output=True, text=True).stdout
    row = {"file": with_file, "marks": marks, "cardSeen": seen, "windows": title.split("\n")[:3], "running": proc.poll() is None}
    result["starts"][tag] = row
    say(tag, "with the project" if with_file else "plain", "| trace:", marks, "| 'Where are you coming from' on the screen:", seen, "|", row["windows"])
    if proc.poll() is None:
        proc.send_signal(signal.SIGTERM)  # (the card unanswered, the app ended: 195o's step 1)
        try:
            proc.wait(15)
        except Exception:
            proc.kill()
    time.sleep(2)


try:
    a = folder / "profile-a"
    start("A1", a, False)
    start("A2", a, True)
    start("A3", a, False)
    b = folder / "profile-b"
    start("B1", b, True)
    start("B2", b, False)
except Exception as e:
    result["errors"].append(repr(e))
    say("error:", repr(e))
finally:
    (folder / "result.json").write_text(json.dumps(result, indent=1))
