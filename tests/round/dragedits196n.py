#!/usr/bin/env python3
"""PR #427 (round 196n): drags while the song plays, with the X server's mouse (xdotool) in LYNX's real window (--demo).
    dragedits196n.py make <folder>                    writes <folder>/a.lynx (a LYNX demo song, an effect on insert 1)
    dragedits196n.py run <a.lynx> <folder> <edits.log>  LYNX runs already (--demo, LYNX_TRACE_EDITS=1); "ok" / "FAIL" lines
Each drag: about 250 moves a second for 1.2 s, the mouse resting 0.4 s with the button down, 0.8 s more, the release. Counted:
the snapshots built while the button was down (the lines LYNX_TRACE_EDITS writes, one per snapshot, in every build), and what
the song holds after the release. Rules (written before any number):
  "few": at most one snapshot per 30 ms of the drag, plus 3, and fewer than a third of the moves (a build without PR #427
         builds one per move);
  "kept": what was drawn or moved after the rest is in the song (a build whose rest-time snapshot looks like somebody
          else's change ends the stroke there)."""
import json, os, re, shutil, subprocess, sys, time
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "examples"))
BAR = 3840


def make(folder):
    folder = Path(folder); folder.mkdir(parents=True, exist_ok=True)
    project = json.loads((ROOT / "resources/demos/LYNX Demo - Late Bus.lynx").read_text(encoding="utf-8"))
    project["mode"] = "song"
    project.setdefault("mixer", [])
    project["mixer"][1]["effects"] = [{"kind": os.environ.get("EFFECT", "delay"), "on": True}]
    project["channels"][0]["mixer"] = 1
    project["midiLinks"] = [[20, -1, "mixerVolume", 1, 0, 0]]  # (controller 20 on any channel moves insert 1's volume)
    (folder / "a.lynx").write_text(json.dumps(project), encoding="utf-8")


bad = 0


def run(first, shots, trace):
    import remote_control as rc
    shots = Path(shots); shots.mkdir(parents=True, exist_ok=True); trace = Path(trace)

    def call(op, _tries=12, **args):
        last = None
        for k in range(_tries):
            try:
                return rc.Client(rc.default_discovery()).call(op, args)
            except Exception as e:
                last = e; time.sleep(0.5)
        return {"error": repr(last)}

    def check(what, good, detail=""):
        global bad
        print(("ok   " if good else "FAIL ") + what + (f"  ({detail})" if detail != "" else ""), flush=True)
        bad += not good
        return good

    def shot(name):
        time.sleep(0.3)
        out = str(shots / (name + ".png"))
        if shutil.which("import"):
            subprocess.run(["import", "-window", "root", out], stdin=subprocess.DEVNULL, check=False)
        elif shutil.which("xwd"):  # (here: xwd, turned into PNG afterwards)
            with open(out[:-4] + ".xwd", "wb") as f:
                subprocess.run(["xwd", "-root", "-silent"], stdout=f, stdin=subprocess.DEVNULL, check=False)

    def song():
        last = None
        for k in range(20):
            try:
                return json.loads(rc.Client(rc.default_discovery()).read_project()[0])
            except Exception as e:
                last = e; time.sleep(0.5)
        raise SystemExit("no project: " + repr(last))

    xdo = lambda *a: subprocess.run(["xdotool", *map(str, a)], check=True, timeout=60, stdout=subprocess.PIPE, text=True).stdout
    snapshots = lambda: trace.read_text(errors="replace").count(" ms publish") if trace.exists() else 0

    app_pid = [None]

    def window_thread_cpu():  # (the message thread's processor time, seconds: the paint and edit cost of a drag)
        if app_pid[0] is None:
            try:
                wid = xdo("search", "--name", "^(\\* )?LYNX SHARE").split()[0]
                app_pid[0] = int(xdo("getwindowpid", wid).strip())
            except Exception:
                app_pid[0] = 0
        if not app_pid[0]:
            return 0.0
        f = open(f"/proc/{app_pid[0]}/task/{app_pid[0]}/stat").read().rsplit(")", 1)[1].split()
        return (int(f[11]) + int(f[12])) / os.sysconf("SC_CLK_TCK")

    def drag(x0, y0, x1, y1, xm=None, ym=None):
        """press at (x0, y0), ~250 moves/s to the middle (xm, ym) in 1.2 s, rest 0.4 s, on to (x1, y1) in 0.8 s, release.
        Answers (moves, seconds held, snapshots while held, snapshots after the release)"""
        xm = (x0 + x1) // 2 if xm is None else xm
        ym = (y0 + y1) // 2 if ym is None else ym
        xdo("mousemove", x0, y0); time.sleep(0.3)
        n0 = snapshots(); c0 = window_thread_cpu(); xdo("mousedown", 1); t0 = time.time(); m0 = time.monotonic()
        steps = []
        for (a, b, c, d, n) in ((x0, y0, xm, ym, 300), (xm, ym, x1, y1, 200)):
            seg = []
            for i in range(1, n + 1):
                seg += ["mousemove", str(round(a + (c - a) * i / n)), str(round(b + (d - b) * i / n)), "sleep", "0.004"]
            steps.append(seg)
        subprocess.run(["xdotool", *steps[0]], check=True, timeout=60)
        time.sleep(0.4)
        subprocess.run(["xdotool", *steps[1]], check=True, timeout=60)
        held = time.time() - t0
        n1 = snapshots(); cpu = 100 * (window_thread_cpu() - c0) / (time.time() - t0); m1 = time.monotonic()
        # LYNX_TRACE_UI's once-a-second lines (its clock is the monotonic one): main-window frames and big views' paints
        time.sleep(1.2)
        secs = []
        ui = trace.parent / "ui.log"
        for line in (ui.read_text(errors="replace").splitlines() if ui.exists() else []):
            m = re.match(r"([\d.]+)  second: .*?frames (\d+) .*?paints (\d+)", line)
            if m and m0 + 1.0 <= float(m.group(1)) <= m1:
                secs.append((int(m.group(2)), int(m.group(3))))
        fr = sum(f for f, _ in secs) / len(secs) if secs else -1; pa = sum(p for _, p in secs) / len(secs) if secs else -1
        print(f"PAINTCOST window thread {cpu:.0f} % of a core, main-window frames {fr:.1f}/s, paints {pa:.1f}/s over {len(secs)} s", flush=True)
        xdo("mouseup", 1); time.sleep(0.6)
        return 500, held, n1 - n0, snapshots() - n1

    def judge(name, moves, held, during, after):
        most = int(held * 1000 / 30) + 3
        return check(f"{name}: few snapshots while the button is down", during <= most and during * 3 < moves,
                     f"{during} snapshots in {held:.2f} s for {moves} moves, at most {most}; {after} after the release")

    def play():
        call("ui.action", id="transport.playStop"); time.sleep(1.0)

    def stop():
        call("ui.action", id="transport.playStop"); time.sleep(1.0)

    call("status", 120)
    call("ui.welcome", choice="skip"); time.sleep(1.5)
    call("ui.open", file=str(Path(first).resolve())); time.sleep(4)
    win = call("ui.window").get("screen", {})
    print("main window", win, flush=True)

    # ---- the event editor: a stroke of the first channel's volume
    call("ui.show", panel="channelRack"); time.sleep(0.8)
    shot("1-rack")
    print("channel editor", call("ui.editor", channel=0), flush=True); time.sleep(1.2)
    # the first instrument parameter with a knob in the channel's own window, right-clicked with the X server's mouse
    for param in ["volume"] + list(range(12)):
        knob = call("ui.find", 2, target=f"param:channel.0.{param}")
        if knob.get("found"):
            break
    r = knob["control"]["screen"]
    print("knob", param, r, flush=True)
    xdo("mousemove", r["x"] + r["width"] // 2, r["y"] + r["height"] // 2); time.sleep(0.3)
    xdo("click", "3"); time.sleep(1.0)
    shot("2-menu")
    item = call("ui.find", 3, target="menu:Edit events in new window")
    print("menu item", item, flush=True)
    if not item.get("found"):
        item = call("ui.find", 3, target="menu:Edit events in the pattern")
        print("menu item (pattern)", item, flush=True)
    m = item.get("control", {}).get("screen")
    if m:
        xdo("mousemove", m["x"] + m["width"] // 2, m["y"] + m["height"] // 2); time.sleep(0.3); xdo("click", "1"); time.sleep(1.5)
    shot("3-eventeditor")
    ids = xdo("search", "--onlyvisible", "--name", "^Event editor").split()
    if not check("the event editor opened in a window of its own", len(ids) >= 1, " ".join(ids)):
        return
    geo = dict(re.findall(r"(\w+)=(\d+)", xdo("getwindowgeometry", "--shell", ids[-1])))
    X, Y, W, H = (int(geo[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
    print("event editor", X, Y, W, H, flush=True)
    if os.environ.get("PROBE"):
        return
    # the plot: below the editor's tool row and ruler, above its lower edge (fractions measured on its picture)
    fx0, fxm, fx1, fy = [float(v) for v in os.environ.get("EV_FRACTIONS", "0.12 0.45 0.80 0.55").split()]
    play()
    moves, held, during, after = drag(X + int(W * fx0), Y + int(H * fy), X + int(W * fx1), Y + int(H * (fy + 0.1)), X + int(W * fxm), Y + int(H * (fy - 0.1)))
    stop()
    shot("4-stroke")
    judge("event editor stroke", moves, held, during, after)
    s = song()
    pattern = s["patterns"][s.get("currentPattern", 0)]
    print("pattern events", json.dumps(pattern.get("events", ""))[:600], flush=True)
    # (the stroke ran from 12 % of the window's width to 80 %, resting at 45 %: bar 1.5, 4.7 and 3.1 of the pattern's four
    # bars at this window's size; "kept" asks for events past bar 4.2, a bar beyond the rest)
    ticks = [e[0] for lane in (pattern.get("events") or []) if isinstance(lane, dict) for e in lane.get("events", []) if isinstance(e, list) and e]
    last = max(ticks) if ticks else -1
    check("event editor stroke: what was drawn after the rest is kept", last >= int(3.2 * BAR), f"events from tick {min(ticks) if ticks else -1} to {last}, {len(ticks)} of them")
    # one undo step takes the whole stroke away
    call("ui.action", id="edit.undo"); time.sleep(1.0)
    s2 = song(); p2 = s2["patterns"][s2.get("currentPattern", 0)]
    left = [e for lane in (p2.get("events") or []) if isinstance(lane, dict) for e in lane.get("events", [])]
    check("event editor stroke: one undo step takes it all away", not left, f"{len(left)} events left after one undo")

    # ---- an insert effect's knob in its own window (a hosted LYNX effect: each move was a whole snapshot before)
    fx = lambda s: (s["mixer"][1].get("effects") or [{}])[0]
    before = fx(song())
    print("effect editor", call("ui.editor", insert=1, slot=0), flush=True); time.sleep(1.5)
    for param in range(16):
        knob = call("ui.find", 2, target=f"param:insert.1.0.{param}")
        if knob.get("found"):
            break
    if not check("effect knob: found in the effect's window", knob.get("found", False), str(param)):
        return
    r = knob["control"]["screen"]
    cx, cy = r["x"] + r["width"] // 2, r["y"] + r["height"] // 2
    shot("5-effect")
    play()
    moves, held, during, after = drag(cx, cy, cx, cy - 160, cx, cy - 60)
    stop()
    judge("effect knob", moves, held, during, after)
    now = fx(song())
    print("effect before", json.dumps(before)[:300], flush=True); print("effect after", json.dumps(now)[:300], flush=True)
    check("effect knob: the drag changed the effect", now != before)
    call("ui.action", id="edit.undo"); time.sleep(1.0)
    check("effect knob: one undo step takes it back", fx(song()) == before)

    # ---- a linked MIDI controller while a press has opened a menu (the release never reaches the knob): its moves must go
    # to the audio as often as without any press, not one per 30 ms
    def controller(seconds=2.0, rate=100):
        n0 = snapshots()
        events = [{"type": "cc", "cc": 20, "value": 20 + (k * 7) % 100, "at": round(0.2 + k / rate, 3), "channel": 1} for k in range(int(seconds * rate))]
        print("midi.input", str(call("midi.input", events=events))[:160], flush=True)
        time.sleep(seconds + 0.8)
        return snapshots() - n0
    play()
    free = controller()
    xdo("mousemove", cx, cy); time.sleep(0.3)
    xdo("mousedown", "3"); time.sleep(0.8)
    shot("6-menu-held")
    held = controller()
    xdo("mouseup", "3"); time.sleep(0.3); xdo("key", "Escape"); time.sleep(0.5)
    stop()
    # (LYNX applies linked controllers about 30 times a second, so the 30 ms rule could hardly lower the count: this row
    # guards against any slower path with a press held, it can't tell 30 ms from no rule)
    if check("controller: its moves reach the audio without a press", free >= 20, f"{free} snapshots in 2 s"):
        check("controller: as often with a menu opened by a press", held >= 0.8 * free, f"{held} with the press, {free} without")

if __name__ == "__main__":
    if sys.argv[1] == "make":
        make(sys.argv[2])
    else:
        run(sys.argv[2], sys.argv[3], sys.argv[4])
        sys.exit(1 if bad else 0)
