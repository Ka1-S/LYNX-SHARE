#!/usr/bin/env python3
"""Round 192b: does a file dialog stay in front of the LYNX window it was opened from, and can it be used? Seen from outside, with real
mouse and keys, so it runs on any build, the released ones too.

  python dialogs192b.py <repo> <LYNX> <out folder> <label> [--cases export,main,...] [--report-only]

Windows: only on a GitHub-hosted runner (tools/wininput.py refuses elsewhere). Linux: on $DISPLAY (Xvfb with a window manager), needs
xdotool, xprop, xwininfo and ImageMagick's import; LYNX_FILE_DIALOG=builtin / native picks the dialog.

For each case: LYNX opens the dialog, the dialog is put over a part of the window it came from, that window is clicked, and the
windows' order is read again (a picture of the whole screen before and after). Then the dialog is cancelled, opened again and, in the
export case, a file is named and saved."""
import json, os, subprocess, sys, time
from pathlib import Path

repo, app, out, label = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), Path(sys.argv[3]).resolve(), sys.argv[4]
cases = sys.argv[sys.argv.index("--cases") + 1].split(",") if "--cases" in sys.argv else ["export", "main", "settings", "channel", "browser"]
report_only = "--report-only" in sys.argv
WIN = os.name == "nt"
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--app", app, "--out", str(out)] + (["--windows"] if WIN else ["--display", os.environ["DISPLAY"]])
import ui_monkey  # noqa: E402

os.environ["LYNX_DOCKED_PLUGINS"] = "0"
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
                         ("SetWindowPos", [w.HWND, w.HWND, c.c_int, c.c_int, c.c_int, c.c_int, w.UINT], w.BOOL)):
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
    m.xdo("key", k)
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


def new_window(before, wait=12, title=None):
    end = time.time() + wait
    while time.time() < end:
        for x in windows():
            if x["id"] not in before and x["title"] and x["title"] != "menu" and (title is None or title.lower() in x["title"].lower()):
                time.sleep(1.0)  # (it has come up and taken its size)
                return next((y for y in windows() if y["id"] == x["id"]), None)
        time.sleep(0.2)
    return None


def get(win):
    return next((x for x in windows() if x["id"] == win["id"]), None)


def main_window():
    return max(windows(), key=lambda x: (x["rect"][2] - x["rect"][0]) * (x["rect"][3] - x["rect"][1]))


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


def dialog_main():
    return failed(m.call("ui.action", {"id": "file.open"}))


def failed(r):
    return json.dumps(r)[:200] if isinstance(r, dict) and (r.get("error") or r.get("oserror")) else ""


def open_settings():
    before = {x["id"] for x in windows()}
    r = m.call("ui.action", {"id": "view.settings"})
    x = new_window(before)
    if x is None:
        return None, f"no Settings window: {json.dumps(r)[:200]}"
    why = press_text("text:Files")
    return (None, why) if why else (get(x), "")


def dialog_settings():
    return press_text("text:Choose...")


def open_channel():  # a channel's own window, floating (LYNX_DOCKED_PLUGINS=0 below): the first one with a Load button
    for ch in range(12):
        before = {x["id"] for x in windows()}
        m.call("ui.editor", {"channel": ch})
        x = new_window(before, 5)
        if x is None:
            continue
        if (m.call("ui.find", {"target": "load"}) or {}).get("found"):
            return x, ""
        key("Escape")
    return None, "no channel window with a Load button"


def dialog_channel():
    return press_text("load")


def dialog_browser():
    return failed(m.call("ui.click", {"target": "panelmenu:browser"})) or time.sleep(0.8) or failed(m.call("ui.click", {"target": "menu:Add folder..."}))


CASES = {"export": (open_export, dialog_export), "main": (open_main, dialog_main), "settings": (open_settings, dialog_settings),
         "channel": (open_channel, dialog_channel), "browser": (open_main, dialog_browser)}


def run(name):
    r = {"case": name}
    host, why = CASES[name][0]()
    if host is None:
        return {**r, "problem": why}
    before = {x["id"] for x in windows()}

    def dialog():
        problem = CASES[name][1]()
        d = None if problem else new_window(before)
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
    key("Escape")
    time.sleep(1.0)
    r["Escape closed it"] = get(d) is None
    if get(d) is not None:  # (as a user can: bring it back through the window manager, then Escape)
        if WIN:
            u.PostMessageW(d["id"], 0x10, 0, 0)
        else:
            sh("xdotool", "windowactivate", "--sync", d["id"])
            key("Escape")
        time.sleep(1.0)
        r["closed another way"] = get(d) is None
    if get(host) is None:
        return {**r, "problem": "the window is gone with its dialog"}
    if name == "export" and get(d) is None:
        d, why = dialog()
        r["opened again"] = d is not None
        if d is not None:
            target = out / f"named-{label}.wav"
            if not WIN and "zenity" not in d["class"].lower() and "kdialog" not in d["class"].lower():  # (JUCE's own: the name field, above the buttons)
                click(d["rect"][0] + (d["rect"][2] - d["rect"][0]) * 6 // 10, d["rect"][3] - 61)
            key("ctrl+a")
            type_text(str(target))
            time.sleep(0.5)
            picture(f"{name}-3-named")
            key("Return")
            end = time.time() + 60
            while time.time() < end and not target.exists():
                time.sleep(0.5)
            r["OK wrote the file"] = target.exists()
            picture(f"{name}-4-saved")
    return r


m = Lynx(ui_monkey.parse())
if not m.start(""):
    sys.exit("dialogs192b: LYNX did not start")
m.call("ui.welcome", {"choice": "skip"})
time.sleep(2)
results, bad = [], 0
for case in cases:
    r = run(case)
    results.append(r)
    ok = "problem" not in r and r["shown after a click"] == 100 and r["Escape closed it"] and r.get("opened again", True) and r.get("OK wrote the file", True)
    bad += not ok
    print(f"{label} {case}: {'ok' if ok else 'BAD'} {json.dumps(r)}", flush=True)
    if not m.alive():
        print(f"{label}: LYNX is gone", flush=True)
        bad += 1
        break
    for _ in range(3):
        key("Escape")
(out / f"dialogs-{label}.json").write_text(json.dumps(results, indent=1))
if m.alive():
    m.proc.kill()
print(f"{label}: {bad} of {len(cases)} cases wrong", flush=True)
sys.exit(0 if report_only or not bad else 1)
