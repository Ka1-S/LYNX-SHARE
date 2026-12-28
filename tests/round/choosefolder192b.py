#!/usr/bin/env python3
"""Round 192b (Discussion #601): in the New project window "Choose..." does not switch on "Save it there now" (Linux, on $DISPLAY with a window manager; any
build). The real program, real clicks, the folder typed into the file dialog (JUCE's own, LYNX_FILE_DIALOG=builtin).

  python3 choosefolder192b.py <repo> <LYNX> <out folder> <label> [--rounds N] [--report-only] [--cases "typed;first save"]

"off": the tick is off, as on a fresh profile. "Choose...", a folder: it is still off. Create: no project file in that folder. File > New project... again: still off.
"own": the user's own click on the tick, then "Choose...": it is on. Create: the project file is in the folder. File > New project... again: on, remembered.
"own, off again": the tick clicked off again before "Choose...": off, no file.
"first save": the tick off, "Choose...", a folder: the line under it says how the project is saved there with File > Save. Create, Ctrl+S, Return in the Save as
window: the project is in that folder. "first save, file dialog": the same with that window switched off in the settings (askSaveWindow=0): the file dialog
shows the folder; only a name is typed. "next project": after such a Create another new project without "Choose...": its first save does not go there.
"default folder": the user's own tick, no "Choose...", Create: the project is in Documents/LYNX/Projects, where the Save as window puts projects too, and not in
Documents/LYNX Projects. A project that is in that older folder, and in the recent files, stays as it is and opens from the File menu. "file dialog, start-up project":
the Save as window switched off, Ctrl+S right after the start: the file dialog shows Documents/LYNX/Projects.
"system's dialog, start-up project": the same with the system's own dialog (a stand-in for zenity that notes what it was given): it gets no folder of LYNX's, as in
0.1.35.1, and starts in the home folder. "system's dialog, chosen folder": after "Choose..." in the New project window it starts in that folder.
"typed path": a whole path typed as the Name, the tick on: Create puts the project in that folder under that name, in a folder of its own. "typed path, no folder of its own":
"Create a folder for the project" off: exactly that file. "typed path, saved later": the tick off: the first save offers that folder and that name.
"typed name": "AC/DC" stays a name."""
import json, os, shutil, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
rounds, report_only = int(sys.argv[sys.argv.index("--rounds") + 1]) if "--rounds" in sys.argv else 3, "--report-only" in sys.argv
sys.path.insert(0, str(repo / "tools"))
os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)
os.environ["LYNX_FILE_DIALOG"] = "builtin"
import ui_monkey  # noqa: E402

wanted = tuple(sys.argv[sys.argv.index("--cases") + 1].split(";")) if "--cases" in sys.argv else ()
TICK = "text:Save it there now"


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=60).stdout


def until(f, seconds, step=0.2):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


def windows():
    return {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}


class Lynx:
    def __init__(self, folder, options="", old=False):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--display", os.environ["DISPLAY"]]
        self.m, self.folder = ui_monkey.Monkey(ui_monkey.parse()), folder
        if options:
            (self.m.profile / "LYNX").mkdir(parents=True, exist_ok=True)
            (self.m.profile / "LYNX/ui-options.txt").write_text(options)
        self.documents = self.m.profile / "Documents"
        if old:  # (a project of 0.1.35.1's New project window, and the list of recent files that names it)
            self.old = self.documents / "LYNX Projects/Older song/Older song.lynx"
            self.old.parent.mkdir(parents=True)
            shutil.copy(sorted((repo / "resources/demos").glob("*.lynx"))[0], self.old)
            (self.m.profile / "LYNX").mkdir(parents=True, exist_ok=True)
            (self.m.profile / "LYNX/recentes.txt").write_text(str(self.old) + "\n")
        disc = folder / "lynx.json"
        self.log = open(folder / "lynx.out", "ab")
        self.p = subprocess.Popen([app, "--demo"], env={**self.m.env(), "LYNX_CONTROL_DISCOVERY": str(disc)}, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT, cwd=str(folder))

        def up():
            try:
                self.m.client = ui_monkey.Client(disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not until(lambda: disc.exists() and up(), 120, 0.5):
            raise RuntimeError(f"LYNX did not start (exit {self.p.poll()})")
        self.m.call("ui.welcome", {"choice": "skip"})
        time.sleep(2)

    def control(self, target):
        r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
        return r["control"] if isinstance(r, dict) and r.get("found") else None

    def press(self, target, wait=10):
        c = until(lambda: self.control(target), wait, 0.3)
        if not c:
            raise RuntimeError(f"no {target}; windows {list(windows().values())}")
        s, k = c["screen"], (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((s["x"] + s["width"] / 2) * k), int((s["y"] + s["height"] / 2) * k))
        time.sleep(0.15)
        sh("xdotool", "click", 1)
        time.sleep(0.7)

    def picture(self, name):
        sh("import", "-window", "root", self.folder / f"{name}.png")

    def new_project(self):
        self.press("menu:File")
        self.press("menu:New project...")
        if not until(lambda: self.control(TICK), 10):
            raise RuntimeError("the New project window did not come up")

    def tick(self):
        return bool(self.control(TICK)["on"])

    def choose(self, folder):
        before = windows()
        self.press("text:Choose...")
        box = until(lambda: next((i for i, t in windows().items() if i not in before and t), None), 12)
        if not box:
            raise RuntimeError("no folder dialog")
        time.sleep(1)
        g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in v)
        left, top, wide, high = (int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
        for do in (("mousemove", left + wide * 6 // 10, top + high - 61), ("click", 1), ("key", "ctrl+a"), ("type", "--delay", "15", str(folder)), ("key", "Return")):
            sh("xdotool", *do)
            time.sleep(0.5)
        self.picture("folder-dialog")
        sh("xdotool", "mousemove", left + wide - 45, top + high - 24, "click", 1)
        if not until(lambda: box not in windows(), 8):
            self.picture("dialog-stays")
            raise RuntimeError("the folder dialog stayed open")
        time.sleep(0.7)

    def save(self, name=None):
        """Ctrl+S with the main window in front, then Return in what comes up (after a name, when there is a file dialog)"""
        before = windows()
        size = lambda i: (lambda g: int(g.get("WIDTH", 0)) * int(g.get("HEIGHT", 0)))(  # noqa: E731
            dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", i).split() if "=" in v))
        sh("xdotool", "windowactivate", "--sync", max(before, key=size))
        time.sleep(0.4)
        c, k = self.control("panelmenu:playlist"), (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        if c:  # (the Playlist's title: LYNX has the keyboard then)
            sh("xdotool", "mousemove", int((c["screen"]["x"] + c["screen"]["width"] / 2 + 45) * k), int((c["screen"]["y"] + c["screen"]["height"] / 2) * k), "click", 1)
            time.sleep(0.4)
        sh("xdotool", "key", "ctrl+s")
        box = until(lambda: next((i for i, t in windows().items() if i not in before and t and t != "menu"), None), 12)
        if not box:
            self.picture("no-save-window")
            return False  # (the project has its file already)
        time.sleep(1)
        self.picture("save")
        if name:
            g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in v)
            left, top, wide, high = (int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
            sh("xdotool", "mousemove", left + wide * 6 // 10, top + high - 61, "click", 1, "key", "ctrl+a")
            sh("xdotool", "type", "--delay", "15", name)
        sh("xdotool", "key", "Return")
        time.sleep(3)
        return True

    def type_name(self, name):
        """the Name field of the New project window, right of its label"""
        c = until(lambda: self.control("text:Name"), 5)
        s, k = c["screen"], (self.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        sh("xdotool", "mousemove", int((s["x"] + s["width"] + 80) * k), int((s["y"] + s["height"] / 2) * k), "click", 1)
        time.sleep(0.3)
        sh("xdotool", "key", "ctrl+a")
        sh("xdotool", "type", "--delay", "15", name)
        time.sleep(0.7)

    def end(self):
        if self.p.poll() is None:
            self.p.kill()
        self.p.wait(30)
        self.log.close()


def row(kind, n):
    folder = out / f"{kind.replace(', ', '-').replace(' ', '-')}{n}"
    place = folder / "My songs"
    place.mkdir(parents=True)
    x, r = Lynx(folder), {}
    try:
        x.new_project()
        r["at first"] = x.tick()
        for _ in range({"off": 0, "own": 1, "own, off again": 2}[kind]):
            x.press(TICK)
        r["before Choose"] = x.tick()
        x.choose(place)
        r["after Choose"] = x.tick()
        x.picture("chosen")
        x.press("text:Create")
        time.sleep(3)
        r["files"] = sorted(str(p.relative_to(place)) for p in place.rglob("*.lynx"))
        x.new_project()
        r["next time"] = x.tick()
        x.picture("next-time")
    finally:
        x.end()
    on = kind == "own"
    return {**r, "right": not r["at first"] and r["before Choose"] == on and r["after Choose"] == on and bool(r["files"]) == on and r["next time"] == on}


def first_save(kind, n):
    folder = out / f"{kind.replace(', ', '-').replace(' ', '-')}{n}"
    place = folder / "My songs"
    place.mkdir(parents=True)
    dialog = kind.endswith("file dialog")
    x, r = Lynx(folder, "askSaveWindow=0\n" if dialog else ""), {}
    try:
        x.new_project()
        x.choose(place)
        r["the line"] = "its own folder there" if x.control("text:Saved here in its own folder when you choose File › Save") else "in that folder" if x.control("text:Saved in this folder when you choose File › Save") else "not saved" if x.control("text:Not saved until you choose File › Save") else "another"
        x.picture("chosen")
        x.press("text:Create")
        time.sleep(3)
        r["files after Create"] = [str(p.relative_to(place)) for p in place.rglob("*.lynx")]
        if kind == "next project":
            x.new_project()
            r["the next one's line"] = "its own folder there" if x.control("text:Saved here in its own folder when you choose File › Save") else "in that folder" if x.control("text:Saved in this folder when you choose File › Save") else "not saved" if x.control("text:Not saved until you choose File › Save") else "another"
            x.press("text:Create")
            time.sleep(3)
        r["the first save asks for a place"] = x.save("Track" if dialog else None)
        x.picture("saved")
        r["files after the first save"] = [str(p.relative_to(place)) for p in place.rglob("*.lynx")]
        r["elsewhere"] = [str(p.relative_to(folder)) for p in folder.rglob("*.lynx") if place not in p.parents and "autosave" not in str(p)]
    finally:
        x.end()
    there, away = r["files after the first save"], r["elsewhere"]
    if not r["the first save asks for a place"]:
        return {**r, "right": False}
    if kind == "next project":
        return {**r, "right": r["the line"] == "its own folder there" and r["the next one's line"] == "not saved" and not there and len(away) == 1}
    return {**r, "right": r["the line"] == ("in that folder" if dialog else "its own folder there") and not r["files after Create"] and not away
            and there == (["Track.lynx"] if dialog else ["Project_1/Project_1.lynx"])}


def default_folder(kind, n):
    folder = out / f"{kind.replace(', ', '-').replace(' ', '-')}{n}"
    folder.mkdir(parents=True)
    dialog = kind.startswith("file dialog")
    x, r = Lynx(folder, "askSaveWindow=0\n" if dialog else "", old=not dialog), {}
    try:
        if dialog:
            r["asks for a place"] = x.save("Track")
        else:
            before = x.old.read_bytes()
            x.new_project()
            x.press(TICK)
            x.picture("window")
            x.press("text:Create")
            time.sleep(3)
            r["older project untouched"] = x.old.read_bytes() == before and sorted(p.name for p in x.old.parent.parent.iterdir()) == ["Older song"]
            x.press("menu:File")
            x.press("menu:Older song.lynx")
            r["it opens from the File menu"] = bool(until(lambda: any("Older song" in t for t in windows().values()), 20))
        x.picture("after")
        r["files"] = sorted(str(p.relative_to(folder)) for p in folder.rglob("*.lynx") if "autosave" not in str(p) and "Older song" not in str(p))
    finally:
        x.end()
    want = "profile/Documents/LYNX/Projects/" + ("Track.lynx" if dialog else "Project_1/Project_1.lynx")
    return {**r, "right": r["files"] == [want] and (r["asks for a place"] if dialog else r["older project untouched"] and r["it opens from the File menu"])}


def typed_path(kind, n):
    folder = out / f"{kind.replace(', ', '-').replace(' ', '-')}{n}"
    place = folder / "My songs"
    place.mkdir(parents=True)
    later, alone = kind.endswith("later"), kind.endswith("own")
    x, r = Lynx(folder), {}
    try:
        x.new_project()
        x.type_name("AC/DC" if kind == "typed name" else str(place / ("Track.lynx" if alone else "Track")))
        if not later:
            x.press(TICK)
        if alone:
            x.press("text:Create a folder for the project")
        x.picture("typed")
        x.press("text:Create")
        time.sleep(4)
        if later:
            r["files after Create"] = [str(p) for p in folder.rglob("*.lynx") if "autosave" not in str(p)]
            r["the first save asks for a place"] = x.save()
        x.picture("after")
        r["files"] = sorted(str(p.relative_to(folder)) for p in folder.rglob("*.lynx") if "autosave" not in str(p))
    finally:
        x.end()
    want = "My songs/Track.lynx" if alone else "profile/Documents/LYNX/Projects/AC_DC/AC_DC.lynx" if kind == "typed name" else "My songs/Track/Track.lynx"
    return {**r, "right": r["files"] == [want] and (not later or not r["files after Create"] and r["the first save asks for a place"])}


ZENITY = """#!/bin/sh
case "$*" in
  *--version*) echo 3.44.0;;
  *--directory*) cat "$ZENITY_FOLDER";;
  *) { echo "cwd=$PWD"; echo "$*"; } >> "$ZENITY_LOG"; sleep 2; exit 1;;
esac
"""


def system_dialog(kind, n):
    folder = out / f"{kind.replace(', ', '-').replace(' ', '-').replace(chr(39), '')}{n}"
    place, tools, home = folder / "My songs", folder / "bin", folder / "home"
    for d in (place, tools, home):
        d.mkdir(parents=True)
    (tools / "zenity").write_text(ZENITY)
    (tools / "zenity").chmod(0o755)
    (folder / "answer").write_text(str(place) + "\n")
    log = folder / "zenity.log"
    kept = dict(os.environ)
    os.environ.update(PATH=f"{tools}:{kept['PATH']}", LYNX_FILE_DIALOG="native", ZENITY_LOG=str(log), ZENITY_FOLDER=str(folder / "answer"), HOME=str(home))
    os.environ.pop("KDE_FULL_SESSION", None)
    r = {}
    try:
        x = Lynx(folder, "askSaveWindow=0\n")
        try:
            if kind.endswith("chosen folder"):
                x.new_project()
                x.press("text:Choose...")
                time.sleep(1.5)
                x.press("text:Create")
                time.sleep(3)
            x.save()
            r["the dialog was given"] = log.read_text().splitlines() if log.exists() else []
        finally:
            x.end()
    finally:
        os.environ.clear()
        os.environ.update(kept)
    want = place if kind.endswith("chosen folder") else home
    r["it starts in"] = next((t[4:] for t in r["the dialog was given"] if t.startswith("cwd=")), None)
    return {**r, "right": r["it starts in"] is not None and Path(r["it starts in"]).resolve() == want.resolve() and not any("--filename" in t for t in r["the dialog was given"])}


results = []
for kind in ("off", "own", "own, off again", "first save", "first save, file dialog", "next project", "default folder", "file dialog, start-up project", "system's dialog, start-up project", "system's dialog, chosen folder",
             "typed path", "typed path, no folder of its own", "typed path, saved later", "typed name"):
    if wanted and not kind.startswith(wanted):
        continue
    for n in range(1, rounds + 1):
        try:
            r = (typed_path if kind.startswith("typed") else first_save if kind.startswith(("first", "next")) else system_dialog if kind.startswith("system") else default_folder if kind.startswith(("default", "file")) else row)(kind, n)
        except Exception as e:
            r = {"problem": f"{type(e).__name__}: {e}"}
        r = {"case": kind, "round": n, "right": False, **r}
        results.append(r)
        print(f"{label} {json.dumps(r)}", flush=True)
    rs = [r for r in results if r["case"] == kind]
    print(f"{label}: {kind}: {sum(r['right'] for r in rs)} of {len(rs)} right, {sum('problem' in r for r in rs)} did not come about", flush=True)
(out / f"choosefolder-{label}.json").write_text(json.dumps(results, indent=1))
sys.exit(0 if report_only else 1 if any("problem" in r for r in results) else 3 if not all(r["right"] for r in results) else 0)
