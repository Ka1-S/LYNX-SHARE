#!/usr/bin/env python3
"""Round 192a (#572): the rows of longsession192a.py in the real LYNX on Windows, with real mouse clicks; any build, the released ones too.

  python longsessionwin192a.py <repo> <LYNX.exe> <out folder> <label> <folder of the slow test plug-ins>

Only on a GitHub-hosted runner (it uses realtimeload192a.py's tools). A plug-in's window is opened and closed by clicks on its channel until the session's
60 steps no longer hold the start's; LYNX then ends without closing. The next LYNX starts as from its icon, in the same profile; its own files say how.
  long-killed   ended from outside (TerminateProcess, as the Task Manager does): that start is a normal one
  long-crashed  ended by a fault in it (an access violation): the same
  short-killed  ended after two windows, the start still in its steps: a normal one
  early-killed  a start ended before it was through: a safe one, as before
Exit code: 0 all right, 1 one wrong, 3 one that did not happen."""
import sys
from pathlib import Path

src = (Path(sys.argv[1]).resolve() / "tests/round/realtimeload192a.py").read_text(encoding="utf-8")
exec(compile(src[:src.index("\ncable = Cable()")], "realtimeload192a.py", "exec"))  # (its functions; its rows are not run)


class NoCable:
    pid = 0


cable, k, WINDOWS = NoCable(), c.WinDLL("kernel32", use_last_error=True), 15
k.OpenProcess.restype, k.OpenProcess.argtypes = w.HANDLE, [w.DWORD, w.BOOL, w.DWORD]
k.CreateRemoteThread.argtypes = [w.HANDLE, c.c_void_p, c.c_size_t, c.c_void_p, c.c_void_p, w.DWORD, c.c_void_p]


def profile(x):
    return x.m.profile / "LYNX"


def session(p, pid):
    try:
        return (p / f"sessions/session-{pid}.txt").read_text(errors="replace").splitlines()
    except OSError:
        return []


def steps(p, pid):
    return [s[14:] for s in session(p, pid) if s.startswith("step=")]


def click_name(x):  # the Synth channel's name in the Channel rack: left of its first step
    f = x.m.call("ui.find", {"target": "channelRack", "cell": {"row": 1, "column": 0}})
    if not isinstance(f, dict) or not f.get("found"):
        return False
    s, scale = f["control"]["screen"], (x.m.call("ui.window") or {}).get("scale", 1.0) or 1.0
    click((s["x"] + s["width"] / 2 - 106) * scale, (s["y"] + s["height"] / 2) * scale)
    return True


def end(proc, crash):  # what it left is seen by the next start
    if crash:
        h = k.OpenProcess(0x1F0FFF, False, proc.pid)
        k.CreateRemoteThread(h, None, 0, 16, None, 0, None)  # (a thread of it that starts where no code is: an access violation)
    else:
        proc.kill()
    try:
        proc.wait(90)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(20)
        return None
    time.sleep(1)
    return proc.returncode


def start(x):  # as from its icon: no remote control, no test mode
    env = {n: v for n, v in x.m.env().items() if not n.startswith("LYNX_CONTROL") and n != "LYNX_TEST_MODE"}
    x.proc = subprocess.Popen([app], env=env, stdin=subprocess.DEVNULL, stdout=x.log, stderr=subprocess.STDOUT, cwd=str(x.out))
    return x.proc


def row(kind):
    x = Lynx(0)
    p, r = profile(x), {"row": kind, "windows": 0}
    try:
        x.m.call("ui.open", {"file": str(out / "load.lynx")})
        until(lambda: x.main() and "load" in text(x.main()), 60)
        x.m.call("ui.show", {"panel": "channelRack"})
        x.front(x.main())
        time.sleep(2)
        r["found"] = str(x.m.call("ui.find", {"target": "channelRack", "cell": {"row": 1, "column": 0}}))[:400]
        r["start noted"] = bool(until(lambda: "start-up finished" in steps(p, x.proc.pid), 20))
        many = 1 if kind == "early-killed" else 2 if kind == "short-killed" else WINDOWS
        for _ in range(many + 5):  # (a click on the channel opens its plug-in's window; that window's own close message shuts it)
            if r["windows"] == many:
                break
            x.front(x.main())
            h = click_name(x) and until(lambda: x.named("Synth ["), 8)
            if not h:
                picture(x, f"{kind}-no-window")
                continue
            r["windows"] += 1
            time.sleep(0.4)
            u.PostMessageW(h, 0x10, 0, 0)
            until(lambda: not x.named("Synth ["), 8)
            time.sleep(0.2)
        s = steps(p, x.proc.pid)
        r["steps"], r["start still in them"] = len(s), "start-up finished" in s
        picture(x, f"{kind}-worked")
        if kind == "early-killed":
            r["closed"] = x.close()["code"]
            x.log = open(x.out / "lynx.out", "ab")
            q = start(x)
            r["early"] = bool(until(lambda: any(s.startswith("info.startMode=") for s in session(p, q.pid)), 30, 0.002))
            q.kill()
            q.wait(20)
            r["early"] = r["early"] and "start-up finished" not in steps(p, q.pid)
        else:
            r["exit"] = end(x.proc, kind == "long-crashed")
        log = p / "startup.log"
        log.unlink(missing_ok=True)
        q = start(x)
        r["window"] = bool(until(x.main, 90, 0.2))
        until(lambda: "start-up finished" in steps(p, q.pid), 40, 0.2)
        time.sleep(3)
        until(log.exists, 25, 0.1)  # (due 5 s after the window; the common branch writes it 0.3 s later, off the message thread)
        said = log.read_text(errors="replace") if log.exists() else ""
        r["start-up log says"] = "clean" if "clean start (" in said else "safe" if "safe start (" in said else "normal" if said else "no start-up log"
        r["mode"] = next((s for s in session(p, q.pid) if s.startswith("info.startMode=")), "")
        r["set aside"] = sorted(f.name for f in p.iterdir() if "before safe start" in f.name or "before the clean start" in f.name)
        r["autosave path"] = sorted(set(re.findall(r"autosave.", (p / "crash-history.log").read_text(errors="replace")))) if (p / "crash-history.log").exists() else []
        picture(x, f"{kind}-next-start")
        q.kill()
        q.wait(20)
    except Exception as e:  # noqa: BLE001
        r["error"] = repr(e)
    finally:
        x.end()
    wanted = "safe" if kind == "early-killed" else "normal"
    r["tried"] = bool("error" not in r and r["start noted"] and r.get("window") and (r.get("early") if kind == "early-killed" else r.get("exit") not in (None, 0))
                      and (r["steps"] == 60 and not r["start still in them"] if kind.startswith("long") else r["windows"] > 0))
    r["ok"] = r["tried"] and r["mode"] == "info.startMode=" + wanted and bool(r["set aside"]) == (wanted == "safe")
    return r


seed()
(out / "seed/separate-process.txt").unlink(missing_ok=True)
results = []
for kind in ("long-killed", "long-crashed", "short-killed", "early-killed"):
    r = row(kind)
    results.append(r)
    print("ok  " if r["ok"] else "FAIL" if r["tried"] else "FAIL (not tried)", label, json.dumps(r), flush=True)
sys.exit(0 if all(r["ok"] for r in results) else 1 if any(r["tried"] and not r["ok"] for r in results) else 3)
