#!/usr/bin/env python3
"""Which keys come back from a plug-in's window (discussion #345, round 192a): LYNX.exe, a real plug-in and real key presses.

  hostkeys192a.py --app LYNX.exe --plugins <folder with "LYNX Keys *.vst3"> --out <folder> [--tag old] [--only sep-Leaves,...]

The test plug-ins (tools/testplugin/keys) use every key, use none, or have a text field with the focus, and write down what reaches
them. Each runs in LYNX's own process and in one of its own; the keys come from SendInput, as a keyboard's do, and what LYNX did is
read through --demo's Remote Control. Only on GitHub's own machines: it takes the screen and the keyboard (tools/wininput.py).
Writes <out>/<tag>.json and prints one line per question. It judges nothing: tests/round/hostkeys192a.ps1 does.
"""
import argparse, ctypes as c, json, os, re, shutil, subprocess, sys, time
from ctypes import wintypes as w
from pathlib import Path
here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "examples")]
from remote_control import Client  # noqa: E402
import wininput  # noqa: E402

user = c.WinDLL("user32", use_last_error=True)
VK = dict(space=0x20, z=0x5A, x=0x58, f9=0x78, escape=0x1B, ctrl=0x11, a=0x41, b=0x42, l=0x4C, r=0x52)


class Lynx:
    def __init__(self, app, home, args, log):
        self.home = home
        home.mkdir(parents=True, exist_ok=True)
        (home / "LYNX").mkdir(exist_ok=True)  # (the first start's welcome page lies over everything)
        for name, text in {"setup-done.txt": "1", "language.txt": "en", "onboarding.txt": "choice=fl\npending=0\nnext3Hidden=1\nticked=0\ntipsOff=1\ntipsSeen=0\nhintsOff=1\n"}.items():
            (home / "LYNX" / name).write_text(text, "utf-8")
        disc = home / "control/connection.json"
        env = dict(os.environ, LYNX_OFFLINE="1", LYNX_NO_FL="1", LYNX_PROFILE_DIR=str(home), LYNX_CONTROL_ENABLED="1", LYNX_CONTROL_DISCOVERY=str(disc),
                   LYNX_KEYS_LOG=str(log), LYNX_KEYS_RUN=home.name)
        if os.environ.get("HOSTKEYS_TRACE") == "1":  # (round 196h: LYNX's own trace of its key decisions; test mode, so not for the rows)
            env.update(LYNX_TEST_MODE="1", LYNX_KEYS_TRACE=str(home / "keys-trace.txt"))
        self.p = subprocess.Popen([str(app), "--demo"] + [str(a) for a in args], env=env, cwd=str(home))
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

    def playing(self):
        return bool(self.call("status")["playing"])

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


def windows(part):
    """Visible top-level windows whose title holds `part`: (handle, process, title, client rectangle on the screen)."""
    found = []

    @c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def each(h, _):
        t = c.create_unicode_buffer(300)
        user.GetWindowTextW(h, t, 300)
        if user.IsWindowVisible(h) and part in t.value:
            pid, r, p = w.DWORD(), w.RECT(), w.POINT(0, 0)
            user.GetWindowThreadProcessId(h, c.byref(pid))
            user.GetClientRect(h, c.byref(r))
            user.ClientToScreen(h, c.byref(p))
            found.append((h, pid.value, t.value, (p.x, p.y, r.right, r.bottom)))
        return True
    user.EnumWindows(each, 0)
    return found


def views(h):
    """Every visible native window inside h, the deepest last: (class, rectangle)."""
    found = []

    @c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def each(k, _):
        t, r = c.create_unicode_buffer(100), w.RECT()
        user.GetClassNameW(k, t, 100)
        user.GetWindowRect(k, c.byref(r))
        if user.IsWindowVisible(k):
            found.append((t.value, (r.left, r.top, r.right - r.left, r.bottom - r.top)))
        return True
    user.EnumChildWindows(h, each, 0)
    return found


class GuiThread(c.Structure):
    _fields_ = [("size", w.DWORD), ("flags", w.DWORD), ("active", w.HWND), ("focus", w.HWND), ("capture", w.HWND), ("menu", w.HWND), ("move", w.HWND), ("caret", w.HWND), ("rect", w.RECT)]


def keyboard(lynx_pid=None):
    """Who has the keyboard: the title of the window in front, and the class and top-level title of the one with the focus;
    round 196h: also the front window's handle, class and process (LYNX, its plug-in process or another)."""
    text, i = c.create_unicode_buffer(300), GuiThread(size=c.sizeof(GuiThread))
    user.GetForegroundWindow.restype = w.HWND
    front = user.GetForegroundWindow()
    user.GetWindowTextW(front, text, 300)
    got = [text.value]
    if user.GetGUIThreadInfo(0, c.byref(i)) and i.focus:
        user.GetClassNameW(i.focus, text, 300)
        got.append(text.value)
        user.GetAncestor.restype = w.HWND
        user.GetWindowTextW(w.HWND(user.GetAncestor(w.HWND(i.focus), 2)), text, 300)
        got.append(text.value)
    if lynx_pid is not None:
        pid = w.DWORD()
        user.GetWindowThreadProcessId(front, c.byref(pid))
        user.GetClassNameW(front, text, 300)
        got.append({"front": "%#x" % (front or 0), "class": text.value,
                    "process": "none" if not front else "LYNX" if pid.value == lynx_pid else "pid %d" % pid.value, "caret": bool(i.caret)})
    return got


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


def scan(app, plugins, out, log):
    """A profile that knows the test plug-ins, and what LYNX calls each of them."""
    home = out / "scan"
    one = Lynx(app, home, [], log)
    found, end = {}, time.time() + 180
    while one.call("plugin.scan", status=True)["running"] and time.time() < end:  # (the one a new profile starts with)
        time.sleep(1)
    one.call("plugin.scan", folders=[str(plugins)])
    want = len(list(Path(plugins).glob("LYNX Keys *.vst3"))) or 3
    while len(found) < want and time.time() < end:
        time.sleep(1)
        for file in home.rglob("plugins.xml"):
            for m in re.finditer(r"<PLUGIN\b.*?/>", file.read_text("utf-8", "replace"), re.S):
                a = dict(re.findall(r'(\w+)="([^"]*)"', m[0]))
                if a.get("name", "").startswith("LYNX Keys "):
                    h = 0
                    for ch in a["file"].replace("&amp;", "&"):
                        h = (h * 31 + ord(ch)) & 0xFFFFFFFF
                    found[a["name"].split()[-1]] = ("VST3-%s-%x-%s" % (a["name"], h, a["uniqueId"]), file)
    one.end()
    if len(found) < min(want, 3):
        raise SystemExit("the scan found only %s" % sorted(found))
    return found


def project(to, ident, kind, sep, first, boxoff=False):
    ref = {"id": ident, "name": "LYNX Keys " + kind, "state": "", "detached": True}
    if sep:
        ref["separateProcess"] = True
    if first:
        ref["hostKeysFirst"] = True
    if boxoff:  # (round 196h: the wrapper's box "Allow LYNX to process keyboard presses..." off; an older LYNX ignores it)
        ref["leftKeysToHost"] = False
    song = {"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "channelGroups": [], "currentPattern": 0,
            "channels": [{"name": "LYNX Keys", "instrument": "plugin", "volume": 0.8, "pan": 0.0, "muted": False, "mixer": 0, "plugin": ref}],
            "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [], "playlistTrackColours": [], "playlistTrackGroups": [],
            "mixer": [{"name": "Master" if i == 0 else "Insert %d" % i, "volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []} for i in range(5)],
            "mode": "pattern"}
    to.write_text(json.dumps(song), "utf-8")


def case_name(kind, sep, first, boxoff=False):
    return ("sep" if sep else "own") + "-" + kind + ("-lynxfirst" if first else "") + ("-boxoff" if boxoff else "")


def case(app, known, out, log, kind, sep, first, hands, boxoff=False):
    name = case_name(kind, sep, first, boxoff)
    home = out / name
    ident, listed = known[kind]
    (home / "LYNX").mkdir(parents=True)
    shutil.copy(listed, home / "LYNX/plugins.xml")
    project(home / "keys.lynx", ident, kind, sep, first, boxoff)
    r = {"case": name}
    lynx = Lynx(app, home, [], log)
    seen = lambda: [l.split(" ", 2)[2] for l in (log.read_text("utf-8").splitlines() if log.exists() else []) if l.split(" ", 2)[1] == name]  # noqa: E731
    try:
        time.sleep(3)
        for main in windows("LYNX SHARE")[:1]:
            user.SetForegroundWindow(main[0])
        hands.tap("escape")  # (the start page)
        time.sleep(1)
        r["opened"] = lynx.call("ui.open", file=str(home / "keys.lynx"))  # (--demo starts with its own song)
        time.sleep(4)
        m = windows("LYNX SHARE")[0][3]
        hands.click(m[0] + m[2] - 30, m[1] + m[3] - 12)  # (as a person would: LYNX is in front, then the plug-in's window opens)
        r["before it opens"] = keyboard(lynx.p.pid)

        def wait_window(seconds):
            end, mine = time.time() + seconds, []
            while time.time() < end:
                mine = windows("LYNX Keys")
                if mine and any("focus" not in v[0] and v[1][2] >= 300 for v in views(mine[0][0])):
                    return mine
                time.sleep(0.3)
            return mine
        # round 196h: opened as a person does, a real click on the channel's button in the Channel rack (a double-click is
        # two clicks there, as in FL: open, close). The remote opening only when no button is found.
        # (the button: left of the row's first step; steps start 25 px after its right edge, ChannelRackComponent::stepBounds)
        try:
            lynx.call("ui.show", panel="channelRack")  # (the project opens on the Playlist: the rack shown, as a person would with F6)
            time.sleep(1)
            step = lynx.call("ui.find", target="channelRack", cell={"row": 0, "column": 0})
        except Exception as e:
            step, r["channel row"] = None, str(e)
        place = (step.get("control") or {}).get("screen") if isinstance(step, dict) else None
        if isinstance(place, dict):
            hands.click(place["x"] - 60, place["y"] + place["height"] // 2)
            r["opened by"] = "a click on the channel button"
            wait_window(25)
        if not windows("LYNX Keys"):
            r["editor"] = lynx.call("ui.editor", channel=0)
            r["opened by"] = "remote (ui.editor)" + (": the click opened nothing" if isinstance(place, dict) else ": no channel row found")
            wait_window(40)
        time.sleep(1.5)
        mine = windows("LYNX Keys")
        r["windows"] = [x[2:] + ("LYNX" if x[1] == lynx.p.pid else "its process",) for x in windows("LYNX Keys")]
        if not mine:
            r["error"] = "no window"
            r["titles"] = [x[2:] for x in windows("") if x[2]]
            shot(out / (name + ".png"))
            return r
        h = mine[0][0]
        inner = [v for v in views(h) if 330 <= v[1][2] <= 400 and 180 <= v[1][3] <= 230] or [("", mine[0][3])]
        r["views"] = views(h)
        ox, oy, _, high = inner[-1][1]
        focus = lambda: hands.click(ox + 180, oy + 74 if kind == "Field" else oy + 150)  # noqa: E731

        def ask(what, do, wait=0.7):
            """Does it, and says whether LYNX plays afterwards, what the plug-in saw, and where the focus was."""
            if lynx.playing():
                lynx.call("transport.stop")
                time.sleep(0.2)
            before = len(seen())
            extra = do()
            time.sleep(wait)
            r[what] = {"plays": lynx.playing(), "plugin": seen()[before:]}
            if extra is not None:
                r[what]["more"] = extra
            if lynx.playing():
                lynx.call("transport.stop")

        def held():
            """1.5 s with the repeats a keyboard sends: how often playback changed meanwhile."""
            hands.key("space")
            states, end = [lynx.playing()], time.time() + 1.5
            while time.time() < end:
                hands.key("space")
                now = lynx.playing()
                if now != states[-1]:
                    states.append(now)
                time.sleep(0.03)
            hands.key("space", True)
            return states
        shot(out / (name + "-opened.png"))
        if kind == "Faults":  # (round 196h: its popup faults on a hit test from outside; LYNX must live and leave Space to it)
            focus()
            hands.click(ox + 230, oy + 22)
            time.sleep(1)
            shot(out / (name + "-popup.png"))
            r["popup opened"] = any("popup opens" in l for l in seen())
            try:
                ask("popup open: space", lambda: hands.tap("space"))
            except Exception as e:
                r["error"] = "%s: %s" % (type(e).__name__, e)
            time.sleep(1)
            r["LYNX alive"] = lynx.p.poll() is None
            r["popup faulted"] = any("faulting" in l for l in seen())
            return r
        r["opened, not clicked"] = keyboard(lynx.p.pid)
        ask("not clicked: space", lambda: hands.tap("space"))
        focus()
        r["clicked"] = keyboard(lynx.p.pid)
        if a_short:
            return r
        shot(out / (name + ".png"))
        ask("space", lambda: hands.tap("space"))
        ask("space twice", lambda: [hands.tap("space"), time.sleep(0.5), r.update(between=lynx.playing()), hands.tap("space")] and None)
        ask("space held", held)
        ask("ctrl space", lambda: hands.tap("ctrl", "space"))

        def letter():  # held, the focus goes to LYNX's main window, then released: the note must end
            hands.key("z")
            time.sleep(0.4)
            m = lynx.call("ui.window")["screen"]
            hands.click(m["x"] + m["width"] - 30, m["y"] + m["height"] - 12) if isinstance(m, dict) else None
            time.sleep(0.3)
            hands.key("z", True)
            time.sleep(0.4)
            user.SetForegroundWindow(h)
            focus()
        ask("z", lambda: hands.tap("z"))
        ask("z held, focus moves", letter)
        mixer = lambda: bool(lynx.call("ui.find", target="mixer.strips").get("found"))  # noqa: E731
        was = mixer()
        ask("f9", lambda: hands.tap("f9"))
        r["f9 changed the mixer"] = mixer() != was
        focus()
        # round 196h: the mouse rests on the plug-in's Box button until its tooltip shows (a window of the plug-in's own), then Space
        before_tip = {x[0] for x in windows("")}
        hands.d.move(ox + 140, oy + 22)
        time.sleep(1.8)
        r["tooltip windows"] = [x[2:] for x in windows("") if x[0] not in before_tip]
        shot(out / (name + "-tooltip.png"))
        ask("tooltip shown: space", lambda: hands.tap("space"))
        hands.d.move(ox + 180, oy + 150)
        time.sleep(0.5)
        if kind == "Field":
            ask("typed: a, space, b", lambda: [hands.tap(k) for k in ("a", "space", "b")] and None)
        for what, x in (("menu", 50), ("box", 140)):
            before = len(seen())
            hands.click(ox + x, oy + 22)
            time.sleep(0.8)
            shot(out / (name + "-" + what + ".png"))
            r[what + " opened"] = any(what + " opens" in s for s in seen()[before:])
            ask(what + " open: space", lambda: hands.tap("space"))
            if not any(what + " closes" in s for s in seen()[before:]):  # (Esc with nothing open closes the plug-in's window)
                hands.tap("escape")
                time.sleep(0.5)
            r[what + " closed"] = any(what + " closes" in s for s in seen()[before:])
        main_ = windows("LYNX SHARE")[0]
        hands.click(main_[3][0] + main_[3][2] - 30, main_[3][1] + main_[3][3] - 12)
        ask("LYNX's own window: space held", held)
        user.SetForegroundWindow(h)
        r["windows at the end"] = [x[2] for x in windows("LYNX Keys")]
        if any(x[0] == h for x in windows("LYNX Keys")):
            focus()
            ask("escape", lambda: hands.tap("escape"))
            r["escape closed it"] = not any(x[0] == h for x in windows("LYNX Keys"))
    except Exception as e:
        r["error"] = "%s: %s" % (type(e).__name__, e)
    finally:
        r["exit"] = lynx.end()
    return r


a_short = False


def main():
    global a_short
    p = argparse.ArgumentParser()
    p.add_argument("--app", required=True)
    p.add_argument("--plugins", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--tag", default="new")
    p.add_argument("--only", default="")
    p.add_argument("--short", action="store_true")
    a = p.parse_args()
    a_short = a.short
    if not wininput.allowed():
        raise SystemExit("only on a GitHub-hosted machine: it takes the screen and the keyboard")
    out = Path(a.out).resolve() / a.tag
    out.mkdir(parents=True)
    log = out / "plugin.log"
    known = scan(Path(a.app).resolve(), Path(a.plugins).resolve(), out, log)
    hands, all_ = Hands(), []
    # round 196h: + a plug-in that uses Space with LYNX first (the red line of discussion #345), and the wrapper's box off
    for sep in (False, True):
        for kind, first, boxoff in (("Leaves", False, False), ("Uses", False, False), ("Field", False, False), ("Field", True, False),
                                    ("Leaves", True, False), ("Uses", True, False), ("Leaves", False, True), ("Faults", True, False)):
            if kind == "Faults" and (sep or kind not in known):  # (LYNX's own process only, and only where the plug-in was built)
                continue
            name = case_name(kind, sep, first, boxoff)
            if a.only and name not in a.only.split(","):
                continue
            r = case(Path(a.app).resolve(), known, out, log, kind, sep, first, hands, boxoff)
            all_.append(r)
            print("==", a.tag, name)
            for k, v in r.items():
                if k not in ("case", "views"):
                    print("  %-22s %s" % (k, json.dumps(v)))
            sys.stdout.flush()
            (out.parent / (a.tag + ".json")).write_text(json.dumps(all_, indent=1), "utf-8")


main()
