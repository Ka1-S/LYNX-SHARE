#!/usr/bin/env python3
"""Round 195g: Gross Beat's factory presets without FL Studio (LYNX_NO_FL=1), as a user reaches them.
    gbpresets195g.py make <folder>             writes the test loop project (open.lynx) and its sound
    gbpresets195g.py run <folder of pictures>  LYNX runs already (--demo, private profile, open.lynx open); "ok"/"FAIL" lines
Every press and key goes through the X server (xdotool); Remote Control only reads where controls are and the project."""
import json, math, os, struct, sys, time, wave
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))

BAR = 3840  # ticks of a 4/4 bar at PPQ 960
RATE = 44100
BPM = 120.0


def make(folder):
    """A two-bar loop on the Playlist: a sine whose pitch rises through every beat (220 Hz -> 880 Hz), at one steady level,
    so the rendered pitch tells which part of the beat Gross Beat plays (time) and the level how loud (volume)."""
    folder = Path(folder); folder.mkdir(parents=True, exist_ok=True)
    beat = 60.0 / BPM
    n = int(RATE * beat * 8)
    phase = 0.0; frames = bytearray()
    for k in range(n):
        u = (k / RATE % beat) / beat
        f = 220.0 * (4.0 ** u)
        phase += 2 * math.pi * f / RATE
        frames += struct.pack("<h", int(12000 * math.sin(phase)))
    path = folder / "chirp.wav"
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(bytes(frames))
    channels = [{"name": "Chirp", "instrument": "audioClip", "samplePath": str(path), "sample": str(path), "volume": 0.78, "pan": 0.0,
                 "muted": False, "mixer": 0}]
    song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": BPM, "beatsPerBar": 4, "currentPattern": 0,
            "channels": channels, "patterns": [{"name": "Pattern 1", "notes": []}],
            "playlist": [[0, 0, 0, 2 * BAR, 0, 1, 0]], "currentArrangement": 0, "mode": "song",
            "arrangements": [{"name": "Arrangement 1"}]}
    (folder / "open.lynx").write_text(json.dumps(song, indent=1))


def center(r):
    return r["x"] + r["width"] / 2, r["y"] + r["height"] / 2


def start(L):
    """The first start of a fresh profile, as a user: the welcome card's Skip, the audio question's Continue without audio,
    tip cards' Got it (round 194t's steps)."""
    L.wait_ready(); time.sleep(2)
    for _ in range(3):
        skip = L.find("Skip: keep the FL-style Pattern layout")
        if skip:
            L.click(*center(skip["screen"])); time.sleep(1.5)
        noaudio = L.find("setup.withoutAudio")
        if noaudio:
            L.click_target("setup.withoutAudio"); time.sleep(1)
        if not skip and not noaudio:
            break
    time.sleep(1); tips(L)


def tips(L):
    for _ in range(3):
        g = L.find("tip.gotIt")
        if not g:
            return
        L.click(*center(g["screen"])); time.sleep(0.6)


def cell(L, target, row, col):
    a = L.call("ui.find", _tries=3, target=target, cell={"row": row, "column": col})
    return a["control"]["screen"] if a.get("found") else None


def menubar(L, title, *items):
    a = L.call("ui.find", target="menu:" + title)
    if not a.get("found"):
        return None
    L.click(*center(a["control"]["screen"])); time.sleep(0.6)
    for it in items:
        r = L.call("ui.find", _tries=3, target="menu:" + it)
        if not r.get("found"):
            return None
        L.click(*center(r["control"]["screen"])); time.sleep(0.6)
    return True


def window_named(L, part, tries=12):
    for _ in range(tries):
        for w in L.windows():
            if part.lower() in w[1].lower():
                return w
        time.sleep(0.5)
    return None


def wincrop(w):
    """The window and its title strip above (the X geometry starts under the plugin header's top on openbox)."""
    top = max(0, w[3] - 45)
    return {"x": max(0, w[2] - 4), "y": top, "width": w[4] + 8, "height": w[5] + (w[3] - top) + 4}


def gb_window(L):
    w = window_named(L, "Gross Beat")
    return w


def editor_map(L, w):
    """Screen point of a point of Gross Beat's layout (836 x 563 below the plugin header): from the Time mix and Volume mix
    knobs (layout centres 31,30 and 31,531) when Remote Control finds them, else from the window's size."""
    a = L.find("param:insert.0.0.2")
    b = L.find("param:insert.0.0.3")
    if a and b:
        ca = center(a["screen"]); cb = center(b["screen"])
        k = (cb[1] - ca[1]) / 501.0
        if k > 0.3:
            return lambda x, y: (ca[0] + k * (x - 31), ca[1] + k * (y - 30)), k
    k = w[4] / 836.0
    head = w[5] - 563 * k
    return lambda x, y: (w[2] + k * x, w[3] + head + k * y), k


def open_preset_menu(L, w):
    """A click on the preset box of the plugin header (right of its middle, left of the two arrows)."""
    pt, k = editor_map(L, w)
    x0, y0 = pt(0, 0)
    tries = [(pt(702, 0)[0], y0 - 13 * k), (pt(702, 0)[0], y0 - 10 * k), (pt(660, 0)[0], y0 - 13 * k), (w[2] + w[4] - 134 * k, w[3] + 14 * k)]
    for n, (x, y) in enumerate(tries):
        L.click(x, y); time.sleep(0.8)
        if L.find("menu:Save preset..."):
            print(f"preset box: try {n + 1} of {len(tries)} at {x:.0f},{y:.0f}" + ("" if n == 0 else " (the geometry drifted: earlier tries clicked elsewhere)"))
            return n == 0 or os.environ.get("RUN_MODE") != "new"
        L.key("Escape"); time.sleep(0.4)
    return False


def menu_click(L, text):
    r = L.call("ui.find", _tries=3, target="menu:" + text)
    if not r.get("found"):
        return False
    L.click(*center(r["control"]["screen"])); time.sleep(0.8)
    return True


def gross_effect(song):
    for t, track in enumerate(song.get("mixer", [])):
        for k, fx in enumerate(track.get("effects", []) or []):
            if "gross" in str(fx.get("kind", "")).lower():
                return t, k, fx
    return None


def save_and_render(L, app, project, wav, shots, tag):
    """Ctrl+S (the project was opened from its file: saved in place), then LYNX's own renderer on the saved file."""
    before = os.path.getmtime(project)
    L.key("ctrl+s"); time.sleep(2.5)
    if os.path.getmtime(project) == before:
        L.shot(shots, tag + "-save-question")
        L.key("Return"); time.sleep(2.5)
    saved = os.path.getmtime(project) != before
    L.check(tag + ": Ctrl+S saved the project", saved)
    if not saved:
        return None
    import subprocess
    env = dict(os.environ)
    subprocess.run([app, "--render", project, wav, "4"], timeout=300, capture_output=True, env=env)
    return wav if os.path.exists(wav) else None


def read_wav(path):
    """The first channel as floats (plain Python: the check machines have no numpy)."""
    import array
    with wave.open(path, "rb") as w:
        n, ch, width, rate = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        raw = w.readframes(n)
    step = ch * width
    if width == 3:
        x = [int.from_bytes(raw[k:k + 3], "little", signed=True) / 8388608.0 for k in range(0, len(raw) - 2, step)]
    else:
        a = array.array("h"); a.frombytes(raw)
        x = [v / 32768.0 for v in a[::ch]]
    return x, rate


def pitch_track(path):
    """Frequency every 10 ms from zero crossings (20 ms windows): the chirp's pitch says which part of the beat plays."""
    x, rate = read_wav(path)
    out = []
    win, hop = int(0.02 * rate), int(0.01 * rate)
    for s0 in range(0, len(x) - win, hop):
        seg = x[s0:s0 + win]
        if math.sqrt(sum(v * v for v in seg) / len(seg)) < 0.01:
            out.append(0.0); continue
        t = [k + seg[k] / (seg[k] - seg[k + 1]) for k in range(len(seg) - 1) if seg[k] < 0 <= seg[k + 1]]
        out.append(rate * (len(t) - 1) / (t[-1] - t[0]) if len(t) >= 3 else 0.0)
    return out


def percentile(v, q):
    v = sorted(v)
    return v[min(len(v) - 1, int(round(q / 100.0 * (len(v) - 1))))]


def step_levels(path, steps=16, bars=2):
    """RMS of the last 40 % of every sixteenth note (120 BPM: 0.125 s)."""
    x, rate = read_wav(path)
    n = int(0.125 * rate); levels = []
    for i in range(steps * bars):
        seg = x[i * n + int(0.6 * n):(i + 1) * n]
        levels.append(math.sqrt(sum(v * v for v in seg) / len(seg)) if seg else 0.0)
    return levels


def judge_stutter(path, tag):
    f = [v for v in pitch_track(path) if v > 0]
    if len(f) < 50:
        L_check(tag + ": the render has sound", False, "%d windows" % len(f))
        return None
    p90 = percentile(f, 90); med = percentile(f, 50)
    print(f"{tag}: pitch median {med:.0f} Hz, 90th percentile {p90:.0f} Hz (unchanged chirp: ~440 / ~800)")
    return p90, med


def judge_gate(path, bits, tag):
    lv = step_levels(path)
    on = sorted(v for v, b in zip(lv, bits * 2) if b == "1")
    ref = on[len(on) // 2] if on else 0.0
    got = "".join("1" if v > 0.5 * ref else "0" for v in lv)
    print(f"{tag}: sixteenths {got[:16]} {got[16:]} (want {bits}); levels " + " ".join(f"{v:.3f}" for v in lv[:16]))
    return got


L_check = None


def run(shots):
    import gb195g_lib as L
    global L_check
    L_check = L.check
    app = os.environ["RUN_APP"]; project = os.environ["RUN_PROJECT"]; mode = os.environ.get("RUN_MODE", "new")
    import subprocess
    ref = os.path.join(shots, "render-untouched.wav")
    subprocess.run([app, "--render", project, ref, "4"], timeout=300, capture_output=True)
    if os.path.exists(ref):
        judge_stutter(ref, "the loop without Gross Beat")
    start(L)
    L.shot(shots, "01-start")
    if not cell(L, "mixer.slots", 0, 0):
        menubar(L, "View", "Mixer"); time.sleep(1.2); tips(L)
    head = cell(L, "mixer.strips", 7, 0)
    if head:
        L.click(*center(head)); time.sleep(0.6)  # the Master track (the loop plays into it)
    r = cell(L, "mixer.slots", 0, 0)
    if not L.check("the Mixer's first insert slot of the Master is on screen", r):
        L.shot(shots, "02-nomixer"); return 1
    # FL's Find an effect: a middle-click on an empty slot, the name, Enter
    L.click(r["x"] + 100, r["y"] + r["height"] / 2, button=2); time.sleep(0.8)
    L.typ("Gross Beat"); time.sleep(0.8); L.key("Return"); time.sleep(3)
    w = gb_window(L)
    song = L.song()
    found = gross_effect(song)
    if found and not w:  # (the window did not open by itself: a click on the slot opens it)
        L.click(r["x"] + 100, r["y"] + r["height"] / 2); time.sleep(2)
        w = gb_window(L)
    if not L.check("Gross Beat added through Find an effect, its window open", w and found, str(w)):
        L.shot(shots, "03-noeffect"); return 1
    L.shot(shots, "03-grossbeat-new", crop=wincrop(w))
    print("new Gross Beat: preset %r" % found[2].get("preset", ""))
    if not L.check("the preset box opens its menu (a real click)", open_preset_menu(L, w)):
        L.shot(shots, "04-nomenu"); return 1
    L.shot(shots, "04-preset-menu")
    has_banks = bool(L.find("menu:Slot banks"))
    has_lynx = bool(L.find("menu:Time"))
    print(f"preset menu: LYNX presets (Time folder) {'yes' if has_lynx else 'no'}, Slot banks {'yes' if has_banks else 'no'}")
    rc = 0
    if mode == "old-presets":
        # what a build without the banks offers: LYNX's slot presets (Time > Stutter 1/8), heard in the render
        ok = menu_click(L, "Time") and menu_click(L, "Stutter 1/8")
        L.check("OLD-HAS: Time > Stutter 1/8 picked", ok)
    else:
        ok = L.check("the preset menu has the Slot banks folder", has_banks)
        if not ok:
            L.key("Escape"); L.key("Escape")
            return 1
        ok = menu_click(L, "Slot banks"); L.shot(shots, "05-slot-banks")
        ok = ok and menu_click(L, "Stutters")
        L.check("Slot banks > Stutters picked with the mouse", ok)
    time.sleep(1.5)
    song = L.song(); fx = gross_effect(song)[2]
    print("after the pick: preset %r, params %s" % (fx.get("preset", ""), str(fx.get("params", ""))[:80]))
    w = gb_window(L)
    L.shot(shots, "06-grossbeat-picked", crop=wincrop(w))
    wav = save_and_render(L, app, project, os.path.join(shots, "render-stutter.wav"), shots, "stutter")
    if not wav:
        return 1
    j = judge_stutter(wav, "stutter render")
    rc |= 0 if L.check("the render stutters: the pitch stays at the beat's first eighth (90th percentile < 330 Hz)", j is not None and j[0] < 330,
                       f"{j[0]:.0f} Hz" if j else "no sound") else 1
    if mode != "old-presets":
        # the second bank: a volume pattern
        if L.check("the preset box opens again", open_preset_menu(L, w)):
            ok = menu_click(L, "Slot banks") and menu_click(L, "Grooves and gates")
            L.check("Slot banks > Grooves and gates picked", ok)
            time.sleep(1.5)
            w = gb_window(L)
            L.shot(shots, "07-grossbeat-grooves", crop=wincrop(w))
            wav = save_and_render(L, app, project, os.path.join(shots, "render-gate.wav"), shots, "gate")
            if wav:
                got = judge_gate(wav, "1101101101101011", "gate render")
                rc |= 0 if L.check("the render follows Trance 1 in both bars", got == "1101101101101011" * 2, got) else 1
                j = judge_stutter(wav, "gate render (time slot 1: as it comes)")
                rc |= 0 if L.check("time slot 1 of the bank plays the chirp as it comes (90th percentile > 650 Hz)", j is not None and j[0] > 650,
                                   f"{j[0]:.0f} Hz" if j else "no sound") else 1
            else:
                rc = 1
        else:
            rc = 1
    return rc


def handset(folder, saved):
    """Projects with Gross Beat set by hand on the Master (slots, mix knobs, smoothing), from the project 0.1.35.1 saved in
    the GUI run (its Gross Beat state as 0.1.35.1 wrote it), and one without a state (a project from before 0.1.22)."""
    folder = Path(folder); folder.mkdir(parents=True, exist_ok=True)
    if not Path(saved).exists():
        print("handset: no project saved by 0.1.35.1 at " + str(saved)); return 1
    song = json.loads(Path(saved).read_text())
    t, k, fx = gross_effect(song)
    slot = lambda raw: raw / 35.0
    cases = {
        "repeat332-pump": {0: slot(21), 1: slot(9), 2: 0.75, 3: 0.6, 4: 0.3, 5: 0.6},
        "halfspeed": {0: slot(7), 1: slot(0), 2: 1.0, 3: 1.0},
        "tapestop-trance": {0: slot(9), 1: slot(11), 2: 0.5, 3: 0.9, 6: (100 + 256) / 512.0},
        "reverse-gate": {0: slot(11), 1: slot(3), 4: 0.0, 5: 0.0},
    }
    for name, values in cases.items():
        for keep_state in (True, False):
            s2 = json.loads(json.dumps(song))
            e = s2["mixer"][t]["effects"][k]
            params = list(e.get("params", []))
            for i, v in values.items():
                while len(params) <= i:
                    params.append(0.0)
                params[i] = v
            e["params"] = params
            e.pop("preset", None)
            if not keep_state:
                e.pop("state", None)
            (folder / f"{name}{'' if keep_state else '-nostate'}.lynx").write_text(json.dumps(s2, indent=1))
    return 0


def main():
    if sys.argv[1] == "make":
        make(sys.argv[2]); return 0
    if sys.argv[1] == "handset":
        return handset(sys.argv[2], sys.argv[3])
    return run(Path(sys.argv[2]))


if __name__ == "__main__":
    sys.exit(main())
