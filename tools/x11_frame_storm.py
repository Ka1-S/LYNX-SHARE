#!/usr/bin/env python3
"""X11 frame-move storm (round 190xq, JUCE fix 71): how much the X server is asked while windows move.

JUCE selects SubstructureNotify on the root window, so LYNX hears a ConfigureNotify for every top-level frame that moves
on the screen (its own windows' window-manager frames included). Before fix 71, each such event made every LYNX window
ask the server for its parent chain (XQueryTree round trips: windows x depth per event): with ~50 windows open, the UI
monkey logged 2-s UI stalls there (round 190xd). This opens many LYNX windows through the Remote Control API (channel
and insert-effect editors of a project), then moves one of them with xdotool MOVES times, and reports:
  - the LYNX process's write system calls during the moves (/proc/<pid>/io syscw: an X request batch is one writev),
  - the API round-trip times measured every 10 moves (the message thread's latency), the slowest one,
  - LYNX's own hang-watch files (UI stalls) written during the run.

  x11_frame_storm.py --app LYNX --display :191 --project Thief.flp --out /tmp/storm [--windows 50] [--moves 400]

Needs a window manager on the display (the frames), xdotool (--xdotool), and a run folder of its own.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "examples"))
from remote_control import Client  # noqa: E402


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--app", required=True)
    p.add_argument("--display", required=True)
    p.add_argument("--project", default="")
    p.add_argument("--out", required=True)
    p.add_argument("--windows", type=int, default=50)
    p.add_argument("--moves", type=int, default=400)
    p.add_argument("--xdotool", default="xdotool")
    p.add_argument("--settle", type=float, default=25, help="seconds for the project to load before the windows open")
    a = p.parse_args()
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    prof = out / "profile"
    env = {**os.environ, "DISPLAY": a.display, "LYNX_PROFILE_DIR": str(prof), "XDG_CONFIG_HOME": str(prof / "config"),
           "XDG_CACHE_HOME": str(prof / "cache"), "LYNX_CONTROL_ENABLED": "1", "LYNX_OFFLINE": "1",
           "LYNX_CONTROL_DISCOVERY": str(prof / "control/connection.json")}
    env.pop("WAYLAND_DISPLAY", None)
    xenv = {**os.environ, "DISPLAY": a.display}
    log = open(out / "lynx.out", "ab")
    proc = subprocess.Popen([a.app, "--demo"], env=env, stdin=subprocess.DEVNULL,
                            stdout=log, stderr=subprocess.STDOUT, cwd=str(out))
    result = {"status": "start failed"}
    try:
        client = None
        end = time.time() + 120
        while time.time() < end and proc.poll() is None:
            if (prof / "control/connection.json").exists():
                try:
                    client = Client(prof / "control/connection.json")
                    client.call("ui.window", {})
                    break
                except Exception:
                    client = None
            time.sleep(0.5)
        if client is None:
            raise SystemExit(f"LYNX did not start (see {out / 'lynx.out'})")
        try:
            client.call("ui.welcome", {"choice": "skip"})
        except Exception:
            pass
        if a.project:  # (through the API, after the welcome card: a project on the command line can be replaced by it)
            try:
                client.call("ui.open", {"file": str(Path(a.project).resolve())})
            except Exception as e:
                print(f"ui.open: {e}", file=sys.stderr)
        time.sleep(a.settle)  # (the project loads in the background)

        def lynx_windows():
            r = subprocess.run([a.xdotool, "search", "--onlyvisible", "--pid", str(proc.pid)], env=xenv, capture_output=True, text=True, timeout=30)
            return r.stdout.split()

        # many windows: channel editors, then every insert slot's editor
        opened = 0
        notes = []
        for ch in range(200):
            if opened >= a.windows:
                break
            try:
                client.call("ui.editor", {"channel": ch})
                opened += 1
            except RuntimeError as e:
                notes.append(f"channel {ch}: {str(e)[:80]}")
                if "outside" in str(e):
                    break
            time.sleep(0.15)
        for track in range(128):
            for slot in range(10):
                if opened >= a.windows:
                    break
                try:
                    client.call("ui.editor", {"insert": track, "slot": slot})
                    opened += 1
                except RuntimeError as e:
                    if slot == 0 and track < 3:
                        notes.append(f"insert {track} slot {slot}: {str(e)[:80]}")
                    break
                time.sleep(0.15)
        time.sleep(3)
        wins = lynx_windows()
        hangs0 = set(str(f) for f in prof.rglob("hang *.txt"))

        def io():
            fields = dict(line.split(": ") for line in Path(f"/proc/{proc.pid}/io").read_text().split("\n") if ": " in line)
            return int(fields["syscw"]), int(fields["syscr"])

        # the main window (the largest of LYNX's mapped windows): its frame is what the window manager moves
        def area(w):
            r = subprocess.run([a.xdotool, "getwindowgeometry", "--shell", w], env=xenv, capture_output=True, text=True, timeout=30)
            g = dict(l.split("=", 1) for l in r.stdout.split() if "=" in l)
            return int(g.get("WIDTH", 0)) * int(g.get("HEIGHT", 0))
        target = max(wins, key=area) if wins else None
        def geom(w):
            r = subprocess.run([a.xdotool, "getwindowgeometry", w], env=xenv, capture_output=True, text=True, timeout=30)
            return " ".join(r.stdout.split()[2:])
        g0 = geom(target) if target else ""
        try:
            subprocess.run([a.xdotool, "windowmove", "--sync", target, "333", "222"], env=xenv, capture_output=True, timeout=10)
        except subprocess.TimeoutExpired:
            pass
        g1 = geom(target) if target else ""
        lat = []
        w0, r0 = io()
        t0 = time.time()
        for i in range(a.moves):
            x, y = (100 + (i % 20) * 15, 80 + (i % 7) * 12)
            subprocess.run([a.xdotool, "windowmove", target, str(x), str(y)], env=xenv, capture_output=True, timeout=30)
            if i % 10 == 9:
                t = time.time()
                client.call("ui.window", {})
                lat.append(time.time() - t)
        took = time.time() - t0
        time.sleep(2)
        t = time.time()
        client.call("ui.window", {})
        lat.append(time.time() - t)
        w1, r1 = io()
        hangs = sorted(set(str(f) for f in prof.rglob("hang *.txt")) - hangs0)
        result = {"status": "ok", "editors_opened": opened, "lynx_windows": len(wins), "moves": a.moves, "seconds": round(took, 2),
                  "write_syscalls": w1 - w0, "read_syscalls": r1 - r0, "api_ms_max": round(max(lat) * 1000, 1),
                  "api_ms_median": round(sorted(lat)[len(lat) // 2] * 1000, 1), "hang_files": len(hangs), "alive": proc.poll() is None, "notes": notes[:12], "target": target, "geometry": [g0, g1]}
        try:
            client.call("app.quit", {})
        except Exception:
            pass
        try:
            proc.wait(30)
        except subprocess.TimeoutExpired:
            proc.kill()
    finally:
        if proc.poll() is None:
            proc.kill()
        (out / "storm.json").write_text(json.dumps(result, indent=1))
        print(json.dumps(result))
    return 0


if __name__ == "__main__":
    sys.exit(main())
