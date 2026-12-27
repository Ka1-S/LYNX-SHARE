#!/usr/bin/env python3
"""Round 192b, throw-away: can a real mouse or keyboard get more than one menu open at once? Windows, GitHub-hosted runners only.

  python menu_real.py <repo> <LYNX.exe> <out folder> [clicks=300]

0. counter-proof: two clicks through the API must give two open menus, or the count sees nothing. 1. real clicks (SendInput) in random
order on controls that open a menu and on others, never an Escape in between. 2. every key of the monkey's list pressed while a menu
is open. After each step the open menus are counted (JUCE names their windows "menu"; a submenu is one too, so places are printed)."""
import ctypes as c, ctypes.wintypes as w, json, random, sys, time
from pathlib import Path

repo, app, out = Path(sys.argv[1]).resolve(), sys.argv[2], sys.argv[3]
clicks = int(sys.argv[4]) if len(sys.argv) > 4 else 300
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
        sys.exit("menu_real: LYNX is gone")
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


def places():
    scale = (call("ui.window") or {}).get("scale", 1.0) or 1.0
    r = call("ui.list", {"limit": 2000})
    p = {}
    for x in (r.get("controls") or []) if isinstance(r, dict) else []:
        s = x.get("screen") or {}
        if x.get("id") and x.get("showing") and s.get("width", 0) > 4 and s.get("height", 0) > 4:
            p[x["id"]] = (int((s["x"] + s["width"] / 2) * scale), int((s["y"] + s["height"] / 2) * scale))
    return p


def press(at, button):
    m.xdo("mousemove", *at)
    m.xdo("click", button)


OPENERS = [("toolbar.layoutSwitch", 1), ("toolbar.stop", 3), ("toolbar.record", 3), ("toolbar.tempo", 3), ("browser.tree", 3)]
OTHERS = [("toolbar.stop", 1), ("toolbar.key", 1), ("toolbar.link", 1), ("toolbar.cpu", 1), ("browser.search", 1)]
result = {}
call("ui.welcome", {"choice": "skip"})
time.sleep(1)
call("ui.layout", {"style": "pattern"})
time.sleep(3)

for t in ("toolbar.stop", "toolbar.record"):
    call("ui.click", {"target": t, "right": True, "double": False, "at": {"x": 0.5, "y": 0.5}})
settle(0.4)
result["api_two_clicks"] = len(menus())
print("counter-proof, two API clicks:", result["api_two_clicks"], "menus open", flush=True)
ok = result["api_two_clicks"] == 2 and close_all()

at = places()
print("controls found:", [t for t, _ in OPENERS + OTHERS if t in at], flush=True)
opens = []
for t, b in OPENERS:
    if t in at:
        press(at[t], b)
        settle(0.4)
        n = len(menus())
        print(f"  real click on {t} (button {b}): {n} menu(s)", flush=True)
        if n:
            opens.append((t, b))
        close_all()
ok = ok and len(opens) >= 2

rng, seen, more, open_before = random.Random(192), {0: 0, 1: 0}, [], 0
for k in range(1, clicks + 1):
    if k % 20 == 1:
        close_all()
        call("ui.layout", {"style": "pattern"})  # (an item a click hit may have changed the layout)
        settle(0.6)
        at = places()
    before = len(menus())
    open_before += before > 0
    picks = [rng.choice(opens if rng.random() < 0.7 else OTHERS) for _ in range(2 if k % 3 == 0 else 1)]  # (every third time two at once)
    for t, b in picks:
        if t in at:
            press(at[t], b)
    settle(rng.choice((0.05, 0.12, 0.3)))
    now = menus()
    seen[len(now)] = seen.get(len(now), 0) + 1
    if len(now) > 1:
        more.append({"click": k, "picks": picks, "menus": now})
        close_all()
result["real_clicks"] = {"steps": clicks, "a menu was open before": open_before, "open menus afterwards": seen, "more than one": more}
print("real clicks:", json.dumps(result["real_clicks"]), flush=True)
ok = ok and open_before > clicks // 4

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
    at = places()
    if "toolbar.stop" in at:
        press(at["toolbar.stop"], 3)
    settle(0.3)
    before = len(menus())
    m.xdo("key", key)
    settle(0.3)
    now = menus()
    keys.append({"key": key, "before": before, "after": len(now), "menus": now if len(now) > 1 else []})
result["keys"] = keys
tried = [x for x in keys if x["before"] == 1]
print(f"keys: {len(keys)} pressed, {len(tried)} of them with one menu open; more than one afterwards:", json.dumps([x for x in keys if x["after"] > 1]), flush=True)
ok = ok and len(tried) > len(keys) * 0.8
result["input"] = {"sent": m.input.sent, "refused": m.input.failed}
result["test_ran_fully"] = bool(ok)
Path(out, "menu-real.json").write_text(json.dumps(result, indent=1))
print("input:", result["input"], "| the test ran fully:", bool(ok))
m.count, m.t0 = 0, time.time()
call("app.quit", {"discard": True})
time.sleep(5)
m.proc.kill()
sys.exit(0 if ok else 1)
