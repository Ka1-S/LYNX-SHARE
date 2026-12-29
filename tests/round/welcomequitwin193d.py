#!/usr/bin/env python3
"""Round 193d (197d's find): the first start's Welcome card ("Where are you coming from?") up, and a user who wants out, on
Windows with real mouse and keyboard input (SendInput, tools/wininput.py: only on a GitHub-hosted runner). From 197d's
aiquitwin197d.py (App, quit) and 192b's titlebuttons192b.py (the window's X as Windows places it).

  python welcomequitwin193d.py <repo> <head LYNX.exe> <base LYNX.exe (0.1.35.1)> <out folder> [<second base LYNX.exe>]

Rows in <out>/rows.txt, for <b> = base and head, each on a fresh profile without LYNX_TEST_MODE (so the card shows):
  <b>-altf4  Alt+F4 with the card up: exit 0 within 60 s, no crash file
  <b>-close  a real click on the window's X with the card up: the same
  <b>-esc    Esc with the card up: LYNX runs on, the card is answered (onboarding.txt choice=skip)
  <b>-altspace  Alt+Space with the card up: Windows' window menu (a "#32768" menu window of LYNX's) opens, once; Esc closes it
             and the card is still up, unanswered (no onboarding choice), LYNX running
  <b>-altspace-nocard  the same Alt+Space after Esc skipped the card: the window menu opens (both builds: the control)
  <b>-docked  (the coordinator) the card gone, a plug-in's window docked in the main window (an effect loaded and its editor
             opened by --demo, the setup only), a real click in it, Alt+F4: LYNX runs on (Alt+F4 there must not quit LYNX); the
             clicked point must be a native child window of the main window (WindowFromPoint, GA_ROOT: the docked route)
Builds: "rel" = 0.1.35.1, "base" = the second base (the welcome-quit head without the Alt+Space fix), "head". Each row is
judged on its own: the head's rows all PASS; base-altspace FAILs (the fix's red); <b>-docked PASSes on all three; rel-altf4's
red is printed. Exit 0 when that holds."""
import ctypes as c, ctypes.wintypes as w, os, re, subprocess, sys, tempfile, time
from pathlib import Path

repo, head, base, out = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), str(Path(sys.argv[3]).resolve()), Path(sys.argv[4]).resolve()
out.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(repo / "tools"))
import wininput  # noqa: E402

u = c.WinDLL("user32", use_last_error=True)
dwm = c.WinDLL("dwmapi")
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
for f, args, res in (("EnumWindows", [Enum, w.LPARAM], w.BOOL), ("GetForegroundWindow", [], w.HWND), ("GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                     ("IsWindowVisible", [w.HWND], w.BOOL), ("SetForegroundWindow", [w.HWND], w.BOOL),
                     ("GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD), ("GetWindowRect", [w.HWND, c.POINTER(w.RECT)], w.BOOL),
                     ("GetWindowLongW", [w.HWND, c.c_int], c.c_long), ("GetClassNameW", [w.HWND, w.LPWSTR, c.c_int], c.c_int), ("WindowFromPoint", [w.POINT], w.HWND), ("GetAncestor", [w.HWND, c.c_uint], w.HWND)):
    getattr(u, f).argtypes, getattr(u, f).restype = args, res
driver = wininput.Driver("Default")
rows = []


def row(name, ok, detail):
    line = f"{name} {'PASS' if ok else 'FAIL'} {detail}"
    print(line, flush=True)
    rows.append(line)


def title(h):
    t = c.create_unicode_buffer(300)
    u.GetWindowTextW(h, t, 300)
    return t.value


def windows(pid):
    found = []

    def one(h, _):
        p = w.DWORD()
        u.GetWindowThreadProcessId(h, c.byref(p))
        if p.value == pid and u.IsWindowVisible(h) and title(h):
            found.append(h)
        return True
    u.EnumWindows(Enum(one), 0)
    return found


def menus(pid):
    """Windows' menu windows (class "#32768") of the process, shown"""
    found = []

    def one(h, _):
        p, k = w.DWORD(), c.create_unicode_buffer(64)
        u.GetWindowThreadProcessId(h, c.byref(p))
        u.GetClassNameW(h, k, 64)
        if p.value == pid and u.IsWindowVisible(h) and k.value == "#32768":
            found.append(h)
        return True
    u.EnumWindows(Enum(one), 0)
    return found


def until(f, seconds, step=0.25):
    end = time.time() + seconds
    while time.time() < end:
        v = f()
        if v:
            return v
        time.sleep(step)
    return None


def click(x, y):
    driver.move(int(x), int(y)); time.sleep(0.15)
    driver.button(1, True, False); time.sleep(0.08); driver.button(1, False, True); time.sleep(0.4)


def chord(*names):
    driver.keys(list(names), True, False); time.sleep(0.08); driver.keys(list(reversed(names)), False, True); time.sleep(0.4)


def crash_files(profile, since):
    return [str(p.relative_to(profile)) for p in profile.rglob("*") if p.is_file() and p.stat().st_mtime > since - 1
            and ("crash" in str(p.relative_to(profile)).lower() or p.name.startswith("hang")) and p.name != "crash-reports.txt"]


def close_button(h):
    """the middle of the window's X as Windows draws it (192b's find: DWM's rectangle of the caption buttons)"""
    b, r = w.RECT(), w.RECT()
    u.GetWindowRect(h, c.byref(r))
    if dwm.DwmGetWindowAttribute(h, 5, c.byref(b), c.sizeof(b)) != 0 or b.right <= b.left:
        return None
    many = 3 if u.GetWindowLongW(h, -16) & 0x30000 else 1
    wide, top = (b.right - b.left) / many, max(r.top + b.top, 0)
    return int(r.left + b.left + wide * (many - 0.5)), (top + r.top + b.bottom) // 2


class App:
    def __init__(self, exe, profile, demo=False):
        self.profile = Path(profile)
        env = {k: v for k, v in os.environ.items() if k not in ("LYNX_OFFLINE", "LYNX_TEST_MODE")}
        env.update({"LYNX_PROFILE_DIR": str(self.profile), "LYNX_NO_FL": "1"})
        self.proc = subprocess.Popen([exe] + (["--demo"] if demo else []), env=env, stdin=subprocess.DEVNULL, stdout=open(out / f"{self.profile.name}.out", "ab"), stderr=subprocess.STDOUT)
        self.main = until(lambda: next((h for h in windows(self.proc.pid) if "LYNX SHARE" in title(h)), None), 120, 0.5)
        time.sleep(15)  # (the card comes after the window)

    def front(self):
        for _ in range(10):
            if u.GetForegroundWindow() == self.main:
                return True
            u.SetForegroundWindow(self.main); time.sleep(0.3)
        return u.GetForegroundWindow() == self.main

    def picture(self, tag):
        try:
            from PIL import ImageGrab
            ImageGrab.grab().save(out / f"{self.profile.name}-{tag}.png")
        except Exception as e:
            print(f"  no picture: {e}", flush=True)

    def wait_end(self, seconds=60):
        try:
            return self.proc.wait(seconds)
        except subprocess.TimeoutExpired:
            return None

    def stop(self):
        if self.proc.poll() is None:
            self.proc.kill(); self.proc.wait(20)


def cases(tag, exe, work):
    # Alt+F4 with the card up
    a = App(exe, work / f"{tag}-altf4")
    a.front(); a.picture("1-card"); fg = title(u.GetForegroundWindow()); t0 = time.time()
    chord("alt", "f4")
    code = a.wait_end()
    if code is None:
        a.picture("2-stuck")
    row(f"{tag}-altf4", code == 0 and not crash_files(a.profile, t0), f"exit {code}, {time.time() - t0:.1f} s, foreground '{fg}', crash files {crash_files(a.profile, t0) or 'none'}")
    a.stop()
    # the window's X with the card up
    b = App(exe, work / f"{tag}-close")
    b.front(); xy = close_button(b.main); t1 = time.time()
    if xy:
        click(*xy)
    code = b.wait_end()
    if code is None:
        b.picture("2-stuck")
    row(f"{tag}-close", xy is not None and code == 0 and not crash_files(b.profile, t1), f"X at {xy}; exit {code}, {time.time() - t1:.1f} s, crash files {crash_files(b.profile, t1) or 'none'}")
    b.stop()
    # Esc with the card up
    e = App(exe, work / f"{tag}-esc")
    e.front(); chord("escape"); time.sleep(3); e.picture("2-after-esc")
    onb = "".join(p.read_text(errors="replace") for p in e.profile.rglob("onboarding.txt"))
    choice = (re.search(r"choice=(\S*)", onb) or [None, ""])[1]
    running = e.proc.poll() is None
    row(f"{tag}-esc", running and choice == "skip", f"running {running}, onboarding choice '{choice}'")
    # (round 193d, 192d's (b)) Alt+Space without the card: the window menu (the control: as in 0.1.35.1)
    if running:
        e.front(); chord("alt", "space")
        shown = until(lambda: menus(e.proc.pid), 3)
        e.picture("3-altspace")
        chord("escape"); time.sleep(1.0)
        row(f"{tag}-altspace-nocard", bool(shown) and len(shown) == 1 and not menus(e.proc.pid), f"menus {len(shown or [])}, after Esc {len(menus(e.proc.pid))}")
    e.stop()
    # Alt+Space with the card up: the window menu as without the card; Esc closes it; the card stays, unanswered
    s = App(exe, work / f"{tag}-altspace")
    s.front(); s.picture("1-card"); chord("alt", "space")
    shown = until(lambda: menus(s.proc.pid), 3)
    s.picture("2-menu")
    many = len(shown or [])
    chord("escape"); time.sleep(1.5)
    again = len(menus(s.proc.pid))
    s.picture("3-after-esc")
    onb = "".join(p.read_text(errors="replace") for p in s.profile.rglob("onboarding.txt"))
    choice = (re.search(r"choice=(\S*)", onb) or [None, ""])[1]
    running = s.proc.poll() is None
    row(f"{tag}-altspace", many == 1 and again == 0 and running and choice == "",
        f"menus {many}, after Esc {again}, running {running}, onboarding choice '{choice}'")
    s.stop()


def docked(tag, exe, work):
    """the card gone, an effect's editor docked in the main window, a real click in it, Alt+F4: LYNX must run on"""
    sys.path.insert(0, str(repo / "examples"))
    import remote_control as rc
    a = App(exe, work / f"{tag}-docked", demo=True)
    m = None
    for disc in (a.profile / "control/connection.json", a.profile / "LYNX/control/connection.json"):
        if until(lambda: disc.exists(), 20):
            try:
                m = rc.Client(disc); m.call("ui.window"); break
            except Exception:
                m = None
    if m is None:
        row(f"{tag}-docked", False, "no remote control"); a.stop(); return
    try:
        m.call("ui.welcome", {"choice": "skip"}); time.sleep(2)
        effects = (m.call("effect.catalog", {"query": ""}) or {}).get("effects", [])
        effect = next((e for e in effects if e.get("type") != "hosted"), effects[0] if effects else None)
        i = m.call("session.inspect")
        m.call("effect.load", {"mixerIndex": 1, "effectId": effect["effectId"], "expectedProjectId": i["project"]["id"],
                               "expectedEpoch": i["controlEpoch"], "expectedRevision": i["revision"]}, write=True)
        m.call("ui.editor", {"insert": 1, "slot": 0}); time.sleep(2)
        ed = m.call("ui.find", {"target": "editor"})
        r = ed["control"]["screen"]
    except Exception as e:
        row(f"{tag}-docked", False, f"no docked editor: {e!r}"[:200]); a.stop(); return
    px, py = r["x"] + r["width"] // 2, r["y"] + 8
    a.front(); click(px, py); a.picture("1-docked")
    # (192d) the guard counts only when the editor is a native window of its own inside the main window (the docked
    # windows' key forwarder, where Alt+F4 closes that window), not a plain part of the main window's own native window
    hit = u.WindowFromPoint(w.POINT(px, py))
    root = u.GetAncestor(hit, 2) if hit else None  # (GA_ROOT)
    as_int = lambda h: int(getattr(h, "value", h) or 0)  # noqa: E731  (HWND values as plain ints, 192d)
    hit, root, main = as_int(hit), as_int(root), as_int(a.main)
    native = hit != 0 and hit != main and root == main
    t0 = time.time(); chord("alt", "f4"); time.sleep(3)
    a.picture("2-after-altf4")
    alive = a.proc.poll() is None
    still = False
    try:
        still = bool(m.call("ui.find", {"target": "editor"}).get("found")) if alive else False
    except Exception:
        pass
    row(f"{tag}-docked", native and alive and not crash_files(a.profile, t0),
        f"effect {effect.get('name')!r}; editor at {r}; the click's window {'a native child of the main window' if native else 'NOT a native child (hit ' + str(hit) + ', root ' + str(root) + ', main ' + str(main) + ')'}; after Alt+F4: LYNX running {alive}, editor still open {still}")
    a.stop()


def main():
    work = Path(tempfile.mkdtemp(prefix="welcomequit193d-"))
    builds = [("rel", base)] + ([("base", str(Path(sys.argv[5]).resolve()))] if len(sys.argv) > 5 else []) + [("head", head)]
    for tag, exe in builds:
        cases(tag, exe, work)
        docked(tag, exe, work)
    (out / "rows.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    has = lambda name, verdict: any(r.startswith(name + " " + verdict) for r in rows)  # noqa: E731
    green = all(" PASS " in r for r in rows if r.startswith("head-"))
    red = has("base-altspace", "FAIL") if len(builds) == 3 else has("rel-altspace", "FAIL")
    guard = all(has(f"{t}-docked", "PASS") for t, _ in builds)
    print("the head's rows: " + ("all PASS" if green else "NOT all PASS"))
    print("Alt+Space with the card up without the fix: " + ("FAIL (red, as it should be)" if red else "NOT red"))
    print("Alt+F4 in a docked plug-in window: LYNX runs on in " + ("every build" if guard else "NOT every build"))
    print("0.1.35.1, Alt+F4 with the card up: " + ("FAIL (the old fault)" if has("rel-altf4", "FAIL") else "PASS"))
    ok = green and red and guard
    print("welcomequitwin193d=" + ("OK" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
