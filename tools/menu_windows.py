#!/usr/bin/env python3
"""Round 192b, throw-away: does a closed menu leave anything behind, and what does a menu left open cost? Windows, GitHub-hosted
runners only (real keys through tools/wininput.py on a hidden desktop).

  python menu_windows.py <repo> <LYNX.exe> <out folder> [closed=400] [open=60]

Part 1: a menu is opened through the API and closed with Escape, `closed` times; every 50 times what LYNX holds is counted (top-level
windows, GDI and USER objects, handles, private memory) and how long opening took. Part 2: `open` menus are left open, the same counts
every 10; then Escape until they are gone, and the counts once more. result.json has the numbers, the output the table."""
import ctypes as c, ctypes.wintypes as w, json, statistics as st, sys, time
from pathlib import Path

repo, app, out = Path(sys.argv[1]).resolve(), sys.argv[2], sys.argv[3]
closed, opened = (int(sys.argv[4]) if len(sys.argv) > 4 else 400), (int(sys.argv[5]) if len(sys.argv) > 5 else 60)
sys.path.insert(0, str(repo / "tools"))
sys.argv = ["ui_monkey.py", "--windows", "--os-input", "--app", app, "--out", out, "--layout", "pattern"]
import ui_monkey  # noqa: E402

user, kernel, psapi = c.WinDLL("user32", use_last_error=True), c.WinDLL("kernel32", use_last_error=True), c.WinDLL("psapi", use_last_error=True)
EnumProc = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.EnumDesktopWindows.argtypes = [w.HANDLE, EnumProc, w.LPARAM]
user.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
user.IsWindowVisible.argtypes = [w.HWND]
user.GetGuiResources.argtypes = [w.HANDLE, w.DWORD]
user.GetGuiResources.restype = w.DWORD
kernel.OpenProcess.argtypes = [w.DWORD, w.BOOL, w.DWORD]
kernel.OpenProcess.restype = w.HANDLE
kernel.GetProcessHandleCount.argtypes = [w.HANDLE, c.POINTER(w.DWORD)]


class MEM(c.Structure):
    _fields_ = [("cb", w.DWORD), ("PageFaultCount", w.DWORD)] + [(n, c.c_size_t) for n in (
        "PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage", "QuotaPagedPoolUsage", "QuotaPeakNonPagedPoolUsage",
        "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage", "PrivateUsage")]


psapi.GetProcessMemoryInfo.argtypes = [w.HANDLE, c.POINTER(MEM), w.DWORD]

m = ui_monkey.Monkey(ui_monkey.parse())
if not m.start(""):
    sys.exit("menu_windows: LYNX did not start")
proc = kernel.OpenProcess(0x0400 | 0x0010, False, m.proc.pid)  # PROCESS_QUERY_INFORMATION | PROCESS_VM_READ
if not proc:
    sys.exit(f"menu_windows: OpenProcess {c.get_last_error()}")


def windows():
    all_, seen = [], []

    def one(h, _):
        pid = w.DWORD()
        user.GetWindowThreadProcessId(h, c.byref(pid))
        if pid.value == m.proc.pid:
            all_.append(h)
            if user.IsWindowVisible(h):
                seen.append(h)
        return True
    user.EnumDesktopWindows(m.input.desk, EnumProc(one), 0)
    return len(all_), len(seen)


def counts():
    mem, handles = MEM(cb=c.sizeof(MEM)), w.DWORD()
    psapi.GetProcessMemoryInfo(proc, c.byref(mem), c.sizeof(MEM))
    kernel.GetProcessHandleCount(proc, c.byref(handles))
    a, v = windows()
    return {"windows": a, "visible": v, "gdi": user.GetGuiResources(proc, 0), "user": user.GetGuiResources(proc, 1), "handles": handles.value,
            "private_mb": round(mem.PrivateUsage / 1048576, 1)}


def call(op, args=None):
    if not m.alive():
        sys.exit("menu_windows: LYNX is gone")
    return m.call(op, args)


def open_menu(t):
    """ms until the click is answered and the window's thread answers again"""
    a = time.perf_counter()
    call("ui.click", {"target": t[0], "right": t[1], "double": False, "at": {"x": 0.5, "y": 0.5}})
    call("ui.window")
    return (time.perf_counter() - a) * 1000


def escape():
    m.xdo("key", "Escape")
    call("ui.window")


def closes(before, tries=12):
    for _ in range(tries):
        escape()
        time.sleep(0.15)
        if windows()[1] <= before:
            return True
    return False


call("ui.welcome", {"choice": "skip"})
time.sleep(1)
call("ui.layout", {"style": "pattern"})
time.sleep(3)
base = counts()
print("LYNX as started:", base, flush=True)
menus = []  # (the controls that open a menu which Escape closes again)
for t in (("toolbar.layoutSwitch", False), ("toolbar.stop", True), ("toolbar.key", False), ("toolbar.key", True), ("toolbar.record", True),
          ("toolbar.tempo", True), ("toolbar.link", True), ("browser.tree", True)):
    v = windows()[1]
    open_menu(t)
    time.sleep(0.4)
    more = windows()[1] - v
    ok = more > 0 and closes(v)
    print(f"  {t[0]}{' (right click)' if t[1] else ''}: {more} windows more, closed by Escape: {ok}", flush=True)
    if ok:
        menus.append(t)
    elif more > 0:
        closes(v)
if len(menus) < 2:
    sys.exit("menu_windows: fewer than two menus opened")

result = {"as_started": base, "menus": menus, "closed": [], "open": []}
row = "%-22s %8s %8s %8s %8s %8s %11s %9s %9s"
head = ("", "windows", "visible", "GDI", "USER", "handles", "private MB", "open ms", "longest")


def note(where, name, times):
    n = dict(counts(), n=name, open_ms=round(st.median(times), 1) if times else None, longest_ms=round(max(times), 1) if times else None)
    result[where].append(n)
    print(row % (name, n["windows"], n["visible"], n["gdi"], n["user"], n["handles"], n["private_mb"], n["open_ms"] or "", n["longest_ms"] or ""), flush=True)


print("\nMenus opened and closed again\n" + row % head)
v0, times, stuck = windows()[1], [], 0
for k in range(1, closed + 1):
    times.append(open_menu(menus[k % len(menus)]))
    escape()
    if k % 50 == 0 or windows()[1] > v0 + 12:
        stuck += 0 if closes(v0, 40) else 1
    if k % 50 == 0:
        time.sleep(1.5)
        note("closed", f"after {k}", times)
        times = []
result["not_closed"] = stuck
print("times that menus stayed open after 40 Escapes:", stuck)

print("\nMenus left open\n" + row % head)
note("open", "before", [])
v0 = windows()[1]
for k in range(1, opened + 1):
    times.append(open_menu(menus[k % len(menus)]))
    if k % 10 == 0:
        note("open", f"{k} opened", times)
        times = []
result["gone_again"] = closes(v0, 4 * opened)
time.sleep(5)
note("open", "all closed", [])
Path(out, "menu-result.json").write_text(json.dumps(result, indent=1))
print("closed again:", result["gone_again"])
m.count = 0
m.t0 = time.time()
call("app.quit", {"discard": True})
time.sleep(5)
m.proc.kill()
