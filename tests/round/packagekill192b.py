#!/usr/bin/env python3
"""Round 192b: LYNX ended by signal 9 while it writes a zipped loop package or a DAWproject file (Linux, on $DISPLAY with a window manager; any
build, the released ones too). The real program, the export through File > Export with real clicks and a typed name.

  python3 packagekill192b.py <repo> <LYNX> <out folder> <label> --slow <fsync192b.so> [--rounds N] [--report-only]

The disk needs 25 s for the new file (fsync192b.c), so that the end comes in the middle of the write. Odd rounds: a file of that name is there
before ("Overwrite" clicked); even rounds: none. After the end: under the chosen name there is the old file as it was, or nothing. Then LYNX is
started again: the hidden temporary file has to be gone within 20 s, and a file with a name like it that is not LYNX's is still there. Then the
same export runs through: the file is a whole zip and nothing else is left."""
import json, os, signal, subprocess, sys, time, zipfile
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
given = sys.argv[:]  # (sys.argv is another one below: a script that imports this one asks later)
option = lambda n, d=None: given[given.index(n) + 1] if n in given else d  # noqa: E731
rounds, slow, report_only = int(option("--rounds", "4")), str(Path(option("--slow")).resolve()), "--report-only" in sys.argv
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
import ui_monkey  # noqa: E402

os.umask(0o077)  # (LYNX opens its control connection only in a folder that is this user's alone)

os.environ["LYNX_FILE_DIALOG"] = "builtin"
KINDS = {"package": ("menu:Zipped loop package...", ".zip"), "dawproject": ("menu:DAWproject (.dawproject)...", ".dawproject")}
song = repo / "resources/demos/LYNX Demo - Late Bus.lynx"


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=30).stdout


def until(f, seconds, step=0.1):
    end = time.time() + seconds
    while time.time() < end:
        if v := f():
            return v
        time.sleep(step)
    return None


class Lynx:
    def __init__(self, folder, name, preload=False):
        sys.argv = ["ui_monkey.py", "--app", app, "--out", str(folder), "--display", os.environ["DISPLAY"]]
        self.m, self.folder, self.name = ui_monkey.Monkey(ui_monkey.parse()), folder, name
        disc = folder / f"{name}.json"
        env = {**self.m.env(), "LYNX_CONTROL_DISCOVERY": str(disc)}
        if preload:
            env.update(LD_PRELOAD=slow, SLOW192B="Kept_temp", **(preload if isinstance(preload, dict) else {"SLOW192B_S": "25"}))
        self.log = open(folder / f"{name}.out", "ab")
        self.p = subprocess.Popen([app, "--demo", str(song)], env=env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=subprocess.STDOUT)

        def up():
            try:
                self.m.client = ui_monkey.Client(disc)
                return bool(self.m.call("ui.window", timeout_ok=True))
            except Exception:
                return False
        if not until(lambda: disc.exists() and up(), 120, 0.5):
            raise RuntimeError(f"{name}: LYNX did not start (exit {self.p.poll()})")
        self.m.call("ui.welcome", {"choice": "skip"}, timeout_ok=True)
        time.sleep(2)
        if name == "B":  # (the box about the last session first, as a user would)
            self.press("text:Don't send", 5)
            self.press("text:Ignore", 3)
        self.m.call("ui.open", {"file": str(song)})
        if not until(lambda: "Late Bus" in " ".join(windows().values()), 30, 0.5):
            raise RuntimeError(f"{name}: the song did not open: {windows()}")
        time.sleep(3)

    def shows(self, target):
        r = self.m.call("ui.find", {"target": target}, timeout_ok=True)
        return r["control"] if isinstance(r, dict) and r.get("found") else None

    def press(self, target, wait=8):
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


def windows():
    return {i: sh("xdotool", "getwindowname", i).strip() for i in sh("xdotool", "search", "--onlyvisible", "--name", ".").split()}


def picture(folder, name):
    sh("import", "-window", "root", folder / f"{name}.png")


def export(x, kind, target):
    """"" when the name was given and the dialog is gone"""
    before = windows()
    for t in ("menu:File", "menu:Export", KINDS[kind][0]):
        if not x.press(t):
            picture(x.folder, f"{x.name}-no-entry")
            return f"no {t}"
    box = until(lambda: next((i for i, t in windows().items() if i not in before and t and t != "menu"), None), 12, 0.3)
    if not box:
        picture(x.folder, f"{x.name}-no-dialog")
        return "no file dialog"
    time.sleep(1)
    g = dict(v.split("=", 1) for v in sh("xdotool", "getwindowgeometry", "--shell", box).split() if "=" in v)
    left, top, wide, high = (int(g[k]) for k in ("X", "Y", "WIDTH", "HEIGHT"))
    for do in (("mousemove", left + wide * 6 // 10, top + high - 61), ("click", 1), ("key", "ctrl+a"), ("type", "--delay", "15", str(target)), ("key", "Return")):
        sh("xdotool", *do)
        time.sleep(0.4)
    for _ in range(3):  # (the first Return went to the folder; then the question whether to overwrite)
        time.sleep(1)
        if box not in windows():
            return ""
        picture(x.folder, f"{x.name}-asked")
        if not x.press("text:Overwrite", 1):
            sh("xdotool", "windowactivate", "--sync", box)
            sh("xdotool", "key", "Return")
    time.sleep(1)
    return "" if box not in windows() else "the file dialog stayed open"


def one(kind, n):
    folder = out / f"{kind}{n}"
    files = folder / "files"
    files.mkdir(parents=True)
    target = files / f"Kept{KINDS[kind][1]}"
    old = b"the file that was there " * 5000 if n % 2 else None
    if old:
        target.write_bytes(old)
    users = files / f"Kept_temp{KINDS[kind][1]}"
    users.write_bytes(b"mine")
    others = lambda: sorted(f"{p.name} {p.stat().st_size}" for p in files.iterdir() if p not in (target, users))  # noqa: E731
    r = {"a file was there": bool(old)}
    x = Lynx(folder, "A", preload=True)
    try:
        if why := export(x, kind, target):
            return {**r, "problem": why}
        if not until(lambda: "slow192b:" in (folder / "A.out").read_text(errors="replace"), 60, 0.05):
            picture(folder, "A-not-slow")
            return {**r, "problem": "the disk was not asked for the new file"}
        time.sleep(1)
        picture(folder, "A-writing")
        x.p.send_signal(signal.SIGKILL)
        x.p.wait(20)
    finally:
        x.end()
    r["left by the end"] = others()
    r["under the name"] = "the old file" if old and target.exists() and target.read_bytes() == old else "nothing" if not target.exists() else f"another file, {target.stat().st_size} bytes"
    if not r["left by the end"]:
        return {**r, "problem": "no temporary file at the end: nothing is proven"}
    x = Lynx(folder, "B")
    try:
        until(lambda: not others(), 20, 0.5)
        r["left after the next start"] = others()
        picture(folder, "B-started")
        if why := export(x, kind, target):
            return {**r, "problem": f"the next export: {why}"}
        until(lambda: target.exists() and target.read_bytes() != old, 60, 0.5)
        time.sleep(2)
        r["the next export"] = zipfile.is_zipfile(target) and zipfile.ZipFile(target).testzip() is None
        r["left after the next export"] = others()
    finally:
        x.end()
    r["the user's file"] = users.exists() and users.read_bytes() == b"mine"
    return {**r, "name kept": r["under the name"] == ("the old file" if old else "nothing"),
            "right": r["under the name"] == ("the old file" if old else "nothing") and not r["left after the next start"] and r["the next export"]
            and not r["left after the next export"] and r["the user's file"]}


def main():
    results = []
    for kind in KINDS:
        for n in range(1, rounds + 1):
            try:
                r = one(kind, n)
            except Exception as e:
                r = {"problem": f"{type(e).__name__}: {e}"}
            r = {"kind": kind, "round": n, "right": False, **r}
            results.append(r)
            print(f"{label} {json.dumps(r)}", flush=True)
    (out / f"packagekill-{label}.json").write_text(json.dumps(results, indent=1))
    for kind in KINDS:
        rs = [r for r in results if r["kind"] == kind]
        print(f"{label}: {kind}: {sum(r['right'] for r in rs)} of {len(rs)} right; name kept {sum(r.get('name kept', False) for r in rs)}; temporary file gone at the next start "
              f"{sum(r.get('left after the next start') == [] for r in rs)}; {sum('problem' in r for r in rs)} did not come about", flush=True)
    broken = any("problem" in r for r in results)
    sys.exit(0 if report_only else 1 if broken else 3 if not all(r["right"] for r in results) else 0)


if __name__ == "__main__":  # (boxstill192b.py uses the rest)
    main()
