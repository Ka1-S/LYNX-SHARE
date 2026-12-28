#!/usr/bin/env python3
"""Round 197d (192d's row, the coordinator's must): quit LYNX on Windows while the AI assistant's answer has stalled, with real
mouse and keyboard input (SendInput, tools/wininput.py: only on a GitHub-hosted runner).

  python aiquitwin197d.py <repo> <head LYNX.exe> <base LYNX.exe (0.1.35.1)> <out folder>

Rows ("<row> PASS|FAIL <detail>" lines in <out>/rows.txt; exit 0 all PASS, 1 a FAIL, 2 the check itself could not run):
  setup        Alt+F1 opens the panel; "Set up the AI assistant..." clicked; the key typed and Save key clicked: the key file is there
  stalled      "[stall] ..." typed and Send clicked; the fake server answers message_start and then nothing
  quit         Alt+F4 on the main window (its title written down first): exit code 0, no crash file, gone within 0.1.35.1's quit + 2 s
  base-quit    0.1.35.1 started and quit the same way (no assistant there): its time is the yardstick
  plain-quit   this build without LYNX_TEST_MODE (no assistant used): exit 0, no crash file
  quit-leftbehind  the quit again with LYNX_AI_TEST_STUCK_MS=5000 (the worker deaf for 5 s after cancel): exit 0, no crash
               file, and the log line "left to the process's end" (the clean exit beside a still running worker)
The fake server is tests/ai/fake_anthropic.py; LYNX reaches it only through LYNX_AI_BASE_URL, honoured with LYNX_TEST_MODE=1."""
import ctypes as c, ctypes.wintypes as w, os, re, subprocess, sys, tempfile, time
from pathlib import Path

repo, head, base, out = Path(sys.argv[1]).resolve(), str(Path(sys.argv[2]).resolve()), str(Path(sys.argv[3]).resolve()), Path(sys.argv[4]).resolve()
out.mkdir(parents=True, exist_ok=True)
sys.path.insert(0, str(repo / "tools"))
import wininput  # noqa: E402

u = c.WinDLL("user32", use_last_error=True)
u.SetProcessDpiAwarenessContext.argtypes = [c.c_void_p]
u.SetProcessDpiAwarenessContext(c.c_void_p(-4))
Enum = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
for f, args, res in (("EnumWindows", [Enum, w.LPARAM], w.BOOL), ("GetForegroundWindow", [], w.HWND), ("GetWindowTextW", [w.HWND, w.LPWSTR, c.c_int], c.c_int),
                     ("IsWindowVisible", [w.HWND], w.BOOL), ("SetForegroundWindow", [w.HWND], w.BOOL),
                     ("GetWindowThreadProcessId", [w.HWND, c.POINTER(w.DWORD)], w.DWORD)):
    getattr(u, f).argtypes, getattr(u, f).restype = args, res
driver = wininput.Driver("Default")
rows = []
KEY = "sk-ant-test-197d-win"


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


def type_text(s):
    for ch in s:
        for up in (0, 2):
            i = wininput.INPUT(); i.type = 1; i.u.ki = wininput.KEYBDINPUT(0, ord(ch), 4 | up, 0, 0); driver._send(i)
        time.sleep(0.03)


def place(log, name, seconds=20):
    pattern = re.compile(r"aiui " + re.escape(name) + r" (-?\d+) (-?\d+) (\d+) (\d+)\s*$")

    def look():
        try:
            hits = [pattern.search(l) for l in log.read_text(encoding="utf-8", errors="replace").splitlines()]
        except OSError:
            return None
        hits = [m for m in hits if m]
        if not hits:
            return None
        x, y, wd, ht = (int(v) for v in hits[-1].groups())
        return (x + wd // 2, y + ht // 2)
    return until(look, seconds)


def crash_files(profile, since):
    return [str(p.relative_to(profile)) for p in profile.rglob("*") if p.is_file() and p.stat().st_mtime > since - 1
            and ("crash" in str(p.relative_to(profile)).lower() or p.name.startswith("hang")) and p.name != "crash-reports.txt"]


class App:
    def __init__(self, exe, profile, test_mode, fake_url=None, extra=None):
        self.profile = Path(profile)
        env = {k: v for k, v in os.environ.items() if k not in ("LYNX_OFFLINE",)}
        env.update({"LYNX_PROFILE_DIR": str(self.profile), "LYNX_NO_FL": "1"})
        if test_mode:
            env["LYNX_TEST_MODE"] = "1"
        if fake_url:
            env["LYNX_AI_BASE_URL"] = fake_url
        env.update(extra or {})
        self.log = self.profile / "LYNX" / "test-mode.log"
        self.proc = subprocess.Popen([exe], env=env, stdin=subprocess.DEVNULL, stdout=open(out / f"{self.profile.name}.out", "ab"), stderr=subprocess.STDOUT)
        self.main = until(lambda: next((h for h in windows(self.proc.pid) if "LYNX SHARE" in title(h)), None), 120, 0.5)
        time.sleep(12)

    def skip_welcome(self):
        """The first start's Welcome overlay (without test mode) takes Alt+F4: its "Skip" button clicked for real, found
        through UI Automation (JUCE's accessibility); returns what happened"""
        try:
            import uiautomation as auto
        except Exception as e:
            return f"no uiautomation ({e})"
        self.front()
        for _ in range(20):
            win = auto.ControlFromHandle(self.main)
            hit = None
            for ctrl, _depth in auto.WalkControl(win, maxDepth=12):
                if (ctrl.Name or "").startswith("Skip"):
                    hit = ctrl
                    break
            if hit is not None:
                r = hit.BoundingRectangle
                click((r.left + r.right) // 2, (r.top + r.bottom) // 2)
                time.sleep(2)
                return f"clicked '{hit.Name}'"
            time.sleep(1)
        return "no Skip button found"

    def front(self):
        for _ in range(10):
            if u.GetForegroundWindow() == self.main:
                return True
            u.SetForegroundWindow(self.main); time.sleep(0.3)
        return u.GetForegroundWindow() == self.main

    def quit(self):
        """Alt+F4 on the main window: (exit code or None, seconds, the foreground title when pressed)"""
        self.front()
        fg = title(u.GetForegroundWindow())
        t0 = time.time()
        chord("alt", "f4")
        try:
            code = self.proc.wait(60)
        except subprocess.TimeoutExpired:
            code = None
            try:  # (what was on the screen, and the process's windows, when it did not end)
                from PIL import ImageGrab
                ImageGrab.grab().save(out / f"{self.profile.name}-stuck.png")
            except Exception as e:
                print(f"  no picture: {e}", flush=True)
            print(f"  {self.profile.name}: still running after Alt+F4; its windows: {[title(h) for h in windows(self.proc.pid)]}", flush=True)
            self.proc.kill(); self.proc.wait(20)
        return code, time.time() - t0, fg, t0


def main():
    work = Path(tempfile.mkdtemp(prefix="aiquit197d-"))
    port_file, log = work / "port.txt", out / "requests.jsonl"
    fake = subprocess.Popen([sys.executable, "-I", str(repo / "tests/ai/fake_anthropic.py"), "--key", KEY, "--log", str(log), "--port-file", str(port_file)])
    if not until(lambda: port_file.exists() and port_file.read_text().strip(), 20):
        print("aiquitwin197d: the fake server did not start"); return 2
    url = "http://127.0.0.1:" + port_file.read_text().strip()

    # 0.1.35.1's quit: the yardstick
    b = App(base, work / "base", test_mode=True)
    if not b.main:
        print("aiquitwin197d: 0.1.35.1 did not open a window"); return 2
    bcode, btook, bfg, bt0 = b.quit()
    row("base-quit", bcode == 0 and not crash_files(b.profile, bt0), f"exit {bcode}, {btook:.1f} s, foreground '{bfg}', crash files {crash_files(b.profile, bt0) or 'none'}")

    # 0.1.35.1 without test mode too (the yardstick for the plain quit below)
    bp = App(base, work / "baseplain", test_mode=False)
    bpskip = bp.skip_welcome()
    bpcode, bptook, bpfg, bpt0 = bp.quit()
    row("base-plain-quit", bpcode == 0 and not crash_files(bp.profile, bpt0), f"Welcome: {bpskip}; exit {bpcode}, {bptook:.1f} s, foreground '{bpfg}', crash files {crash_files(bp.profile, bpt0) or 'none'}")

    # this build, no test mode, nothing of the assistant used
    p = App(head, work / "plain", test_mode=False)
    pskip = p.skip_welcome()
    pcode, ptook, pfg, pt0 = p.quit()
    row("plain-quit", pcode == 0 and not crash_files(p.profile, pt0) and (bpcode != 0 or ptook <= bptook + 2.0), f"Welcome: {pskip}; (0.1.35.1: exit {bpcode}, {bptook:.1f} s) exit {pcode}, {ptook:.1f} s, foreground '{pfg}', crash files {crash_files(p.profile, pt0) or 'none'}")

    # this build, the assistant waiting on a stalled answer
    a = App(head, work / "ai", test_mode=True, fake_url=url)
    if not a.main:
        print("aiquitwin197d: LYNX did not open a window"); return 2
    a.front(); chord("alt", "f1"); time.sleep(3)
    xy = place(a.log, "setup", 20)
    if xy:
        click(*xy); time.sleep(2)
    key_xy, save_xy = place(a.log, "setup-key", 15), place(a.log, "setup-save", 5)
    if key_xy and save_xy:
        click(*key_xy); chord("ctrl", "a"); type_text(KEY); click(*save_xy); time.sleep(1); chord("escape"); time.sleep(1)
    secret = a.profile / "LYNX" / "control" / "ai-assistant-secret.bin"
    row("setup", secret.exists() and KEY.encode() not in secret.read_bytes(), f"key file {'there' if secret.exists() else 'missing'} (DPAPI: the key not in it as text)")
    a.front(); time.sleep(0.5)
    if not place(a.log, "input", 5):
        chord("alt", "f1"); time.sleep(3)
    in_xy, send_xy = place(a.log, "input", 15), place(a.log, "send", 5)
    sent_at = time.time()
    if in_xy and send_xy:
        click(*in_xy); type_text("[stall] take a moment"); click(*send_xy)
    stalled = until(lambda: log.exists() and any("[stall]" in l for l in log.read_text(encoding="utf-8").splitlines()), 20)
    row("stalled", bool(stalled), f"the request reached the fake server: {bool(stalled)} ({time.time() - sent_at:.1f} s)")
    time.sleep(3)
    code, took, fg, t0 = a.quit()
    crashes = crash_files(a.profile, t0)
    note = ""
    try:
        note = next((l for l in reversed(a.log.read_text(encoding="utf-8", errors="replace").splitlines()) if "aiui quit" in l), "")
    except OSError:
        pass
    row("quit", code == 0 and not crashes and took <= btook + 2.0,
        f"exit {code}, {took:.1f} s (0.1.35.1 {btook:.1f} s, limit {btook + 2.0:.1f} s), foreground '{fg}', crash files {crashes or 'none'}{(' | ' + note[-120:]) if note else ''}")

    # the same with the worker kept busy 5 s after cancel (LYNX_AI_TEST_STUCK_MS, test mode only, 192d): the quit's 2 s run
    # out, the session is left to the process's end, and LYNX still leaves cleanly
    s = App(head, work / "ai", test_mode=True, fake_url=url, extra={"LYNX_AI_TEST_STUCK_MS": "5000"})
    s.front(); chord("alt", "f1"); time.sleep(3)
    in_xy, send_xy = place(s.log, "input", 15), place(s.log, "send", 5)
    if in_xy and send_xy:
        click(*in_xy); type_text("[stall] another moment"); click(*send_xy)
    time.sleep(4)
    code2, took2, fg2, t2 = s.quit()
    crashes2 = crash_files(s.profile, t2)
    left = sum(1 for l in s.log.read_text(encoding="utf-8", errors="replace").splitlines() if "left to the process's end" in l) if s.log.exists() else 0
    row("quit-leftbehind", code2 == 0 and not crashes2 and left >= 1,
        f"exit {code2}, {took2:.1f} s, foreground '{fg2}', crash files {crashes2 or 'none'}, 'left to the process's end' lines {left}")
    fake.kill()
    (out / "rows.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    return 0 if all(" PASS " in r for r in rows) else 1


if __name__ == "__main__":
    sys.exit(main())
