#!/usr/bin/env python3
"""Round 192b: backup copies with two LYNX windows that work on projects of the same name (Linux, on $DISPLAY with a window manager; any
build, the released ones too). Real programs, a real SIGTERM (as a log-out sends it), real mouse; the timed backup runs by itself.

  python3 backups192b.py <repo> <LYNX> <out folder> <label> [--rounds N] [--slow <fsync192b.so>] [--report-only]

"offered": window B has "Song" open, and window A another "Song" with changes that are not saved. The system ends A, which leaves a copy
for the next start. B changes its song and makes its timed backup, with "Keep: 1". The next LYNX has to offer A's copy ("Open backup",
clicked) and it has to be A's song (its tempo tells).
"last" (with --slow): B's timed backup is being written, on a disk that needs 8 s for it, when the system ends A. A's copy is newer than what B
copied. The next LYNX ("Ignore" clicked), File > Revert to last backup > Revert: it has to be A's song.
"theme": Options > Theme > Save preset... > Save, twice with the same name, all clicked: the preset and its small picture are there, and the
second picture is a new file in the first one's place (the file's number tells; emptied and written again it keeps it).
"older" (--cases older): a project an older LYNX saved ("savedBy" 0.1.34, and one that says nothing) is opened, changed and saved four times with
Ctrl+S, with "Keep: 3": its file as it was has to be in the backup folder still, once, byte for byte. One this LYNX saved gets no such copy;
nor does the older one with the setting off.
"second" (--cases second, with --slow): Settings > General > "Also copy backups to" is clicked and a folder's path typed into the dialog. Five saves
with Ctrl+S, "Keep: 3": the backups are in that folder too, the same bytes, three of them. The folder gone: the save is as quick, the notice comes,
and the next one with the folder back is copied. A folder on a disk that needs 8 s: neither the save nor the quit waits. "Off": no copy more."""
import json, os, shutil, signal, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
option = lambda n, d=None: sys.argv[sys.argv.index(n) + 1] if n in sys.argv else d  # noqa: E731
wanted_cases = option("--cases")
rounds, slow, report_only = int(option("--rounds", "5")), option("--slow"), "--report-only" in sys.argv
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
import ui_monkey  # noqa: E402

os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)

out.mkdir(parents=True, exist_ok=True)
os.environ["LYNX_DOCKED_PLUGINS"] = "0"
OPTIONS = "autosaveMinutes=1\nautosaveKeep={}\nbackupWaitsForQuiet=0\n"


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=30).stdout


def until(f, seconds, step=0.1):
    end = time.time() + seconds
    while time.time() < end:
        v = f()
        if v:
            return v
        time.sleep(step)
    return None


class Window:
    """one LYNX of the round's profile, with a control connection of its own"""

    def __init__(self, folder, name, song=None, preload=None, slow_name="(autosaved on"):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--display", os.environ["DISPLAY"]]
        self.m = ui_monkey.Monkey(ui_monkey.parse())
        self.name, self.folder = name, folder
        disc = folder / f"{name}.json"
        env = {**self.m.env(), "LYNX_CONTROL_DISCOVERY": str(disc)}
        if preload:
            env.update(LD_PRELOAD=preload, SLOW192B=slow_name, SLOW192B_S="8")
        self.log = open(folder / f"{name}.out", "ab")
        self.p = subprocess.Popen([app, "--demo"] + ([str(song)] if song else []), env=env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)
        running.append(self)

        def up():
            try:
                self.m.client = ui_monkey.Client(disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not until(lambda: disc.exists() and up(), 120, 0.5):
            raise RuntimeError(f"{name}: LYNX did not start (exit {self.p.poll()})")
        time.sleep(2)
        if self.shows("text:Continue without audio"):  # (the setup window of a profile that has settings already)
            self.press("text:Skip")
            time.sleep(1.5)
        if song:
            self.m.call("ui.open", {"file": str(song)})
            title = lambda: any(song.stem in sh("xdotool", "getwindowname", i) for i in sh("xdotool", "search", "--onlyvisible", "--pid", self.p.pid).split())  # noqa: E731
            if not until(title, 30, 0.5):
                raise RuntimeError(f"{name}: {song.name} did not open")
            time.sleep(2)

    def tempo(self):
        return (self.m.call("session.inspect") or {}).get("bpm")

    def bpm(self, value):
        x = self.m.call("session.inspect")
        self.m.call("tempo.set", {"bpm": value, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})

    def shows(self, target):
        r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
        return r["control"] if isinstance(r, dict) and r.get("found") else None

    def press(self, target, wait=10):
        c = until(lambda: self.shows(target), wait, 0.3)
        if not c:
            return False
        s, k = c["screen"], (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((s["x"] + s["width"] / 2) * k), int((s["y"] + s["height"] / 2) * k))
        time.sleep(0.15)
        sh("xdotool", "click", 1)
        time.sleep(0.6)
        return True

    def end(self):
        if self.p.poll() is None:
            self.p.kill()
        self.p.wait(30)
        self.log.close()


running = []
source = repo / "resources/demos/LYNX Demo - Late Bus.lynx"


def setup(case, n, keep):
    folder = out / f"{case}{n}"
    settings = folder / "profile/LYNX"
    settings.mkdir(parents=True)
    (settings / "ui-options.txt").write_text(OPTIONS.format(keep))
    songs = [folder / "a/Song.lynx", folder / "b/Song.lynx"]
    for s in songs:
        s.parent.mkdir()
        shutil.copy(source, s)
    return folder, settings / "autosave", songs


def copies(backups):
    return sorted(p.name for p in backups.glob("Song (autosaved*.lynx"))


def picture(folder, name):
    sh("import", "-window", "root", folder / f"{name}.png")


def offered(n):
    folder, backups, (a_song, b_song) = setup("offered", n, 1)
    r = {}
    b = Window(folder, "B", b_song)
    a = Window(folder, "A", a_song)
    a.bpm(111)
    a.p.send_signal(signal.SIGTERM)
    r["A ended"] = until(lambda: a.p.poll() is not None, 30) is not None and a.p.poll()
    left = (folder / "profile/LYNX/closed-by-system.txt")
    r["A's copy"] = left.read_text().strip() if left.exists() else None
    if not r["A's copy"]:
        return {**r, "right": False, "lost": "A was closed by the system and left no copy"}  # (0.1.35.1 on Linux)
    b.bpm(88)
    r["B's backup"] = until(lambda: next((c for c in copies(backups) if c != r["A's copy"]), None), 150, 0.5)
    if not r["B's backup"]:
        return {**r, "problem": "B made no timed backup"}
    time.sleep(3)
    r["copies then"] = copies(backups)
    c = Window(folder, "C")
    r["offered"] = bool(until(lambda: c.shows("text:Open backup"), 20, 0.3))
    picture(folder, "next-start")
    if r["offered"]:
        c.press("text:Open backup")
        time.sleep(5)
        r["opened, bpm"] = c.tempo()
    return {**r, "right": r["offered"] and r.get("opened, bpm") == 111}


def answer_start(w, killed=True):
    """the boxes of a start, answered as a user does: after a kill the report and the last session; the first start's window, the start page"""
    if killed:
        w.press("text:Don't send", 3)
    asked = killed and w.press("text:Ignore", 20)
    w.press("text:Keep my setup", 4)
    if until(lambda: w.shows("text:Show the start page when LYNX starts"), 4, 0.3):
        sh("xdotool", "key", "Escape")
        time.sleep(1)
    return asked


def last(n):
    folder, backups, (a_song, b_song) = setup("last", n, 5)
    r = {}
    a = Window(folder, "A", a_song)
    b = Window(folder, "B", b_song, slow)
    b.bpm(88)
    if not until(lambda: "slow192b:" in (folder / "B.out").read_text(errors="replace"), 150, 0.2):
        return {**r, "problem": "B's timed backup did not come"}
    a.bpm(111)
    a.p.send_signal(signal.SIGTERM)
    until(lambda: a.p.poll() is not None, 30)
    left = (folder / "profile/LYNX/closed-by-system.txt")
    r["A's copy"] = left.read_text().strip() if left.exists() else None
    r["B's copy was there first"] = len(copies(backups)) > (1 if r["A's copy"] else 0)
    if not r["A's copy"]:
        return {**r, "right": False, "lost": "A was closed by the system and left no copy"}  # (0.1.35.1 on Linux)
    if r["B's copy was there first"]:
        return {**r, "problem": "the order was another one"}
    if not until(lambda: len(copies(backups)) == 2, 30):
        return {**r, "problem": f"B's copy did not come: {copies(backups)}"}
    time.sleep(1)
    r["copies"] = {c: round((backups / c).stat().st_mtime, 1) for c in copies(backups)}
    c = Window(folder, "C", a_song)
    r["Ignore"] = answer_start(c)
    r["File"] = c.press("menu:File")
    r["Revert to last backup"] = c.press("menu:Revert to last backup...")
    time.sleep(1)
    picture(folder, "revert")
    r["Revert"] = c.press("text:Revert")
    time.sleep(4)
    r["opened, bpm"] = c.tempo()
    if not r["Revert"]:
        return {**r, "problem": "the revert box did not come up"}
    return {**r, "right": r["opened, bpm"] == 111}


def theme(n):
    folder, _, songs = setup("theme", n, 5)
    themes = folder / "profile/LYNX/Themes"
    c = Window(folder, "C", songs[0])
    r = {"Options": c.press("menu:Options"), "Theme": c.press("menu:Theme (colors, background)...")}
    time.sleep(1.5)
    seen = []
    for i in (1, 2):
        if not c.press("text:Save preset..."):
            picture(folder, "no-button")
            return {**r, "problem": "no Save preset button"}
        time.sleep(0.5)
        picture(folder, f"save-{i}")
        if not c.press("text:Save"):
            return {**r, "problem": "the box for the name did not come up"}
        png = until(lambda: next(iter(themes.glob("*.png")), None), 10)
        time.sleep(1)
        if not png:
            return {**r, "right": False, "files": sorted(p.name for p in themes.glob("*"))}
        data = png.read_bytes()
        seen.append({"file": png.stat().st_ino, "bytes": len(data), "whole": data[:8] == b"\x89PNG\r\n\x1a\n" and data[-8:-4] == b"IEND"})
    r["pictures"], r["files"] = seen, sorted(p.name for p in themes.glob("*"))
    r["a new file each time"] = seen[0]["file"] != seen[1]["file"]
    return {**r, "right": r["a new file each time"] and all(x["whole"] for x in seen) and len(r["files"]) == 2}


def save_with_keys(w):
    """Ctrl+S in the main window (a click on the Playlist's title first, so that LYNX has the keyboard)"""
    ids = sh("xdotool", "search", "--onlyvisible", "--pid", w.p.pid).split()
    main = max(ids, key=lambda i: (lambda g: int(g.get("WIDTH", 0)) * int(g.get("HEIGHT", 0)))(
        dict(x.split("=", 1) for x in sh("xdotool", "getwindowgeometry", "--shell", i).split() if "=" in x)))
    sh("xdotool", "windowactivate", "--sync", main)
    time.sleep(0.3)
    c, k = w.shows("panelmenu:playlist"), (w.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    if c:  # (the Playlist's title, beside its menu button)
        sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2 + 45) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k))
        sh("xdotool", "click", 1)
        time.sleep(0.4)
    sh("xdotool", "keydown", "ctrl", "keydown", "s")
    time.sleep(0.08)
    sh("xdotool", "keyup", "s", "keyup", "ctrl")


def older(n):
    r, right = {}, True
    text = source.read_text()
    stamp = json.loads(text).get("savedBy")
    for kind in ("0.1.34", "no stamp", "this version", "setting off"):
        folder, backups, (song, _) = setup("older-" + kind.replace(" ", "-"), n, 3)
        if kind == "setting off":
            with open(folder / "profile/LYNX/ui-options.txt", "a") as f:
                f.write("keepOlderCopy=0\n")
        project = json.loads(text)
        if kind == "no stamp":
            project.pop("savedBy", None)
        else:
            project = {"format": project.pop("format"), "version": project.pop("version"), "savedBy": "0.1.34", **{k: v for k, v in project.items() if k != "savedBy"}}
        song.write_text(json.dumps(project))
        w = Window(folder, "A", song)
        if kind == "this version":  # (LYNX writes it once itself, then what lies there is its own; its copies go)
            save_with_keys(w)
            until(lambda: '"0.1.34"' not in song.read_text()[:400], 20)
            time.sleep(2)
            for f in backups.glob("*.lynx"):
                f.unlink()
        before, saves = song.read_bytes(), 0
        for i in range(4):
            w.bpm(100 + i)
            was = song.stat().st_ino, song.stat().st_mtime_ns
            save_with_keys(w)
            saves += bool(until(lambda: song.exists() and (song.stat().st_ino, song.stat().st_mtime_ns) != was, 20))
            time.sleep(2)
        picture(folder, "after")
        names = sorted(p.name for p in backups.glob("*.lynx"))
        same = [f for f in names if (backups / f).read_bytes() == before]
        kept = [f for f in names if "(as saved by " in f]
        r[kind] = {"saves": saves, "the file as it was": same, "copies": names}
        if saves != 4 or json.loads(song.read_text())["bpm"] != 103:
            return {**r, "problem": f"{kind}: not saved four times (stamp of the source: {stamp})"}
        right &= (not kept) if kind in ("this version", "setting off") else len(same) == 1 and kept == same
        w.end()
    return {**r, "right": right}


def second(n):
    os.environ["LYNX_FILE_DIALOG"] = "builtin"
    folder, backups, (song, _) = setup("second", n, 3)
    other = folder / "synced"
    other.mkdir()
    r, wrong = {}, []
    ids = lambda: {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}  # noqa: E731
    names = lambda d: {p.name: p.read_bytes() for p in d.glob("*.lynx")}  # noqa: E731
    tempos = lambda d: sorted(json.loads(t)["bpm"] for t in names(d).values())  # noqa: E731  (the name of a copy that was rotated away is used again)
    there = lambda: next(iter(other.glob("LYNX SHARE backups - *")), other / "none")  # noqa: E731
    options = folder / "profile/LYNX/ui-options.txt"

    def save(w, bpm):
        """how long until the project file is the new one"""
        w.bpm(bpm)
        t = time.time()
        save_with_keys(w)
        done = until(lambda: song.exists() and json.loads(song.read_text())["bpm"] == bpm, 20, 0.05)
        return round(time.time() - t, 1) if done else None

    def settings(w, press):
        if not any("Settings" in t for t in ids().values()):  # (still open from the last time: it may cover the menus)
            w.press("menu:Options")
            w.press("menu:General settings...")
            time.sleep(1.5)
        box = next((i for i, t in ids().items() if "Settings" in t), None)
        if not box:
            picture(folder, "no-settings")
            return False
        g = dict(x.split("=", 1) for x in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in x)
        x, y, wide, high = (int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
        sh("xdotool", "mousemove", x + wide * 3 // 5, y + high // 2)
        for _ in range(80):  # (the page is longer than the window: the wheel, until the control is well inside)
            c = w.shows(press)
            if not c or c["screen"]["y"] + 120 < y + high:  # (the page ends above the search line)
                break
            sh("xdotool", "click", 5)
            time.sleep(0.15)
        picture(folder, "0-settings")
        ok = w.press(press)
        time.sleep(1)
        return ok
    w = Window(folder, "A", song)
    r["button"] = settings(w, "general.secondBackup")
    picture(folder, "1-dialog")
    box = next((i for i, t in ids().items() if "copy backups" in t), None)
    if not r["button"] or not box:
        return {**r, "problem": f"no folder dialog: {ids()}"}
    g = dict(x.split("=", 1) for x in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in x)
    x, y, wide, high = (int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
    for do in (("mousemove", x + wide * 6 // 10, y + high - 61), ("click", 1), ("key", "ctrl+a"), ("type", "--delay", "15", str(other)), ("key", "Return")):
        sh("xdotool", *do)
        time.sleep(0.4)
    picture(folder, "2-typed")
    if box in ids():
        sh("xdotool", "mousemove", x + wide - 45, y + high - 24)
        sh("xdotool", "click", 1)
    chosen = lambda: next((x for x in options.read_text().splitlines() if x.startswith("secondBackupFolder=")), None)  # noqa: E731
    r["chosen"] = until(chosen, 10, 0.3)  # (the options are written a moment later)
    picture(folder, "3-chosen")
    if r["chosen"] != f"secondBackupFolder={other}":
        return {**r, "problem": "the folder was not taken"}
    r["saves, s"] = [save(w, 100 + i) for i in range(5)]
    time.sleep(3)
    a, b = names(backups), names(there())
    r["backups"], r["in the second folder"] = sorted(a), sorted(b)
    older = [n for n in b if "(as saved by " in n]  # (the copy of an older version's project is kept beside the three)
    if a != b or len(b) - len(older) != 3 or len(older) > 1:
        wrong.append("not the same three")
    r["a notice before"] = bool(w.shows("notice"))
    other.rename(folder / "gone")
    r["folder gone: save, s"] = save(w, 110)
    r["notice"] = bool(until(lambda: w.shows("notice"), 10, 0.5))  # (its words are painted: see the picture)
    picture(folder, "4-notice")
    if r["a notice before"] or not r["notice"] or r["folder gone: save, s"] is None or other.exists():
        wrong.append("folder gone")
    (folder / "gone").rename(other)
    save(w, 111)
    time.sleep(3)
    r["folder back"] = 110 in tempos(there())  # (the save at 111 keeps the file as it was, at 110)
    if not r["folder back"]:
        wrong.append("folder back")
    r["Off"] = settings(w, "general.secondBackupOff")
    b = names(there())
    save(w, 112)
    time.sleep(3)
    r["after Off"] = names(there()) == b and "secondBackupFolder" not in options.read_text()
    if not r["Off"] or not r["after Off"]:
        wrong.append("Off")
    w.m.call("app.quit", {"discard": True}, timeout_ok=True)
    until(lambda: w.p.poll() is not None, 20)
    w.end()
    if slow:
        with open(options, "a") as f:
            f.write(f"\nsecondBackupFolder={other}\n")
        w = Window(folder, "B", song, slow, "LYNX SHARE backups")
        answer_start(w, False)
        r["slow disk: save, s"] = save(w, 120)
        picture(folder, "5-slow-disk")
        r["slow disk was used"] = bool(until(lambda: "slow192b:" in (folder / "B.out").read_text(errors="replace"), 5))
        t = time.time()
        w.m.call("app.quit", {"discard": True}, timeout_ok=True)
        r["slow disk: quit, s"] = round(time.time() - t, 1) if until(lambda: w.p.poll() is not None, 30) is not None else None
        if not r["slow disk was used"]:
            return {**r, "problem": "the slow disk was not asked"}
        if (r["slow disk: save, s"] or 99) > 4 or (r["slow disk: quit, s"] or 99) > 5:
            wrong.append("slow disk")
    return {**r, "wrong": wrong, "right": not wrong}


results = []
all_cases = {"second": second, "offered": offered, "last": last, "theme": theme, "older": older}
for case in [all_cases[x] for x in wanted_cases.split(",")] if wanted_cases else [offered] + ([last] if slow else []) + [theme]:
    for n in range(1, rounds + 1):
        try:
            r = case(n)
        except Exception as e:
            r = {"problem": f"{type(e).__name__}: {e}"}
        for w in running:
            w.end()
        running.clear()
        r = {"case": case.__name__, "round": n, "right": False, **r}
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
(out / f"backups-{label}.json").write_text(json.dumps(results, indent=1))
broken, wrong = sum("problem" in r for r in results), sum(not r["right"] and "problem" not in r for r in results)
for case in all_cases:
    rs = [r for r in results if r["case"] == case]
    if rs:
        print(f"{label}: {case}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} did not come about", flush=True)
sys.exit(0 if report_only else 1 if broken else 3 if wrong else 0)  # (3: tries wrong; 1: a try did not come about, nothing is proven)
