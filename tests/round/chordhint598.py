#!/usr/bin/env python3
"""chordhint598.py <name> <app> <folder>: issue #598 by a user's own input (chordhint598.sh).

The Chord helper with no chord selected, in the Pattern, Clip-launch and Simple layouts: the hint "Select a chord in the Piano
roll: two or more notes that play together" must read whole, with no "Key" / "Mode" drawn over it (0.1.35.1 drew both names).

Set-up by files and --demo operations (none of them the action under test): a fresh profile of a user who has answered the
first start, and the layout (ui.layout). The action under test is real X input from outside LYNX (xdotool): a click on the
menu bar's "Tools", the popup's "Chord helper..." entry found by OCR (tesseract) of the new X window and clicked. The Chord
helper's header is then read by OCR from the screen's picture. Writes <folder>/result.json and the pictures."""
import difflib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))
from remote_control import Client  # noqa: E402

from PIL import Image, ImageOps  # noqa: E402

HINT = "Select a chord in the Piano roll: two or more notes that play together"
name, app, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
folder.mkdir(parents=True, exist_ok=True)
result = {"name": name, "layouts": {}, "errors": []}


def say(*parts):
    print(f"[{name}] " + " ".join(str(p) for p in parts), flush=True)


def run(*args):
    return subprocess.run([str(a) for a in args], capture_output=True, text=True)


def xdo(*args):
    r = run("xdotool", *args)
    if r.returncode != 0:
        say("xdotool", *args, "failed:", r.stderr.strip())
    return r.stdout.strip()


def shot(path):
    run("import", "-window", "root", path)
    return Image.open(path).convert("RGB")


def norm(s):
    return re.sub(r"[^a-z]", "", s.lower())


def prep(img):
    g = ImageOps.grayscale(img)
    if sum(g.resize((1, 1), Image.BILINEAR).getdata()) < 128:
        g = ImageOps.invert(g)
    return ImageOps.autocontrast(g).resize((g.width * 3, g.height * 3), Image.LANCZOS)


def ocr(img, psm=6):
    tmp = folder / "ocr-tmp.png"
    prep(img).save(tmp)
    return run("tesseract", tmp, "stdout", "--psm", str(psm)).stdout


def ocr_lines(img):
    """[(text, (x0, y0, x1, y1))] of a picture's lines"""
    tmp = folder / "ocr-tmp.png"
    prep(img).save(tmp)
    lines = {}
    for row in run("tesseract", tmp, "stdout", "--psm", "6", "tsv").stdout.splitlines()[1:]:
        c = row.split("\t")
        if len(c) < 12 or not c[11].strip():
            continue
        key = (c[2], c[3], c[4])
        x, y, w_, h_ = (int(v) // 3 for v in c[6:10])
        t, b = lines.get(key, ("", None))
        box = (x, y, x + w_, y + h_) if b is None else (min(b[0], x), min(b[1], y), max(b[2], x + w_), max(b[3], y + h_))
        lines[key] = ((t + " " + c[11]).strip(), box)
    return sorted(lines.values(), key=lambda l: l[1][1])


def windows():
    out = run("xwininfo", "-root", "-children").stdout
    found = {}
    for m in re.finditer(r"^\s+(0x[0-9a-f]+) .*?\s(\d+)x(\d+)\+(-?\d+)\+(-?\d+)\s", out, re.M):
        info = run("xwininfo", "-id", m.group(1)).stdout
        if "IsViewable" in info:
            ax = re.search(r"Absolute upper-left X:\s+(-?\d+)", info)
            ay = re.search(r"Absolute upper-left Y:\s+(-?\d+)", info)
            found[m.group(1)] = (int(ax.group(1)), int(ay.group(1)), int(m.group(2)), int(m.group(3)))
    return found


def ratio(a, b):
    return round(difflib.SequenceMatcher(None, norm(a), norm(b)).ratio(), 3)


def helper_header(tag, row):
    """Tools > Chord helper... by real clicks; the helper's header read by OCR (None, with row['error'], when a step fails)"""
    # the menu bar's "Tools", by a real click
    t = client.call("ui.find", {"target": "menu:Tools"})
    r = (t.get("control") or {}).get("screen") if t.get("found", True) else None
    if not r:
        row["error"] = "no Tools in the menu bar"
        say(row["error"], t)
        shot(folder / f"{tag}-x-no-tools.png")
        return None
    xdo("mousemove", r["x"] + r["width"] // 2, r["y"] + r["height"] // 2)
    time.sleep(0.4)
    before = windows()
    xdo("click", 1)
    time.sleep(1.5)
    new = {k: v for k, v in windows().items() if (k not in before or before[k] != v) and v[2] > 40 and v[3] > 40}
    img = shot(folder / f"{tag}-1-tools.png")
    if not new:
        row["error"] = "the Tools menu did not open"
        say(row["error"])
        return None
    x0, y0 = min(v[0] for v in new.values()), min(v[1] for v in new.values())
    x1, y1 = max(v[0] + v[2] for v in new.values()), max(v[1] + v[3] for v in new.values())
    crop = img.crop((x0, y0, x1, y1))
    crop.save(folder / f"{tag}-1-tools-crop.png")
    best = max(((ratio("Chord helper...", l[0][:16]), l) for l in ocr_lines(crop)), key=lambda b: b[0], default=(0, None))
    if best[0] < 0.85:
        row["error"] = "no 'Chord helper...' in the Tools menu"
        say(row["error"], [l[0] for l in ocr_lines(crop)])
        xdo("key", "Escape")
        return None
    b = best[1][1]
    xdo("mousemove", x0 + (b[0] + b[2]) // 2, y0 + (b[1] + b[3]) // 2)
    time.sleep(0.4)
    xdo("click", 1)
    time.sleep(2.5)
    # the Chord helper: its window (Pattern layout) or its panel; the header is the strip with the hint
    w = client.call("ui.find", {"target": "window:chordHelper"})
    cr = (w.get("control") or {}).get("screen") if w.get("found", True) else None
    img = shot(folder / f"{tag}-2-helper.png")
    if not cr:
        row["error"] = "the Chord helper did not open"
        say(row["error"], w)
        return None
    header = img.crop((cr["x"], cr["y"], cr["x"] + min(cr["width"], 900), cr["y"] + 56))
    header.save(folder / f"{tag}-3-header.png")
    text = " ".join(ocr(header).split())
    row["header"] = text
    return text


profile = folder / "profile"
settings = profile / "LYNX"
settings.mkdir(parents=True, exist_ok=True)
(folder / "home/.config").mkdir(parents=True, exist_ok=True)
(settings / "setup-done.txt").write_text("")
(settings / "onboarding.txt").write_text("choice=skip\npending=0\n")
(settings / "updates.txt").write_text("automatic=0\n")
(settings / "ui-options.txt").write_text("startPage=0\n")
discovery = profile / "control/connection.json"
env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), HOME=str(folder / "home"), XDG_CONFIG_HOME=str(folder / "home/.config"),
           LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(discovery), LYNX_OFFLINE="1", LYNX_NO_FL="1")
proc = subprocess.Popen([app, "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / "app.log", "wb"),
                        stderr=subprocess.STDOUT, cwd=str(folder))
client = None
try:
    deadline = time.time() + 120
    while time.time() < deadline:
        if proc.poll() is not None:
            raise RuntimeError(f"LYNX ended at the start (exit {proc.returncode})")
        if discovery.exists():
            try:
                client = Client(discovery)
                client.call("ui.window")
                break
            except Exception:
                client = None
        time.sleep(0.5)
    if client is None:
        raise RuntimeError("no Remote Control answer in 120 s")
    time.sleep(3)
    try:
        client.call("ui.welcome", {"choice": "skip"})
    except Exception as e:  # (no welcome card: fine)
        say("ui.welcome:", e)
    for layout in ("pattern", "clipLaunch", "simple"):
        row = {"layout": layout}
        result["layouts"][layout] = row
        try:
            say("layout", layout, client.call("ui.layout", {"style": layout}))
        except Exception as e:
            row["error"] = f"ui.layout {layout}: {e}"
            say(row["error"])
            continue
        time.sleep(2.5)
        text = helper_header(layout, row)
        if text is None:
            continue
        # the hint's words as read, against the hint; the two names are words that are not in the hint
        # (the hint's own letters against as many letters read from the start: what follows it, "Hear on hover", is not the hint)
        want = norm(HINT)
        row["hintRatio"] = round(difflib.SequenceMatcher(None, want, norm(text)[:len(want)]).ratio(), 3)
        words = set(re.findall(r"[A-Za-z]+", text))
        row["keyOrModeSeen"] = sorted(w_ for w_ in words if w_ in ("Key", "Mode"))
        row["whole"] = row["hintRatio"] >= 0.93 and not row["keyOrModeSeen"]
        say(f"{layout}: header reads {text!r}; against the hint {row['hintRatio']}; Key/Mode words {row['keyOrModeSeen']}")
        xdo("key", "Escape")  # (closes the helper's window; a next layout opens it again)
        time.sleep(0.8)
    # 192d's row the other way round: with a chord selected the names stand beside their chips (Pattern layout). The project
    # (a C major triad in pattern 1) is opened by ui.open (set-up); the Piano roll by F7 and its notes selected by Ctrl+A
    # (real keys), then Tools > Chord helper... as above
    row = {"layout": "pattern, a chord selected"}
    result["chord"] = row
    chord = folder / "chord.lynx"
    chord.write_text(json.dumps({"format": "lynx-project", "version": 1, "bpm": 120, "currentPattern": 0,
                                 "channels": [{"name": "Chord", "volume": 0.78125, "pan": 0.0, "muted": False, "mixer": 1}],
                                 "patterns": [{"name": "Pattern 1", "notes": [[0, 960, 0, 60, 0.8], [0, 960, 0, 64, 0.8], [0, 960, 0, 67, 0.8]]}]}))
    try:
        client.call("ui.layout", {"style": "pattern"})
        say("chord project:", client.call("ui.open", {"file": str(chord)}))
        time.sleep(3)
        # (coordinator) is F7 LYNX's or the check's? A real click on an empty place of the main window (the Browser's
        # empty lower part: it selects nothing), then which X window has the keyboard and whose it is, then F7; then F9
        # in the same state: if F9 opens the Mixer and F7 no Piano roll, LYNX got the keys and F7 did not work
        win = client.call("ui.window").get("screen") or {}
        xdo("mousemove", win.get("x", 0) + 150, win.get("y", 0) + win.get("height", 800) - 220)
        time.sleep(0.3)
        xdo("click", 1)
        time.sleep(0.6)
        fw = xdo("getwindowfocus")
        row["focus"] = {"window": fw, "name": xdo("getwindowname", fw) if fw else "", "pid": xdo("getwindowpid", fw) if fw else "", "lynxPid": str(proc.pid)}
        say("keyboard focus before F7:", row["focus"])
        xdo("key", "F7")
        time.sleep(2)
        roll = client.call("ui.find", {"target": "panelmenu:pianoRoll"})
        row["pianoRollShown"] = bool(roll.get("found", True) and roll.get("control"))
        say("Piano roll after F7:", row["pianoRollShown"])
        row["f7OpenedPianoRoll"] = row["pianoRollShown"]
        if not row["pianoRollShown"]:
            mix0 = client.call("ui.find", {"target": "panelmenu:mixer"})
            xdo("key", "F9")
            time.sleep(1.5)
            mix = client.call("ui.find", {"target": "panelmenu:mixer"})
            row["f9"] = {"mixerBefore": bool(mix0.get("found", True) and mix0.get("control")), "mixerAfter": bool(mix.get("found", True) and mix.get("control"))}
            say("F9 in the same state, Mixer before/after:", row["f9"])
            shot(folder / "chord-0a-after-f9.png")
            if row["f9"]["mixerAfter"] != row["f9"]["mixerBefore"]:
                xdo("key", "F9")  # (back as it was)
                time.sleep(1)
            # (F7 did not reach it in runs 52276571711 / 52322673383: the channel's own note preview, right of its name button,
            # opens its Piano roll on a click, as FL's does)
            ch = client.call("ui.find", {"target": "text:Chord"})
            cr = (ch.get("control") or {}).get("screen") if ch.get("found", True) else None
            if cr:
                xdo("mousemove", cr["x"] + cr["width"] + 60, cr["y"] + cr["height"] // 2)
                time.sleep(0.4)
                xdo("click", 1)
                time.sleep(2)
                roll = client.call("ui.find", {"target": "panelmenu:pianoRoll"})
                row["pianoRollShown"] = bool(roll.get("found", True) and roll.get("control"))
                row["pianoRollBy"] = "a click on the channel's note preview"
                say("Piano roll after a click on the channel's notes:", row["pianoRollShown"])
            shot(folder / "chord-0b-after-click.png")
        xdo("key", "ctrl+a")
        time.sleep(1)
        shot(folder / "chord-0-roll.png")
        text = helper_header("chord", row)
        if text is not None:
            row["header"] = text
            words = set(re.findall(r"[A-Za-z]+", text))
            row["keyOrModeSeen"] = sorted(w_ for w_ in words if w_ in ("Key", "Mode"))
            row["namesShown"] = row["keyOrModeSeen"] == ["Key", "Mode"]
            say(f"chord: header reads {text!r}; Key/Mode words {row['keyOrModeSeen']}")
    except Exception as e:
        row["error"] = repr(e)
        say("chord row:", repr(e))
except Exception as e:
    result["errors"].append(repr(e))
    say("error:", repr(e))
finally:
    (folder / "result.json").write_text(json.dumps(result, indent=1))
    proc.terminate()
    try:
        proc.wait(10)
    except Exception:
        proc.kill()
