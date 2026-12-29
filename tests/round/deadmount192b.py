#!/usr/bin/env python3
"""Round 192b: a drive that does not answer any more (hangfs192b.py) must hold neither LYNX's window, nor a save, nor its end (Linux, on $DISPLAY
with a window manager). The real program, real keys.

  python3 deadmount192b.py <repo> <LYNX> <out folder> <label> [--cases typed,second] [--rounds N] [--report-only]

"typed": a new project, Ctrl+S, and in the Save as window a path on the dead drive typed as the name. The window's thread is asked ten times a
second and has to answer within a second all the time. Return: within eight seconds a box says that the drive does not answer. The drive
back: Return again saves the project there.
"presses" (--cases presses): the path typed as the name in the New project window ("Create" pressed five times) and in the Save as window (Return five times): LYNX says
each time that the drive does not answer, one thread waits for it and no more, and LYNX ends within five seconds with code 0 and without a crash file, also when the
drive comes back at that moment.
"far away" (--cases "far away"): the drive works and takes 3 s for each request; the path typed and Return or Create pressed at once: the project is saved there and LYNX
does not say that the drive does not answer.
"second": "Also copy backups to" is on the drive. One save with the drive alive is copied. Then the drive is dead ("all": nothing is answered;
"write": the copy hangs in the middle of its file): Ctrl+S writes the project in four seconds, and LYNX ends by itself within five, exit code 0.
"dialog" (--cases dialog; JUCE's own file dialog, LYNX_FILE_DIALOG=builtin): Ctrl+O, a click into the name field, a path on the dead drive typed: the window's
thread answers within a second all the time; Cancel closes the dialog within two.
"listing" (--cases listing): the dialog shows a folder of the drive with 3000 files when the drive dies, and the folder above it is typed and
asked for with Return. Cancel closes it within two seconds, LYNX goes on answering, and ends within five.
"slowdrive" (--cases slowdrive): a drive that works but needs 0.3 s for each request. "Save as" of an opened project in JUCE's own dialog, the path of a file that is there
typed, Return: the question whether to overwrite it comes, the file is untouched until then, and "Overwrite" saves the project there; the window's
thread answers within a second until the question is there.
"unanswered" (--cases unanswered): "Save as" of an opened project in JUCE's own dialog, a file that is there chosen, the drive dies, "Save" clicked twice at once: within eight
seconds LYNX asks once whether to overwrite it, since nobody can tell whether it is there. Escape: the dialog is still there and no second question
comes. Five more clicks, each with its question: LYNX has no more than three threads more than before. "Overwrite": the file is untouched while
the drive is silent, a notice says so within eight seconds, LYNX goes on answering, and within ten seconds of the drive's return the whole project is there under that name."""
import json, os, subprocess, sys, threading, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
option = lambda n, d=None: sys.argv[sys.argv.index(n) + 1] if n in sys.argv else d  # noqa: E731
rounds, report_only, wanted = int(option("--rounds", "3")), "--report-only" in sys.argv, option("--cases", "typed,second").split(",")
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
import ui_monkey  # noqa: E402

os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)

os.environ["LYNX_DOCKED_PLUGINS"] = "0"
source = repo / "resources/demos/LYNX Demo - Late Bus.lynx"


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=60).stdout


def until(f, seconds, step=0.1):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


class Drive:
    def __init__(self, folder):
        self.real, self.mount, self.switch = folder / "real", folder / "drive", folder / "switch"
        self.real.mkdir(parents=True)
        self.mount.mkdir()
        self.log = open(folder / "drive.log", "ab")
        self.p = subprocess.Popen([sys.executable, str(Path(__file__).with_name("hangfs192b.py")), str(self.real), str(self.mount), str(self.switch)],
                                  stdout=self.log, stderr=subprocess.STDOUT)
        if not until(lambda: str(self.mount) in Path("/proc/mounts").read_text(), 20):
            raise RuntimeError("the drive was not mounted")

    def dead(self, how):
        self.switch.write_text(how)

    def back(self):
        self.switch.unlink(missing_ok=True)

    def end(self):
        self.back()
        sh("fusermount", "-uz", self.mount)
        self.p.kill()
        self.p.wait(20)
        self.log.close()


class Lynx:
    def __init__(self, folder, song=None):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--display", os.environ["DISPLAY"]]
        self.m, self.folder = ui_monkey.Monkey(ui_monkey.parse()), folder
        self.disc = folder / "lynx.json"
        self.disc.unlink(missing_ok=True)
        self.log = open(folder / "lynx.out", "ab")
        self.p = subprocess.Popen([app, "--demo"] + ([str(song)] if song else []), env={**self.m.env(), "LYNX_CONTROL_DISCOVERY": str(self.disc)},
                                  stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)

        def up():
            try:
                self.m.client = ui_monkey.Client(self.disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not until(lambda: self.disc.exists() and up(), 120, 0.5):
            raise RuntimeError(f"LYNX did not start (exit {self.p.poll()})")
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(2)
        if song:  # (named on the command line it is only shown, in a demo: opened, it is a project with a file)
            self.m.call("ui.open", {"file": str(song)})
            if not until(lambda: any(song.stem in t for t in windows().values()), 30, 0.5):
                raise RuntimeError(f"the song did not open: {windows()}")
            time.sleep(3)

    def bpm(self, value):
        x = self.m.call("session.inspect")
        self.m.call("tempo.set", {"bpm": value, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})

    frozen = 0  # how often LYNX did not answer when it was asked where a control is

    def shows(self, target):
        try:
            r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
        except (OSError, RuntimeError):  # (a window that stands still: what a user sees then is what the row is about, not a try that did not come about)
            self.frozen += 1
            try:
                self.m.client = ui_monkey.Client(self.disc)  # (an answer that comes late would be taken for the next one's)
            except (OSError, RuntimeError, ValueError):
                pass
            return None
        return r["control"] if isinstance(r, dict) and r.get("found") else None

    def press(self, target):
        c = self.shows(target)
        if c:
            k = (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
            click(int((c["screen"]["x"] + c["screen"]["width"] / 2) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k))
        return bool(c)

    def save_keys(self):
        self.keys("ctrl", "s")

    def keys(self, held, key):
        ids = sh("xdotool", "search", "--onlyvisible", "--pid", self.p.pid).split()
        size = lambda i: (lambda g: int(g.get("WIDTH", 0)) * int(g.get("HEIGHT", 0)))(  # noqa: E731
            dict(x.split("=", 1) for x in sh("xdotool", "getwindowgeometry", "--shell", i).split() if "=" in x))
        sh("xdotool", "windowactivate", "--sync", max(ids, key=size))
        time.sleep(0.3)
        c, k = self.shows("panelmenu:playlist"), (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        if c:  # (the Playlist's title, beside its menu button: LYNX has the keyboard then)
            sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2 + 45) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k))
            sh("xdotool", "click", 1)
            time.sleep(0.4)
        held = held.split("+")
        sh("xdotool", *(w for h in held for w in ("keydown", h)), "keydown", key)
        time.sleep(0.08)
        sh("xdotool", "keyup", key, *(w for h in held for w in ("keyup", h)))

    def end(self):
        if self.p.poll() is None:
            self.p.kill()
        try:
            self.p.wait(30)
        except subprocess.TimeoutExpired:
            print("  LYNX does not end even by signal 9", flush=True)
        self.log.close()


class Watch:
    """how long the window's thread left a question open, at most"""

    def __init__(self, x):
        self.client, self.worst, self.asked, self.stop = ui_monkey.Client(x.disc), 0.0, None, False
        self.t = threading.Thread(target=self.run, daemon=True)
        self.t.start()

    def run(self):
        while not self.stop:
            self.asked = time.time()
            try:
                self.client.call("ui.window", {})
            except Exception:
                pass
            self.worst, self.asked = max(self.worst, time.time() - self.asked), None
            time.sleep(0.1)

    def longest(self):
        open_since = self.asked
        return round(max(self.worst, time.time() - open_since if open_since else 0), 2)


def windows():
    return {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}


def picture(folder, name):
    sh("import", "-window", "root", folder / f"{name}.png")


def typed(n):
    folder = out / f"typed{n}"
    drive = Drive(folder)
    x = Lynx(folder)
    r = {}
    try:
        before = windows()
        x.save_keys()
        box = until(lambda: next((i for i, t in windows().items() if i not in before and t == "Save as"), None), 10, 0.3)
        if not box:
            picture(folder, "no-box")
            return {"problem": f"Ctrl+S opened no Save as window: {windows()}"}
        time.sleep(1)
        drive.dead("all")
        w = Watch(x)
        subprocess.run(["xdotool", "type", "--delay", "60", str(drive.mount / "Songs/Track")], timeout=120)
        time.sleep(3)
        r["typing: longest without an answer, s"] = w.longest()
        picture(folder, "typed")
        t = time.time()
        sh("xdotool", "key", "Return")
        said = until(lambda: next((i for i, name in windows().items() if name.startswith("Could not save")), None), 12, 0.2)
        r["said after, s"] = round(time.time() - t, 1) if said else None
        r["Return: longest without an answer, s"] = w.longest()
        w.stop = True
        picture(folder, "said")
        drive.back()
        time.sleep(1.5)
        if said:
            sh("xdotool", "windowactivate", "--sync", said)
            sh("xdotool", "key", "Return")
            time.sleep(1)
        if box in windows():
            sh("xdotool", "windowactivate", "--sync", box)
            sh("xdotool", "key", "Return")
        saved = drive.real / "Songs/Track/Track.lynx"
        r["saved there when it is back"] = bool(until(saved.exists, 15))
        picture(folder, "back")
    finally:
        x.end()
        drive.end()
    worst = max(r["typing: longest without an answer, s"], r["Return: longest without an answer, s"])
    return {**r, "right": worst <= 1 and (r["said after, s"] or 99) <= 8 and r["saved there when it is back"]}


def ended(x):
    """LYNX is over: it has ended, or all that is left of it are threads that wait in the kernel for the dead drive (nothing can end those before it answers)"""
    if x.p.poll() is not None:
        return True
    try:
        return Path(f"/proc/{x.p.pid}/stat").read_text().rsplit(")", 1)[1].split()[0] == "Z"
    except OSError:
        return True


def open_name(x, folder, how):
    """the New project window ("Save it there now" on) or the Save as window, the keys in its name field; the window, or why it is not there"""
    before = windows()
    if how == "new project":
        x.press("menu:File")
        time.sleep(0.7)
        x.press("menu:New project...")
        c = until(lambda: x.shows("text:Name"), 10, 0.3)
        if not c:
            picture(folder, "no-window")
            return {"problem": f"no New project window: {windows()}"}
        x.press("text:Save it there now")
        time.sleep(0.5)
        q, k = c["screen"], (x.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        click(int((q["x"] + q["width"] + 80) * k), int((q["y"] + q["height"] / 2) * k))
        sh("xdotool", "key", "ctrl+a")
        return next((i for i, t in windows().items() if i not in before and t == "New project"), "0")
    x.save_keys()
    box = until(lambda: next((i for i, t in windows().items() if i not in before and t == "Save as"), None), 10, 0.3)
    if not box:
        picture(folder, "no-window")
        return {"problem": f"Ctrl+S opened no Save as window: {windows()}"}
    return box


def presses(n, how):
    """a path on the dead drive typed as the name; "Create" (New project window) or Return (Save as window) five times, each time after LYNX has said that the
    drive does not answer: one thread waits for the drive, not five. LYNX ends with it: the drive still dead (odd rounds), or back just as LYNX ends (even rounds)"""
    folder = out / f"presses-{how}{n}"
    drive = Drive(folder)
    x, r = Lynx(folder), {}
    threads = lambda: len(os.listdir(f"/proc/{x.p.pid}/task"))  # noqa: E731
    stuck = lambda: sum("fuse" in p.read_text(errors="replace") for p in Path(f"/proc/{x.p.pid}/task").glob("*/wchan"))  # noqa: E731
    title = "New project" if how == "new project" else "Could not save"
    try:
        box = open_name(x, folder, how)
        if isinstance(box, dict):
            return box
        time.sleep(1)
        drive.dead("all")
        w, first, there = Watch(x), threads(), set(windows())
        subprocess.run(["xdotool", "type", "--delay", "60", str(drive.mount / "Songs/Track")], timeout=120)
        time.sleep(1)
        picture(folder, "typed")
        r["said"], r["threads more"], r["threads in the drive"] = 0, [], []
        for i in range(5):
            if how == "new project":
                x.press("text:Create")
            else:
                sh("xdotool", "windowactivate", "--sync", box)
                sh("xdotool", "key", "Return")
            said = until(lambda: next((i for i, t in windows().items() if i not in there and t.startswith(title)), None), 10, 0.2)
            r["said"] += bool(said)
            r["threads more"].append(threads() - first)
            r["threads in the drive"].append(stuck())
            picture(folder, f"press-{i + 1}")
            if said:
                sh("xdotool", "windowactivate", "--sync", said)
                sh("xdotool", "key", "Return")
                until(lambda: said not in windows(), 5)
            time.sleep(0.5)
        r["longest without an answer, s"] = w.longest()
        w.stop = True
        time.sleep(0.5)
        t = time.time()
        try:
            x.m.call("app.quit", {"discard": True}, timeout_ok=True)
        except (OSError, RuntimeError):
            r["the quit was not answered"] = True
        if n % 2 == 0:
            drive.back()
        r["ended after, s"] = round(time.time() - t, 1) if until(lambda: ended(x), 40, 0.05) else None
        r["the drive"] = "came back" if n % 2 == 0 else "stayed dead"
        drive.back()  # (the exit code comes when the last thread is let go)
        until(lambda: x.p.poll() is not None, 10)
        r["exit code"] = x.p.poll()
        r["crash files"] = [p.name for p in (folder / "profile/LYNX").rglob("*") if p.name.startswith(("crash 2", "hang"))]
    finally:
        drive.back()
        x.end()
        drive.end()
    return {**r, "right": r["said"] == 5 and max(r["threads in the drive"]) == 1 and r["threads in the drive"][-1] == 1 and r["longest without an answer, s"] <= 1
            and (r["ended after, s"] or 99) <= 5 and r["exit code"] == 0 and not r["crash files"]}


def far_away(n, how):
    """a drive that works but takes 3 s for each request: a path on it typed as the name, Return (Save as window) or Create (New project window) at once (odd
    rounds) or a second later, when the Save as window's look for its Location line is still under way (even rounds): LYNX
    saves the project there and never says that the drive does not answer"""
    folder = out / f"far-{how}{n}"
    drive = Drive(folder)
    (drive.real / "Songs").mkdir()
    x, r = Lynx(folder), {}
    try:
        there = open_name(x, folder, how)
        if isinstance(there, dict):
            return there
        drive.dead("slow 3")
        time.sleep(1)
        before, w = set(windows()), Watch(x)
        subprocess.run(["xdotool", "type", "--delay", "15", str(drive.mount / "Songs/Track")], timeout=120)
        time.sleep(0 if n % 2 else 1)
        t = time.time()
        if how == "new project":
            x.press("text:Create")
        else:
            sh("xdotool", "key", "Return")
        saved, said = drive.real / "Songs/Track/Track.lynx", []

        def over():
            said.extend(t for i, t in windows().items() if i not in before and t and t not in said and "LYNX SHARE" not in t)
            return saved.exists() or said
        until(over, 240, 0.3)
        r["saved after, s"], r["said"] = round(time.time() - t, 1) if saved.exists() else None, said
        picture(folder, "after")
        r["longest without an answer, s"] = w.longest()  # (written down: the save itself is as slow as the drive)
        w.stop = True
    finally:
        drive.back()
        time.sleep(1)
        x.end()
        drive.end()
    return {**r, "right": r["saved after, s"] is not None and not r["said"]}


def second(n, how):
    folder = out / f"second-{how}{n}"
    drive = Drive(folder)
    (drive.real / "synced").mkdir()
    song = folder / "Song.lynx"
    song.write_bytes(source.read_bytes())
    options = folder / "profile/LYNX/ui-options.txt"
    options.parent.mkdir(parents=True, exist_ok=True)
    options.write_text(f"autosaveMinutes=0\nautosaveKeep=5\nsecondBackupFolder={drive.mount / 'synced'}\n")
    x = Lynx(folder, song)
    copies = lambda: sorted(p.name for p in drive.real.glob("synced/*/*.lynx") if not p.name.startswith("."))  # noqa: E731
    r = {}

    def save(bpm):
        x.bpm(bpm)
        t = time.time()
        x.save_keys()
        return round(time.time() - t, 1) if until(lambda: json.loads(song.read_text())["bpm"] == bpm, 20, 0.05) else None
    try:
        save(101)
        if not until(copies, 10):
            return {"problem": "the first save was not copied"}
        r["copied while it lives"] = len(copies())
        time.sleep(1)
        drive.dead(how)
        w = Watch(x)
        r["save, s"] = save(102)
        time.sleep(2)
        r["longest without an answer, s"] = w.longest()
        w.stop = True
        time.sleep(0.5)
        r["LYNX's threads in the drive"] = sum("fuse" in p.read_text(errors="replace") for p in Path(f"/proc/{x.p.pid}/task").glob("*/wchan"))
        picture(folder, "dead")
        t = time.time()
        x.m.call("app.quit", {"discard": True}, timeout_ok=True)
        r["ended after, s"] = round(time.time() - t, 1) if until(lambda: ended(x), 40) else None
        r["the drive was dead until then"] = drive.switch.exists()
        drive.back()  # (the exit code comes when the last thread is let go)
        until(lambda: x.p.poll() is not None, 10)
        r["exit code"] = x.p.poll()
    finally:
        drive.back()
        x.end()
        drive.end()
    return {**r, "right": (r["save, s"] or 99) <= 4 and r["longest without an answer, s"] <= 1 and (r["ended after, s"] or 99) <= 5 and r["exit code"] == 0}


def shown_dialog(x, before):
    x.keys("ctrl", "o")
    return until(lambda: next((i for i, t in windows().items() if i not in before and t and t != "menu"), None), 12, 0.3)


def place(win):
    g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", win).split() if "=" in v)
    return tuple(int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))


def click(x, y):
    for do in (("mousemove", x, y), ("click", 1)):
        sh("xdotool", *do)
        time.sleep(0.15)


def close_and_end(x, w, box, r, drive):
    left, top, wide, high = place(box)
    t = time.time()
    click(left + wide - 125, top + high - 24)  # (its Cancel)
    r["Cancel: gone after, s"] = round(time.time() - t, 1) if until(lambda: box not in windows(), 25, 0.1) else None
    time.sleep(2)
    r["Cancel: longest without an answer, s"] = w.longest()
    w.stop = True
    time.sleep(0.5)
    t = time.time()
    try:
        x.m.call("app.quit", {"discard": True}, timeout_ok=True)
    except (OSError, RuntimeError):  # (a window that does not answer: how it ends is measured below)
        r["the quit was not answered"] = True
    r["ended after, s"] = round(time.time() - t, 1) if until(lambda: ended(x), 40) else None
    drive.back()  # (the exit code comes when the last thread is let go)
    until(lambda: x.p.poll() is not None, 10)
    r["exit code"] = x.p.poll()
    return (r["Cancel: gone after, s"] or 99) <= 2 and r["Cancel: longest without an answer, s"] <= 1 and (r["ended after, s"] or 99) <= 5 and r["exit code"] == 0


def save_dialog(x, folder):
    """JUCE's own dialog of "Save as..." (a project that has a file: one never saved gets LYNX's own Save as window); its window, or why it is not there"""
    before = windows()
    x.keys("ctrl+shift", "s")
    box = until(lambda: next((i for i, t in windows().items() if i not in before and t and t != "menu"), None), 12, 0.3)
    if box and windows().get(box, "").startswith("Save project"):
        return box, None
    picture(folder, "no-dialog")
    return None, {"problem": f"no Save project dialog: {windows()}"}


def opened(folder):
    song = folder / "Opened.lynx"
    song.write_bytes(source.read_bytes())
    return song


def slowdrive(n):
    os.environ["LYNX_FILE_DIALOG"] = "builtin"
    folder = out / f"slowdrive{n}"
    drive = Drive(folder)
    (drive.real / "Songs").mkdir()
    kept = drive.real / "Songs/Kept.lynx"
    kept.write_bytes(b"the file that was there")
    x, r = Lynx(folder, opened(folder)), {}
    try:
        box, why = save_dialog(x, folder)
        if not box:
            return why
        time.sleep(1)
        left, top, wide, high = place(box)
        click(left + wide * 6 // 10, top + high - 61)
        sh("xdotool", "key", "ctrl+a")
        drive.dead("slow")
        w = Watch(x)
        subprocess.run(["xdotool", "type", "--delay", "60", str(drive.mount / "Songs/Kept.lynx")], timeout=120)
        for _ in range(3):  # (the first Return goes to the folder)
            sh("xdotool", "key", "Return")
            r["asked"] = bool(until(lambda: x.shows("text:Overwrite"), 9, 0.3))
            if r["asked"] or box not in windows():
                break
        r["asked in vain"] = x.frozen
        r["longest without an answer, s"] = w.longest()
        r["untouched until the answer"] = kept.read_bytes() == b"the file that was there"
        picture(folder, "asked")
        if r["asked"]:
            until(lambda: x.press("text:Overwrite"), 5, 0.5)
            r["saved"] = bool(until(lambda: kept.read_bytes()[:1] == b"{" and b'"channels"' in kept.read_bytes(), 40, 0.5))
        picture(folder, "after")
        w.stop = True
    finally:
        drive.back()
        x.end()
        drive.end()
    return {**r, "right": r["asked"] and r["untouched until the answer"] and r.get("saved", False) and r["longest without an answer, s"] <= 1}


def unanswered(n):
    os.environ["LYNX_FILE_DIALOG"] = "builtin"
    folder = out / f"unanswered{n}"
    drive = Drive(folder)
    (drive.real / "Songs").mkdir()
    kept = drive.real / "Songs/Kept.lynx"
    kept.write_bytes(b"the file that was there")
    x, r = Lynx(folder, opened(folder)), {}
    try:
        box, why = save_dialog(x, folder)
        if not box:
            return why
        time.sleep(1)
        left, top, wide, high = place(box)
        click(left + wide * 6 // 10, top + high - 61)
        sh("xdotool", "key", "ctrl+a")
        subprocess.run(["xdotool", "type", "--delay", "40", str(drive.mount / "Songs/Kept.lynx")], timeout=120)
        sh("xdotool", "key", "Return")  # (goes to the folder; the name stays)
        time.sleep(2)
        picture(folder, "chosen")
        if box not in windows():
            return {"problem": "the first Return closed the dialog already"}
        threads = lambda: len(os.listdir(f"/proc/{x.p.pid}/task"))  # noqa: E731
        asks = lambda s: bool(until(lambda: x.shows("text:Overwrite"), s, 0.2))  # noqa: E731
        save = (left + wide - 45, top + high - 24)
        drive.dead("all")
        w, first = Watch(x), threads()
        t = time.time()
        sh("xdotool", "mousemove", *save)
        sh("xdotool", "click", "--repeat", 2, "--delay", 250, 1)
        r["asked after, s"] = round(time.time() - t, 1) if asks(12) else None
        picture(folder, "asked")
        r["the dialog is there"] = box in windows()
        if r["asked after, s"]:
            sh("xdotool", "key", "Escape")
            time.sleep(0.5)
            r["asked again by itself"] = asks(8)
            r["questions"] = 0
            for _ in range(5):
                click(*save)
                r["questions"] += asks(12)
                sh("xdotool", "key", "Escape")
                time.sleep(0.5)
            r["threads more"] = threads() - first
            click(*save)
            asks(12)
            x.press("text:Overwrite")
            r["a notice before"] = x.shows("notice")
            t = time.time()
            r["a notice after, s"] = round(time.time() - t, 1) if until(lambda: x.shows("notice"), 12, 0.3) else None
            time.sleep(max(0, 12 - (time.time() - t)))
            r["untouched while the drive is silent"] = (drive.real / "Songs/Kept.lynx").read_bytes() == b"the file that was there"
            picture(folder, "waits")
        r["asked in vain"] = x.frozen
        r["longest without an answer, s"] = w.longest()
        w.stop = True
        drive.back()
        t = time.time()

        def whole():
            try:
                return json.loads(kept.read_text())["bpm"] == json.loads((folder / "Opened.lynx").read_text())["bpm"]
            except (OSError, ValueError, KeyError):
                return False
        r["saved after the drive's return, s"] = round(time.time() - t, 1) if until(whole, 10, 0.2) else None
        r["its name in the title"] = bool(until(lambda: [w for w in windows().values() if "Kept" in w], 5, 0.2))
        r["the notice is gone"] = bool(until(lambda: not x.shows("notice"), 5, 0.3))
        picture(folder, "saved")
    finally:
        drive.back()
        x.end()
        drive.end()
    return {**r, "right": (r["asked after, s"] or 99) <= 8 and r["the dialog is there"] and not r["asked again by itself"] and r["questions"] == 5 and r["threads more"] <= 3
            and r["untouched while the drive is silent"] and r["longest without an answer, s"] <= 1 and r["saved after the drive's return, s"] is not None
            and r["its name in the title"] and not r["a notice before"] and (r["a notice after, s"] or 99) <= 8 and r["the notice is gone"]}


def dialog(n, listing=False):
    os.environ["LYNX_FILE_DIALOG"] = "builtin"
    folder = out / f"{'listing' if listing else 'dialog'}{n}"
    drive = Drive(folder)
    (drive.real / "Songs").mkdir()
    for i in range(3000 if listing else 5):
        (drive.real / "Songs" / f"song {i:04}.lynx").write_bytes(b"{}")
    x = Lynx(folder)
    r = {}
    try:
        before = windows()
        box = shown_dialog(x, before)
        if not box:
            picture(folder, "no-dialog")
            return {"problem": f"Ctrl+O opened no dialog: {windows()}"}
        time.sleep(1)
        left, top, wide, high = place(box)
        name = left + wide * 6 // 10, top + high - 61
        click(*name)
        sh("xdotool", "key", "ctrl+a")
        if listing:
            subprocess.run(["xdotool", "type", "--delay", "20", str(drive.mount / "Songs") + "/"], timeout=60)
            sh("xdotool", "key", "Return")
            time.sleep(2)
            picture(folder, "listed")
        drive.dead("all")
        w = Watch(x)
        if listing:  # (the folder is read again: its name typed once more, Return)
            click(*name)
            sh("xdotool", "key", "ctrl+a")
            subprocess.run(["xdotool", "type", "--delay", "60", str(drive.mount) + "/"], timeout=60)
            sh("xdotool", "key", "Return")
        else:
            subprocess.run(["xdotool", "type", "--delay", "60", str(drive.mount / "Songs/song 0001.lynx")], timeout=120)
        time.sleep(3)
        r["longest without an answer, s"] = w.longest()
        picture(folder, "dead")
        ok = close_and_end(x, w, box, r, drive)
        picture(folder, "after")
    finally:
        drive.back()
        x.end()
        drive.end()
    return {**r, "right": ok and r["longest without an answer, s"] <= 1}


results = []
for name, case in (("dialog", dialog), ("listing", lambda n: dialog(n, True)), ("slowdrive", slowdrive), ("unanswered", unanswered), ("typed", typed), ("presses, new project", lambda n: presses(n, "new project")), ("presses, save as", lambda n: presses(n, "save as")),
                   ("far away, new project", lambda n: far_away(n, "new project")), ("far away, save as", lambda n: far_away(n, "save as")), ("second, all", lambda n: second(n, "all")), ("second, write", lambda n: second(n, "write"))):
    if name.split(",")[0] not in wanted:
        continue
    for n in range(1, rounds + 1):
        try:
            r = case(n)
        except Exception as e:
            r = {"problem": f"{type(e).__name__}: {e}"}
        r = {"case": name, "round": n, "right": False, **r}
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
(out / f"deadmount-{label}.json").write_text(json.dumps(results, indent=1))
for name in dict.fromkeys(r["case"] for r in results):
    rs = [r for r in results if r["case"] == name]
    print(f"{label}: {name}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} did not come about", flush=True)
broken = any("problem" in r for r in results)
sys.exit(0 if report_only else 1 if broken else 3 if not all(r["right"] for r in results) else 0)
