#!/usr/bin/env python3
"""Closing a CLAP plug-in's window while the plug-in waits for the host's main thread in gui.hide (QUEUE-0.1.37 Q12, round 196h),
as a plug-in run through yabridge can: Linux, X11 with a window manager, real input (xdotool), LYNX --demo's Remote Control only
to open the project.

  clapclose196h.py --app LYNX --plugins <folder with "LYNX Test Child.clap"> --out <folder> --tag head

tools/testplugin/lynx_test_child.c with LYNX_TEST_CHILD=hide: its hide waits up to 5 s for on_main_thread. For LYNX's own process
and a separate one: the window is opened by a click on the channel button, the plug-in's window is clicked and closed with Alt+F4 (the window manager's Close), and
the time until the window is gone is measured; the plug-in's own lines say whether hide was called and how long it waited.
Writes <out>/<tag>.json. It judges nothing.
"""
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "examples")]
from remote_control import Client  # noqa: E402


def sh(*args, check=False):
    r = subprocess.run(list(args), capture_output=True, text=True, timeout=30)
    return r.stdout.strip() if r.returncode == 0 or not check else None


def geometry(name):
    """(x, y, width, height) of the first window whose name is `name` (xwininfo), or None"""
    out = sh("xwininfo", "-name", name)
    if not out:
        return None
    v = dict(re.findall(r"^\s*(Absolute upper-left X|Absolute upper-left Y|Width|Height):\s*(-?\d+)", out, re.M))
    return [int(v.get(k, 0)) for k in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height")] if v else None


def frames(title):
    """the top-level windows with this title (xdotool), as (id, x, y, w, h) of the client area"""
    found = []
    for wid in (sh("xdotool", "search", "--onlyvisible", "--name", title) or "").split():
        g = sh("xdotool", "getwindowgeometry", "--shell", wid) or ""
        v = dict(re.findall(r"^(\w+)=(-?\d+)$", g, re.M))
        if v:
            found.append((wid, int(v["X"]), int(v["Y"]), int(v["WIDTH"]), int(v["HEIGHT"])))
    return found


class Lynx:
    def __init__(self, app, home, env_extra):
        home.mkdir(parents=True, exist_ok=True)
        (home / "LYNX").mkdir(exist_ok=True)
        for name, text in {"setup-done.txt": "1", "language.txt": "en", "onboarding.txt": "choice=fl\npending=0\nnext3Hidden=1\nticked=0\ntipsOff=1\ntipsSeen=0\nhintsOff=1\n"}.items():
            (home / "LYNX" / name).write_text(text, "utf-8")
        disc = home / "control/connection.json"
        env = dict(os.environ, LYNX_OFFLINE="1", LYNX_NO_FL="1", LYNX_PROFILE_DIR=str(home), LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(disc), **env_extra)
        self.p = subprocess.Popen([str(app), "--demo"], env=env, cwd=str(home), stdout=open(home / "log.txt", "w"), stderr=subprocess.STDOUT)
        end = time.time() + 90
        while True:
            if self.p.poll() is not None or time.time() > end:
                raise RuntimeError("LYNX did not start: exit %s" % self.p.poll())
            try:
                self.client = Client(disc)
                self.call("ui.window")
                return
            except Exception:
                time.sleep(0.5)

    def call(self, op, **args):
        r = self.client.call(op, args)
        if isinstance(r, dict) and r.get("ok") is False:
            raise RuntimeError(op + ": " + str(r.get("error")))
        return r.get("result", r) if isinstance(r, dict) else r

    def end(self):
        try:
            self.call("app.quit")
            self.p.wait(20)
        except Exception:
            pass
        if self.p.poll() is None:
            self.p.kill()
            self.p.wait(10)
        return self.p.returncode


def plugin_id(name, xml):
    for m in re.finditer(r"<PLUGIN\b.*?/>", xml.read_text("utf-8", "replace"), re.S):
        a = dict(re.findall(r'(\w+)="([^"]*)"', m[0]))
        if a.get("name") == name and a.get("format") == "CLAP":
            h = 0
            for ch in a["file"].replace("&amp;", "&"):
                h = (h * 31 + ord(ch)) & 0xFFFFFFFF
            return "CLAP-%s-%x-%s" % (a["name"], h, a["uniqueId"])
    return None


def click(x, y):
    sh("xdotool", "mousemove", str(x), str(y))
    time.sleep(0.15)
    sh("xdotool", "click", "1")
    time.sleep(0.4)


def gone_after(title, seconds):
    """ms until no visible window has this title (None: still there after `seconds`)"""
    start = time.time()
    while time.time() - start < seconds:
        if not frames(title):
            return round((time.time() - start) * 1000)
        time.sleep(0.05)
    return None


def drag(x0, y0, x1, y1):
    sh("xdotool", "mousemove", str(x0), str(y0))
    time.sleep(0.3)
    sh("xdotool", "mousedown", "1")
    time.sleep(0.3)
    for i in range(1, 11):  # (in steps, as a hand moves)
        sh("xdotool", "mousemove", str(x0 + (x1 - x0) * i // 10), str(y0 + (y1 - y0) * i // 10))
        time.sleep(0.05)
    time.sleep(0.3)
    sh("xdotool", "mouseup", "1")
    time.sleep(1.5)


def case(app, out, name, ident, listed, sep, env_extra):
    tag = ("sep" if sep else "own")
    home = out / tag
    (home / "LYNX").mkdir(parents=True)
    shutil.copy(listed, home / "LYNX/plugins.xml")
    ref = {"id": ident, "name": name, "state": "", "detached": True}
    if sep:
        ref["separateProcess"] = True
    song = {"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "channelGroups": [], "currentPattern": 0,
            "channels": [{"name": name, "instrument": "plugin", "volume": 0.8, "pan": 0.0, "muted": False, "mixer": 0, "plugin": ref}],
            "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [], "playlistTrackColours": [], "playlistTrackGroups": [],
            "mixer": [{"name": "Master" if i == 0 else "Insert %d" % i, "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []} for i in range(5)],
            "mode": "pattern"}
    (home / "p.lynx").write_text(json.dumps(song), "utf-8")
    r = {"case": tag}
    report = home / "plugin.txt"
    lynx = Lynx(app, home, dict(env_extra, LYNX_TEST_CHILD="hide", LYNX_TEST_CHILD_REPORT=str(report)))
    try:
        time.sleep(2)
        lynx.call("ui.open", file=str(home / "p.lynx"))
        time.sleep(3)
        sh("xdotool", "key", "Escape")  # (the start page lies over the window: Esc keeps the open project)
        time.sleep(1)
        lynx.call("ui.show", panel="channelRack")  # (the project opens on the Playlist: the rack shown, as F6 would)
        time.sleep(1)
        step = lynx.call("ui.find", target="channelRack", cell={"row": 0, "column": 0})
        place = (step.get("control") or {}).get("screen")
        click(place["x"] - 60, place["y"] + place["height"] // 2)  # (the channel button: left of the first step)
        r["opened by"] = "a click on the channel button"
        end = time.time() + 20
        while time.time() < end and not [f for f in frames(name) if f[3] >= 100]:
            time.sleep(0.3)
        if not [f for f in frames(name) if f[3] >= 100]:
            sh("import", "-window", "root", str(out / (tag + "-click.png")))
            lynx.call("ui.editor", channel=0)
            r["opened by"] = "remote (ui.editor): the click opened nothing"
        end, mine = time.time() + 30, []
        while time.time() < end and not mine:
            mine = [f for f in frames(name) if f[3] >= 100]
            time.sleep(0.3)
        time.sleep(1.5)
        r["windows"] = mine
        if not mine:
            r["error"] = "no window"
            sh("import", "-window", "root", str(out / (tag + "-none.png")))
            return r
        wid, x, y, w, h = mine[-1]
        click(x + w // 2, y + h // 2)  # (the plug-in's window has the keyboard)
        sh("import", "-window", "root", str(out / (tag + "-open.png")))
        sh("xdotool", "key", "alt+F4")  # (openbox: Close, as the title bar's X)
        r["window gone after ms"] = gone_after(name, 15)
        time.sleep(1)
        r["plugin says"] = [l for l in report.read_text().splitlines()] if report.exists() else []
    except Exception as e:
        r["error"] = "%s: %s" % (type(e).__name__, e)
    finally:
        r["exit"] = lynx.end()
    return r


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--app", required=True)
    p.add_argument("--plugins", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--tag", default="head")
    a = p.parse_args()
    out = Path(a.out).resolve() / a.tag
    out.mkdir(parents=True)
    name = "LYNX Test Child"
    scan_home = out / "scan"
    one = Lynx(Path(a.app).resolve(), scan_home, {})
    end, found = time.time() + 120, None
    while one.call("plugin.scan", status=True)["running"] and time.time() < end:
        time.sleep(1)
    one.call("plugin.scan", folders=[str(Path(a.plugins).resolve())])
    while found is None and time.time() < end:
        time.sleep(1)
        for xml in scan_home.rglob("plugins.xml"):
            if (ident := plugin_id(name, xml)):
                found = (ident, xml)
    one.end()
    results = [{"scan": found[0] if found else None}]
    if found:
        for sep in (False, True):
            r = case(Path(a.app).resolve(), out, name, found[0], found[1], sep, {})
            results.append(r)
            print("==", a.tag, json.dumps(r))  # (one line per case)
            sys.stdout.flush()
    (out.parent / (a.tag + ".json")).write_text(json.dumps(results, indent=1), "utf-8")


main()
