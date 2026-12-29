#!/usr/bin/env python3
"""playhead604.py <name> <app> <folder>: where the Playlist's playhead sits after a click on the time ruler while the song
plays with Continuous scrolling on (PR #604, FKHR26: "Keep the dropped playhead position in continuous scrolling").

This records; it does not judge. Today's code holds the playhead at a third of the grid; the PR holds it where it was
dropped (clamped at 0.98 of the grid). FL Studio's own behaviour is measured elsewhere and decides.

LYNX starts as a user starts it with a project (the program and the .lynx file; --demo only so that this script can READ
where things are), on a fresh profile. Everything the user does is real X input (xdotool):
  1. the project opens: 640 one-bar pattern clips at 180 BPM in Song mode (14 minutes, so the end is never reached);
     the first-run welcome card, if it is up, is skipped (ui.welcome choice=skip: no input under test).
  2. Follow: the Playlist's Follow button is read (ui.find "follow", inside the Playlist); off, a left click turns it on.
  3. Continuous scrolling: a right click on the Follow button opens its menu, a left click on "Continuous scrolling".
     (Read back from the profile's ui-options.txt: playlistContinuousScroll=1.)
  4. Space plays. The script waits until the playhead has passed a third of the visible grid (the view scrolls).
     "pre-a" / "pre-b": two pictures 1.5 s apart (continuous scrolling: the playhead stands still on the screen).
  5. A left click on the time ruler at 75 % of the visible grid's width. Pictures right after it, at +2 s and at +5 s.
  6. Space (Stop: the position goes back to where the ruler was clicked): a picture 1 s later, stopped.
     Space (Play): a picture 3 s later.
  7. A left click on the ruler at 95 %: pictures at +2 s and +5 s.
  8. A left click on the ruler at 99 % (past the PR's 0.98 clamp): pictures at +2 s and +5 s. Space stops.
After each click the pointer is parked on the track headers, so no hover mark is in the grid.

Every picture is the whole screen (import -window root). The playhead is found in it by its colour (theme::colour::playhead,
the accent 0xffe5383b, drawn 1.5 px wide over the whole grid's height by PlaylistComponent::paintPlayheadAt): the column of
the grid with that red over most of the grid's height. A second reading comes from LYNX itself: the song position
(status positionTicks) placed by the Playlist's own cell geometry (ui.find "playlist" with a cell at that 16th).
Both are printed as fractions of the visible grid's width (0 = its left edge, 1 = its right edge).

Writes <folder>/result.json, <folder>/NN-<step>.png, <folder>/app.log. Exit 0 when every step ran and was measured in its
picture, else 1.
  playhead604.py --selftest <folder>: the picture detector alone, on drawn pictures (no LYNX)."""
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

BARS, BPM = 640, 180.0
PPQ, TPS = 960, 240  # (ticks per quarter, per 16th: src/core/Song.h)
RED = (0xE5, 0x38, 0x3B)  # theme::colour::playhead (= accent), src/ui/Theme.h


# --- the picture detector ----------------------------------------------------------------------------------------------

def is_red(r, g, b):
    # the playhead's red; not the glow trail left of it (at most 38 % of it over the dark grid), not the pattern clips
    return r >= 185 and g <= 115 and b <= 115 and r - max(g, b) >= 100


def pixels(path, box):
    """The RGB bytes of box = (x, y, w, h) of the picture (physical pixels): PIL, else ImageMagick."""
    x, y, w, h = box
    try:
        from PIL import Image
        with Image.open(path) as im:
            return im.convert("RGB").crop((x, y, x + w, y + h)).tobytes()
    except ImportError:
        tool = shutil.which("magick") or shutil.which("convert")
        if tool is None:
            raise RuntimeError("neither PIL nor ImageMagick to read the picture")
        out = subprocess.run([tool, str(path), "-crop", f"{w}x{h}+{x}+{y}", "+repage", "-depth", "8", "rgb:-"],
                             capture_output=True, timeout=120).stdout
        if len(out) != w * h * 3:
            raise RuntimeError(f"ImageMagick gave {len(out)} bytes for {w}x{h}")
        return out


def detect(path, box, row_step=3, need=0.75):
    """The playhead's column in box (physical pixels): x (absolute, the red columns' weighted centre), coverage (the share of
    sampled rows that are red in the best column), and every run of columns red over `need` of the rows."""
    x0, y0, w, h = box
    data = pixels(path, box)
    rows = list(range(0, h, row_step))
    counts = [0] * w
    for y in rows:
        base = y * w * 3
        for x in range(w):
            i = base + 3 * x
            if is_red(data[i], data[i + 1], data[i + 2]):
                counts[x] += 1
    n = max(1, len(rows))
    runs, run = [], []
    for x in range(w + 1):
        if x < w and counts[x] >= need * n:
            run.append(x)
        elif run:
            runs.append(run)
            run = []
    best = max(range(w), key=lambda x: counts[x]) if w else 0
    found = {"x": None, "coverage": round(counts[best] / n, 3) if w else 0.0, "bestColumn": x0 + best, "runs": []}
    for r in runs:
        weight = sum(counts[x] for x in r)
        found["runs"].append({"from": x0 + r[0], "to": x0 + r[-1], "x": round(x0 + sum(x * counts[x] for x in r) / weight, 2), "weight": weight})
    if found["runs"]:
        top = max(found["runs"], key=lambda r: r["weight"])
        found["x"] = top["x"]
    return found


def selftest(folder):
    """Draws two dark grid pictures with a playhead (a red 1-px column, a half-red column beside it, its glow trail and a red
    clip header across the grid) and checks the detector finds the line and nothing else."""
    from PIL import Image, ImageDraw
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    bad = 0
    for name, line, w, h in (("a", 700.25, 2000, 900), ("b", 1888.75, 2000, 900)):
        im = Image.new("RGB", (w, h), (0x1E, 0x22, 0x27))
        d = ImageDraw.Draw(im)
        for gx in range(0, w, 16):
            d.line([(gx, 0), (gx, h)], fill=(0x2A, 0x30, 0x36))
        d.rectangle([100, 200, 1990, 214], fill=(200, 60, 60))   # a red clip header across the grid (a row, not a column)
        d.rectangle([300, 300, 900, 380], fill=(0xBF, 0x91, 0x69))  # a pattern clip
        full = int(line)
        for k in range(14):  # the trail: 38 % of the red at the line, fading out over 14 px
            a = 0.38 * (14 - k) / 14
            c = tuple(int(a * RED[i] + (1 - a) * (0x1E, 0x22, 0x27)[i]) for i in range(3))
            d.line([(full - 1 - k, 0), (full - 1 - k, h)], fill=c)
        d.line([(full, 0), (full, h)], fill=RED)
        half = tuple(int(0.5 * RED[i] + 0.5 * (0x1E, 0x22, 0x27)[i]) for i in range(3))
        d.line([(full + 1, 0), (full + 1, h)], fill=half)
        p = folder / f"selftest-{name}.png"
        im.save(p)
        f = detect(p, (0, 0, w, h))
        good = f["x"] is not None and abs(f["x"] - full) <= 1 and len(f["runs"]) == 1
        print(("ok   " if good else "FAIL ") + f"selftest {name}: line drawn at {full}, found {f}")
        bad += not good
    return bad


# --- the run -----------------------------------------------------------------------------------------------------------

def write_project(path):
    # one 1-bar pattern (a kick and a hat), placed bar after bar on track 1: the format of tests/round/cutoffui192f.sh
    notes = [[s * TPS, 120, 0, 60, 0.8] for s in range(0, 16, 4)] + [[s * TPS, 120, 1, 64, 0.6] for s in range(0, 16, 2)]
    ch = lambda n: {"name": n, "instrument": "synth", "volume": 0.5, "pan": 0.0, "muted": False, "mixer": 0}
    bar = 4 * PPQ
    song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": BPM, "beatsPerBar": 4, "currentPattern": 0,
            "channels": [ch("Kick"), ch("Hat")], "patterns": [{"name": "Pattern 1", "notes": notes}], "automations": [],
            "playlist": [[0, 0, b * bar, bar, 0, 0, -1] for b in range(BARS)], "currentArrangement": 0, "mode": "song",
            "arrangements": [{"name": "Arrangement 1"}]}
    path.write_text(json.dumps(song))


def main(name, app, folder):
    import remote_control as rc
    folder = Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    work = Path(os.environ.get("TMPDIR", "/tmp")) / f"playhead604-{name}"
    shutil.rmtree(work, ignore_errors=True)
    for sub in ("home/.config", "profile", "tmp"):
        (work / sub).mkdir(parents=True, exist_ok=True)
    profile = work / "profile"
    project = work / "song604.lynx"
    write_project(project)
    result = {"name": name, "app": app, "errors": [], "notes": [], "geometry": {}, "steps": [], "complete": False}

    def say(*parts):
        print(f"[{name}] " + " ".join(str(p) for p in parts), flush=True)

    def note(text):
        result["notes"].append(text)
        say(text)

    def error(text):
        result["errors"].append(text)
        say("ERROR " + text)

    def save():
        (folder / "result.json").write_text(json.dumps(result, indent=1))

    env = dict(os.environ, HOME=str(work / "home"), XDG_CONFIG_HOME=str(work / "home/.config"), LYNX_PROFILE_DIR=str(profile),
               TMPDIR=str(work / "tmp"), LYNX_OFFLINE="1", LYNX_NO_FL="1")
    os.environ["LYNX_PROFILE_DIR"] = str(profile)  # (remote_control.default_discovery: this profile's connection file)
    proc = subprocess.Popen([app, str(project), "--demo"], env=env, stdin=subprocess.DEVNULL, stdout=open(folder / "app.log", "wb"),
                            stderr=subprocess.STDOUT, cwd=str(work))

    def call(op, tries=12, **args):
        last = None
        for i in range(tries):
            try:
                return rc.Client(rc.default_discovery()).call(op, args)
            except Exception as e:
                last = e
                if i + 1 < tries:
                    time.sleep(0.5)
        return {"error": repr(last)}

    def find(target, tries=2, **extra):
        f = call("ui.find", tries, target=target, **extra)
        return f.get("control") if isinstance(f, dict) and f.get("found") else None

    def wait_for(target, seconds=10):
        for _ in range(int(seconds * 2)):
            c = find(target, 1)
            if c:
                return c
            time.sleep(0.5)
        return None

    xdo = lambda *a: subprocess.run(["xdotool", *map(str, a)], check=False, timeout=20, capture_output=True, text=True).stdout
    shots = [0]

    def shot(step):
        shots[0] += 1
        p = folder / f"{shots[0]:02d}-{step}.png"
        subprocess.run(["import", "-window", "root", str(p)], stdin=subprocess.DEVNULL, check=False, timeout=60)
        return p

    try:
        # 1. LYNX is up with the project
        st = {}
        for _ in range(120):
            st = call("status", 1)
            if isinstance(st, dict) and "error" not in st and str(st.get("project", {}).get("path", "")).endswith("song604.lynx"):
                break
            if proc.poll() is not None:
                break
            time.sleep(1)
        if proc.poll() is not None:
            error(f"LYNX ended at the start (exit {proc.returncode})")
            return result
        if not str(st.get("project", {}).get("path", "")).endswith("song604.lynx"):
            error(f"the project did not open (status: {json.dumps(st)[:300]})")
            return result
        say(f"LYNX {st.get('appVersion')}: project {st['project']['path']}, {st.get('bpm')} BPM, song mode {st.get('songMode')}")
        time.sleep(3)
        welcome = call("ui.welcome", 2, choice="skip")
        say("welcome card skipped:", json.dumps(welcome)[:200])
        time.sleep(1.5)
        ids = xdo("search", "--onlyvisible", "--name", "^LYNX SHARE").split()
        if ids:
            xdo("windowactivate", "--sync", ids[-1])
            time.sleep(0.8)
        win = call("ui.window", 3)
        scale = float(win.get("scale", 1.0) or 1.0) if isinstance(win, dict) else 1.0
        say("main window:", json.dumps(win)[:300])
        listed = call("ui.list", 2, limit=2000)
        (folder / "controls.json").write_text(json.dumps(listed, indent=1)[:2_000_000])
        P = lambda v: int(round(v * scale))  # (LYNX's logical pixels -> the screen's)

        pl = find("playlist", 4)
        if not pl:
            say("the Playlist is not showing: F5")
            xdo("key", "F5")
            pl = wait_for("playlist", 5)
        if not pl:
            error("no Playlist on the screen")
            shot("no-playlist")
            return result
        prect = pl["screen"]
        time.sleep(1.0)
        # geometry, before Play (the view at the song's start): the grid's left edge = the x of the song's first 16th
        c0 = find("playlist", 3, cell={"row": 0, "column": 0})
        steps_per_bar = int(st.get("barTicks", 4 * PPQ)) // TPS
        c8 = None
        for bars in (8, 4, 1):
            c8 = find("playlist", 2, cell={"row": 0, "column": bars * steps_per_bar})
            if c8:
                break
        if not c0 or not c8:
            error(f"the Playlist's cells were not found ({c0}, {c8})")
            return result
        ppt = (c8["screen"]["x"] - c0["screen"]["x"]) / (bars * steps_per_bar * TPS)  # (logical px per tick)
        left = c0["screen"]["x"]
        right = prect["x"] + prect["width"] - 12  # (PlaylistComponent::scrollBarSize: the vertical bar right of the grid)
        top = c0["screen"]["y"]
        bottom = prect["y"] + prect["height"] - 12
        width = right - left
        ruler_y = prect["y"] + 48 + 12  # (PlaylistComponent::rulerTop = 32 + 16; the ruler is 24 tall: its middle)
        geo = {"playlist": prect, "gridLeft": left, "gridRight": right, "gridWidth": width, "gridTop": top, "playlistBottom": bottom,
               "rulerY": ruler_y, "pixelsPerBar": round(ppt * steps_per_bar * TPS, 3), "scale": scale, "headerWidth": left - prect["x"]}
        result["geometry"] = geo
        say("geometry (logical px):", json.dumps(geo))
        if not (40 <= left - prect["x"] <= 800 and width > 300 and top >= prect["y"] + 72 and ppt > 0):
            error("the Playlist's geometry does not look right")
            return result
        # the rows the detector looks at: the upper 60 % of the grid below the ruler (always grid, whatever is at its bottom)
        box = (P(left), P(top + 2), P(right) - P(left), max(20, P(top + 0.6 * (bottom - top)) - P(top + 2)))
        park = (prect["x"] + 8, top + 20)  # the track headers' column: no hover mark in the grid

        def move(x, y):
            xdo("mousemove", P(x), P(y))
            time.sleep(0.25)

        def click(x, y, button=1):
            move(x, y)
            xdo("click", button)

        def read_x():
            s = call("status", 2)
            pos = s.get("positionTicks") if isinstance(s, dict) else None
            if pos is None:
                return None, None, s
            col = int(pos // TPS)
            c = find("playlist", 1, cell={"row": 0, "column": col})
            if not c:
                return None, pos, s
            return c["screen"]["x"] + (pos - col * TPS) * ppt, pos, s

        def measure(step, since=None):
            p = shot(step)
            rx, pos, s = read_x()
            try:
                f = detect(p, box)
            except Exception as e:
                f = {"x": None, "error": repr(e), "runs": [], "coverage": 0.0}
            px = f["x"] / scale if f.get("x") is not None else None
            row = {"step": step, "after": round(time.time() - since, 2) if since else None, "picture": p.name,
                   "pictureX": round(px, 2) if px is not None else None,
                   "pictureFraction": round((px - left) / width, 4) if px is not None else None,
                   "coverage": f.get("coverage"), "redRuns": f.get("runs"),
                   "readX": round(rx, 2) if rx is not None else None,
                   "readFraction": round((rx - left) / width, 4) if rx is not None else None,
                   "positionBars": round(pos / (steps_per_bar * TPS), 3) if pos is not None else None,
                   "playing": s.get("playing") if isinstance(s, dict) else None}
            if px is not None and rx is not None and abs(px - rx) > 4:
                row["mismatch"] = f"the picture and LYNX's own geometry differ by {px - rx:.1f} px"
            result["steps"].append(row)
            pf = f"{row['pictureFraction']:.4f}" if row["pictureFraction"] is not None else "none"
            rf = f"{row['readFraction']:.4f}" if row["readFraction"] is not None else "none"
            say(f"{step:<14} picture x={row['pictureX']} fraction={pf} (coverage {row['coverage']}, red runs {len(row['redRuns'])}) | "
                f"read x={row['readX']} fraction={rf} | bar {row['positionBars']} playing {row['playing']} | grid {left}..{right}"
                + (f" | {row['mismatch']}" if "mismatch" in row else ""))
            save()
            return row

        def wait_until(t0, seconds):
            rest = t0 + seconds - time.time()
            if rest > 0:
                time.sleep(rest)

        shot("opened")
        # 2. Follow on
        fb = find("follow", 3)
        inside = lambda r: r and prect["x"] <= r["x"] and r["x"] + r["width"] <= prect["x"] + prect["width"] and prect["y"] <= r["y"] <= prect["y"] + 48
        if not fb or not inside(fb["screen"]):
            error(f"the Playlist's Follow button was not found in its toolbar ({fb})")
            return result
        say(f"Follow button at {fb['screen']}, on={fb.get('on')}")
        if not fb.get("on"):
            r = fb["screen"]
            click(r["x"] + r["width"] / 2, r["y"] + r["height"] / 2)
            time.sleep(0.8)
            fb = find("follow", 3)
            say(f"Follow clicked: on={fb.get('on') if fb else None}")
        if not fb or not fb.get("on"):
            error("Follow is not on")
            return result
        # 3. Continuous scrolling, from the Follow button's right-click menu
        r = fb["screen"]
        click(r["x"] + r["width"] / 2, r["y"] + r["height"] / 2, 3)
        item = wait_for("menu:Continuous scrolling", 5)
        shot("follow-menu")
        if not item:
            error("the Follow button's right-click menu has no \"Continuous scrolling\"")
            return result
        ir = item["screen"]
        move(ir["x"] + ir["width"] / 2, ir["y"] + ir["height"] / 2)
        time.sleep(0.4)
        xdo("click", 1)
        time.sleep(1.0)
        saved = ""
        for _ in range(20):
            saved = "".join(t.read_text(errors="replace") for t in profile.rglob("ui-options.txt"))
            if re.search(r"^playlistContinuousScroll=1", saved, re.M):
                break
            time.sleep(0.5)
        cont = bool(re.search(r"^playlistContinuousScroll=1", saved, re.M))
        result["geometry"]["continuousSaved"] = cont
        if cont:
            say("Continuous scrolling: on (ui-options.txt playlistContinuousScroll=1)")
        else:
            note("ui-options.txt does not say playlistContinuousScroll=1 (yet); the pre-a/pre-b pictures tell whether the view scrolls continuously")
        if find("menu:Continuous scrolling", 1):
            xdo("key", "Escape")  # (the menu still up: closed)
            time.sleep(0.5)
        move(*park)
        # 4. Play, until the view scrolls
        if ids:
            xdo("windowactivate", "--sync", ids[-1])
            time.sleep(0.5)
        xdo("key", "space")
        lead_ticks = (width / 3.0) / ppt
        need_ticks = lead_ticks + 2 * steps_per_bar * TPS
        ticks_per_second = BPM * PPQ / 60.0
        limit = min(360.0, need_ticks / ticks_per_second * 1.5 + 30)
        say(f"Space: playing; waiting for bar {need_ticks / (steps_per_bar * TPS):.1f} (a third of the grid + 2 bars), at most {limit:.0f} s")
        t0, s = time.time(), {}
        while time.time() - t0 < limit:
            s = call("status", 2)
            if isinstance(s, dict) and s.get("playing") and (s.get("positionTicks") or 0) >= need_ticks:
                break
            if time.time() - t0 > 8 and isinstance(s, dict) and not s.get("playing"):
                break
            time.sleep(1)
        if not (isinstance(s, dict) and s.get("playing")):
            shot("not-playing")
            error(f"Space did not start the song (status: {json.dumps(s)[:300]}; no sound device?)")
            return result
        if (s.get("positionTicks") or 0) < need_ticks:
            error(f"the playhead did not pass a third of the grid in {limit:.0f} s")
            return result
        if not s.get("songMode"):
            note("status says the song is not in Song mode")
        measure("pre-a")
        time.sleep(1.5)
        measure("pre-b")

        # 5-8. the clicks on the ruler
        def ruler_click(frac):
            x = left + frac * width
            move(x, ruler_y)
            time.sleep(0.2)
            xdo("click", 1)
            t = time.time()
            move(*park)
            return t, x

        t, x = ruler_click(0.75)
        say(f"ruler clicked at x={x:.1f} (75 %)")
        result["geometry"]["click75"] = round(x, 2)
        measure("click75+0", t)
        wait_until(t, 2.0)
        measure("click75+2s", t)
        wait_until(t, 5.0)
        measure("click75+5s", t)
        xdo("key", "space")
        ts = time.time()
        say("Space: stop")
        wait_until(ts, 1.0)
        measure("stopped+1s", ts)
        xdo("key", "space")
        tp = time.time()
        say("Space: play")
        wait_until(tp, 3.0)
        measure("replay+3s", tp)
        for frac, tag in ((0.95, "click95"), (0.99, "click99")):
            t, x = ruler_click(frac)
            say(f"ruler clicked at x={x:.1f} ({int(frac * 100)} %)")
            result["geometry"][tag] = round(x, 2)
            wait_until(t, 2.0)
            measure(f"{tag}+2s", t)
            wait_until(t, 5.0)
            measure(f"{tag}+5s", t)
        xdo("key", "space")
        time.sleep(1.0)
        shot("end")
        want = ["pre-a", "pre-b", "click75+0", "click75+2s", "click75+5s", "stopped+1s", "replay+3s", "click95+2s", "click95+5s", "click99+2s", "click99+5s"]
        got = {r["step"]: r for r in result["steps"]}
        missing = [w for w in want if w not in got or got[w]["pictureFraction"] is None]
        if missing:
            error("no playhead found in the picture of: " + ", ".join(missing))
        if proc.poll() is not None:
            error(f"LYNX ended during the check (exit {proc.returncode})")
        result["complete"] = not result["errors"]
        return result
    except Exception as e:
        error(repr(e))
        return result
    finally:
        save()
        if proc.poll() is None:
            proc.send_signal(signal.SIGTERM)
            try:
                proc.wait(15)
            except Exception:
                proc.kill()
                proc.wait(10)
        save()


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--selftest":
        sys.exit(1 if selftest(sys.argv[2]) else 0)
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    r = main(sys.argv[1], sys.argv[2], sys.argv[3])
    sys.exit(0 if r.get("complete") else 1)
