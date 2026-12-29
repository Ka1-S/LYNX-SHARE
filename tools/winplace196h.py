#!/usr/bin/env python3
"""Where a plug-in's window first appears and who has the front after it closes (QUEUE-0.1.37 Q18, round 196h): LYNX.exe, real
plug-ins, a real click on the channel button, and real keys to close the window (Esc; Alt+F4 as the title bar's X does).

  winplace196h.py --app LYNX.exe --plugins <folder> --names "Surge XT,LYNX Keys Leaves" --out <folder> [--tag old]

Another program (Notepad) is open behind LYNX the whole time, as on a desktop. For each plug-in, in LYNX's own process and in a
separate one: the window's frame against the screen's work area, then after each way of closing it, the front window's process.
Writes <out>/<tag>.json and pictures. It judges nothing (tools/winplace196h_judge.py). Only on GitHub's own machines.
"""
import argparse, ctypes as c, json, os, re, shutil, subprocess, sys, time
from ctypes import wintypes as w
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "examples")]
from remote_control import Client  # noqa: E402
import wininput  # noqa: E402

user = c.WinDLL("user32", use_last_error=True)
user.GetForegroundWindow.restype = w.HWND
user.GetAncestor.restype = w.HWND
VK = dict(escape=0x1B, alt=0x12, f4=0x73)
SCALE = 100


class Lynx:
    def __init__(self, app, home):
        self.home = home
        home.mkdir(parents=True, exist_ok=True)
        (home / "LYNX").mkdir(exist_ok=True)
        for name, text in {"setup-done.txt": "1", "language.txt": "en", "onboarding.txt": "choice=fl\npending=0\nnext3Hidden=1\nticked=0\ntipsOff=1\ntipsSeen=0\nhintsOff=1\n"}.items():
            (home / "LYNX" / name).write_text(text, "utf-8")
        disc = home / "control/connection.json"
        env = dict(os.environ, LYNX_OFFLINE="1", LYNX_NO_FL="1", LYNX_PROFILE_DIR=str(home), LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(disc))
        if SCALE != 100:
            env["LYNX_UI_SCALE"] = str(SCALE)
        self.p = subprocess.Popen([str(app), "--demo"], env=env, cwd=str(home))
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


def rect_of(h):
    r = w.RECT()
    user.GetWindowRect(h, c.byref(r))
    return [r.left, r.top, r.right - r.left, r.bottom - r.top]


def windows(part):
    """Visible top-level windows whose title holds `part`: (handle, process, title, frame on the screen)."""
    found = []

    @c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def each(h, _):
        t = c.create_unicode_buffer(300)
        user.GetWindowTextW(h, t, 300)
        if user.IsWindowVisible(h) and part in t.value:
            pid = w.DWORD()
            user.GetWindowThreadProcessId(h, c.byref(pid))
            found.append((h, pid.value, t.value, rect_of(h)))
        return True
    user.EnumWindows(each, 0)
    return found


def z_order():
    """every visible top-level window, front first (EnumWindows' order)"""
    found = []

    @c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def each(h, _):
        if user.IsWindowVisible(h):
            found.append(h)
        return True
    user.EnumWindows(each, 0)
    return found


def work_area():
    r = w.RECT()
    user.SystemParametersInfoW(0x30, 0, c.byref(r), 0)  # SPI_GETWORKAREA
    return [r.left, r.top, r.right - r.left, r.bottom - r.top]


def front(lynx_pid, other_pid):
    h = user.GetForegroundWindow()
    if not h:
        return {"process": "none"}
    pid, t = w.DWORD(), c.create_unicode_buffer(300)
    user.GetWindowThreadProcessId(h, c.byref(pid))
    user.GetWindowTextW(h, t, 300)
    who = "LYNX" if pid.value == lynx_pid else "the other program" if pid.value == other_pid else "pid %d" % pid.value
    return {"process": who, "title": t.value}


class Hands:
    def __init__(self):
        self.d = wininput.Driver("Default")

    def key(self, name, up=False):
        i = wininput.INPUT(type=wininput.INPUT_KEYBOARD)
        vk = VK[name]
        i.u.ki = wininput.KEYBDINPUT(vk, user.MapVirtualKeyW(vk, 0), wininput.KEYEVENTF_KEYUP if up else 0, 0, 0)
        self.d._send(i)

    def tap(self, *names):
        """as a hand does (12-28 rule): modifiers down ~120 ms before the key, up ~250 ms after it"""
        mods = [n for n in names if n in ("ctrl", "alt", "shift")]
        keys = [n for n in names if n not in mods]
        for n in mods:
            self.key(n)
            time.sleep(0.04)
        if mods:
            time.sleep(0.12)
        for n in keys:
            self.key(n)
            time.sleep(0.04)
        for n in reversed(keys):
            self.key(n, True)
            time.sleep(0.04)
        if mods:
            time.sleep(0.25)
        for n in reversed(mods):
            self.key(n, True)
            time.sleep(0.04)

    def click(self, x, y):
        self.d.move(x, y)
        time.sleep(0.05)
        self.d.button(1)
        time.sleep(0.4)


def shot(to):
    script = ("Add-Type -AssemblyName System.Windows.Forms,System.Drawing; $s=[Windows.Forms.Screen]::PrimaryScreen.Bounds; $b=New-Object Drawing.Bitmap $s.Width,$s.Height;"
              "[Drawing.Graphics]::FromImage($b).CopyFromScreen(0,0,0,0,$b.Size); $b.Save('%s')" % to)
    subprocess.run(["powershell", "-NoProfile", "-Command", script], timeout=60)


def plugin_id(name, plugins_xml):
    for m in re.finditer(r"<PLUGIN\b.*?/>", plugins_xml.read_text("utf-8", "replace"), re.S):
        a = dict(re.findall(r'(\w+)="([^"]*)"', m[0]))
        if a.get("name") == name and a.get("format") == "VST3":
            h = 0
            for ch in a["file"].replace("&amp;", "&"):
                h = (h * 31 + ord(ch)) & 0xFFFFFFFF
            return "VST3-%s-%x-%s" % (a["name"], h, a["uniqueId"])
    return None


def scan(app, plugins, names, out):
    home = out / "scan"
    one = Lynx(app, home)
    end, found = time.time() + 300, {}
    while one.call("plugin.scan", status=True)["running"] and time.time() < end:
        time.sleep(1)
    one.call("plugin.scan", folders=[str(plugins)])
    while len(found) < len(names) and time.time() < end:
        time.sleep(2)
        for file in home.rglob("plugins.xml"):
            for n in names:
                if n not in found and (ident := plugin_id(n, file)):
                    found[n] = (ident, file)
    one.end()
    return found


def project(to, ident, name, sep):
    ref = {"id": ident, "name": name, "state": "", "detached": True}
    if sep:
        ref["separateProcess"] = True
    song = {"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "channelGroups": [], "currentPattern": 0,
            "channels": [{"name": name, "instrument": "plugin", "volume": 0.8, "pan": 0.0, "muted": False, "mixer": 0, "plugin": ref}],
            "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [], "playlistTrackColours": [], "playlistTrackGroups": [],
            "mixer": [{"name": "Master" if i == 0 else "Insert %d" % i, "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []} for i in range(5)],
            "mode": "pattern"}
    to.write_text(json.dumps(song), "utf-8")


def case(app, out, name, ident, listed, sep, hands, other):
    tag = re.sub(r"\W+", "-", name) + ("-sep" if sep else "-own")
    home = out / tag
    (home / "LYNX").mkdir(parents=True)
    shutil.copy(listed, home / "LYNX/plugins.xml")
    project(home / "p.lynx", ident, name, sep)
    r = {"case": tag, "work area": work_area()}
    lynx = Lynx(app, home)
    title = name

    def plugin_windows():
        return [x for x in windows(title) if "LYNX SHARE" not in x[2] or x[1] != lynx.p.pid]

    def wait_window(seconds):
        end = time.time() + seconds
        while time.time() < end:
            if plugin_windows():
                return True
            time.sleep(0.3)
        return False
    try:
        time.sleep(3)
        for main in windows("LYNX SHARE")[:1]:  # (a click: Notepad, started before, may hold the front)
            m = main[3]
            hands.click(m[0] + m[2] - 30, m[1] + m[3] - 12)
        hands.tap("escape")
        time.sleep(1)
        lynx.call("ui.open", file=str(home / "p.lynx"))
        time.sleep(4)
        r["main window"] = windows("LYNX SHARE")[0][3] if windows("LYNX SHARE") else None
        for attempt in ("first", "again"):
            try:
                lynx.call("ui.show", panel="channelRack")  # (at 150 % and more the project opened on the Playlist alone)
                time.sleep(1)
                step = lynx.call("ui.find", target="channelRack", cell={"row": 0, "column": 0})
                place = (step.get("control") or {}).get("screen")
            except Exception as e:
                place, r["channel row"] = None, str(e)
            if not isinstance(place, dict):
                r["error"] = "no channel row"
                break
            k = SCALE / 100.0  # (ui.find gives LYNX's logical pixels: LYNX_UI_SCALE scales them onto the screen)
            hands.click(int((place["x"] - 60) * k), int((place["y"] + place["height"] // 2) * k))
            if not wait_window(40):
                r[attempt + ": error"] = "no window"
                shot(out / ("%s-%s-none.png" % (tag, attempt)))
                continue
            time.sleep(2.5)  # (a plug-in may move or size its window after it shows)
            mine = plugin_windows()
            r[attempt + ": windows"] = [[x[2], x[3], "LYNX" if x[1] == lynx.p.pid else "its process"] for x in mine]
            # round 196h: a separate process's window and LYNX's stand-in: is the stand-in in front of it where they overlap?
            child = [x for x in mine if x[1] != lynx.p.pid]
            stand = [x for x in mine if x[1] == lynx.p.pid]
            if child and stand:
                z = z_order()
                cf, sf = child[0][3], stand[0][3]
                overlap = cf[0] < sf[0] + sf[2] and sf[0] < cf[0] + cf[2] and cf[1] < sf[1] + sf[3] and sf[1] < cf[1] + cf[3]
                if child[0][0] in z and stand[0][0] in z:
                    r[attempt + ": stand-in over the window"] = overlap and z.index(stand[0][0]) < z.index(child[0][0])
                wa = work_area()
                r[attempt + ": window on the work area"] = cf[0] >= wa[0] and cf[1] >= wa[1] and cf[0] + cf[2] <= wa[0] + wa[2] and cf[1] + cf[3] <= wa[1] + wa[3]
                shot(out / ("%s-%s.png" % (tag, attempt)))
                # a person clicks LYNX's plug-in window (the stand-in) where the plug-in's window leaves it free
                spots = [(sf[0] + 20, sf[1] + sf[3] - 20), (sf[0] + sf[2] - 20, sf[1] + sf[3] - 20), (sf[0] + 20, sf[1] + 45)]
                free = [q for q in spots if not (cf[0] <= q[0] < cf[0] + cf[2] and cf[1] <= q[1] < cf[1] + cf[3])]
                if free:
                    hands.click(*free[0])
                    time.sleep(1.5)
                    z = z_order()
                    if child[0][0] in z and stand[0][0] in z:
                        r[attempt + ": stand-in over the window after a click on it"] = overlap and z.index(stand[0][0]) < z.index(child[0][0])
                    r[attempt + ": clicked the stand-in at"] = list(free[0])
                    shot(out / ("%s-%s-stand-in-clicked.png" % (tag, attempt)))
            h = mine[0][0]
            frame = rect_of(h)
            hands.click(frame[0] + frame[2] // 2, frame[1] + min(frame[3] // 2, 200))  # (into the plug-in, as before closing it)
            r[attempt + ": front before closing"] = front(lynx.p.pid, other)
            how = ("escape",) if attempt == "first" else ("alt", "f4")
            hands.tap(*how)
            time.sleep(1.2)
            r[attempt + ": closed with"] = "+".join(how)
            r[attempt + ": still open"] = bool(plugin_windows())
            r[attempt + ": front after closing"] = front(lynx.p.pid, other)
            shot(out / ("%s-%s-closed.png" % (tag, attempt)))
            if plugin_windows():  # (not closed: the next try would toggle it shut)
                break
    except Exception as e:
        r["error"] = "%s: %s" % (type(e).__name__, e)
    finally:
        r["exit"] = lynx.end()
    return r


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--app", required=True)
    p.add_argument("--plugins", required=True)
    p.add_argument("--names", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--tag", default="new")
    p.add_argument("--scale", type=int, default=100)  # (LYNX_UI_SCALE)
    a = p.parse_args()
    global SCALE
    SCALE = a.scale
    if not wininput.allowed():
        raise SystemExit("only on a GitHub-hosted machine: it takes the screen and the keyboard")
    out = Path(a.out).resolve() / a.tag
    out.mkdir(parents=True)
    names = [n.strip() for n in a.names.split(",") if n.strip()]
    found = scan(Path(a.app).resolve(), Path(a.plugins).resolve(), names, out)
    notepad = subprocess.Popen(["notepad.exe"])  # (the other program, behind LYNX)
    time.sleep(2)
    hands, all_ = Hands(), [{"scan found": sorted(found), "screen": [user.GetSystemMetrics(0), user.GetSystemMetrics(1)]}]
    try:
        for name in names:
            if name not in found:
                all_.append({"case": name, "error": "not found by the scan"})
                continue
            for sep in (False, True):
                r = case(Path(a.app).resolve(), out, name, found[name][0], found[name][1], sep, hands, notepad.pid)
                all_.append(r)
                print("==", a.tag, r["case"])
                for k, v in r.items():
                    print("  %-28s %s" % (k, json.dumps(v)))
                sys.stdout.flush()
                (out.parent / (a.tag + ".json")).write_text(json.dumps(all_, indent=1), "utf-8")
    finally:
        notepad.kill()
    (out.parent / (a.tag + ".json")).write_text(json.dumps(all_, indent=1), "utf-8")


main()
