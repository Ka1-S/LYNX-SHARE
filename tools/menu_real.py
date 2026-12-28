#!/usr/bin/env python3
"""Can a real mouse or keyboard get more than one menu open at once? (round 192b's throw-away, kept and widened by round 196t:
QUEUE-0.1.37 line 92). Windows, GitHub-hosted runners only (tools/wininput.py's hidden desktop); .github/workflows/menu-real.yml.

    python tools/menu_real.py <repo> <LYNX.exe> <out folder> [clicks per layout=120]

The UI monkey's API clicks pile menus up (ui.click gives the press to the control, an open menu never sees it): the 46 stalls of
main 03aabe0b1f were that kind (run 52081452489: 322 real clicks + 96 keys never more than one menu, Pattern layout, five
menus). This checks what that run left out, all with real input (SendInput) and the open menus counted after each step (JUCE
names their windows "menu"; a submenu is one too):
  0. control: two API clicks must leave two menus open, or the count sees nothing;
  1. per layout (Pattern, Clip-launch, Simple): real clicks in random order on the controls that open a menu and on others;
  2. submenus: a menu opened by a real click, the pointer walked down its items until a submenu opens (two menus, as it should),
     then a real click on another control that opens a menu: one menu must be left;
  3. a plug-in window (channel 0's editor, its own top-level window): a real right-click on its controls until one opens a menu,
     then a real click in the main window, and the other way round;
  4. every key of the monkey's list pressed while a menu is open (Pattern layout).
menu-real.json: the counts, and every step that left more than one menu (besides a menu and its own submenu).
Exit 0: ran fully, never more than one; 1: a step left more than one menu (a finding: name the step); 2: did not run fully."""
import ctypes as c, ctypes.wintypes as w, json, random, sys, time
from pathlib import Path

repo, app, out = Path(sys.argv[1]).resolve(), sys.argv[2], sys.argv[3]
clicks = int(sys.argv[4]) if len(sys.argv) > 4 else 120
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--windows", "--os-input", "--app", app, "--out", out, "--layout", "pattern"]
import ui_monkey  # noqa: E402

user = c.WinDLL("user32", use_last_error=True)
EnumProc = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.EnumDesktopWindows.argtypes = [w.HANDLE, EnumProc, w.LPARAM]
user.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
user.IsWindowVisible.argtypes = [w.HWND]
user.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
user.GetWindowRect.argtypes = [w.HWND, c.POINTER(w.RECT)]

m = ui_monkey.Monkey(ui_monkey.parse())
if not m.start(""):
    sys.exit("menu_real: LYNX did not start")


def menus():
    found = []

    def one(h, _):
        pid, name, r = w.DWORD(), c.create_unicode_buffer(80), w.RECT()
        user.GetWindowThreadProcessId(h, c.byref(pid))
        if pid.value == m.proc.pid and user.IsWindowVisible(h):
            user.GetWindowTextW(h, name, 80)
            if name.value == "menu":
                user.GetWindowRect(h, c.byref(r))
                found.append((r.left, r.top, r.right, r.bottom))
        return True
    user.EnumDesktopWindows(m.input.desk, EnumProc(one), 0)
    return found


def call(op, args=None):
    if not m.alive():
        finish(2, "LYNX is gone")
    return m.call(op, args)


def settle(seconds=0.12):
    time.sleep(seconds)
    call("ui.window")


def close_all():
    for _ in range(15):
        if not menus():
            return True
        m.xdo("key", "Escape")
        settle()
    return not menus()


def controls():
    scale = (call("ui.window") or {}).get("scale", 1.0) or 1.0
    r = call("ui.list", {"limit": 2000})
    out_ = {}
    for x in (r.get("controls") or []) if isinstance(r, dict) else []:
        s = x.get("screen") or {}
        if x.get("id") and x.get("showing") and s.get("width", 0) > 4 and s.get("height", 0) > 4:
            out_[x["id"]] = (int((s["x"] + s["width"] / 2) * scale), int((s["y"] + s["height"] / 2) * scale),
                             int(s["x"] * scale), int(s["y"] * scale), int(s["width"] * scale), int(s["height"] * scale))
    return out_


def press(at, button):
    m.xdo("mousemove", at[0], at[1])
    m.xdo("click", button)


def nested(rects):
    """Two menus where the second starts beside the first (a submenu at its side) count as one menu and its submenu."""
    if len(rects) != 2:
        return False
    a, b = sorted(rects)
    return abs(b[0] - a[2]) < 40 or abs(a[0] - b[2]) < 40


result, more = {}, []
ok = True


def finish(code, why=""):
    result["more_than_one"] = more
    result["input"] = {"sent": m.input.sent, "refused": m.input.failed}
    result["test_ran_fully"] = code != 2
    result["why"] = why
    Path(out, "menu-real.json").write_text(json.dumps(result, indent=1))
    print("menu_real:", why or ("never more than one menu" if code == 0 else "MORE THAN ONE MENU"), "| input:", result["input"], flush=True)
    try:
        m.call("app.quit", {"discard": True})
        time.sleep(5)
    finally:
        m.proc.kill()
    sys.exit(code)


def counted(step, picks):
    now = menus()
    if len(now) > 1 and not nested(now):
        more.append({"step": step, "picks": picks, "menus": now})
        print(f"  MORE THAN ONE: {step} {picks} -> {now}", flush=True)
    return now


call("ui.welcome", {"choice": "skip"})
time.sleep(1)
call("ui.layout", {"style": "pattern"})
time.sleep(3)

# 0. the control
for t in ("toolbar.stop", "toolbar.record"):
    call("ui.click", {"target": t, "right": True, "double": False, "at": {"x": 0.5, "y": 0.5}})
settle(0.4)
result["api_two_clicks"] = len(menus())
print("control, two API clicks:", result["api_two_clicks"], "menus open", flush=True)
if result["api_two_clicks"] != 2 or not close_all():
    finish(2, "the control did not see two menus: the count proves nothing")

CANDIDATES = [("toolbar.layoutSwitch", 1), ("toolbar.stop", 3), ("toolbar.record", 3), ("toolbar.tempo", 3), ("browser.tree", 3),
              ("toolbar.pattern", 3), ("toolbar.snap", 1), ("toolbar.key", 3)]
OTHERS = [("toolbar.stop", 1), ("toolbar.key", 1), ("toolbar.link", 1), ("toolbar.cpu", 1), ("browser.search", 1)]
rng = random.Random(196)
result["layouts"] = {}
openers_pattern = []

# 1. per layout
for layout in ("pattern", "clipLaunch", "simple"):
    close_all()
    call("ui.layout", {"style": layout})
    settle(2.0)
    at = controls()
    opens = []
    for t, b in CANDIDATES:
        if t in at:
            press(at[t], b)
            settle(0.4)
            if menus():
                opens.append((t, b))
            close_all()
    print(f"{layout}: openers {opens}", flush=True)
    if layout == "pattern":
        openers_pattern = opens
    seen, open_before = {}, 0
    for k in range(1, clicks + 1):
        if k % 20 == 1:
            close_all()
            call("ui.layout", {"style": layout})  # (an item a click hit may have changed the layout)
            settle(0.6)
            at = controls()
        open_before += len(menus()) > 0
        pool = opens if opens and rng.random() < 0.7 else OTHERS
        picks = [rng.choice(pool) for _ in range(2 if k % 3 == 0 else 1)]
        for t, b in picks:
            if t in at:
                press(at[t], b)
        settle(rng.choice((0.05, 0.12, 0.3)))
        now = counted(f"{layout} click {k}", picks)
        seen[len(now)] = seen.get(len(now), 0) + 1
        if len(now) > 1:
            close_all()
    result["layouts"][layout] = {"openers": opens, "steps": clicks, "a menu was open before": open_before, "open menus afterwards": seen}
    print(f"{layout}: {json.dumps(result['layouts'][layout])}", flush=True)
    ok = ok and len(opens) >= 1 and open_before > clicks // 5

# 2. submenus
close_all()
call("ui.layout", {"style": "pattern"})
settle(1.0)
at = controls()
subs = []
for t, b in openers_pattern + [("browser.tree", 3)]:
    if t not in at:
        continue
    press(at[t], b)
    settle(0.4)
    first = menus()
    if len(first) != 1:
        close_all()
        continue
    l, top, r, bottom = first[0]
    found = None
    for y in range(top + 8, bottom - 4, 6):  # (the pointer down the items: a submenu opens on hover)
        m.xdo("mousemove", (l + r) // 2, y)
        time.sleep(0.25)
        now = menus()
        if len(now) == 2:
            found = y
            break
    if found is None:
        close_all()
        continue
    others = [(o, ob) for o, ob in openers_pattern if o != t and o in at]
    if not others:
        close_all()
        continue
    o, ob = others[0]
    press(at[o], ob)
    settle(0.4)
    now = counted(f"submenu of {t} open, real click on {o}", [[t, b], [o, ob]])
    subs.append({"menu": t, "submenu_at_y": found, "then": o, "menus_after": len(now)})
    close_all()
result["submenus"] = subs
print("submenus:", json.dumps(subs), flush=True)
ok = ok and len(subs) >= 1

# 3. a plug-in window
close_all()
ed = call("ui.editor", {"channel": 0})
settle(1.5)
scr = ed.get("screen") if isinstance(ed, dict) else None
plug = {"window": scr}
if isinstance(scr, dict):
    scale = (call("ui.window") or {}).get("scale", 1.0) or 1.0
    x0, y0, x1, y1 = (scr["x"] * scale, scr["y"] * scale, (scr["x"] + scr["width"]) * scale, (scr["y"] + scr["height"]) * scale)
    inside = [(t, p) for t, p in controls().items() if x0 <= p[0] < x1 and y0 + 20 <= p[1] < y1]
    rng.shuffle(inside)
    plug["controls_inside"] = len(inside)
    # (its named controls first; then, as a user would, right-clicks over a grid of the window: run 52212830695 found no
    # named control there that opens a menu)
    grid = [("grid %d,%d" % (gx, gy), (int(x0 + (x1 - x0) * (gx + 0.5) / 10), int(y0 + 24 + (y1 - y0 - 28) * (gy + 0.5) / 6)))
            for gy in range(6) for gx in range(10)]
    opener = None
    for t, p in inside[:40] + grid:
        press(p, 3)
        settle(0.4)
        if menus():
            opener = (t, p)
            close_all()
            break
        close_all()
    plug["opener"] = opener[0] if opener else None
    main_at = controls()
    mains = [(t, b) for t, b in openers_pattern if t in main_at]
    if opener and mains:
        cases = []
        for k in range(10):
            mt, mb = mains[k % len(mains)]
            press(opener[1], 3)  # plug-in menu open, real click on a main-window menu control
            settle(0.4)
            press(main_at[mt], mb)
            settle(0.4)
            cases.append(len(counted(f"plug-in menu open, real click on {mt}", [opener[0], mt])))
            close_all()
            press(main_at[mt], mb)  # and the other way round
            settle(0.4)
            press(opener[1], 3)
            settle(0.4)
            cases.append(len(counted(f"{mt} menu open, real right-click in the plug-in window", [mt, opener[0]])))
            close_all()
        plug["menus_after"] = cases
    ok = ok and opener is not None and bool(mains)
result["plugin_window"] = plug
print("plug-in window:", json.dumps(plug), flush=True)

# 4. keys with a menu open
close_all()
keys = []
for key in dict.fromkeys(ui_monkey.KEYS):
    if ui_monkey.key_not_sent(key):
        continue
    if not close_all():
        print("  a menu does not close before", key, flush=True)
        ok = False
        break
    m.xdo("key", "Escape")  # (a dialog the last key opened)
    call("ui.layout", {"style": "pattern"})
    settle(0.3)
    at = controls()
    if "toolbar.stop" in at:
        press(at["toolbar.stop"], 3)
    settle(0.3)
    before = len(menus())
    m.xdo("key", key)
    settle(0.3)
    now = counted(f"key {key} with a menu open", [key])
    keys.append({"key": key, "before": before, "after": len(now)})
result["keys"] = keys
tried = [x for x in keys if x["before"] == 1]
print(f"keys: {len(keys)} pressed, {len(tried)} with one menu open", flush=True)
ok = ok and len(tried) > len(keys) * 0.8

finish(2 if not ok else (1 if more else 0), "" if ok else "some part did not run fully (see the counts)")
