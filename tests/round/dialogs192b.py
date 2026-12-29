#!/usr/bin/env python3
"""Round 192b: does a file dialog stay in front of the LYNX window it was opened from, and can it be used? Seen from outside, with real
mouse and keys, so it runs on any build, the released ones too.

  python dialogs192b.py <repo> <LYNX> <out folder> <label> [--cases export,main,...] [--report-only]

Cases: export, main, settings, channel (a device window of LYNX's own, the Scratcher), plugin, browser (the window the dialog is opened
from); two (Linux: Settings' dialog is open and Ctrl+O in the main window opens another one, after it has come up and at once: zenity does
not block LYNX), overwrite (the dialog's own "replace it?" box),
ontop (the dialog's window is "always on top"), under (another LYNX window that is "always on top" lies there), closes (the window
goes while its dialog is up), again (and another window opens the next dialog soon after, eight times), run (LYNX plays and paints meanwhile), quit (LYNX ends with a dialog open; the last one),
escape (LYNX's own dialog: Escape with its path list, its New Folder box, its name field and its file list), escapes (not by default:
Escape 20 times each, held for 80 ms and only tapped, from the name field and from the file list),
typed (not by default: the Export dialog comes up and a name is typed at once, without a click into it, then Return: the file has to
be there under that name, five times; and Escape right after the dialog came up, five times),
path (not by default: LYNX's Save as window of a project never saved: whole paths typed as the name, one that can't be, "AC/DC", and one without a folder of its own),
places (not by default: the file dialogs of "Save as..." and "Save a copy for an older LYNX...": whole paths, and "Song" typed next to a Song.lynx),
endings (not by default: a preset, a pattern as MIDI, a theme and the audio editor's sample, each named without its ending next to a file that has it),
keys (not by default: which shortcuts work in a LYNX that has just started),
several (not by default: the dialog that opens several files: names, paths and folders typed, and two files chosen in the list),
monitor (not by default: two screens of 1920 side by side, the window is on the right one).

Windows: only on a GitHub-hosted runner (tools/wininput.py refuses elsewhere). Linux: on $DISPLAY (Xvfb with a window manager), needs
xdotool, xprop, xwininfo and ImageMagick's import; LYNX_FILE_DIALOG=builtin / native picks the dialog.

For each case: LYNX opens the dialog, the dialog is put over a part of the window it came from, that window is clicked, and the
windows' order is read again (a picture of the whole screen before and after). Dialogs are opened and windows closed with the mouse and the
keyboard: buttons, menu items, Ctrl+O, the X in the title bar. Then the dialog is cancelled, opened again and, in the
export case, a file is named and saved."""
import hashlib, json, os, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
cases = sys.argv[sys.argv.index("--cases") + 1].split(",") if "--cases" in sys.argv else ["export", "main", "settings", "two", "channel", "plugin", "browser",
                                                                                              "escape", "overwrite", "ontop", "under", "closes", "again", "run", "quit"]
report_only = "--report-only" in sys.argv
WIN = os.name == "nt"
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out)] + (["--windows"] if WIN else ["--display", os.environ["DISPLAY"]])
import ui_monkey  # noqa: E402

os.environ["LYNX_DOCKED_PLUGINS"] = "0"
if "run" in cases:  # (LYNX's silent test device "Answers", which plays in real time: the runners have no sound card)
    os.environ.update(LYNX_TEST_MODE="1", LYNX_TEST_DEVICE_HANG="1")
out.mkdir(parents=True, exist_ok=True)
pictures = out / "pictures"
pictures.mkdir(exist_ok=True)
ours = {"title": None}

if WIN:
    import ctypes as c
    import ctypes.wintypes as w
    import wininput
    u = c.WinDLL("user32", use_last_error=True)
    u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
    u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
    Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    for f, args, res in (("EnumWindows", [Enum, w.LPARAM], w.BOOL), ("GetWindow", [w.HWND, w.UINT], w.HWND), ("WindowFromPoint", [w.POINT], w.HWND),
                         ("GetAncestor", [w.HWND, w.UINT], w.HWND), ("GetForegroundWindow", [], w.HWND), ("IsWindowEnabled", [w.HWND], w.BOOL),
                         ("GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int), ("GetClassNameW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                         ("GetWindowRect", [w.HWND, c.POINTER(w.RECT)], w.BOOL), ("IsWindowVisible", [w.HWND], w.BOOL),
                         ("GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD), ("PostMessageW", [w.HWND, w.UINT, w.WPARAM, w.LPARAM], w.BOOL),
                         ("SetWindowPos", [w.HWND, w.HWND, c.c_int, c.c_int, c.c_int, c.c_int, w.UINT], w.BOOL),
                         ("GetWindowDC", [w.HWND], w.HDC), ("ReleaseDC", [w.HWND, w.HDC], c.c_int)):
        getattr(u, f).argtypes, getattr(u, f).restype = args, res


class Lynx(ui_monkey.Monkey):
    """LYNX as a user runs it (Windows: on the runner's own desktop, not the monkey's hidden one)."""

    def start(self, project):
        if not WIN:
            return super().start(project)
        self.stdout = open(self.out / "lynx.out", "ab")
        self.proc = subprocess.Popen([app, "--demo"], env=self.env(), stdin=subprocess.DEVNULL, stdout=self.stdout, stderr=subprocess.STDOUT, cwd=str(self.out))
        disc, end = self.profile / "control/connection.json", time.time() + 120
        while time.time() < end and self.proc.poll() is None:
            if disc.exists():
                try:
                    self.client = ui_monkey.Client(disc)
                    self.call("ui.window", timeout_ok=True)
                    self.input = wininput.Driver("Default")
                    return True
                except Exception:
                    pass
            time.sleep(0.5)
        return False


def sh(*a):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=20).stdout


def windows():
    """The visible top-level windows of LYNX and of its file dialog, front one first: [{id, title, rect, owner, class, enabled}]."""
    found = []
    if WIN:
        def one(h, _):
            pid, r = w.DWORD(), w.RECT()
            u.GetWindowThreadProcessId(h, c.byref(pid))
            if pid.value == m.proc.pid and u.IsWindowVisible(h):
                t, k = c.create_unicode_buffer(200), c.create_unicode_buffer(80)
                u.GetWindowTextW(h, t, 200), u.GetClassNameW(h, k, 80), u.GetWindowRect(h, c.byref(r))
                if r.right - r.left > 1 and r.bottom - r.top > 1:
                    found.append({"id": h, "title": t.value, "rect": [r.left, r.top, r.right, r.bottom], "owner": u.GetWindow(h, 4) or 0,
                                  "class": k.value, "enabled": bool(u.IsWindowEnabled(h))})
            return True
        u.EnumWindows(Enum(one), 0)
        return found
    ids = [x.strip() for x in sh("xprop", "-root", "_NET_CLIENT_LIST_STACKING").partition("#")[2].split(",") if x.strip().startswith("0x")]
    for i in reversed(ids):
        p = sh("xprop", "-id", i, "WM_CLASS", "_NET_WM_NAME", "WM_NAME", "WM_TRANSIENT_FOR", "_NET_WM_STATE")
        g = dict(x.strip().split(":", 1) for x in sh("xwininfo", "-id", i).splitlines() if x.strip().startswith(("Absolute", "Width", "Height")))
        if len(g) < 4 or "_NET_WM_STATE_HIDDEN" in p:
            continue
        def field(name, p=p):
            line = next((x for x in p.splitlines() if x.startswith(name) and ("=" in x or "#" in x)), "")
            return line.replace("window id #", "=").partition("=")[2].strip().strip('"')
        x, y = int(g["Absolute upper-left X"]), int(g["Absolute upper-left Y"])
        found.append({"id": int(i, 16), "title": field("_NET_WM_NAME") or field("WM_NAME"), "class": field("WM_CLASS"),
                      "rect": [x, y, x + int(g["Width"]), y + int(g["Height"])], "owner": int(field("WM_TRANSIENT_FOR") or "0", 16), "enabled": True})
    return found


def front():
    if WIN:
        return u.GetForegroundWindow() or 0
    v = sh("xprop", "-root", "_NET_ACTIVE_WINDOW").partition("#")[2].split(",")[0].strip()
    return int(v, 16) if v.startswith("0x") else 0


def inside(p, r):
    return r[0] <= p[0] < r[2] and r[1] <= p[1] < r[3]


def shown(win):
    """The share of the window's own area that nothing covers, in percent (a grid of points)."""
    r, hit, n = win["rect"], 0, 0
    order = windows()
    for a in range(1, 20):
        for b in range(1, 20):
            p = (r[0] + (r[2] - r[0]) * a // 20, r[1] + (r[3] - r[1]) * b // 20)
            n += 1
            if WIN:
                hit += u.GetAncestor(u.WindowFromPoint(w.POINT(*p)), 2) == win["id"]
            else:
                hit += next((x["id"] for x in order if inside(p, x["rect"])), 0) == win["id"]
    return round(100 * hit / n)


def move(win, x, y):
    if WIN:
        u.SetWindowPos(win["id"], None, x, y, 0, 0, 0x1 | 0x4 | 0x10)
    else:
        sh("xdotool", "windowmove", win["id"], x, y)
    time.sleep(0.6)


def close_window(win):
    """a real click on the X in the window's title bar, as the window manager draws it (openbox, KWin, Windows: top right)"""
    x, y = win["rect"][2], win["rect"][1]
    if WIN:
        click(x - 24, y + 14)
    else:
        top = frame_top(win)
        if top > 0:
            click(x - top // 2, y - top // 2)
        else:  # (a window manager that draws no title bars: its own key)
            sh("xdotool", "windowactivate", "--sync", win["id"])
            key("alt+F4")


def frame_top(win):
    """X11: how high the window manager's title bar is"""
    extents = [int(v) for v in sh("xprop", "-id", win["id"], "_NET_FRAME_EXTENTS").partition("=")[2].split(",") if v.strip().isdigit()]
    return extents[2] if len(extents) == 4 else 20


def picture(name):
    f = pictures / f"{label}-{name}.png"
    if WIN:
        sh("powershell", "-NoProfile", "-Command", "Add-Type -AssemblyName System.Windows.Forms,System.Drawing; $b=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds;"
           f"$i=New-Object System.Drawing.Bitmap $b.Width,$b.Height; [System.Drawing.Graphics]::FromImage($i).CopyFromScreen(0,0,0,0,$i.Size); $i.Save('{f}')")
    else:
        sh("import", "-window", "root", f)


def click(x, y):
    m.xdo("mousemove", x, y)
    time.sleep(0.1)
    m.xdo("click", 1)
    time.sleep(0.8)


def key(k):
    """pressed as a hand does: JUCE's button shortcuts look whether the key is down, and on Windows JUCE asks for Ctrl, Shift and Alt when it comes to the
    key, not when it was pressed (round 193c's key log): they are down 0.12 s before it and 0.25 s after it"""
    *held, last = k.split("+")
    if WIN:  # (tools/wininput.py: the same, with the scan codes: without them LYNX's window gets a letter it can't name)
        m.input.press(*held, last)
        time.sleep(0.5)
        return
    for x in held:
        m.xdo("keydown", x)
    time.sleep(0.12 if held else 0)
    m.xdo("keydown", last)
    time.sleep(0.08)
    m.xdo("keyup", last)
    time.sleep(0.25 if held else 0)
    for x in reversed(held):
        m.xdo("keyup", x)
    time.sleep(0.5)


def type_text(text):
    if not WIN:
        subprocess.run(["xdotool", "type", "--delay", "15", text], timeout=60)
        return
    for ch in text:
        for flags in (0x4, 0x4 | 0x2):  # KEYEVENTF_UNICODE, + KEYUP
            i = wininput.INPUT(type=1)
            i.u.ki = wininput.KEYBDINPUT(0, ord(ch), flags, 0, 0)
            m.input._send(i)
        time.sleep(0.015)


def built_in(d):
    """JUCE's own dialog, not the system's or zenity's / kdialog's"""
    return "juce" in d["class"].lower() if WIN else not any(x in d["class"].lower() for x in ("zenity", "kdialog"))


def cancel(d):
    """a real click on Cancel (the built-in dialog's; the others are brought to the front and get Escape)"""
    q = (get(d) or d)["rect"]
    if built_in(d):
        click(q[2] - 125, q[3] - 24)
    elif WIN:
        u.PostMessageW(d["id"], 0x10, 0, 0)
    else:
        sh("xdotool", "windowactivate", "--sync", d["id"])
        key("Escape")
    time.sleep(1.0)
    return get(d) is None


DIALOGS = set()  # every file dialog the cases have opened
opened = []  # their titles: a case names the ones it had (a question box is no file dialog)


def new_dialog(before):
    d = new_window(before, 45 if os.environ.get("LYNX_FILE_DIALOG") == "native" and not WIN else 12)  # (zenity takes its time on a fresh machine)
    if d is not None:
        DIALOGS.add(d["id"])
        opened.append(d["title"])
    return d


def new_window(before, wait=12, title=None):
    end = time.time() + wait
    while time.time() < end:
        for x in windows():
            if x["id"] not in before and x["title"] and x["title"] != "menu" and (title is None or title.lower() in x["title"].lower()):
                time.sleep(1.0)  # (it has come up and taken its size)
                if (there := get(x)) is not None:  # (a window may be made anew while it comes up: look again)
                    return there
                break
        time.sleep(0.2)
    return None


def get(win):
    return next((x for x in windows() if x["id"] == win["id"]), None)


def main_window():
    here = windows()  # (by its name: zenity's Open dialog can be the larger one)
    return max([x for x in here if "LYNX SHARE" in x["title"] and x["id"] not in DIALOGS] or here, key=lambda x: (x["rect"][2] - x["rect"][0]) * (x["rect"][3] - x["rect"][1]))


def press_text(target):
    """a real click on the control the interface finds by its text or ID"""
    r = m.call("ui.find", {"target": target})
    if not isinstance(r, dict) or not r.get("found"):
        return f"no {target}: {json.dumps(r)[:200]}"
    s, k = r["control"]["screen"], (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    click(int((s["x"] + s["width"] / 2) * k), int((s["y"] + s["height"] / 2) * k))
    return ""


# case -> (opens the window the dialog belongs to and returns it, opens the dialog)
def open_export():
    before = {x["id"] for x in windows()}
    r = m.call("ui.export", {"format": "wav"})
    x = new_window(before)
    return x, "" if x else f"no Export window: {json.dumps(r)[:200]}"


def open_main():
    return main_window(), ""


def dialog_export():
    return press_text("text:Export...")


def dialog_main():  # (only while the project is unchanged: else a question box comes first)
    click(*quiet_place(main_window()))
    key("ctrl+o")
    return ""


def keys_to_lynx():
    """a click on the Playlist's title: LYNX's main window has the keyboard, not only the window manager's focus"""
    c = (m.call("ui.find", {"target": "panelmenu:playlist"}) or {}).get("control")
    if not c:
        return click(*quiet_place(main_window()))
    s, k = c["screen"], (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    click(int((s["x"] + s["width"] / 2 + 45) * k), int((s["y"] + s["height"] / 2) * k))


def quiet_place(main):
    """a free point in the main window's title bar: a click there only makes it the window in use"""
    a, order = main["rect"], windows()
    top = 0 if WIN else frame_top(main)
    y, middle = a[1] + 14 if WIN else a[1] - top // 2, (a[0] + a[2]) // 2
    free = [x for x in range(a[0] + 60, a[2] - 160, 10) if not any(w["id"] != main["id"] and inside((x, y), [w["rect"][0], w["rect"][1] - top, *w["rect"][2:]]) for w in order)]
    return min(free, key=lambda x: abs(x - middle), default=middle), y


def failed(r):
    return json.dumps(r)[:200] if isinstance(r, dict) and (r.get("error") or r.get("oserror")) else ""


def open_settings():
    before = {x["id"] for x in windows()}
    x = next((y for y in windows() if y["title"] == "Settings"), None)  # (still there after a case that stopped)
    if x is None:
        r = m.call("ui.action", {"id": "view.settings"})
        x = new_window(before)
    if x is None:
        return None, f"no Settings window: {json.dumps(r)[:200]}"
    return x, files_page()


def files_page():
    for _ in range(3):  # (the page may take a moment to be built)
        if why := press_text("text:Files"):
            return why
        time.sleep(0.5)
        if (m.call("ui.find", {"target": "text:Browse..."}) or {}).get("found"):
            return ""
    return "no Browse button on the Files page"


def dialog_settings():
    return press_text("text:Browse...")


def edit(op, args):
    """an editing call of the control interface, bound to the project as it is now"""
    x = m.call("session.inspect")
    return m.call(op, {**args, "expectedProjectId": x["project"]["id"], "expectedEpoch": x["controlEpoch"], "expectedRevision": x["revision"]})


made = {}


LOAD = "text:Load sample..."


def open_channel():  # one of LYNX's own device windows, floating (LYNX_DOCKED_PLUGINS=0): the Scratcher, whose button opens a dialog
    if "device" not in made:
        found = [x for x in (m.call("effect.catalog", {"query": "Scratcher"}) or {}).get("effects", []) if x["type"] == "native"]
        if not found:
            return None, "no Scratcher in the effect list"
        r = edit("effect.load", {"mixerIndex": 2, "effectId": found[0]["effectId"]})
        if not r.get("loaded"):
            return None, f"the Scratcher was not loaded: {json.dumps(r)[:200]}"
        made["device"] = True
    there = next((x for x in windows() if "scratcher" in x["title"].lower()), None)
    if there is None:
        r = m.call("ui.editor", {"insert": 2, "slot": 0})
        there = new_window(set(), 8, "scratcher")
        if there is None:
            return None, f"no Scratcher window: {json.dumps(r)[:200]}"
    bring_up(there)
    return there, "" if (m.call("ui.find", {"target": LOAD}) or {}).get("found") else "no Load button in the Scratcher's window"


def bring_up(win):
    """the window in front, as the task bar does it (another one may lie on it)"""
    if not WIN and front() != win["id"]:
        sh("xdotool", "windowactivate", "--sync", win["id"])
        time.sleep(0.5)


def open_plugin():  # a hosted plugin's window (LYNX_DLG_PLUGINS: a folder with "LYNX Test Gain.clap")
    folder = os.environ.get("LYNX_DLG_PLUGINS", "")
    if not folder:
        return None, "no plugin folder given"
    if "plugin" not in made:
        end, found, asked = time.time() + 90, [], 0
        while time.time() < end and not found:
            if time.time() - asked > 20:  # (again: LYNX's own scan at its first start may still have been running)
                m.call("plugin.scan", {"folders": [str(Path(folder).resolve())]})
                asked = time.time()
            time.sleep(1)
            found = [x for x in (m.call("effect.catalog", {"query": "LYNX Test Gain"}) or {}).get("effects", []) if x["type"] == "hosted"]
        if not found:
            return None, "the test plugin was not found by the scan"
        r = edit("effect.load", {"mixerIndex": 1, "effectId": found[0]["effectId"]})
        if not r.get("loaded"):
            return None, f"the test plugin was not loaded: {json.dumps(r)[:200]}"
        made["plugin"] = True
    there = next((x for x in windows() if "test gain" in x["title"].lower()), None)
    if there is None:
        r = m.call("ui.editor", {"insert": 1, "slot": 0})
        there = new_window(set(), 10, "test gain")
        if there is None:
            picture("no-plugin-window")
            return None, f"no plugin window among {[(x['title'], x['class'], x['rect']) for x in windows()]}: {json.dumps(r)[:200]}"
    bring_up(there)
    return there, ""


def dialog_plugin(entry="menu:Load preset file..."):  # the preset name in the title strip opens the preset menu
    r = next(x for x in windows() if "test gain" in x["title"].lower())["rect"]
    for y in ((46, 58, 70) if WIN else (14, 40)):  # (Windows: below the title bar, whose buttons a click would press)
        for k in range(12, 2, -1):
            click(r[0] + (r[2] - r[0]) * k // 14, r[1] + y)
            if (m.call("ui.find", {"target": entry}) or {}).get("found"):
                return press_text(entry)
            if menus():
                key("Escape")
            if not any("test gain" in x["title"].lower() for x in windows()):
                return "the plugin's window closed while its preset menu was looked for"
    picture("no-preset-menu")
    return "no preset menu in the plugin's window"


def dialog_channel():
    return press_text(LOAD)


def dialog_browser():
    return press_text("panelmenu:browser") or press_text("menu:Add folder...")


CASES = {"export": (open_export, dialog_export), "main": (open_main, dialog_main), "settings": (open_settings, dialog_settings),
         "channel": (open_channel, dialog_channel), "plugin": (open_plugin, dialog_plugin),
         "browser": (open_main, dialog_browser)}


def run(name):
    r = {"case": name}
    host, why = CASES[name][0]()
    if host is None or why:
        return {**r, "problem": why}
    before = {x["id"] for x in windows()}

    def dialog():
        problem = CASES[name][1]()
        d = None if problem else new_dialog(before)
        return d, problem or ("" if d else "the file dialog did not come up")

    d, why = dialog()
    if d is None:
        picture(f"{name}-no-dialog")
        return {**r, "problem": why, "windows": windows()}
    host = get(host) or host
    h, q = host["rect"], d["rect"]
    r.update({"dialog": d["title"], "class": d["class"], "place": q, "window": h, "owner": "its window" if d["owner"] == host["id"] else
              next((x["title"] for x in windows() if x["id"] == d["owner"]), "none" if not d["owner"] else hex(d["owner"]))})
    # over the lower right part of its window, so that the window's title row stays free to click
    move(d, h[0] + max(120, (h[2] - h[0]) // 3), h[1] + max(90, (h[3] - h[1]) // 4))
    d = get(d) or d
    r["shown before"] = shown(d)
    picture(f"{name}-1-before")
    at = (h[0] + 60, h[1] + (14 if name not in ("main", "browser") else 60))
    r["clicked"] = at
    click(*at)
    now = get(d)
    r["shown after a click"] = shown(now) if now else "gone"
    r["in front after a click"] = "dialog" if front() == d["id"] else next((x["title"] or x["class"] for x in windows() if x["id"] == front()), hex(front()))
    picture(f"{name}-2-clicked")
    r["order"] = [x["title"] or x["class"] for x in windows()]
    if not WIN and not built_in(d):  # (zenity does not block LYNX: the click gave its window the keyboard, and Escape would close that one)
        sh("xdotool", "windowactivate", "--sync", d["id"])
        time.sleep(0.3)
    key("Escape")
    time.sleep(1.0)
    r["Escape closed it"] = get(d) is None
    if get(d) is not None and built_in(d):  # (which control has the keyboard decides: the file list instead of the name field)
        q = get(d)["rect"]
        click(q[0] + 200, q[1] + 300)
        key("Escape")
        time.sleep(1.0)
        r["Escape closed it from the file list"] = get(d) is None
    if get(d) is not None:
        r["Cancel closed it"] = cancel(d)
    if get(d) is not None:
        return {**r, "problem": "the dialog is still open"}
    if get(host) is None:
        return {**r, "problem": "the window is gone with its dialog"}
    if name == "export" and get(d) is None:
        d, why = dialog()
        r["opened again"] = d is not None
        if d is not None:
            target = out / f"named-{label}.wav"
            name_field(d)
            type_text(str(target))
            time.sleep(0.5)
            picture(f"{name}-3-named")
            key("Return")
            if built_in(d) and get(d) is not None:  # (a name with a folder: the first Return goes there, the second one saves)
                key("Return")
            end = time.time() + 60
            while time.time() < end and not target.exists():
                time.sleep(0.5)
            r["OK wrote the file"] = target.exists()
            picture(f"{name}-4-saved")
            if get(d) is not None:
                cancel(d)
    return r


# --- what else can happen while a dialog is open -----------------------------------------------------------------------------------
def dialog_from(name):
    """(window, its dialog, problem)"""
    host, why = CASES[name][0]()
    if host is None or why:
        return None, None, why
    before = {x["id"] for x in windows()}
    why = CASES[name][1]()
    d = None if why else new_dialog(before)
    return get(host) or host, d, why or ("" if d else "the file dialog did not come up")


def on_top(win, on):
    """"Always on top", the flag LYNX's own menu entry sets (Windows: WS_EX_TOPMOST, X11: _NET_WM_STATE_ABOVE)"""
    if WIN:
        u.SetWindowPos(win["id"], w.HWND(-1 if on else -2), 0, 0, 0, 0, 0x1 | 0x2 | 0x10)
    else:
        import ctypes as x
        lib = x.CDLL("libX11.so.6")
        lib.XOpenDisplay.restype, lib.XInternAtom.restype = x.c_void_p, x.c_ulong
        lib.XDefaultRootWindow.argtypes, lib.XDefaultRootWindow.restype = [x.c_void_p], x.c_ulong
        lib.XInternAtom.argtypes = [x.c_void_p, x.c_char_p, x.c_int]
        lib.XSendEvent.argtypes = [x.c_void_p, x.c_ulong, x.c_int, x.c_long, x.c_void_p]
        lib.XCloseDisplay.argtypes = [x.c_void_p]
        d = lib.XOpenDisplay(None)
        atom = lambda n: lib.XInternAtom(d, n, 0)  # noqa: E731
        event = (x.c_long * 24)(33, 0, 1, 0, win["id"], atom(b"_NET_WM_STATE"), 32, int(on), atom(b"_NET_WM_STATE_ABOVE"), 0, 1)
        lib.XSendEvent(d, lib.XDefaultRootWindow(d), 0, (1 << 20) | (1 << 19), event)  # (a ClientMessage to the window manager)
        lib.XCloseDisplay(d)
    time.sleep(0.8)


def in_front():
    f = front()
    return next((x["title"] or x["class"] for x in windows() if x["id"] == f), hex(f))


def title_row(win):
    return win["rect"][0] + 60, win["rect"][1] + 14


def close_dialog(d):
    if get(d) is not None:
        key("Escape")
        time.sleep(1.0)
    if get(d) is not None and not WIN:  # (it may lie behind its window: brought forward, as the task bar would)
        sh("xdotool", "windowactivate", "--sync", d["id"])
        key("Escape")
        time.sleep(1.0)
    return get(d) is None or cancel(d)


def name_field(d):
    if built_in(d):  # (above the buttons)
        click(d["rect"][0] + (d["rect"][2] - d["rect"][0]) * 6 // 10, d["rect"][3] - 61)
    key("ctrl+a")


def case_overwrite():
    there = out / f"there-{label}.wav"
    there.write_bytes(b"not to be replaced")
    host, d, why = dialog_from("export")
    if d is None:
        return {"problem": why}
    move(d, host["rect"][0] + 120, host["rect"][1] + 90)
    before = {x["id"] for x in windows()}
    name_field(d)
    type_text(str(there))
    key("Return")
    box = new_window(before, 8)
    if box is None and built_in(d) and get(d) is not None:  # (the first Return went to the folder)
        key("Return")
        box = new_window(before, 8)
    r = {"box": box["title"] if box else "none of its own"}
    picture("overwrite-1-box")
    click(*title_row(host))
    picture("overwrite-2-clicked")
    r["order"] = [x["title"] or x["class"] for x in windows()]
    r["in front after a click"] = in_front()
    if box:
        b = get(box)
        r["box shown after a click"] = shown(b) if b else "gone"
        r["ok"] = r["box shown after a click"] == 100 and (not WIN or front() == box["id"])
        key("Escape")
        time.sleep(0.8)
        r["Escape closed the box only"] = get(box) is None and get(d) is not None
        r["ok"] = r["ok"] and r["Escape closed the box only"]
    r["dialog closed"] = close_dialog(d)
    r["file untouched"] = there.read_bytes() == b"not to be replaced"
    r["ok"] = r.get("ok", True) and r["dialog closed"] and r["file untouched"]
    return r


def case_ontop():
    host, why = open_channel()
    if host is None:
        return {"problem": why}
    on_top(host, True)
    before = {x["id"] for x in windows()}
    why = dialog_channel()
    d = None if why else new_dialog(before)
    if d is None:
        on_top(host, False)
        return {"problem": why or "the file dialog did not come up"}
    move(d, host["rect"][0] + 40, host["rect"][1] + 60)
    r = {"shown before": shown(get(d) or d)}
    picture("ontop-1-before")
    click(*title_row(host))
    now = get(d)
    r["shown after a click"] = shown(now) if now else "gone"
    picture("ontop-2-clicked")
    r["order"] = [x["title"] or x["class"] for x in windows()]
    r["dialog closed"] = close_dialog(d)
    on_top(host, False)
    return {**r, "ok": r["shown before"] == 100 and r["shown after a click"] == 100 and r["dialog closed"]}


def case_under():
    other, why = open_channel()
    if other is None:
        return {"problem": why}
    on_top(other, True)
    host = main_window()
    click(host["rect"][0] + (host["rect"][2] - host["rect"][0]) // 2, host["rect"][3] - 6)  # (the main window is the active one)
    before = {x["id"] for x in windows()}
    why = dialog_browser()
    d = None if why else new_dialog(before)
    if d is None:
        on_top(other, False)
        return {"problem": why or "the file dialog did not come up"}
    move(d, other["rect"][0] - 60, other["rect"][1] - 40)
    r = {"belongs to": next((x["title"] for x in windows() if x["id"] == (get(d) or d)["owner"]), "none"), "shown before": shown(get(d) or d)}
    picture("under-1-before")
    click(*title_row(other))
    now = get(d)
    r["shown after a click"] = shown(now) if now else "gone"
    picture("under-2-clicked")
    r["order"] = [x["title"] or x["class"] for x in windows()]
    r["dialog closed"] = close_dialog(d)
    on_top(other, False)
    return {**r, "ok": r["dialog closed"] and r["shown before"] == 100, "note": "it has to come up in front; after a click on the other window its place is reported"}


def free_the_x(host, d):
    """a dialog that lies over the X in its window's title bar is moved down first; false: it still covers it"""
    d = get(d) or d
    if not WIN and d["rect"][2] > host["rect"][2] - 40:
        move(d, d["rect"][0], host["rect"][1] + 60)
        d = get(d) or d
    return d["rect"][1] > host["rect"][1] or d["rect"][2] < host["rect"][2] - 30


def case_closes():
    host, d, why = dialog_from("channel")
    if d is None:
        return {"problem": why}
    r = {"owner before": hex(d["owner"])}
    r["the X is free"] = free_the_x(host, d)
    close_window(host)
    time.sleep(1.5)
    now = get(d)
    r["window gone"] = get(host) is None
    r["dialog"] = "there" if now else "gone with it"
    r["owner after"] = next((x["title"] for x in windows() if now and x["id"] == now["owner"]), "none")
    picture("closes-1-after")
    if now:
        x = main_window()
        click(x["rect"][0] + 60, x["rect"][1] + 60)
        r["shown after a click"] = shown(get(d) or d)
        r["dialog closed"] = close_dialog(d)
    t = time.time()
    r["LYNX answers"] = "error" not in (m.call("status") or {"error": 1})
    r["answer ms"] = round((time.time() - t) * 1000)
    t = m.call("ui.action", {"id": "view.settings"})  # (and takes input again)
    time.sleep(1.5)
    r["a window opens after it"] = any("settings" in x["title"].lower() for x in windows())
    return {**r, "ok": r["window gone"] and r["LYNX answers"] and r["a window opens after it"] and r.get("shown after a click", 100) == 100 and r.get("dialog closed", True)}


def case_two():
    """two dialogs at once, each belongs to the window it was opened from: Settings' "Browse...", then Ctrl+O in the main window"""
    if WIN:
        return {"ok": True, "note": "Linux only"}
    r = {"tries": 0, "right": 0, "belong to": [], "shown after a click": []}
    names = {}
    again, i = 0, -1
    while i < 5:
        i += 1
        at_once = i % 2 == 1  # (the second one is opened before the first one's window is there)
        host, why = open_settings()
        if host is None or why:
            return {**r, "problem": why}
        move(host, main_window()["rect"][0] + 40, 130)
        host = get(host)
        why = files_page()
        before = {x["id"] for x in windows()}
        if at_once:
            c = (m.call("ui.find", {"target": "text:Browse..."}) or {}).get("control", {}).get("screen")
            k, quiet = (m.call("ui.window") or {}).get("scale", 1.0) or 1.0, quiet_place(main_window())
            m.xdo("mousemove", int((c["x"] + c["width"] / 2) * k), int((c["y"] + c["height"] / 2) * k))
            time.sleep(0.1)
            m.xdo("click", 1)
            time.sleep(0.15)  # (LYNX has started the first dialog's program)
            m.xdo("mousemove", *quiet)
            m.xdo("click", 1)
            time.sleep(0.05)
            key("ctrl+o")
        else:
            why = why or dialog_settings()
            first = None if why else new_dialog(before)
            if first is None:
                return {**r, "problem": why or "the first dialog did not come up"}
            names["first"] = first["title"]
            if built_in(first):  # (LYNX takes no input while its own dialog is open)
                dialog_main()
                time.sleep(2)
                more = [x["title"] for x in windows() if x["id"] not in before | {first["id"]}]
                closed = close_dialog(first)
                close_window(get(host) or host)
                return {"second dialog": more or "none, LYNX waits for the first one", "ok": closed and not more}
            dialog_main()
        end = time.time() + 45
        there = []
        while time.time() < end and len(there) < 2:
            time.sleep(0.2)
            there = [x for x in windows() if x["id"] not in before and not built_in(x)]
        time.sleep(2)
        there = [get(x) or x for x in there]
        first, second = next((x for x in there if x["title"] == names["first"]), None), next((x for x in there if x["title"] != names["first"]), None)
        if first is None or second is None:
            picture(f"two-{i + 1}-missing-{again}")
            for x in there:
                close_dialog(x)
            if not there and at_once and again < 3:  # (neither came up: the click missed its button; tried again, and said)
                again, i = again + 1, i - 1
                r["tried again, no dialog at all"] = again
                close_window(get(host) or host)
                time.sleep(1)
                continue
            return {**r, "problem": f"try {i + 1}: not both dialogs came up", "windows": windows()}
        DIALOGS.update((first["id"], second["id"]))
        main = main_window()
        name = {host["id"]: "Settings", main["id"]: "main", 0: "none"}
        r["tries"] += 1
        r["belong to"].append(("at once: " if at_once else "") + ", ".join(name.get(x["owner"], hex(x["owner"])) for x in (first, second)))
        right = first["owner"] == host["id"] and second["owner"] == main["id"]
        move(first, host["rect"][0] + 40, host["rect"][1] + 90)  # (side by side: neither can lie on the other)
        move(second, (get(first) or first)["rect"][2] + 20, main["rect"][1] + 200)
        click(*title_row(host))
        seen = [shown(get(first) or first)]
        picture(f"two-{i + 1}-settings-clicked")
        click(*quiet_place(main))
        seen.append(shown(get(second) or second))
        r["shown after a click"].append(seen)
        r["right"] += right and seen == [100, 100]
        for x in (second, first):
            if not close_dialog(x):
                return {**r, "problem": "a dialog is still open"}
        close_window(get(host) or host)
        time.sleep(1)
    return {**r, "ok": r["right"] == r["tries"] == 6}


def case_again():
    """a window closes while its dialog is up, and another window opens a dialog soon after: that one belongs to the new window"""
    r = {"tries": 0, "belongs to its window": 0, "shown after a click": []}
    for i in range(8):
        first, d, why = dialog_from("settings")
        if d is None:
            return {**r, "problem": f"the first dialog: {why}"}
        free = free_the_x(first, d)
        close_window(first)
        end = time.time() + 5
        while time.time() < end and get(d) is not None:
            time.sleep(0.1)
        if get(d) is not None:
            picture("again-problem")
            return {**r, "problem": f"the first dialog is still open; its window is {'there' if get(first) else 'gone'}, the X was {'free' if free else 'covered'}"}
        time.sleep(2 + 0.13 * i)  # (two searches for the dialog's window, ten times a second each: either could be the last one)
        host, d, why = dialog_from("channel" if i % 2 else "plugin")
        if d is None:
            return {**r, "problem": f"the second dialog: {why}"}
        time.sleep(1.0)
        d = get(d) or d
        r["tries"] += 1
        r["belongs to its window"] += d["owner"] == host["id"]
        r["first window gone"] = r.get("first window gone", 0) + (get(first) is None)
        move(d, host["rect"][0] + 120, host["rect"][1] + 90)
        click(*title_row(host))
        now = get(d)
        r["shown after a click"].append(shown(now) if now else "gone")
        if not close_dialog(d):
            return {**r, "problem": "the second dialog is still open"}
        close_window(get(host) or host)  # (else it could lie over the next one's dialog)
    picture("again-1")
    return {**r, "ok": r["belongs to its window"] == 8 and r["shown after a click"] == [100] * 8}


def case_escapes():
    """how often Escape closes the dialog: held for 80 ms or only tapped, the keyboard in the name field or in the file list"""
    times = int(os.environ.get("LYNX_DLG_TIMES", "20"))
    host, why = open_export()
    if host is None:
        return {"problem": why}
    r = {"times": times, "opened only by the second press": 0}
    for where in ("name field", "file list"):
        for how in ("held", "tapped"):
            count = 0
            for _ in range(times):
                before = {x["id"] for x in windows()}
                why = dialog_export()
                d = None if why else new_dialog(before)
                if d is None:  # (once more: this case counts Escape, not the button)
                    r["opened only by the second press"] += 1
                    why = dialog_export()
                    d = None if why else new_dialog(before)
                if d is None:
                    picture("escapes-no-dialog")
                    return {**r, f"{where}, {how}": count, "problem": f"{where}, {how}: {why or 'the file dialog did not come up'}", "windows": windows(), "menus": menus()}
                q = d["rect"]
                if where == "file list":
                    click(q[0] + (q[2] - q[0]) // 2, q[1] + (q[3] - q[1]) * 6 // 10)
                elif built_in(d):
                    click(q[0] + (q[2] - q[0]) * 6 // 10, q[3] - 61)
                else:  # (zenity opens a save dialog with the keyboard in its name field)
                    sh("xdotool", "windowactivate", "--sync", d["id"])
                    time.sleep(0.3)
                if how == "held":
                    key("Escape")
                else:
                    sh("xdotool", "keydown", "Escape", "keyup", "Escape")
                    time.sleep(0.5)
                time.sleep(0.7)
                if get(d) is None:
                    count += 1
                elif not cancel(d):
                    return {**r, "problem": f"{where}, {how}: the dialog is still open"}
                if get(host) is None:
                    return {**r, "problem": f"{where}, {how}: the Export window is gone"}
            r[f"{where}, {how}"] = count
            print(f"{label} escapes: {where}, {how}: {count} of {times}", flush=True)
    return {**r, "ok": all(r[f"{a}, {b}"] == times for a in ("name field", "file list") for b in ("held", "tapped"))}


class Watch:
    """LYNX's window thread (a status call goes through it), the song's position and the picture of the main window's top, all the time"""

    def __init__(self, win):
        import hashlib, threading
        self.win, self.hash, self.on = win, hashlib.blake2b, True
        self.calls, self.places, self.frames = [], [], []
        self.threads = [threading.Thread(target=f, daemon=True) for f in ([self.ask, self.look] if WIN else [self.ask])]
        for t in self.threads:
            t.start()

    def ask(self):
        client = ui_monkey.Client(m.profile / "control/connection.json")
        while self.on:
            t = time.perf_counter()
            try:
                s = client.call("status", {})
                self.places.append((time.perf_counter(), s["positionTicks"], s["playing"]))
            except Exception as e:
                self.places.append((time.perf_counter(), str(e)[:80], False))
            self.calls.append((time.perf_counter() - t) * 1000)
            time.sleep(0.02)

    def look(self):
        g = c.WinDLL("gdi32")
        for f, args, res in (("CreateCompatibleDC", [w.HDC], w.HDC), ("CreateCompatibleBitmap", [w.HDC, c.c_int, c.c_int], w.HBITMAP),
                             ("SelectObject", [w.HDC, w.HGDIOBJ], w.HGDIOBJ), ("GetBitmapBits", [w.HBITMAP, w.LONG, c.c_void_p], w.LONG),
                             ("BitBlt", [w.HDC, c.c_int, c.c_int, c.c_int, c.c_int, w.HDC, c.c_int, c.c_int, w.DWORD], w.BOOL)):
            getattr(g, f).argtypes, getattr(g, f).restype = args, res
        wide, high = self.win["rect"][2] - self.win["rect"][0], 90
        dc = u.GetWindowDC(self.win["id"])
        to = g.CreateCompatibleDC(dc)
        bitmap = g.CreateCompatibleBitmap(dc, wide, high)
        g.SelectObject(to, bitmap)
        bits, last = c.create_string_buffer(wide * high * 4), None
        while self.on:
            g.BitBlt(to, 0, 0, wide, high, dc, 0, 0, 0xCC0020)
            g.GetBitmapBits(bitmap, len(bits), bits)
            now = self.hash(bits.raw).digest()
            if now != last:
                self.frames.append(time.perf_counter())
                last = now
            time.sleep(0.01)
        u.ReleaseDC(self.win["id"], dc)

    def end(self):
        self.on = False
        end = time.perf_counter()
        for t in self.threads:
            t.join(15)
        numbers = [p for p in self.places if isinstance(p[1], (int, float))]
        still = [b[0] - a[0] for a, b in zip(numbers, numbers[1:]) if b[1] == a[1]]
        r = {"answers": len(self.calls), "slowest answer ms": round(max(self.calls or [0])), "answers over 100 ms": sum(x > 100 for x in self.calls),
             "playing": bool(numbers) and all(p[2] for p in numbers), "longest without a step ms": round(1000 * max(still or [0])),
             "steps": sum(b[1] != a[1] for a, b in zip(numbers, numbers[1:]))}
        if WIN:
            gaps = [b - a for a, b in zip(self.frames, self.frames[1:] + [end])]
            r.update({"new pictures": len(self.frames), "longest without one ms": round(1000 * max(gaps or [0]))})
        return r


def case_run():
    x = main_window()
    click(x["rect"][0] + (x["rect"][2] - x["rect"][0]) // 2, x["rect"][3] - 6)
    s = m.call("ui.action", {"id": "transport.playStop"})
    time.sleep(2)
    r = {"play": failed(s) or "ok"}
    watch = Watch(main_window())
    time.sleep(10)
    r["no dialog"] = watch.end()
    host, d, why = dialog_from("browser")
    if d is None:
        return {**r, "problem": why}
    move(d, host["rect"][0] + 300, host["rect"][1] + 260)
    watch = Watch(main_window())
    time.sleep(5)
    r["dialog open"] = watch.end()
    watch = Watch(main_window())
    for _ in range(3):  # the window under it clicked, the dialog dragged about, a name typed
        click(host["rect"][0] + 60, host["rect"][1] + 120)
        q = (get(d) or d)["rect"]
        m.xdo("mousemove", q[0] + 150, q[1] + 12)
        m.xdo("mousedown", 1)
        for i in range(40):
            m.xdo("mousemove", q[0] + 150 + 4 * i, q[1] + 12 + 2 * i)
            time.sleep(0.02)
        time.sleep(1.0)  # (held still)
        m.xdo("mouseup", 1)
        type_text("abc")
        time.sleep(0.5)
    r["dialog used"] = watch.end()
    picture("run-1-used")
    if WIN:  # the worst case: the dialog's own thread stands still for 5 s (a folder on a drive that does not answer)
        k = c.WinDLL("kernel32", use_last_error=True)
        k.OpenThread.argtypes, k.OpenThread.restype = [w.DWORD, w.BOOL, w.DWORD], w.HANDLE
        k.SuspendThread.argtypes = k.ResumeThread.argtypes = k.CloseHandle.argtypes = [w.HANDLE]
        thread = u.GetWindowThreadProcessId(d["id"], None)
        if thread != u.GetWindowThreadProcessId(host["id"], None):
            handle = k.OpenThread(0x2, False, thread)
            if handle:
                watch = Watch(main_window())
                time.sleep(0.5)
                k.SuspendThread(handle)
                m.xdo("mousemove", host["rect"][0] + 60, host["rect"][1] + 120)
                m.xdo("click", 1)
                time.sleep(5)
                k.ResumeThread(handle)
                time.sleep(1)
                k.CloseHandle(handle)
                r["dialog's thread stopped for 5 s"] = watch.end()
    r["dialog closed"] = close_dialog(d)
    m.call("ui.action", {"id": "transport.playStop"})
    calm = max(250, 2 * r["no dialog"]["slowest answer ms"])
    good = all(r[k]["slowest answer ms"] <= calm and r[k]["playing"] for k in ("dialog open", "dialog used"))
    if WIN:
        good = good and all(r[k]["longest without one ms"] <= max(250, 2 * r["no dialog"]["longest without one ms"]) for k in ("dialog open", "dialog used"))
    return {**r, "limit ms": calm, "ok": good and r["no dialog"]["playing"] and r["dialog closed"]}


def case_quit():
    host, d, why = dialog_from("export")
    if d is None:
        return {"problem": why}
    t = time.time()
    m.call("app.quit", {"discard": True})
    while time.time() - t < 45 and m.alive():
        time.sleep(0.1)
    r = {"ended": not m.alive(), "after s": round(time.time() - t, 1), "exit code": m.proc.poll()}
    if m.alive():
        picture("quit-still-there")
    return {**r, "ok": r["ended"] and r["exit code"] == 0}


def menus():
    """open drop-down lists (JUCE calls their windows "menu"; the X11 window list has no such windows)"""
    if WIN:
        return sum(x["title"] == "menu" for x in windows())
    return len(sh("xdotool", "search", "--onlyvisible", "--name", "^menu$").split())


def case_escape():
    """the built-in dialog: Escape closes the innermost thing only, wherever the keyboard is"""
    host, d, why = dialog_from("export")
    if d is None:
        return {"problem": why}
    if not built_in(d):
        return {"ok": close_dialog(d), "note": "not LYNX's own dialog"}
    r, q = {}, d["rect"]
    click(q[2] - 86, q[1] + 44)
    r["path list opened"] = menus() > 0
    picture("escape-1-list")
    key("Escape")
    r["path list: Escape closed it only"] = menus() == 0 and get(d) is not None
    if get(d) is None:
        return {**r, "ok": False}
    name_field(d)  # (the keyboard is in the name field as New Folder is pressed)
    before = {x["id"] for x in windows()}
    click(q[0] + 55, q[3] - 24)
    box = new_window(before, 6, "")
    r["New Folder opened"] = box is not None
    picture("escape-2-folder")
    key("Escape")
    r["New Folder: Escape closed it only"] = box is not None and get(box) is None and get(d) is not None
    picture("escape-3-after")
    if get(d) is None:
        return {**r, "ok": False}
    name_field(d)
    key("Escape")
    time.sleep(1.0)
    r["name field: Escape closed the dialog"] = get(d) is None
    if get(d) is not None:
        r["Cancel closed it"] = cancel(d)
    if get(d) is None:
        before = {x["id"] for x in windows()}
        dialog_export()
        d = new_dialog(before)
        if d is not None:
            click(d["rect"][0] + 200, d["rect"][1] + 300)
            key("Escape")
            time.sleep(1.0)
        r["file list: Escape closed the dialog"] = d is not None and get(d) is None
        if d is not None and get(d) is not None:
            cancel(d)
    return {**r, "ok": all(v for k, v in r.items() if k != "Cancel closed it")}


def case_monitor():
    if not WIN and int((sh("xdotool", "getdisplaygeometry").split() or ["0"])[0]) < 3840:
        return {"problem": "not measured: this machine shows no second screen"}
    host, why = open_settings()
    if host is None or why:
        return {"problem": why}
    move(host, 2100, 120)
    host = get(host) or host
    why = files_page()  # (a real click in it: it is the window in use)
    before = {x["id"] for x in windows()}
    why = why or dialog_settings()
    d = None if why else new_dialog(before)
    picture("monitor-1")
    if d is None:
        return {"problem": why or "the file dialog did not come up"}
    r = {"window": host["rect"], "dialog": d["rect"], "dialog closed": close_dialog(d)}
    return {**r, "ok": host["rect"][0] >= 1920 and (d["rect"][0] + d["rect"][2]) // 2 >= 1920 and r["dialog closed"]}


def case_typed():
    """a name typed into a dialog that has just come up, as anyone does it"""
    r = {"tries": 5, "saved under the typed name": 0, "seen": [], "Escape closed it": 0}
    export = None

    def next_dialog():  # (the Export window stays after a Cancel, it goes with an export)
        nonlocal export
        if export is None or get(export) is None:
            export, dialog, why = dialog_from("export")
            return dialog, why
        before = {x["id"] for x in windows()}
        why = dialog_export()
        dialog = None if why else new_dialog(before)
        return dialog, why or ("" if dialog else "the file dialog did not come up")
    for i in range(r["tries"]):
        d, why = next_dialog()
        if d is None:
            return {**r, "problem": why}
        time.sleep(1.0)
        name = f"typed{i}-{label}"
        type_text(name)
        time.sleep(0.5)
        picture(f"typed-{i}-1-typed")
        key("Return")
        found, end = [], time.time() + 45
        while time.time() < end and not found and (get(d) is None or time.time() < end - 40):
            time.sleep(0.5)
            places = sh("find", str(Path.home()), str(out), "-xdev", "-name", f"{name}*", "-size", "+100k", "-not", "-name", "*_temp*")
            found = [f for f in (places or "").splitlines() if f]
        r["saved under the typed name"] += bool(found)
        r["seen"].append(Path(found[0]).name if found else "the dialog is still open" if get(d) is not None else "no file")
        picture(f"typed-{i}-2-after")
        if get(d) is not None:
            cancel(d)
        time.sleep(2.0)
    for i in range(r["tries"]):
        d, why = next_dialog()
        if d is None:
            return {**r, "problem": why}
        time.sleep(1.0)
        key("Escape")
        time.sleep(1.0)
        r["Escape closed it"] += get(d) is None
        if get(d) is not None:
            cancel(d)
    return {**r, "ok": r["saved under the typed name"] == r["Escape closed it"] == r["tries"]}



def case_keys():
    """a project never saved, LYNX just started: which shortcuts and clicks open their window, after a click on the title bar only and after one in the Playlist"""
    r = {"seen": []}
    for first, focus in (("title bar", lambda: click(*quiet_place(main_window()))), ("Playlist", keys_to_lynx)):
        for what in ("ctrl+s", "ctrl+shift+s", "ctrl+o", "ctrl+r", "Save button"):
            focus()
            before = {x["id"] for x in windows()}
            if what == "Save button":
                m.call("ui.find", {"target": "menu:File"})
                why = press_text("menu:File") or press_text("menu:Save")
            else:
                why = key(what) or ""
            w = new_window(before, 6)
            r["seen"].append({"after a click on": first, "pressed": what, "opened": w["title"] if w else why or "nothing"})
            picture(f"keys-{len(r['seen'])}")
            for _ in range(3):
                if [x for x in windows() if x["id"] not in before]:
                    if w and get(w):
                        DIALOGS.add(w["id"]) if w["title"].startswith("Open") else None
                    key("Escape")
                    time.sleep(0.6)
            DIALOGS.clear()
    return {**r, "ok": all(x["opened"] not in ("nothing",) for x in r["seen"])}


def case_sending():
    """Windows: the same shortcut sent in five ways, each three times: which of them does LYNX take? (0.1.35.1's Ctrl+O came through in one batch, not held)"""
    if not WIN:
        return {"ok": True, "note": "Windows only"}
    u.MapVirtualKeyW.argtypes, u.MapVirtualKeyW.restype = [w.UINT, w.UINT], w.UINT
    code = {"ctrl": 0x11, "lctrl": 0xA2, "o": 0x4F, "s": 0x53}

    def one(name, up, scan):
        i = wininput.INPUT(type=1)
        i.u.ki = wininput.KEYBDINPUT(code[name], u.MapVirtualKeyW(code[name], 0) if scan else 0, 2 if up else 0, 0, 0)
        return i

    def batch(k, scan=False):
        m.input._send(one("ctrl", 0, scan), one(k, 0, scan), one(k, 1, scan), one("ctrl", 1, scan))

    def held(k, scan=False, ctrl="ctrl", before=0.12, after=0.25):
        m.input._send(one(ctrl, 0, scan))
        time.sleep(before)
        m.input._send(one(k, 0, scan))
        time.sleep(0.08)
        m.input._send(one(k, 1, scan))
        time.sleep(after)
        m.input._send(one(ctrl, 1, scan))
    ways = {"batch": batch, "batch, scan codes": lambda k: batch(k, True), "held": held, "held, scan codes": lambda k: held(k, True),
            "left Ctrl held, scan codes": lambda k: held(k, True, "lctrl"), "held for 0.02 s": lambda k: held(k, False, "ctrl", 0.02, 0.0),
            "wininput run key (the UI monkey's way)": lambda k: m.xdo("key", f"ctrl+{k}"), "wininput press": lambda k: m.input.press("ctrl", k)}
    r = {"opened": {}}
    r = {"opened": {}}
    for turn in range(3):
        for name, send in ways.items():
            for k in ("o", "s"):
                keys_to_lynx()
                before = {x["id"] for x in windows()}
                front_was = front() == main_window()["id"]
                send(k)
                x = new_window(before, 4)
                r["opened"].setdefault(f"{name}, Ctrl+{k.upper()}", []).append(x["title"] if x else "nothing" if front_was else "nothing, LYNX was not in front")
                for _ in range(3):
                    if any(y["id"] not in before for y in windows()):
                        m.xdo("key", "Escape")
                        time.sleep(0.8)
    return {**r, "ok": True}


def saved_projects():
    """every .lynx in the user's folder (not in Windows' AppData: minutes for each look on a GitHub computer), the profile and this test's folder"""
    found = set()
    for top in {Path.home(), Path(out).resolve(), Path(m.profile).resolve()}:
        for folder, inside_it, files in os.walk(top):
            inside_it[:] = [x for x in inside_it if x not in ("Backup", "Backups", "node_modules", "juce", "AppData") and (x[:1] != "." or folder != str(Path.home()))]
            found |= {str(Path(folder, f)) for f in files if f.endswith(".lynx")}
    return found


def case_path():
    """LYNX's Save as window of a project never saved: a whole path typed as the name is the place and the name; one that can't be is refused"""
    place = Path(out).resolve() / "Songs here"
    there = Path(out).resolve() / "There already"
    there.mkdir(parents=True, exist_ok=True)
    a_file = Path(out).resolve() / "a file"
    a_file.write_text("x")
    tries = {  # what is typed -> the project file it has to become (None: refused, nothing written)
        str(place / "Track 1"): place / "Track 1/Track 1.lynx",
        str(place / "Track 2.lynx"): place / "Track 2/Track 2.lynx",
        str(there) + os.sep: there,
        str(a_file / "Track 4"): None,
        "AC/DC": Path("AC_DC/AC_DC.lynx"),
        str(place / "Track 3.lynx"): place / "Track 3.lynx",  # (last: "Create new project folder" unticked, so exactly there)
    }
    r = {"tries": len(tries), "right": 0, "seen": []}
    for i, (typed, wanted) in enumerate(tries.items()):
        if i:  # (each try is a project never saved: LYNX is ended and started anew)
            m.call("app.quit", {"discard": True})
            m.proc.wait(60)
            (m.profile / "control/connection.json").unlink(missing_ok=True)
            if not m.start(""):
                return {**r, "problem": "LYNX did not start again"}
            m.call("ui.welcome", {"choice": "skip"})
            time.sleep(2)
        old = saved_projects()
        before = {x["id"] for x in windows()}
        keys_to_lynx()
        key("ctrl+s")
        box = new_window(before)
        if box is None:  # (seen and said; then the same window through the menu)
            picture(f"path-{i}-0-no-box")
            r.setdefault("Ctrl+S opened nothing", []).append({"windows": [[x["title"], x["rect"], x["enabled"]] for x in windows()], "Save as window": m.call("ui.find", {"target": "location"}, timeout_ok=True)})
            why = press_text("menu:File") or press_text("menu:Save as...")
            box = new_window(before)
            if why or box is None:
                picture(f"path-{i}-0-no-box-menu")
                return {**r, "problem": f"no Save as window, by key or menu ({why})"}
        type_text(typed)
        time.sleep(0.5)
        picture(f"path-{i}-1-typed")
        with_box = {x["id"] for x in windows()}
        if wanted == place / "Track 3.lynx":
            if why := press_text("ownFolder"):
                return {**r, "problem": why}
            time.sleep(0.5)
            picture(f"path-{i}-1-unticked")
            if why := press_text("save"):
                return {**r, "problem": why}
        else:
            key("Return")
        end, new = time.time() + (8 if wanted is None else 25), set()
        while time.time() < end and not new:
            time.sleep(0.5)
            new = saved_projects() - old
        picture(f"path-{i}-2-after")
        said = [x["title"] for x in windows() if x["id"] not in with_box]
        if wanted is None:
            good = not new and bool(said) and get(box) is not None
        elif wanted == there:
            good = len(new) == 1 and Path(next(iter(new))).is_relative_to(there)
        else:
            good = len(new) == 1 and next(iter(new)).endswith(str(wanted))
        if wanted is None:
            key("Return")  # (the box that says why)
        r["right"] += good
        r["seen"].append({"typed": typed, "ok": good, "written": sorted(new), "said": said})
    if m.alive() and get(box) is not None:
        close_window(box)
    return {**r, "ok": r["right"] == r["tries"]}



def case_places():
    """a whole path typed into a file dialog that writes a project ("Save as..." of an opened project, "Save a copy for an older LYNX..."): the file is
    exactly there. "Song" typed for a copy next to a Song.lynx: a question first, the file untouched until "Replace" """
    place = Path(out).resolve() / "Places"
    place.mkdir(parents=True, exist_ok=True)
    song = place / "Opened.lynx"
    song.write_bytes((repo / "resources/demos/LYNX Demo - Late Bus.lynx").read_bytes())
    m.call("ui.open", {"file": str(song)})
    time.sleep(6)
    r = {"tries": 0, "right": 0, "seen": []}

    def copy_dialog():
        before = {x["id"] for x in windows()}
        entry = "menu:Save a copy for an older LYNX..."
        for _ in range(3):  # (the first click after a dialog may only bring LYNX's window forward)
            why = press_text("menu:File")
            end = time.time() + 3
            while not why and time.time() < end and not (m.call("ui.find", {"target": entry}, timeout_ok=True) or {}).get("found"):
                time.sleep(0.2)
            why = why or press_text(entry)
            if not why:
                break
        box = None if why else new_window(before)
        if box is None:
            return None, why or "no window for the copy"
        before = {x["id"] for x in windows()}
        why = press_text("text:Save copy...")
        d = None if why else new_dialog(before)
        return d, why or ("" if d else "no file dialog for the copy")

    def save_as_dialog():
        before = {x["id"] for x in windows()}
        keys_to_lynx()
        key("ctrl+shift+s")
        d = new_dialog(before)
        return d, "" if d else "no file dialog for Save as"

    def typed(d, text):
        name_field(d)
        type_text(text)
        time.sleep(0.5)
        key("Return")
        time.sleep(1.5)
        if built_in(d) and get(d) is not None and len(windows()) == there_were + 1:  # (the first Return went to the folder)
            key("Return")
            time.sleep(1.0)

    for what, dialog, name, wanted in (("Save as", save_as_dialog, "Exactly here.lynx", "Exactly here.lynx"), ("Save as", save_as_dialog, "Without the ending", "Without the ending.lynx"),
                                       ("copy", copy_dialog, "A copy.lynx", "A copy.lynx"), ("copy", copy_dialog, "Another copy", "Another copy.lynx")):
        old, there_were = saved_projects(), len(windows())
        d, why = dialog()
        if d is None:
            picture(f"places-{r['tries']}-no-dialog")
            return {**r, "problem": why}
        typed(d, str(place / name))
        end, new = time.time() + 25, set()
        while time.time() < end and not new:
            time.sleep(0.5)
            new = saved_projects() - old
        time.sleep(1.0)
        new = saved_projects() - old
        picture(f"places-{r['tries']}-after")
        good = new == {str(place / wanted)}
        r["tries"] += 1
        r["right"] += good
        r["seen"].append({"what": what, "typed": name, "written": sorted(new), "ok": good})
        close_dialog(d)

    kept = place / "Song.lynx"
    kept.write_bytes(b"not to be replaced")
    for answer in ("no", "yes"):
        there_were = len(windows())
        d, why = copy_dialog()
        if d is None:
            picture(f"places-{r['tries']}-no-dialog")
            return {**r, "problem": why, "windows": [(x["title"], x.get("class"), x.get("enabled")) for x in windows()], "after the answer no": r.get("closed")}
        with_dialog = {x["id"] for x in windows()}
        typed(d, str(place / "Song"))
        ours = lambda: (m.call("ui.find", {"target": "text:Replace"}, timeout_ok=True) or {}).get("found")  # noqa: E731
        end, asked = time.time() + 8, None
        while time.time() < end and not asked:
            asked = "LYNX" if ours() else next(("the dialog" for x in windows() if x["id"] not in with_dialog and x["title"]), None)
            time.sleep(0.3)
        untouched = kept.read_bytes() == b"not to be replaced"
        picture(f"places-{r['tries']}-{answer}")
        if answer == "no":
            if asked:
                key("alt+n" if WIN and asked != "LYNX" else "Escape")  # (Windows' own question has Yes and No only: Escape does nothing in it)
                time.sleep(2.0)
            picture(f"places-{r['tries']}-answered")
            r["closed"] = {"the dialog is there after the answer": get(d) is not None, "closed": bool(close_dialog(d)), "windows": [x["title"] for x in windows()]}
            picture(f"places-{r['tries']}-closed")
            good = bool(asked) and untouched and kept.read_bytes() == b"not to be replaced"
        else:
            if asked == "LYNX":
                press_text("text:Replace")
            elif asked:
                key("alt+y")
            end = time.time() + 15
            while time.time() < end and kept.read_bytes()[:1] != b"{":
                time.sleep(0.5)
            good = bool(asked) and untouched and kept.read_bytes()[:1] == b"{"
        r["tries"] += 1
        r["right"] += good
        r["seen"].append({"what": "copy next to Song.lynx", "typed": "Song", "asked by": asked, "untouched until the answer": untouched, "answer": answer, "ok": good})
        if answer == "no" and not untouched:
            kept.write_bytes(b"not to be replaced")
        close_dialog(d)
    return {**r, "ok": r["right"] == r["tries"] == 6}


def case_endings():
    """four dialogs that write one file, for all that share ui/SaveChooser.h: a preset, a pattern as MIDI, a theme, the audio editor's sample. A name typed without its
    ending next to a file that has it: a question first, the file untouched; Return there is Cancel; "Replace" replaces it. "Take v1.2" keeps its whole name"""
    place = Path(out).resolve() / "Endings"
    place.mkdir(parents=True, exist_ok=True)
    song = place / "Opened.lynx"
    song.write_bytes((repo / "resources/demos/LYNX Demo - Late Bus.lynx").read_bytes())
    m.call("ui.open", {"file": str(song)})
    time.sleep(6)
    r = {"tries": 0, "right": 0, "seen": []}

    def tool(title, action):
        """that window of LYNX's, opened and in front"""
        there = lambda: next((x for x in windows() if title in x["title"] and x["id"] not in DIALOGS), None)  # noqa: E731
        if there() is None:
            m.call("ui.action", {"id": action})
        end = time.time() + 12
        while time.time() < end and there() is None:
            time.sleep(0.3)
        time.sleep(1)
        if there():
            bring_up(there())
        return "" if there() else f"no {title} window"

    def roll():
        m.call("ui.show", {"panel": "pianoRoll"})
        time.sleep(1)
        c = (m.call("ui.find", {"target": "panelmenu:pianoRoll"}) or {}).get("control")
        if not c:
            return "no Piano roll"
        q, k = c["screen"], (m.call("ui.window") or {}).get("scale", 1.0) or 1.0
        bring_up(main_window())
        click(int((q["x"] + q["width"] / 2 + 45) * k), int((q["y"] + q["height"] / 2) * k))  # (its title: it has the keyboard)
        return ""

    def theme_page():
        why = tool("Settings", "view.settings") or press_text("text:Theme")
        time.sleep(1)
        return why
    def audio_editor():
        """with a second of a tone opened in it (Ctrl+O)"""
        import math, struct, wave
        first = not any("udio editor" in x["title"] for x in windows())

        def ready():
            why = tool("udio editor", "view.audioEditor")
            if not why:  # (a click in its picture of the sound: its shortcuts, not the main window's)
                q = next(x for x in windows() if "udio editor" in x["title"])["rect"]
                click((q[0] + q[2]) // 2, (q[1] + q[3]) // 2)
            return why
        if (why := ready()) or not first:
            return why
        with wave.open(str(place / "tone.wav"), "wb") as x:
            x.setparams((1, 2, 44100, 0, "NONE", ""))
            x.writeframes(b"".join(struct.pack("<h", int(9000 * math.sin(i / 20))) for i in range(44100)))
        before = {x["id"] for x in windows()}
        key("ctrl+o")
        d = new_dialog(before)
        if d is None:
            return "Ctrl+O opened no dialog in the audio editor"
        name_field(d)
        type_text(str(place / "tone.wav"))
        for _ in range(3):
            key("Return")
            time.sleep(1.5)
            if get(d) is None:
                break
        return ready()

    # what -> its window made ready, the dialog opened, the ending
    ways = {"MIDI": (roll, lambda: key("ctrl+shift+m") or "", "mid"), "theme": (theme_page, lambda: press_text("text:Export..."), "lynxtheme"),
            "sample": (audio_editor, lambda: key("ctrl+s") or "", "wav")}
    if os.environ.get("LYNX_DLG_PLUGINS"):
        ways["preset"] = (lambda: open_plugin()[1], lambda: dialog_plugin("menu:Export preset file..."), "lynxpreset")

    question = lambda: (m.call("ui.find", {"target": "text:Replace"}, timeout_ok=True) or {}).get("found")  # noqa: E731

    def ask(name, text):
        ready, opens, _ = ways[name]
        why = ready()
        before = {x["id"] for x in windows()}
        why = why or opens()
        d = None if why else new_dialog(before)
        if d is None:
            picture(f"endings-{name}-no-dialog")
            return None, why or f"no dialog for {name}"
        name_field(d)
        type_text(str(place / text))
        time.sleep(0.5)
        key("Return")
        time.sleep(1.5)
        if built_in(d) and get(d) is not None and not question():  # (the first Return went to the folder)
            key("Return")
            time.sleep(1.5)
        return d, ""

    for name, (*_, ending) in ways.items():
        kept = place / f"{name}.{ending}"
        seen = {"what": name}
        kept.write_bytes(b"not to be replaced")
        for answer in ("Return", "Replace"):
            d, why = ask(name, name)
            if d is None:
                seen["problem"] = why
                break
            asked, untouched = bool(question()), kept.read_bytes() == b"not to be replaced"
            picture(f"endings-{name}-{answer}")
            if asked and answer == "Return":
                key("Return")
            elif asked:
                press_text("text:Replace")
            time.sleep(2)
            after = kept.read_bytes() == b"not to be replaced"
            seen[answer] = {"asked": asked, "untouched until then": untouched, "then": "kept" if after else "replaced"}
            if get(d) is not None:
                close_dialog(d)
            kept.write_bytes(b"not to be replaced") if answer == "Return" else None
        if "problem" not in seen:
            d, why = ask(name, f"{name} v1.2")
            seen["v1.2"] = sorted(p.name for p in place.iterdir() if p.name.startswith(f"{name} v"))
        good = "problem" not in seen and seen["Return"] == {"asked": True, "untouched until then": True, "then": "kept"} \
            and seen["Replace"] == {"asked": True, "untouched until then": True, "then": "replaced"} and seen["v1.2"] == [f"{name} v1.2.{ending}"]
        r["tries"] += 1
        r["right"] += good
        r["seen"].append({**seen, "ok": good})
    return {**r, "ok": r["right"] == r["tries"] == len(ways)}


def case_several():
    """LYNX's own dialog that opens several files (File > Import > Audio file...): a typed name, a typed path, a typed folder, and two files chosen in the list"""
    import math, struct, wave
    here = Path(out).resolve() / "sounds"
    (here / "more").mkdir(parents=True, exist_ok=True)
    for f in ("one.wav", "two.wav", "more/three.wav"):
        with wave.open(str(here / f), "wb") as x:
            x.setparams((1, 2, 44100, 0, "NONE", ""))
            x.writeframes(b"".join(struct.pack("<h", int(9000 * math.sin(i / 20))) for i in range(22050)))
    song = lambda: json.dumps(m.call("session.inspect"))  # noqa: E731
    r = {"right": 0, "seen": []}

    def choose(how, wanted):
        before = {x["id"] for x in windows()}
        why = press_text("menu:File") or press_text("menu:Import") or press_text("menu:Audio file...")
        d = None if why else new_dialog(before)
        if d is None:
            picture(f"several-{len(r['seen'])}-none")
            r["seen"].append({"how": how, "problem": why or "no dialog"})
            return
        was = song()
        name_field(d)
        for text in how:
            if callable(text):
                text(d)
            else:
                key("ctrl+a")
                type_text(text)
                time.sleep(0.4)
                key("Return")
            time.sleep(0.8)
        picture(f"several-{len(r['seen'])}")
        closed = get(d) is None
        if not closed:
            cancel(d)
        time.sleep(1.5)
        now = song()
        came = sorted(n for n in ("one", "two", "three") if now.count(n + ".wav") > was.count(n + ".wav") or now.count(f'"{n}"') > was.count(f'"{n}"'))
        good = closed and came == wanted
        r["right"] += good
        r["seen"].append({"how": [t if isinstance(t, str) else "list" for t in how], "came": came, "closed": closed, "ok": good})

    def both(d):  # (the first two files of the list: the folder "more" comes first)
        click(d["rect"][0] + 120, d["rect"][1] + 120)
        key("Home")
        key("Down")
        key("shift+Down")
        picture("several-list")
        q = (get(d) or d)["rect"]
        click(q[2] - 45, q[3] - 24)
    choose([str(here / "one.wav")], ["one"])
    choose([str(here), "two.wav"], ["two"])
    choose([str(here), "more", "three.wav"], ["three"])

    def said(d):  # (a name that is not there: a box says so, the dialog stays)
        box = [x for x in windows() if x["title"] == "File not found"]
        r["not there: said"] = bool(box) and get(d) is not None
        picture("several-not-found")
        key("Return")
        time.sleep(0.6)
        name_field(d)
    choose([str(here), "not there.wav", said, "one.wav"], ["one"])
    choose([str(here), both], ["one", "two"])
    return {**r, "ok": r["right"] == 5 and r.get("not there: said", False)}


EXTRA = {"sending": case_sending, "keys": case_keys, "several": case_several, "path": case_path, "places": case_places, "endings": case_endings, "typed": case_typed, "monitor": case_monitor, "two": case_two, "escape": case_escape, "overwrite": case_overwrite, "ontop": case_ontop, "under": case_under, "closes": case_closes, "again": case_again, "escapes": case_escapes, "run": case_run, "quit": case_quit}


def version():
    """this script's checksum and the commit it is from (both sides of a comparison must have used the same one)"""
    me = Path(__file__).resolve()
    git = lambda *a: subprocess.run(["git", "-C", str(repo), *a], capture_output=True, text=True).stdout.strip()  # noqa: E731
    path = "tests/round/dialogs192b.py"
    blob = git("hash-object", f"--path={path}", str(me))
    commit = next((git("rev-parse", c) for c in ("FETCH_HEAD", "HEAD") if blob and git("rev-parse", "-q", "--verify", f"{c}:{path}") == blob), "no commit")
    return {"sha256": hashlib.sha256(me.read_bytes().replace(b"\r\n", b"\n")).hexdigest(), "commit": commit}


test = version()
print(f"{label}: test script sha256 {test['sha256']} commit {test['commit']}", flush=True)
m = Lynx(ui_monkey.parse())
if "run" in cases:
    device = m.profile / "LYNX/audio-device.xml"
    device.parent.mkdir(parents=True, exist_ok=True)
    device.write_text('<?xml version="1.0" encoding="UTF-8"?>\n<DEVICESETUP deviceType="Hang test" audioOutputDeviceName="Answers"'
                      ' audioInputDeviceName="" audioDeviceRate="48000.0" audioDeviceBufferSize="512"/>\n')
if not m.start(""):
    sys.exit("dialogs192b: LYNX did not start")
m.call("ui.welcome", {"choice": "skip"})
time.sleep(2)
results, bad = [], 0
for case in cases:
    opened.clear()
    r = {"case": case, **EXTRA[case]()} if case in EXTRA else run(case)
    r["dialogs"] = list(opened)
    results.append({**r, "test": test})
    ok = "problem" not in r and r["ok"] if case in EXTRA else "problem" not in r and r["shown after a click"] == 100 and r["Escape closed it"] and r.get("opened again", True) and r.get("OK wrote the file", True)
    bad += not ok
    print(f"{label} {case}: {'ok' if ok else 'BAD'} {json.dumps(r)}", flush=True)
    if not m.alive():
        if case != "quit":
            print(f"{label}: LYNX is gone", flush=True)
            bad += 1
        break
    if (left := [x["title"] for x in windows() if x["id"] in DIALOGS]):  # (never one dialog on top of another)
        print(f"{label}: stopped, still open: {left}", flush=True)
        bad += len(cases) - len(results)
        break
    for _ in range(3):
        key("Escape")
(out / f"dialogs-{label}.json").write_text(json.dumps(results, indent=1))
if m.alive():
    m.proc.kill()
print(f"{label}: {bad} of {len(cases)} cases wrong", flush=True)
sys.exit(0 if report_only or not bad else 1)
