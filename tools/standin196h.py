#!/usr/bin/env python3
"""A plug-in in a separate process: does its own window open fully visible, and never under LYNX's stand-in window ("This plugin's
editor window is detached")? Round 196h (192d's look at Q03's pictures; 0.1.35.1 too). Linux, X11 with a window manager, a real
click on the channel button; the stacking order is read from the X server (XQueryTree on the root window: bottom to top).

  standin196h.py --app LYNX --plugins <folder with "LYNX Test Child.clap" built with -DLYNX_TEST_VIEW> --out <folder> --tag head [--scale 150]

Writes <out>/<tag>.json. It judges nothing.
"""
import argparse, ctypes as c, json, os, re, shutil, subprocess, sys, time
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "examples")]
from remote_control import Client  # noqa: E402

x = c.CDLL("libX11.so.6")
x.XOpenDisplay.restype = c.c_void_p
x.XOpenDisplay.argtypes = [c.c_char_p]
x.XDefaultRootWindow.restype = c.c_ulong
x.XDefaultRootWindow.argtypes = [c.c_void_p]
x.XQueryTree.argtypes = [c.c_void_p, c.c_ulong, c.POINTER(c.c_ulong), c.POINTER(c.c_ulong), c.POINTER(c.POINTER(c.c_ulong)), c.POINTER(c.c_uint)]
x.XFree.argtypes = [c.c_void_p]
x.XDisplayWidth.argtypes = x.XDisplayHeight.argtypes = [c.c_void_p, c.c_int]


def sh(*args):
    r = subprocess.run(list(args), capture_output=True, text=True, timeout=30)
    return r.stdout.strip() if r.returncode == 0 else ""


def tree(dpy, w):
    root, parent, kids, n = c.c_ulong(), c.c_ulong(), c.POINTER(c.c_ulong)(), c.c_uint()
    if not x.XQueryTree(dpy, w, c.byref(root), c.byref(parent), c.byref(kids), c.byref(n)):
        return 0, []
    out = [kids[i] for i in range(n.value)]
    if kids:
        x.XFree(kids)
    return parent.value, out


def frame_of(dpy, root, w):
    """the root's child that holds window w (the window manager's frame): its place in the stacking order"""
    while True:
        parent, _ = tree(dpy, w)
        if parent in (0, root):
            return w
        w = parent


def geometry(wid):
    g = sh("xdotool", "getwindowgeometry", "--shell", str(wid))
    v = dict(re.findall(r"^(\w+)=(-?\d+)$", g, re.M))
    return [int(v["X"]), int(v["Y"]), int(v["WIDTH"]), int(v["HEIGHT"])] if v else None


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


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--app", required=True)
    p.add_argument("--plugins", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--tag", default="head")
    p.add_argument("--scale", type=int, default=100)
    a = p.parse_args()
    out = Path(a.out).resolve() / a.tag
    out.mkdir(parents=True)
    name = "LYNX Test Child"
    extra = {"LYNX_UI_SCALE": str(a.scale)} if a.scale != 100 else {}
    scan = Lynx(Path(a.app).resolve(), out / "scan", extra)
    end, found = time.time() + 120, None
    while scan.call("plugin.scan", status=True)["running"] and time.time() < end:
        time.sleep(1)
    scan.call("plugin.scan", folders=[str(Path(a.plugins).resolve())])
    while found is None and time.time() < end:
        time.sleep(1)
        for xml in (out / "scan").rglob("plugins.xml"):
            if (ident := plugin_id(name, xml)):
                found = (ident, xml)
    scan.end()
    r = {"case": "sep", "scale": a.scale}
    if not found:
        r["error"] = "not found by the scan"
    else:
        home = out / "sep"
        (home / "LYNX").mkdir(parents=True)
        shutil.copy(found[1], home / "LYNX/plugins.xml")
        ref = {"id": found[0], "name": name, "state": "", "detached": True, "separateProcess": True}
        song = {"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "channelGroups": [], "currentPattern": 0,
                "channels": [{"name": name, "instrument": "plugin", "volume": 0.8, "pan": 0.0, "muted": False, "mixer": 0, "plugin": ref}],
                "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [], "playlistTrackColours": [], "playlistTrackGroups": [],
                "mixer": [{"name": "Master" if i == 0 else "Insert %d" % i, "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []} for i in range(5)],
                "mode": "pattern"}
        (home / "p.lynx").write_text(json.dumps(song), "utf-8")
        lynx = Lynx(Path(a.app).resolve(), home, extra)
        try:
            time.sleep(2)
            lynx.call("ui.open", file=str(home / "p.lynx"))
            time.sleep(3)
            # (the start page lies over the window: LYNX's main window activated, then Esc, as a person would close it)
            for _ in range(3):
                mains = sh("xdotool", "search", "--onlyvisible", "--name", "LYNX SHARE").split()
                if mains:
                    sh("xdotool", "windowactivate", "--sync", mains[0])
                time.sleep(0.4)
                sh("xdotool", "key", "Escape")
                time.sleep(0.8)
                try:
                    if not lynx.call("ui.find", target="text:Start page").get("found"):
                        break
                except Exception:
                    break
            r["start page closed"] = not (lynx.call("ui.find", target="text:Start page") or {}).get("found")
            lynx.call("ui.show", panel="channelRack")
            time.sleep(1)
            step = lynx.call("ui.find", target="channelRack", cell={"row": 0, "column": 0})
            place = (step.get("control") or {}).get("screen")
            k = a.scale / 100.0  # (ui.find gives LYNX's logical pixels: LYNX_UI_SCALE scales them onto the screen)
            sh("xdotool", "mousemove", str(int((place["x"] - 60) * k)), str(int((place["y"] + place["height"] // 2) * k)))
            time.sleep(0.2)
            sh("xdotool", "click", "1")
            r["opened by"] = "a click on the channel button"
            end = time.time() + 30
            wins = []
            while time.time() < end:
                wins = [int(w) for w in sh("xdotool", "search", "--onlyvisible", "--name", name).split()]
                if len(wins) >= 2:
                    break
                time.sleep(0.3)
            if len(wins) < 2:
                lynx.call("ui.editor", channel=0)
                r["opened by"] = "remote (ui.editor): the click opened nothing"
                time.sleep(4)
                wins = [int(w) for w in sh("xdotool", "search", "--onlyvisible", "--name", name).split()]
            time.sleep(2.5)  # (the window manager settles, LYNX raises its windows)
            dpy = x.XOpenDisplay(None)
            root = x.XDefaultRootWindow(dpy)
            screen = [x.XDisplayWidth(dpy, 0), x.XDisplayHeight(dpy, 0)]
            r["screen"] = screen

            def look(when):
                _, order = tree(dpy, root)
                rows = []
                for w in wins:
                    pid = sh("xdotool", "getwindowpid", str(w))
                    frame = frame_of(dpy, root, w)
                    rows.append({"window": w, "process": "LYNX" if pid == str(lynx.p.pid) else "its process" if pid else "?",
                                 "client": geometry(w), "frame": geometry(frame), "stack": order.index(frame) if frame in order else -1})
                r["windows " + when] = rows
                sh("import", "-window", "root", str(out / ("sep-%s.png" % when.replace(" ", "-"))))
                child = [w for w in rows if w["process"] == "its process"]
                stand = [w for w in rows if w["process"] == "LYNX"]
                if not (child and stand and child[0]["frame"] and stand[0]["frame"]):
                    r["error"] = "the two windows were not found %s: %s" % (when, rows)
                    return None
                cf, sf = child[0]["frame"], stand[0]["frame"]
                overlap = cf[0] < sf[0] + sf[2] and sf[0] < cf[0] + cf[2] and cf[1] < sf[1] + sf[3] and sf[1] < cf[1] + cf[3]
                r["stand-in over the window " + when] = overlap and stand[0]["stack"] > child[0]["stack"]
                cc = child[0]["client"]
                r["window on the screen " + when] = cc[0] >= 0 and cc[1] >= 0 and cc[0] + cc[2] <= screen[0] and cc[1] + cc[3] <= screen[1]
                return stand[0], child[0]

            pair = look("at open")
            if pair is not None:
                # a person clicks LYNX's plug-in window (the stand-in), at a point of its body the plug-in's window leaves free
                sc, cc = pair[0]["client"], pair[1]["frame"]
                spots = [(sc[0] + 20, sc[1] + sc[3] - 20), (sc[0] + sc[2] - 20, sc[1] + sc[3] - 20), (sc[0] + 20, sc[1] + 60)]
                free = [p for p in spots if not (cc[0] <= p[0] < cc[0] + cc[2] and cc[1] <= p[1] < cc[1] + cc[3])]
                if free:
                    sh("xdotool", "mousemove", str(free[0][0]), str(free[0][1]))
                    time.sleep(0.2)
                    sh("xdotool", "click", "1")
                    r["clicked the stand-in at"] = list(free[0])
                    time.sleep(1.5)
                    look("after a click on the stand-in")
                else:
                    r["clicked the stand-in at"] = None
            # 192d's picture (run 52428472512, old/sep-after.png): after the plug-in's window was resized, the stand-in lay over it.
            # The same as there: Alt + right drag from near its bottom-right corner (openbox), then the window manager's own
            # resize when that did nothing (xdotool windowsize)
            if pair is not None:
                cf = pair[1]["frame"]
                child_id = pair[1]["window"]
                x0, y0 = cf[0] + cf[2] - 12, cf[1] + cf[3] - 12
                sh("xdotool", "mousemove", str(x0), str(y0))
                time.sleep(0.3)
                sh("xdotool", "keydown", "alt")
                sh("xdotool", "mousedown", "3")
                for i in range(1, 11):
                    sh("xdotool", "mousemove", str(x0 + 20 * i), str(y0 + 12 * i))
                    time.sleep(0.05)
                sh("xdotool", "mouseup", "3")
                sh("xdotool", "keyup", "alt")
                time.sleep(1.5)
                if geometry(child_id) == pair[1]["client"]:
                    sh("xdotool", "windowsize", str(child_id), str(pair[1]["client"][2] + 200), str(pair[1]["client"][3] + 120))
                    r["resized by"] = "the window manager (xdotool windowsize)"
                    time.sleep(1.5)
                else:
                    r["resized by"] = "Alt + right drag (openbox)"
                look("after resizing the window")
            # (the old keys, for the summary: true if any look found it)
            r["stand-in over the window"] = any(r.get(k) for k in ("stand-in over the window at open", "stand-in over the window after a click on the stand-in",
                                                                    "stand-in over the window after resizing the window"))
            r["window on the screen"] = r.get("window on the screen at open")
        except Exception as e:
            r["error"] = "%s: %s" % (type(e).__name__, e)
        finally:
            r["exit"] = lynx.end()
    print("==", a.tag, json.dumps(r))
    (out.parent / (a.tag + ".json")).write_text(json.dumps(r, indent=1), "utf-8")


main()
