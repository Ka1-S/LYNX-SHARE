#!/usr/bin/env python3
"""PR #583: the Playlist picker's Audio and Automations tabs with several picked, clicked through LYNX's real window (--demo).
    picker583.py make <folder>                    writes a.lynx, b.lynx and their sounds
    picker583.py run <a.lynx> <folder of shots>   LYNX runs already with a.lynx; "ok" / "FAIL" lines, exit 1 with a FAIL
A build without the PR is red from the first Shift click on; one that keeps picks by number alone is red in the "stale" lines."""
import json, math, os, shutil, struct, subprocess, sys, time, wave
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "examples"))

BAR = 3840
TAKES = ["Take A", "Take B", "Take C", "Take D", "Take E"]
CURVES = ["Curve 1", "Curve 2", "Curve 3", "Curve 4"]


def make(folder):
    folder = Path(folder); folder.mkdir(parents=True, exist_ok=True)
    def project(prefix, name):
        channels = [{"name": "Synth", "instrument": "synth", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 0}]
        for i, take in enumerate(TAKES):
            path = folder / f"{prefix}{i}.wav"
            with wave.open(str(path), "wb") as w:
                w.setnchannels(1); w.setsampwidth(2); w.setframerate(44100)
                w.writeframes(b"".join(struct.pack("<h", int(9000 * math.sin(k * (0.02 + 0.01 * i)))) for k in range(44100)))
            channels.append({"name": prefix + take[4:] if prefix != "Take" else take, "instrument": "audioClip", "samplePath": str(path), "sample": str(path),
                             "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 0})
        audio = lambda c, track, bar: [0, track, bar * BAR, BAR, 0, 1, c]
        curve = lambda a, track, bar: [0, track, bar * BAR, BAR, 0, 2, a]
        clips = [audio(c, c - 1, 0) for c in range(1, 6)] + [curve(a, 5 + a, 0) for a in range(4)] + [[0, 10, 0, BAR, 0, 0, -1]]
        song = {"format": "lynx-project", "version": 1, "savedBy": "0.1.35", "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0, "channels": channels,
                # Take B also plays from a pattern, and Curve 4 moves Take C's volume
                "patterns": [{"name": "Pattern 1", "notes": [[0, 240, 0, 60, 0.8], [960, 240, 2, 60, 0.8], [1920, 240, 5, 60, 0.8]]}],
                "automations": [{"name": n, "target": ["mixerVolume", i + 1, 0, 0] if i < 3 else ["channelVolume", 3, 0, 0], "points": [[0, 0.2], [BAR, 0.8]]}
                                for i, n in enumerate(CURVES)],
                "playlist": clips, "currentArrangement": 0, "mode": "song",
                "arrangements": [{"name": "Arrangement 1"}, {"name": "Second", "clips": [audio(2, 0, 2), audio(4, 1, 2), curve(1, 3, 2), curve(3, 4, 2)]}]}
        (folder / name).write_text(json.dumps(song, indent=1))
    project("Take", "a.lynx"); project("Other", "b.lynx")


bad = 0


def run(first, shots):
    import remote_control as rc
    shots = Path(shots); shots.mkdir(parents=True, exist_ok=True)

    def call(op, _tries=12, **args):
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
        for tool in (["import", "-window", "root", out], ["ffmpeg", "-loglevel", "error", "-y", "-f", "x11grab", "-video_size",
                     os.environ.get("SHOT_SIZE", "2560x1440"), "-i", os.environ["DISPLAY"], "-frames:v", "1", out]):
            if shutil.which(tool[0]):
                subprocess.run(tool, stdin=subprocess.DEVNULL, check=False)
                break

    def song():
        for k in range(20):
            try:
                return json.loads(rc.Client(rc.default_discovery()).read_project()[0])
            except Exception as e:
                last = e; time.sleep(0.5)
        raise SystemExit("no project: " + repr(last))

    takes = lambda s: [c["name"] for c in s["channels"] if c["instrument"] == "audioClip"]
    curves = lambda s: [a["name"] for a in s.get("automations", [])]

    def placed(s):  # every clip of every arrangement, by the name of what it plays
        out = []
        lists = [("now", s["playlist"])] + [(a["name"], a["clips"]) for a in s["arrangements"] if "clips" in a]
        for where, clips in lists:
            for c in clips:
                kind = c[5] if len(c) > 5 else 0
                name = s["patterns"][c[0]]["name"] if kind == 0 else s["channels"][c[6]]["name"] if kind == 1 else s["automations"][c[6]]["name"]
                out.append((where, name, c[1], c[2]))
        return sorted(out)

    # the picker by its place: left of the Playlist's tracks, 150 wide, its three tabs under the panel's title, rows of 28 px
    X, TABS, FIRST, STEP = -153, 45, 71, 28

    def press(x, y, **more):
        answer = call("ui.click", target="playlist", at={"x": 0, "y": 0}, dx=x, dy=y, peer=True, **more)
        time.sleep(0.6)  # (a second click soon after would count as a double click)
        return answer

    def tab(n):
        press(X + 31 + 47 * n, TABS); time.sleep(0.2)

    def row(n, *mods, right=False):
        if mods:
            return real_click(X + 60, int(FIRST + STEP * n), mods)
        return press(X + 60, int(FIRST + STEP * n), **({"right": True} if right else {}))

    # a click with Shift / Ctrl held is a real one of the X server (JUCE takes only the buttons from ui.click's own events, so
    # its "mods" reach no control: such a check would be red with every build)
    def real_click(x, y, mods=()):
        r = call("ui.find", target="playlist")["control"]["screen"]
        xdo = lambda *a: subprocess.run(["xdotool", *map(str, a)], check=True, timeout=20)
        xdo("mousemove", r["x"] + x, r["y"] + y); time.sleep(0.2)
        for m in mods:
            xdo("keydown", m)
        time.sleep(0.1); xdo("click", 1); time.sleep(0.1)
        for m in mods:
            xdo("keyup", m)
        time.sleep(0.6)

    def item(text):
        found = call("ui.find", 2, target="menu:" + text)
        if not (isinstance(found, dict) and found.get("found")):
            return False
        call("ui.click", target="menu:" + text); time.sleep(0.8)
        return True

    def close_menu():
        real_click(300, 14); time.sleep(0.3)  # (beside the menu, on the Playlist's title row; ui.click's press leaves it open)

    def undo():
        call("ui.action", id="edit.undo"); time.sleep(0.8)

    def drag(n, x, y):
        call("ui.drag", **{"from": {"target": "playlist", "at": {"x": 0, "y": 0}, "dx": X + 60, "dy": int(FIRST + STEP * n)},
                           "to": {"target": "playlist", "at": {"x": 0, "y": 0}, "dx": x, "dy": y}, "seconds": 0.8})
        time.sleep(2.0)

    call("status", 120)
    call("ui.welcome", choice="skip"); time.sleep(1.5)

    def open_project(path):
        call("ui.open", file=str(Path(path).resolve())); time.sleep(3)

    open_project(first)
    if call("ui.find", 2, target="channelRack").get("found"):  # (it lies over the Playlist)
        call("ui.action", id="view.channelRack"); time.sleep(0.5)
    call("ui.show", panel="playlist"); time.sleep(0.5)
    start = song()
    shot("0-start")
    if os.environ.get("PROBE"):
        print(call("ui.find", target="playlist")); return
    check("the test project is open", takes(start) == TAKES and curves(start) == CURVES, takes(start))

    # --- Audio ---------------------------------------------------------------------------------------------------------------
    tab(1); row(1); shot("1-one-click")
    row(3, "shift"); shot("2-shift")
    row(2, right=True); shot("3-menu")
    check("Shift picks B, C and D: the menu of one of them offers Delete (3)", item("Delete (3)"))
    close_menu()
    s = song()
    check("Delete (3) takes exactly B, C and D", takes(s) == ["Take A", "Take E"], takes(s))
    check("their clips are gone in both arrangements, the others play what they played", placed(s) ==
          [c for c in placed(start) if c[1] not in ("Take B", "Take C", "Take D")], placed(s))
    names = [s["channels"][n[2]]["name"] for n in s["patterns"][0]["notes"]]
    check("the pattern keeps the notes of the others only", names == ["Synth", "Take E"], names)
    check("the automation of a deleted take's volume moves nothing else", s["automations"][3].get("target", ["none"])[0] in ("none", None), s["automations"][3].get("target"))
    undo(); s = song()
    check("one undo brings everything back", takes(s) == TAKES and placed(s) == placed(start) and s["patterns"][0]["notes"] == start["patterns"][0]["notes"]
          and s["automations"][3]["target"] == start["automations"][3]["target"], takes(s))

    # --- stale picks: the numbers move under the selection -------------------------------------------------------------------
    tab(0); tab(1); row(0, right=True)
    check("one take deleted alone, as before", item("Delete (its clips and its channel)") and takes(song()) == TAKES[1:])
    close_menu()
    row(1); row(2, "ctrl")   # C and D (B is row 0 now)
    undo()                   # A is back: C and D moved down by one
    shot("4-stale-undo")
    check("stale: undo brought A back", takes(song()) == TAKES)
    row(3, right=True)       # D
    check("stale: D is still picked with C after the undo: Delete (2)", item("Delete (2)"))
    close_menu(); s = song()
    check("stale: Delete (2) takes C and D, no other", takes(s) == ["Take A", "Take B", "Take E"], takes(s))
    undo()
    check("stale: undo gives C and D back", takes(song()) == TAKES, takes(song()))

    # another project with takes under the same numbers: nothing of it is picked
    tab(0); tab(1); row(1); row(2, "ctrl")
    open_project(Path(first).with_name("b.lynx"))
    opened = takes(song())
    if check("stale: the second project is open", opened[:1] == ["Other A"], opened):
        time.sleep(1); shot("5-stale-project")
        row(2, right=True)
        found = call("ui.find", 2, target="menu:Delete (2)")
        check("stale: nothing of the new project is picked", not found.get("found"), found.get("found"))
        close_menu()

    # --- Automations, and where a drag of several lands ----------------------------------------------------------------------
    start = song()
    tab(2); row(0); row(2, "ctrl"); shot("6-curves")
    row(2, right=True)
    check("Ctrl picks curves 1 and 3: Delete (2)", item("Delete (2)")); close_menu(); s = song()
    check("exactly curves 1 and 3 are gone, with their clips", curves(s) == ["Curve 2", "Curve 4"] and placed(s) == [c for c in placed(start) if c[1] not in ("Curve 1", "Curve 3")], curves(s))
    undo(); check("one undo brings the curves back", curves(song()) == CURVES and placed(song()) == placed(start), curves(song()))
    tab(0); tab(2); row(0); row(1, "shift")
    dx, dy = 500, 250
    before = placed(song()); drag(1, dx, dy); shot("7-curves-dropped")
    new = [c for c in placed(song()) if c not in before]
    check("two curves dragged: one clip each, on tracks one below the other, at the same time",
          [c[1] for c in new] == ["Curve 1", "Curve 2"] and new[1][2] == new[0][2] + 1 and new[0][3] == new[1][3], new)
    undo(); check("one undo takes both clips away", placed(song()) == before)
    tab(1); row(0); row(2, "shift"); before = placed(song()); drag(1, dx, dy); shot("8-takes-dropped")
    new = sorted((c for c in placed(song()) if c not in before), key=lambda c: c[2])
    check("three takes dragged: one clip each on three tracks", len(new) == 3 and [c[2] - new[0][2] for c in new] == [0, 1, 2] and len({c[3] for c in new}) == 1, new)
    undo(); check("one undo takes the three clips away", placed(song()) == before)
    # one entry alone works as before
    tab(0); tab(1); row(4); before = placed(song()); drag(4, dx, dy)
    new = [c for c in placed(song()) if c not in before]
    check("a single take dragged: one clip", len(new) == 1 and new[0][1] == takes(song())[4], new)
    print("picker583: " + ("OK" if bad == 0 else f"{bad} FAIL"))


if __name__ == "__main__":
    make(sys.argv[2]) if sys.argv[1] == "make" else run(sys.argv[2], sys.argv[3])
    sys.exit(1 if bad else 0)
