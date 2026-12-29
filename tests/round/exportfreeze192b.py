#!/usr/bin/env python3
"""Round 192b, issue #517: does LYNX freeze while it exports with a plugin's window open? Linux, real keys and mouse (xdotool), seen from
outside, so it runs on any build, the released ones too.

(round 192a: on a Mac too, tests/round/exportmac192a.sh.)

  python exportfreeze192b.py <repo> <LYNX> <out folder> <label> --plugins <folder> --plugin <name> [--rounds N] [--project file] [--detached] [--patience S]
         [--then cancel|quit|close|term|elsewhere|stuck-cancel|stuck-quit|killed] [--after S] [--every N] [--allow S] [--turn N] [--realtime]

The plugin sits on insert 1 with its window open, the project plays or not by turns. Each round: Ctrl+R in the main window, "Export..." clicked,
a file name typed, Return; while it exports, LYNX's window thread is asked for its status ten times a second. No answer for 10 s (--patience) and
none in the minute after it: frozen; one that comes back was slow (a busy disk), which is said but is no freeze. With XR_LOG set, signal 50 makes the
preloaded probe tests/round/xwaits192b.c write every thread's stack.

--then cancel: S seconds after the export's window is up its Cancel is clicked (in every N-th round; the others export to the end); measured is how
long the window stays and LYNX gives no answer, and whether JUCE had to kill the export's thread. --then quit: Alt+F4 instead (it
goes to the export's window, which holds the keys, and counts as its Cancel; when that is gone a second Alt+F4 goes to the main window); --then close: a
click on the main window's close button, the export's window still there. The question about unsaved work is answered with "Discard"; LYNX has to end by itself with code 0 and without a crash file.
--then stuck-cancel (with stuckplug192b.sh's plugin, which never returns from its block): Cancel is clicked; half a minute later the box has to offer "Keep
waiting" (clicked when --turn is even, then half a minute more) and "Save a copy and quit" (clicked): LYNX ends with code 0, without a crash file, with the
plugin's name in its log, and the next start offers the copy, which opens with the tempo and the plugin set before. --then stuck-quit: the main window's
close button, "Discard": LYNX ends the same way after a minute, and the next start offers nothing. --then
killed: LYNX is ended by signal 9 as it writes the file; the next start deletes the half-written one and says so in its log. Right (else exit 1): no thread
killed by force, no file left, the window gone within 3 s (--allow) and LYNX alive and answering; ended with code 0 within 15 s. --realtime: a hardware insert sits on
insert 2 and the export plays through the audio device ("Render through the hardware in real time"); needs a running jackd (its dummy backend will do). Needs $DISPLAY with a window manager,
xdotool, xprop, xwininfo; LYNX_FILE_DIALOG=builtin.
--save (round 192a, with --then close): the question is answered with "Save"; --project has to be a file of this test's own. --slow-from FILE: made at that
moment, the disk is slow from then on (tests/round/slowfsync192a.c, preloaded by the caller). Right: the export's box goes first, then every window of LYNX, within
1.5 s of it; LYNX ends with code 0; the project has the tempo set before, the settings are written, no half-written export, no crash file."""
import json, os, shutil, signal, subprocess, sys, threading, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]


def option(name, default=None):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default


plugins, plugin, rounds, project, detached, patience, then, after, every, allow, turn, realtime = option("--plugins"), option("--plugin"), int(option("--rounds", "20")), option("--project", ""), "--detached" in sys.argv, float(option("--patience", "10")), option("--then"), float(option("--after", "1.5")), int(option("--every", "1")), float(option("--allow", "3")), int(option("--turn", "1")), "--realtime" in sys.argv
gone_by = float(option("--gone-by", "1.5"))  # (stuck-quit: until when LYNX's windows have to be gone, in seconds after "Discard")
saves, slow_from = "--save" in sys.argv, option("--slow-from")
pictures = Path(os.environ.get("PICTURES") or out)  # (the full disk's rows: not on that disk)
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out), "--display", os.environ["DISPLAY"]]
import ui_monkey  # noqa: E402

mac = None
if sys.platform == "darwin":  # (round 192a: the same rows on a Mac; Cmd+Q stands for Alt+F4 and for the close button, which a main window that fills the screen has not)
    import macdesk192a as mac

out.mkdir(parents=True, exist_ok=True)
os.environ["LYNX_DOCKED_PLUGINS"] = "0"


def sh(*a):
    if mac and a[0] == "import":
        return mac.picture(a[-1])
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=30).stdout


def windows():
    if mac:
        return mac.windows()
    ids = [x.strip() for x in sh("xprop", "-root", "_NET_CLIENT_LIST_STACKING").partition("#")[2].split(",") if x.strip().startswith("0x")]
    found = []
    for i in reversed(ids):
        p = sh("xprop", "-id", i, "_NET_WM_NAME", "WM_NAME", "_NET_WM_STATE", "_NET_WM_PID")
        g = dict(x.strip().split(":", 1) for x in sh("xwininfo", "-id", i).splitlines() if x.strip().startswith(("Absolute", "Width", "Height")))
        if len(g) < 4 or "_NET_WM_STATE_HIDDEN" in p:
            continue
        name = next((x.partition("=")[2].strip().strip('"') for x in p.splitlines() if x.startswith(("_NET_WM_NAME", "WM_NAME")) and "=" in x), "")
        x, y = int(g["Absolute upper-left X"]), int(g["Absolute upper-left Y"])
        pid = next((x.partition("=")[2].strip() for x in p.splitlines() if x.startswith("_NET_WM_PID") and "=" in x), "0")
        found.append({"id": int(i, 16), "pid": int(pid) if pid.isdigit() else 0, "title": name, "rect": [x, y, x + int(g["Width"]), y + int(g["Height"])]})
    return found


def main_window():
    return next(x for x in windows() if "LYNX SHARE" in x["title"] and "Mixer" not in x["title"])


def key(*names):
    if mac:
        return mac.key(*names)
    for n in names:
        sh("xdotool", "keydown", n)
    time.sleep(0.08)
    for n in reversed(names):
        sh("xdotool", "keyup", n)
    time.sleep(0.3)


def click(x, y):
    if mac:
        return mac.click(x, y)
    sh("xdotool", "mousemove", int(x), int(y))
    time.sleep(0.1)
    sh("xdotool", "click", 1)
    time.sleep(0.5)


def click_title(a):
    """the main window's title bar (it comes to the front)"""
    if not mac:
        click(a[0] + 150, a[1] - 9)


def click_close(a):
    """the main window's close button"""
    if mac:
        key("alt", "F4")
    else:
        click(a[2] - 10, a[1] - 9)


def press(target):
    r = m.call("ui.find", {"target": target})
    if not isinstance(r, dict) or not r.get("found"):
        return False
    s, k = r["control"]["screen"], (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    click((s["x"] + s["width"] / 2) * k, (s["y"] + s["height"] / 2) * k)
    return True


class Watch(threading.Thread):
    """LYNX's window thread: when it last answered"""

    def __init__(self):
        super().__init__(daemon=True)
        self.last, self.worst, self.end = time.time(), 0.0, False
        self.start()

    def run(self):
        client = None
        while not self.end:
            t = time.time()
            try:
                client = client or ui_monkey.Client(m.profile / "control/connection.json")
                client.call("status", {})
                self.last = time.time()
                self.worst = max(self.worst, self.last - t)
            except Exception:
                client = None
            time.sleep(0.1)


def forced():
    return (out / "lynx.out").read_text(errors="replace").count("killing thread by force")


def stop_export(r, watch, target):
    end = time.time() + 20
    w = None
    while time.time() < end and w is None:
        w = next((x for x in windows() if x["title"].startswith("Exporting")), None)
        time.sleep(0.05)
    if w is None:
        r["problem"] = "no export window to stop"
        return
    time.sleep(after)
    kills, q = forced(), w["rect"]
    sh("import", "-window", "root", out / f"{label}-stop-{r['round']}.png")
    t = time.time()
    if then == "cancel":
        click((q[0] + q[2]) // 2, q[3] - 23)
        worst = 0.0
        while time.time() - t < 90:
            worst = max(worst, time.time() - watch.last)
            if not any(x["title"].startswith("Exporting") for x in windows()) and time.time() - watch.last < 1:
                break
            time.sleep(0.05)
        time.sleep(3)  # (a thread that was killed can take LYNX with it a moment later)
        r.update({"cancelled: window gone after s": round(time.time() - t - 3, 1), "longest without an answer s": round(worst, 1), "LYNX ended": m.proc.poll(), "files left": [f"{x.name} {x.stat().st_size}" for x in out.glob(f"{label}-{r['round']}*.wav")]})
    else:
        a = main_window()["rect"]
        click_title(a)
        if then == "close":
            click_close(a)
        else:
            key("alt", "F4")
        asked, only_cancelled, worst = False, None, 0.0
        while time.time() - t < 90 and m.proc.poll() is None:
            if time.time() - watch.last < 1 and there("text:Discard") and press("text:Discard"):  # (again while the question is still there: a click can come before its box is ready)
                asked = True
            worst = max(worst, time.time() - watch.last)
            if then == "quit" and not asked and only_cancelled is None and time.time() - watch.last < 1 and not any(x["title"].startswith("Exporting") for x in windows()):
                only_cancelled = round(time.time() - t, 1)
                time.sleep(1)
                if m.proc.poll() is None:
                    click_title(a)
                    key("alt", "F4")
            time.sleep(0.2)
            if int(time.time() - t) in (8, 30):
                sh("import", "-window", "root", out / f"{label}-quit-{int(time.time() - t)}.png")
        r.update({"quit: ended after s": round(time.time() - t, 1), "code": m.proc.poll(), "asked": asked, "the first Alt+F4 only cancelled, s": only_cancelled, "longest without an answer s": round(worst, 1), "windows": [x["title"] for x in windows()],
                  "files left": [f"{x.name} {x.stat().st_size}" for x in out.glob(f"{label}-{r['round']}*.wav")],
                  "crash files": [x.name for x in (m.profile / "LYNX/autosave").glob("crash 2*.txt")]})
    r["thread killed by force"] = forced() - kills


class SaveAnswer(threading.Thread):
    """round 192a: "Save" is clicked, and again while the question is still there 1.5 s later (a click can come before its box is ready). On a
    connection of its own: a LYNX that stands still after it does not hold up what is measured meanwhile"""

    def __init__(self):
        super().__init__(daemon=True)
        self.clicks = [time.time()] if press("text:Save") else []
        if self.clicks:
            self.start()

    def run(self):
        try:
            client = ui_monkey.Client(m.profile / "control/connection.json")
            for _ in range(8):
                time.sleep(1.5)
                if not (client.call("ui.find", {"target": "text:Discard"}) or {}).get("found"):
                    return
                r = client.call("ui.find", {"target": "text:Save"}) or {}
                if r.get("found"):
                    s, k = r["control"]["screen"], (client.call("ui.window", {}) or {}).get("scale", 1.0) or 1.0
                    self.clicks.append(time.time())
                    click((s["x"] + s["width"] / 2) * k, (s["y"] + s["height"] / 2) * k)
        except Exception:  # (LYNX has ended, or does not answer: the question was answered)
            return


class Eyes(threading.Thread):
    """the windows' titles, looked at all the time from before the click on (a LYNX that ends at once is gone before the first look otherwise)"""

    def __init__(self):
        super().__init__(daemon=True)
        self.seen, self.stop = [], False  # (when, titles)
        self.start()

    def run(self):
        while not self.stop:
            try:
                self.seen.append((time.time(), [x["title"] for x in windows()]))
            except Exception:  # (a window that goes while it is asked)
                pass
            time.sleep(0.03)

    def gone(self, since, there):
        """how long after `since` the last look was that `there` (of the titles) said yes to; None: never seen, or still there"""
        last = max((t for t, titles in self.seen if there(titles)), default=None)
        return None if last is None or last == self.seen[-1][0] else max(0.0, last - since)


def saved_end(r, watch):
    """round 192a: the main window's close button during an export, "Save", on a disk that is slow from then on"""
    a, kills = main_window()["rect"], forced()
    if slow_from:
        Path(slow_from).touch()
    t = time.time()
    click_title(a)
    click_close(a)
    r["asked"] = bool(until(lambda: there("text:Discard"), 15))
    sh("import", "-window", "root", out / f"{label}-question.png")
    eyes = Eyes()
    time.sleep(0.3)
    answer = SaveAnswer() if r["asked"] else None
    r["Save clicked"] = bool(answer and answer.clicks)
    said, shots = answer.clicks[0] if answer and answer.clicks else time.time(), 0
    while time.time() - said < 240 and m.proc.poll() is None:
        if answer and answer.clicks[-1:] and answer.clicks[-1] > said + 1:  # (the question was still there: from the click that answered it)
            said = answer.clicks[-1]
        if time.time() - said > (1, 4, 14, 60)[min(shots, 3)] and shots < 4:
            shots += 1
            sh("import", "-window", "root", out / f"{label}-saved-{shots}.png")
        time.sleep(0.03)
    ended = time.time()
    time.sleep(0.5)  # (one more look)
    eyes.stop = True
    box = eyes.gone(said, lambda titles: any(x.startswith("Exporting") for x in titles))
    gone = eyes.gone(said, lambda titles: any("LYNX SHARE" in x and x != "LYNX SHARE" for x in titles))
    profile, song = m.profile / "LYNX", {}
    try:
        song = json.loads(Path(project).read_text())
    except (OSError, ValueError) as e:
        r["project"] = repr(e)
    settings = {n: (profile / n).stat() for n in ("main-window.txt", "workspace.txt") if (profile / n).exists()}
    r["clicks on Save"] = len(answer.clicks) if answer else 0
    r.update({"box gone after s": None if box is None else round(box, 2), "windows gone after s": None if gone is None else round(gone, 2), "LYNX gone after s": round(ended - said, 1), "looks": len(eyes.seen), "code": m.proc.poll(),
              "saved bpm": song.get("bpm"), "settings": {n: x.st_size for n, x in settings.items() if x.st_mtime >= t - 1}, "thread killed by force": forced() - kills, "files left": left(r),
              "crash files": [x.name for x in (profile / "autosave").glob("crash 2*.txt")], "saved": True})


def filled(folder):
    """the disk of that folder is full from now on; returns the file that fills it"""
    f = Path(folder) / "fills-the-disk"
    with open(f, "wb", buffering=0) as o:
        for size in (1 << 20, 4096, 1):
            try:
                while o.write(b"\0" * size):
                    pass
            except OSError:
                pass
    return f


def full_disk(r, watch):
    """rounds 192a, 192b: "Save" can't be written, and the export hangs in a plug-in. --then full-project: the project's disk is full, LYNX's own folder is on
    another one: after a minute LYNX ends, and the next start offers a copy that has the change. --then full-export: the project's disk is full and the export
    does end: LYNX stays, and the message about the save comes once the export's box is gone. --then full-all: both are on that disk: LYNX stays and
    says so; once there is room again its box saves the copy"""
    if not until(exporting, 20):
        r["problem"] = "no export window to stop"
        return
    time.sleep(6)
    a, kills, whole = main_window()["rect"], forced(), Path(project).read_text()
    fill = filled(Path(project).parent)
    click_title(a)
    click_close(a)
    r["asked"] = bool(until(lambda: there("text:Discard"), 15))
    answer, t = SaveAnswer() if r["asked"] else None, time.time()
    r["Save clicked"] = bool(answer and answer.clicks)
    time.sleep(5)
    sh("import", "-window", "root", pictures / f"{label}-save-failed.png")
    r["windows after it"] = [x["title"] for x in windows()]
    if then == "full-export":  # (the export does end)
        until(lambda: not exporting(), 60)
        time.sleep(3)
        titles = [x["title"] for x in windows()]
        r["said after the box"] = any(t.startswith(("The project could not be saved", "Could not save")) for t in titles) and not any(t.startswith("Exporting") for t in titles)
        r["stays"] = m.proc.poll() is None and time.time() - watch.last < 1
        sh("import", "-window", "root", pictures / f"{label}-said.png")
        r.update({"code": m.proc.poll(), "the project is as it was": Path(project).read_text() == whole, "full": then, "thread killed by force": forced() - kills,
                  "crash files": [x.name for x in (m.profile / "LYNX/autosave").glob("crash 2*.txt")]})
        m.proc.kill()
        m.proc.wait(20)
        return
    until(lambda: m.proc.poll() is not None, 85)
    r.update({"ended after s": round(time.time() - t, 1) if m.proc.poll() is not None else None, "code": m.proc.poll(), "the project is as it was": Path(project).read_text() == whole})
    if then == "full-all":
        sh("import", "-window", "root", pictures / f"{label}-stays.png")
        r["stays"], r["windows then"] = m.proc.poll() is None and time.time() - watch.last < 1, [x["title"] for x in windows()]
        fill.unlink()
        # what lies in front is what a user can click: the box, and its button at the first click
        front = windows()[0]["title"] if r["stays"] else ""
        r["in front"], r["clicks on the button"] = front, 0
        while r["stays"] and r["clicks on the button"] < 4 and m.proc.poll() is None:
            r["clicks on the button"] += bool(press("text:Save a copy and quit"))
            until(lambda: m.proc.poll() is not None, 15)
            if r["clicks on the button"] == 0:
                break
        sh("import", "-window", "root", pictures / f"{label}-room-again.png")
        until(lambda: m.proc.poll() is not None, 60)
        r["code"] = m.proc.poll()
    r.update({"thread killed by force": forced() - kills, "crash files": [x.name for x in (m.profile / "LYNX/autosave").glob("crash 2*.txt")], "full": then})
    if m.proc.poll() is None:
        m.proc.kill()
        return
    fill.unlink(missing_ok=True)
    (m.profile / "control/connection.json").unlink(missing_ok=True)
    if not m.start(""):
        r["next start"] = "did not start"
        return
    r["next start"] = "offers the copy" if until(lambda: there("text:Open backup"), 20) else "offers nothing"
    sh("import", "-window", "root", pictures / f"{label}-next-start.png")
    if press("text:Open backup"):
        time.sleep(6)
        r["the copy"] = (m.call("session.inspect") or {}).get("bpm")
    m.proc.kill()
    m.proc.wait(20)


def there(target):
    return (m.call("ui.find", {"target": target}) or {}).get("found")


def until(f, seconds):
    end = time.time() + seconds
    while time.time() < end:
        v = f()
        if v:
            return v
        time.sleep(0.3)
    return None


def exporting():
    return next((x for x in windows() if x["title"].startswith("Exporting")), None)


def left(r):
    return [f"{x.name} {x.stat().st_size}" for x in out.glob(f"{label}-{r['round']}*.wav")]


def killed(r):
    if not until(exporting, 20):
        r["problem"] = "no export window to stop"
        return
    time.sleep(3)
    m.proc.kill()
    m.proc.wait(20)
    r["files left by the kill"] = left(r)
    (m.profile / "control/connection.json").unlink(missing_ok=True)
    if not m.start(""):
        r["problem"] = "the next start did not come up"
        return
    with (out / "pids").open("a") as f:
        f.write(f"{m.proc.pid} LYNX\n")
    until(lambda: not left(r), 20)
    log = m.profile / "LYNX/crash-history.log"
    r["files left after the next start"] = left(r)
    r["log"] = [x for x in log.read_text(errors="replace").splitlines() if "unfinished export" in x] if log.exists() else []
    m.proc.kill()
    m.proc.wait(20)


def term(r):
    """the system ends LYNX during an export (a log-out): SIGTERM. A clean end, no file left, and the unsaved project in a backup for the next start"""
    if not until(exporting, 20):
        r["problem"] = "no export window to stop"
        return
    time.sleep(1.5)
    kills, t, profile = forced(), time.time(), m.profile / "LYNX"
    m.proc.terminate()
    until(lambda: m.proc.poll() is not None, 90)
    mark = profile / "closed-by-system.txt"
    r.update({"quit: ended after s": round(time.time() - t, 1), "code": m.proc.poll(), "crash files": [x.name for x in (profile / "autosave").glob("crash 2*.txt")],
              "files left": left(r), "thread killed by force": forced() - kills, "a copy for the next start": bool(mark.exists() and (profile / "autosave" / mark.read_text().strip()).exists())})


def elsewhere(r, watch):
    """the other ways to end or restart LYNX, the File menu and Ctrl+Q, while the export's box is up: nothing happens, the export goes on; then its Cancel"""
    if not until(exporting, 20):
        r["problem"] = "no export window to stop"
        return
    time.sleep(1.5)
    r["File clicked"] = press("text:File")
    r["menu opened"] = bool(there("menu:Exit"))
    main = main_window()["rect"]
    click(main[0] + 800, main[1] + 155)
    key("ctrl", "q")
    time.sleep(2)
    sh("import", "-window", "root", out / f"{label}-elsewhere.png")
    r.update({"a question": bool(there("text:Discard")), "the export goes on": exporting() is not None, "LYNX ended": m.proc.poll()})
    if r["the export goes on"]:
        q, t = exporting()["rect"], time.time()
        click((q[0] + q[2]) // 2, q[3] - 23)
        r["window gone after s"] = round(time.time() - t, 1) if until(lambda: exporting() is None, 30) else None
    time.sleep(3)
    r.update({"answers": time.time() - watch.last < 1, "LYNX ended": m.proc.poll(), "thread killed by force": forced(), "files left": left(r)})


def stop_stuck(r, watch):
    if not until(exporting, 20):
        r["problem"] = "no export window to stop"
        return
    time.sleep(6)
    kills, t, profile = forced(), time.time(), m.profile / "LYNX"
    if os.environ.get("LYNX_TEST_WAIT_HANGS"):  # (the caller sets it with LYNX_TEST_MODE=1: a step of the wait for the plug-ins never comes back)
        r["hangs in the wait"] = os.environ["LYNX_TEST_WAIT_HANGS"]
    if then == "stuck-cancel":
        q = exporting()["rect"]
        click((q[0] + q[2]) // 2, q[3] - 23)
        until(lambda: m.proc.poll() is not None or there("text:Save a copy and quit"), 60 if not os.environ.get("LYNX_TEST_WAIT_HANGS") else 150)
        r["asked after s"] = round(time.time() - t, 1) if m.proc.poll() is None and there("text:Save a copy and quit") else None
        sh("import", "-window", "root", out / f"{label}-asked.png")
        if r["asked after s"] and turn % 2 == 0:
            r["Keep waiting clicked"] = press("text:Keep waiting")
            time.sleep(2)
            sh("import", "-window", "root", out / f"{label}-waiting.png")
            time.sleep(31)
            r["still there"] = bool(there("text:Save a copy and quit")) and m.proc.poll() is None and time.time() - watch.last < 1
            sh("import", "-window", "root", out / f"{label}-asked-again.png")
        t = time.time()
        if r["asked after s"]:
            press("text:Save a copy and quit")
    else:
        a = main_window()["rect"]
        click_close(a)
        until(lambda: there("text:Discard"), 15)
        look = Quitting(m.proc)
        t = look.start_at = time.time()  # (before the click: 0.1.35.1 has ended before the click's own pause is over)
        r["Discard clicked"] = press("text:Discard")
        quit_watched(r, look, t)
    until(lambda: m.proc.poll() is not None, 90)
    log = profile / "crash-history.log"
    r.update({"ended after s": r.get("ended after s, watched") or round(time.time() - t, 1), "code": m.proc.poll(), "thread killed by force": forced() - kills,
              "crash files": [x.name for x in (profile / "autosave").glob("crash 2*.txt")],
              "files left": left(r),
              "log": log.read_text(errors="replace").splitlines()[-1:] if log.exists() else []})
    if m.proc.poll() is None:
        m.proc.kill()
        return
    for name in ("LYNX_TEST_WAIT_HANGS", "LYNX_TEST_MODE"):  # (the next start is a user's)
        os.environ.pop(name, None)
    (m.profile / "control/connection.json").unlink(missing_ok=True)
    if not m.start(""):
        r["next start"] = "did not start"
        return
    with (out / "pids").open("a") as f:
        f.write(f"{m.proc.pid} LYNX\n")
    offered = until(lambda: there("text:Open backup"), 20)
    sh("import", "-window", "root", out / f"{label}-next-start.png")
    r["next start"] = "offers the copy" if offered else "offers nothing"
    r["windows then"] = [x["title"] for x in windows()]
    if offered and press("text:Open backup"):
        time.sleep(6)
        r["the copy"] = {"bpm": (m.call("session.inspect") or {}).get("bpm"), "plugin": plugin in json.dumps(m.call("plugin.inspect", {}))}
        sh("import", "-window", "root", out / f"{label}-copy.png")
    m.proc.kill()
    m.proc.wait(20)


class Quitting(threading.Thread):
    """round 192a: from the click on "Discard" on, 20 times a second: this process's windows, whether the Dock shows it as open, whether it still runs. (It was
    looked at after a pause of 40 s: 0.1.35.1's "42 s" said no more than "within 42 s")"""

    def __init__(self, proc):
        super().__init__(daemon=True)
        self.proc, self.start_at, self.seen, self.ended = proc, time.time(), [], None  # seen: (when, titles, in the Dock)
        self.own = proc.pid if mac else next((x["pid"] for x in windows() if "LYNX SHARE" in x["title"]), proc.pid)  # (Linux: LYNX may be started by a script)
        self.start()

    def run(self):
        while self.ended is None:
            now = time.time()
            if self.proc.poll() is not None:
                self.ended = now
                break
            try:
                self.seen.append((now, [x["title"] for x in windows() if x["pid"] == self.own], bool(mac) and mac.in_dock(self.own)))
            except Exception:
                pass
            time.sleep(0.05)

    def gone(self, what):
        """seconds from the click until `what` (1: windows, 2: the Dock) was there for the last time; it counts as gone with the process at the latest"""
        last = max((x[0] for x in self.seen if x[what]), default=self.start_at)
        return round(max(0.0, min(last, self.ended or last) - self.start_at), 2)


def quit_watched(r, look, t):
    again = then == "stuck-quit-again"
    old, second, child = look.own, None, None
    if again:
        time.sleep(8)
        if m.proc.poll() is None:  # (LYNX is started again while the old one still waits, by the Dock's way)
            env = {k: v for k, v in m.env().items() if k.startswith(("LYNX_", "XDG_"))}
            # (on a Mac the running LYNX is told, ends and starts the new one itself, which takes the place it was reached at)
            place = m.profile / "control" / ("connection.json" if mac else "again.json")
            place.unlink(missing_ok=True)
            env["LYNX_CONTROL_DISCOVERY"] = str(place)
            t2 = time.time()
            if mac:
                r["opened again"] = mac.open_again(Path(app).parents[2], env)
            else:  # (the program started once more, as from the menu or a terminal)
                child = subprocess.Popen([app], env={**m.env(), **env}, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=str(out))
                r["opened again"] = "started"
            second = until(lambda: next((x for x in windows() if x["pid"] not in (0, old) and "LYNX SHARE" in x["title"]), None), 40)
            r.update({"a new LYNX's window after s": round(time.time() - t2, 1) if second else None, "the old one still ran": m.proc.poll() is None})
            sh("import", "-window", "root", out / f"{label}-again.png")
            files = lambda: {str(f.relative_to(m.profile)): f.stat().st_mtime_ns for f in (m.profile / "LYNX").rglob("*") if f.is_file()}
            if second:  # (it is a LYNX to work with: it answers, and is there a while later)
                time.sleep(5)
                try:
                    c = ui_monkey.Client(place)
                    r["the new one answers"] = bool(c.call("ui.window", {}))
                except Exception as e:
                    r["the new one answers"] = f"no: {e!r}"[:120]
                was = files()
        else:
            r["opened again"] = "not tried: the old one had ended"
    for s in (3, 20, 40):
        while time.time() - t < s and m.proc.poll() is None:
            time.sleep(0.2)
        if m.proc.poll() is None:
            sh("import", "-window", "root", out / f"{label}-closing-{s}.png")
    until(lambda: look.ended is not None, 100)
    r.update({"windows gone after s": look.gone(1), "gone from the Dock after s": look.gone(2), "ended after s, watched": round(look.ended - t, 2) if look.ended else None,
              "windows at 5 s": next((x[1] for x in look.seen if x[0] - t >= 5), [])})
    if second:
        # (what the old one still writes to the settings both have: only its own end may be among it)
        r["files written after the new one was up"] = sorted(f for f, t0 in files().items() if was.get(f) != t0)[:40]
        r["the new one is still there"] = any(x["pid"] == second["pid"] for x in windows())
        if child or second["pid"] in mac.processes(app):  # (this check's own: the one it has just started)
            os.kill(second["pid"], signal.SIGKILL)
        time.sleep(2)


def right(r):
    if "problem" in r or r.get("thread killed by force", 0):
        return False
    if "menu opened" in r:
        return not r["menu opened"] and not r["a question"] and r["the export goes on"] and r["LYNX ended"] is None and r["answers"] and (r["window gone after s"] or 99) <= 3 and not r["files left"]
    if "files left by the kill" in r:
        return bool(r["files left by the kill"] and not r["files left after the next start"] and r["log"])
    if "full" in r:
        if then == "full-export":
            return bool(r["Save clicked"] and r["the project is as it was"] and r["stays"] and r["said after the box"] and not r["crash files"])
        return bool(r["Save clicked"] and r["the project is as it was"] and r["code"] == 0 and not r["crash files"] and r.get("next start") == "offers the copy" and r.get("the copy") == 10
                    and (r["stays"] and r["in front"].startswith("Exporting") and r["clicks on the button"] == 1 if then == "full-all" else r["ended after s"] is not None)
                    and not any(t.startswith(("The project could not be saved", "Could not save")) for t in r["windows after it"] + r.get("windows then", [])))
    if "ended after s" in r and "hangs in the wait" in r:  # (the offer after half a minute; the log and the next start say what is known, no more)
        told = plugin in " ".join(r["log"])
        return bool(r["code"] == 0 and not r["crash files"] and not r["files left"] and r["ended after s"] <= 20 and r["asked after s"] and 28 <= r["asked after s"] <= 35
                    and r.get("still there", True) and told == (r["hangs in the wait"] == "named") and "could not be stopped" in " ".join(r["log"])
                    and r.get("the copy", {}).get("bpm") == 10)
    if "ended after s" in r:
        ok = r["code"] == 0 and not r["crash files"] and not r["files left"] and plugin in " ".join(r["log"])
        if then == "stuck-quit-again":  # (started again while the old one still ends: a LYNX to work with, and nothing is lost by it)
            return bool(ok and (r["opened again"] == "not tried: the old one had ended" or (r["a new LYNX's window after s"] and r["the new one answers"] is True and r["the new one is still there"])))
        if then == "stuck-quit" and "windows gone after s" in r and r["windows gone after s"] > gone_by:
            return False  # (what the user sees: gone at once)
        if then == "stuck-quit":
            return bool(ok and r["ended after s"] <= 75 and r.get("next start") == "offers nothing")
        return bool(ok and r["ended after s"] <= 20 and r["asked after s"] and r.get("still there", True) and r.get("the copy") == {"bpm": 10, "plugin": True})
    if "saved" in r:
        return bool(r["Save clicked"] and r["code"] == 0 and not r["crash files"] and not r["files left"] and r["saved bpm"] == 10 and len(r["settings"]) == 2 and min(r["settings"].values()) > 0
                    and r["box gone after s"] is not None and r["windows gone after s"] is not None and -0.3 <= r["windows gone after s"] - r["box gone after s"] <= 1.5 and r["box gone after s"] <= allow)
    if "code" in r:
        return r["code"] == 0 and not r["crash files"] and r["quit: ended after s"] <= 15 and not r["files left"] and r.get("a copy for the next start", True)
    if "LYNX ended" in r:
        return r["LYNX ended"] is None and r["cancelled: window gone after s"] <= allow and not r["files left"]
    return r.get("file", 0) > 0


def edit(op, args):
    x = m.call("session.inspect")
    return m.call(op, {**args, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})


m = ui_monkey.Monkey(ui_monkey.parse())
if realtime:
    (m.profile / "LYNX").mkdir(parents=True, exist_ok=True)
    (m.profile / "LYNX/audio-device.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="%s" audioOutputDeviceName="%s"'
                                                     ' audioInputDeviceName="%s" audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n' % (("CoreAudio", "BlackHole 2ch", "BlackHole 2ch") if mac else ("JACK", "system", "system")))
if not m.start(""):
    sys.exit("exportfreeze192b: LYNX did not start")
(out / "pids").write_text(f"{os.getpid()} exportfreeze192b.py\n{m.proc.pid} LYNX\n")  # (what this run may end)
m.call("ui.welcome", {"choice": "skip"})
time.sleep(2)
if plugin:
    found, asked, end = [], 0, time.time() + 120
    while time.time() < end and not found:
        if time.time() - asked > 25:
            m.call("plugin.scan", {"folders": [str(Path(plugins).resolve())]})
            asked = time.time()
        time.sleep(1)
        found = [x for x in (m.call("effect.catalog", {"query": plugin}) or {}).get("effects", []) if x["type"] == "hosted"]
    if not found:
        sys.exit(f"exportfreeze192b: '{plugin}' was not found by the scan")
if project:
    m.call("ui.open", {"file": str(Path(project).resolve())})
    time.sleep(6)
if then:  # (a render that takes long enough to be stopped)
    edit("tempo.set", {"bpm": 10})
if plugin:
    r = edit("effect.load", {"mixerIndex": 1, "effectId": found[0]["effectId"]})
    print(f"{label}: loaded {json.dumps(r)[:200]}", flush=True)
    slot = r["target"]["effectIndex"]  # (the demo song has effects of its own on that insert)
    m.call("ui.editor", {"insert": 1, "slot": slot})
    time.sleep(4)
    if not any(x["title"].startswith(plugin) for x in windows()):
        sys.exit(f"exportfreeze192b: the window of '{plugin}' did not open; {[x['title'] for x in windows()]}")
if realtime:
    h = (m.call("effect.catalog", {"query": "Hardware insert"}) or {}).get("effects", [])
    print(f"{label}: hardware insert {json.dumps(edit('effect.load', {'mixerIndex': 2, 'effectId': h[0]['effectId']}))[:200]}", flush=True)
if detached:
    m.call("ui.action", {"id": "mixer.detach"})
    time.sleep(1)
print(f"{label}: windows {[x['title'] for x in windows()]}", flush=True)
sh("import", "-window", "root", out / f"{label}-start.png")
watch, results = Watch(), []
frozen = False
for i in range(rounds):
    r = {"round": i + 1}
    if i % 2:
        m.call("ui.action", {"id": "transport.playStop"})
        time.sleep(0.5)
    main = main_window()
    click(main["rect"][0] + (320 if mac else 800), main["rect"][1] + (114 if mac else 155))  # (Mac: the Playlist's title) # (the Playlist's ruler: with the keys in the Browser Ctrl+R rereads its folders)
    key("ctrl", "r")
    end = time.time() + 15
    while time.time() < end and not (m.call("ui.find", {"target": "text:Export..."}) or {}).get("found"):
        time.sleep(0.2)
    time.sleep(0.7)  # (the window is up and in its place)
    before = {x["id"] for x in windows()}
    if realtime:
        switch = "text:Render through the hardware in real time"  # (each Export window starts with it off)
        if not ((m.call("ui.find", {"target": switch}) or {}).get("control") or {}).get("on") and not press(switch):
            r["problem"] = "no real-time switch"
        r["real time"] = (m.call("ui.find", {"target": "text:Render through the hardware in real time"}) or {}).get("control")
        sh("import", "-window", "root", out / f"{label}-realtime-{i + 1}.png")
    if not press("text:Export..."):
        r["problem"] = f"no Export button; windows {[x['title'] for x in windows()]}"
    else:
        end, d = time.time() + 15, None
        while time.time() < end and d is None:
            d = next((x for x in windows() if x["id"] not in before and "export" in x["title"].lower()), None)
            time.sleep(0.2)
        target = out / f"{label}-{i + 1}.wav"
        if d is None:
            r["problem"] = "no file dialog"
        else:
            time.sleep(0.7)
            q = d["rect"]
            click(q[0] + (q[2] - q[0]) * 6 // 10, q[3] - 61 * ((m.call("ui.window") or {}).get("scale", 1.0) or 1.0))
            key("ctrl", "a")
            mac.type_text(str(target)) if mac else subprocess.run(["xdotool", "type", "--delay", "8", str(target)], timeout=60)
            time.sleep(0.3)
            t = time.time()
            for _ in range(2):  # (a name with a folder: the first Return goes there, the second one saves)
                if any(x["id"] == d["id"] for x in windows()):
                    key("Return")
                    time.sleep(0.4)
            if any(x["id"] == d["id"] for x in windows()):
                sh("import", "-window", "root", out / f"{label}-no-start-{i + 1}.png")
                r["problem"] = "the file dialog is still open, no export started"
                results.append(r)
                print(f"{label} {json.dumps(r)}", flush=True)
                break
            watch.worst = 0
            seen = False
            over = next((x["rect"] for x in windows() if plugin and x["title"].startswith(plugin)), None)
            stopping = then is not None and i % every == 0
            if stopping and then == "killed":
                killed(r)
            elif stopping and saves:
                if until(exporting, 20):
                    time.sleep(1.5)
                    saved_end(r, watch)
                else:
                    r["problem"] = "no export window to stop"
            elif stopping and then.startswith("full"):
                full_disk(r, watch)
            elif stopping and then == "term":
                term(r)
            elif stopping and then == "elsewhere":
                elsewhere(r, watch)
            elif stopping and then.startswith("stuck"):
                stop_stuck(r, watch)
            elif stopping:
                stop_export(r, watch, target)
            while time.time() - t < 180 and not stopping:
                for k in range(4):  # (the mouse moves over the plugin's window, as a waiting user's does)
                    if over:
                        mac.move(over[0] + 60 + 90 * k, over[1] + 200 + 30 * k) if mac else sh("xdotool", "mousemove", over[0] + 60 + 90 * k, over[1] + 200 + 30 * k)
                    time.sleep(0.05)
                if time.time() - watch.last > patience or m.proc.poll() is not None:
                    break
                there = any("Exporting" in x["title"] for x in windows())
                seen = seen or there
                if seen and not there or (not seen and time.time() - t > 8 and target.exists()):
                    break
            if stopping and m.proc.poll() is not None:
                r["right"] = right(r)
                results.append(r)
                print(f"{label} {json.dumps(r)}", flush=True)
                break
            r.update({"seconds": round(time.time() - t, 1), "progress window seen": seen, "file": target.stat().st_size if target.exists() else 0,
                      "longest wait for an answer s": round(max(watch.worst, time.time() - watch.last), 2)})
            if m.proc.poll() is not None:
                r["ended"] = m.proc.poll()
                frozen = True
            elif time.time() - watch.last > patience:
                sh("import", "-window", "root", out / f"{label}-frozen-{i + 1}.png")
                for wait in (5, 55):
                    if os.environ.get("XR_LOG"):
                        os.kill(m.proc.pid, 50)
                    time.sleep(wait)
                frozen = time.time() - watch.last > 60
                r["frozen" if frozen else "slow, came back"] = f"no answer for {max(watch.worst, time.time() - watch.last):.0f} s"
                end = time.time() + 60
                while not frozen and time.time() < end and not target.exists():
                    time.sleep(0.5)
                time.sleep(3)
                r["file"] = target.stat().st_size if target.exists() else 0
            if target.exists():
                target.unlink()
    r["right"] = right(r)
    results.append(r)
    print(f"{label} {json.dumps(r)}", flush=True)
    if frozen:
        break
    if "problem" in r:
        sh("import", "-window", "root", out / f"{label}-problem-{i + 1}.png")
    for _ in range(3):  # (the "exported" note and the Export window; Escape in the main window would move the keys to the Browser)
        more = [x for x in windows() if x["title"] in ("Export audio", "Exporting audio...", "Export complete")]
        if not more:
            break
        click(more[0]["rect"][0] + 90, more[0]["rect"][1] - 9)
        key("Escape")
    if i % 2:
        m.call("ui.action", {"id": "transport.stop"})
watch.end = True
(out / f"exportfreeze-{label}.json").write_text(json.dumps(results, indent=1))
hangs = m.profile / "LYNX/autosave"
for f in [*hangs.glob("hang*.txt"), *hangs.glob("crash 2*.txt")]:
    shutil.copy(f, out)
    print(f"{label}: {f.name}", flush=True)
if m.alive():
    m.proc.kill()
print(f"{label}: {'LYNX ENDED' if any('ended' in r for r in results) else 'FROZEN' if frozen else 'not frozen'}, {len(results)} of {rounds} exports, {sum('problem' in r for r in results)} with a problem, {sum('slow, came back' in r for r in results)} slow, {sum(r.get('file', 0) > 0 for r in results)} files", flush=True)
if then:
    print(f"{label}: {sum(r['right'] for r in results)} of {len(results)} right", flush=True)
sys.exit(1 if frozen or then and not all(r["right"] for r in results) else 0)
