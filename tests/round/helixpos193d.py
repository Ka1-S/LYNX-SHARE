#!/usr/bin/env python3
"""Round 193d (195r's reading of 0.1.35.1): Helix's wave display read frames before its table for an oscillator position
below 0 or NaN, and LYNX crashed as soon as Helix's window painted. helixpos193d.sh runs this.

helixpos193d.py seed <file.lynx>                     a project: one Helix channel, a short pattern, one clip
helixpos193d.py prepare <app> <seed> <valid.lynx> <work>
                                                     LYNX (--demo) opens the seed, puts its own new Helix on the channel and saves
helixpos193d.py variants <valid.lynx> <folder>       pos-minus.lynx (position -0.5) and pos-nan.lynx ("nan") beside a copy
helixpos193d.py als <exported.als> <out.als> <value> oscillator 1's position in a Live set (gzip XML) set to <value>
helixpos193d.py drive <app> <file> <shots> <work> <build>
                                                     a user: Ctrl+O, the path typed into the dialog, Enter; a click on the Helix
                                                     channel's button in the Channel rack. One line; exit 0 if LYNX lives on and
                                                     Helix's window is shown, 3 if LYNX is gone, 1 for anything else
helixpos193d.py compare <a.wav> <b.wav>              the largest difference of two renders, in full scale
helixpos193d.py level <a.wav>                        peak and RMS of a render (and whether every sample is a number)
"""
import gzip
import json
import math
import os
import re
import shutil
import subprocess
import sys
import time
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "examples"))
BAR = 3840
POSITION = 3  # wt::oscIndex (0, wt::osc::position): oscillator 1's position in modelParams (src/core/WavetableSynth.h)


def seed(path):
    notes = [[i * 480, 420, 0, key, 0.8] for i, key in enumerate([48, 55, 60, 64, 67, 72, 67, 64, 60, 55, 52, 48, 60, 64, 67, 72])]
    song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0,
            "channels": [{"name": "Helix", "instrument": "helix", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 1}],
            "patterns": [{"name": "Pattern 1", "length": 2 * BAR, "notes": notes}],
            "playlist": [[0, 0, 0, 2 * BAR, 0, 0, -1]], "currentArrangement": 0, "mode": "song"}
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_text(json.dumps(song, indent=1))


# --- LYNX under --demo: its remote API (examples/remote_control.py) ----------------------------------------------------
def client():
    import remote_control as rc
    return rc.Client(rc.default_discovery())


def call(op, tries=12, write=False, **args):
    last = None
    for _ in range(tries):
        try:
            return client().call(op, args, write=write)
        except Exception as e:  # (not up yet, or a moment of a modal loop)
            last = e
            if write:
                break
            time.sleep(0.5)
    return {"error": repr(last)}


def song():
    for _ in range(20):
        try:
            return json.loads(client().read_project()[0])
        except Exception:
            time.sleep(0.5)
    return None


def launch(app, work, name):
    profile = Path(work) / name
    if profile.exists():
        shutil.rmtree(profile)
    (profile / "LYNX").mkdir(parents=True)
    (profile / "home").mkdir()
    (profile / "tmp").mkdir()
    # a user who has seen the set-up once (as macswap193d.sh's plain start): no welcome card over the window
    (profile / "LYNX/setup-done.txt").write_text("")
    (profile / "LYNX/onboarding.txt").write_text("choice=skip\npending=0\n")
    (profile / "LYNX/updates.txt").write_text("automatic=0\n")
    (profile / "LYNX/defaults-seen.txt").write_text("99.0.0\n")
    env = dict(os.environ, LYNX_PROFILE_DIR=str(profile), HOME=str(profile / "home"), TMPDIR=str(profile / "tmp"),
               LYNX_FILE_DIALOG="builtin")  # (JUCE's own dialog: zenity may or may not be on the machine)
    os.environ["LYNX_PROFILE_DIR"] = str(profile)  # (the remote API's discovery file)
    log = open(profile / "app.log", "w")
    proc = subprocess.Popen([app, "--demo"], env=env, stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    up = call("status", 240)
    return proc, profile, "error" not in up


def stop(proc):
    if proc.poll() is None:
        call("app.quit", 2)
        for _ in range(20):
            if proc.poll() is not None:
                break
            time.sleep(0.5)
    if proc.poll() is None:
        proc.kill()
    proc.wait()


def prepare(app, seed_file, out, work):
    proc, profile, up = launch(app, work, "prepare")
    try:
        if not up:
            raise SystemExit("prepare: LYNX does not answer")
        call("ui.welcome", 2, choice="skip")
        print("ui.open", call("ui.open", file=str(Path(seed_file).resolve())))
        time.sleep(3)
        inspect = call("session.inspect")
        catalog = call("instrument.catalog", query="Helix")
        ids = [i["instrumentId"] for i in catalog.get("instruments", []) if i.get("name") == "Helix"]
        if not ids:
            raise SystemExit(f"prepare: no Helix in the catalog: {catalog}")
        done = call("instrument.replace", write=True, instrumentId=ids[0], channelIndex=0, name="Helix",
                    expectedProjectId=inspect["project"]["id"], expectedRevision=inspect["revision"], expectedEpoch=inspect["controlEpoch"])
        print("instrument.replace", done)
        print("file.save", call("file.save", path=str(Path(out).resolve())))
    finally:
        stop(proc)
    project = json.loads(Path(out).read_text())
    channel = project["channels"][0]
    values = channel.get("modelParams", "").split()
    print(f"saved by LYNX: {channel['instrument']}, {len(values)} values, oscillator 1 position {values[POSITION] if len(values) > POSITION else None}, "
          f"{len(project['patterns'][0]['notes'])} notes")
    if channel["instrument"] != "helix" or len(values) <= POSITION or not project["patterns"][0]["notes"]:
        raise SystemExit("prepare: the saved project is not one Helix channel with its values and notes")


def variants(valid, folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    text = Path(valid).read_text()
    project = json.loads(text)
    shutil.copy(valid, folder / "pos-valid.lynx")
    for name, token in (("pos-minus.lynx", "-0.5"), ("pos-nan.lynx", "nan")):  # ("nan": what LYNX itself writes for a NaN)
        values = project["channels"][0]["modelParams"].split(" ")
        values[POSITION] = token
        changed = json.loads(text)
        changed["channels"][0]["modelParams"] = " ".join(values)
        (folder / name).write_text(json.dumps(changed, indent=1))
        print(f"{name}: modelParams[{POSITION}] = {token}")


def als(exported, out, value):
    xml = gzip.decompress(Path(exported).read_bytes()).decode("utf-8")
    name = "Voice_Oscillator1_Wavetables_WavePosition"  # (helixLiveNames(), src/core/AlsDevicesWt.cpp)
    found = re.search(rf"<{name}>.*?</{name}>", xml, re.S)
    if not found:
        raise SystemExit(f"als: no {name} in {exported}")
    block, n = re.subn(r'(<Manual Value=")([^"]*)(")', lambda m: m.group(1) + value + m.group(3), found.group(0), count=1)
    if n != 1:
        raise SystemExit("als: no Manual value in " + found.group(0)[:200])
    was = re.search(r'<Manual Value="([^"]*)"', found.group(0)).group(1)
    print(f"als: {name} {was} -> {value}")
    Path(out).write_bytes(gzip.compress((xml[:found.start()] + block + xml[found.end():]).encode("utf-8")))


# --- the user ------------------------------------------------------------------------------------------------------------
def xdo(*args, check=False):
    return subprocess.run(["xdotool", *map(str, args)], capture_output=True, text=True, timeout=30, check=check).stdout


def shot(path):
    time.sleep(0.3)
    if shutil.which("import"):
        subprocess.run(["import", "-window", "root", str(path)], stdin=subprocess.DEVNULL, check=False)
    else:
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-video_size", os.environ.get("SHOT_SIZE", "2560x1440"),
                        "-i", os.environ["DISPLAY"], "-frames:v", "1", str(path)], stdin=subprocess.DEVNULL, check=False)


def windows(pid):
    """The showing X windows of LYNX's process: [(id, name)]"""
    out = []
    for w in xdo("search", "--onlyvisible", "--pid", pid, "--name", ".").split():
        out.append((w, xdo("getwindowname", w).strip()))
    return out


def main_window(pid):
    for w, name in windows(pid):
        if "LYNX SHARE" in name:
            return w
    return None


def found(target, tries=2, **more):
    answer = call("ui.find", tries, target=target, **more)
    return answer["control"] if isinstance(answer, dict) and answer.get("found") else None


def centre(r):
    return r["x"] + r["width"] // 2, r["y"] + r["height"] // 2


def click(x, y):
    xdo("mousemove", x, y)
    time.sleep(0.3)
    xdo("click", 1)


def drive(app, file, shots, work, build):
    shots = Path(shots)
    shots.mkdir(parents=True, exist_ok=True)
    file = str(Path(file).resolve())
    label = f"{build} {Path(file).name}"
    proc, profile, up = launch(app, work, build + "-" + Path(file).name.replace(".", "-"))
    said = []
    try:
        if not up:
            print(f"{label}: LYNX did not start"); return 1
        call("ui.welcome", 2, choice="skip")  # (set-up only, as a user who has seen it: nothing if no card is shown)
        time.sleep(2)
        shot(shots / "1-started.png")
        main = main_window(proc.pid)
        if main is None:
            print(f"{label}: no main window: {windows(proc.pid)}"); return 1
        # File > Open as a user: Ctrl+O on LYNX's window, the path typed into the dialog's file field, Enter
        xdo("windowactivate", main); xdo("windowfocus", main); time.sleep(0.8)
        xdo("key", "--clearmodifiers", "ctrl+o")
        field = None
        for _ in range(30):
            field = found("row:file:", 1)
            if field:
                break
            time.sleep(0.5)
        if not field:
            shot(shots / "2-no-dialog.png")
            print(f"{label}: Ctrl+O showed no file dialog: {windows(proc.pid)}"); return 1
        click(*centre(field["screen"])); time.sleep(0.3)
        xdo("key", "--clearmodifiers", "ctrl+a")
        xdo("type", "--delay", 20, file); time.sleep(0.5)
        shot(shots / "2-dialog.png")
        xdo("key", "Return"); time.sleep(1.0)
        xdo("key", "Return")  # (JUCE's dialog: the first Enter goes to the file's folder and picks it, the second opens it)
        for _ in range(60):  # (until the project with its Helix channel is open: a new project has none)
            time.sleep(0.5)
            if proc.poll() is not None:
                break
            try:
                now = json.loads(client().read_project()[0])
            except Exception:
                continue
            if any(c.get("instrument") == "helix" for c in now.get("channels", [])):
                break
        if proc.poll() is not None:
            print(f"{label}: LYNX is gone before the click (opening the file)"); return 3
        if found("row:file:", 1):
            open_button = found("text:Open", 1)
            if open_button:
                click(*centre(open_button["screen"])); time.sleep(3)
        time.sleep(2)
        project = song()
        if project is None:
            print(f"{label}: no project to read"); return 1
        helix = [i for i, c in enumerate(project.get("channels", [])) if c.get("instrument") == "helix"]
        if not helix:
            shot(shots / "3-not-opened.png")
            print(f"{label}: the file did not open (channels {[c.get('instrument') for c in project.get('channels', [])]})"); return 1
        row = helix[0]
        position = project["channels"][row].get("modelParams", "").split()[POSITION:POSITION + 1]
        said.append(f"position in LYNX {position[0] if position else '(none)'}")
        # the Channel rack (F6, FL's key for it) when it is not shown
        if not found("channelRack"):
            xdo("windowactivate", main); time.sleep(0.5); xdo("key", "--clearmodifiers", "F6"); time.sleep(1.5)
        step = found("channelRack", 2, cell={"row": row, "column": 0})
        if not step:
            shot(shots / "3-no-rack.png")
            print(f"{label}: the Channel rack is not shown"); return 1
        # the channel's button: its right edge is 25 px left of the first step (ChannelRackComponent: selectLeft - 4 = gridLeft - 24)
        x, y = step["screen"]["x"] - 55, centre(step["screen"])[1]
        before = proc.poll() is None
        shot(shots / "3-before-click.png")
        click(x, y)
        time.sleep(5)
        shot(shots / "4-after-click.png")
        for _ in range(10):  # (a crash's report takes a moment)
            if proc.poll() is not None:
                break
            time.sleep(1)
        alive = proc.poll() is None
        shown = [n for w, n in windows(proc.pid) if "Helix" in n and "LYNX SHARE" not in n] if alive else []
        if alive:
            shot(shots / "5-end.png")
            # oscillator 1's wave display, above its row of knobs (Position helix.3 ... Pan helix.7: --demo's ui.find says
            # where they are): from the middle of Position to the middle of Pan, 150 to 20 px above the knobs' top
            a, b = found("helix.3"), found("helix.7")
            if a and b:
                ax, bx = centre(a["screen"])[0], centre(b["screen"])[0]
                box = f"{bx - ax}x130+{ax}+{a['screen']['y'] - 150}"
                subprocess.run(["convert", str(shots / "4-after-click.png"), "-crop", box, "+repage", str(shots / "wave.png")], check=False)
                said.append(f"wave display {box}")
            else:
                said.append("Helix's knobs not found: no picture of the wave display")
        said += [f"clicked at {x},{y}", f"LYNX {'runs' if alive else 'is gone (exit ' + str(proc.returncode) + ')'}",
                 f"Helix window {shown[0]!r} shown" if shown else "no Helix window"]
        print(f"{label}: " + ", ".join(said), flush=True)
        if not before:
            return 1
        return 0 if alive and shown else 3 if not alive else 1
    finally:
        stop(proc)


# --- renders -------------------------------------------------------------------------------------------------------------
def samples(path):
    with wave.open(str(path), "rb") as w:
        width, data = w.getsampwidth(), w.readframes(w.getnframes())
    if width != 3:
        raise SystemExit(f"{path}: {width * 8}-bit, 24 expected")
    return [int.from_bytes(data[i:i + 3], "little", signed=True) for i in range(0, len(data), 3)]


def compare(a, b):
    x, y = samples(a), samples(b)
    diff = max((abs(p - q) for p, q in zip(x, y)), default=0) / 8388608.0
    print(f"max abs difference {diff:.9g} ({len(x)} and {len(y)} samples)")
    return 0 if len(x) == len(y) else 1


def level(a):
    x = samples(a)
    peak = max(abs(v) for v in x) / 8388608.0
    rms = math.sqrt(sum(v * v for v in x) / max(1, len(x))) / 8388608.0
    print(f"peak {peak:.6f}, rms {rms:.6f}, finite {all(math.isfinite(v) for v in (peak, rms))}, {len(x)} samples")
    return 0 if peak > 0.001 and rms > 0.0 and math.isfinite(rms) else 1


if __name__ == "__main__":
    cmd, *a = sys.argv[1:]
    sys.exit({"seed": seed, "prepare": prepare, "variants": variants, "als": als, "drive": drive, "compare": compare, "level": level}[cmd](*a) or 0)
