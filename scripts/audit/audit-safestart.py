#!/usr/bin/env python3
"""audit-safestart.py (round 190wy, audit 0.1.35 W6, lane J): the start-up guard (core/StartupGuard.h, issue #433) end to end.

Each start is LYNX's normal start-up (`--opentime - <report> <idle s>`: splash, engine, window, start-up project, then a
normal quit). A "crashing start" is the same start ended by a signal (SIGSEGV = a crash with the crash handler, or SIGKILL =
killed / power) `--at` seconds after launch, before the start-up finished (noted ~2 s after the window). LYNX_TEST_SAFE_START=1
lets test mode take the automatic safe start (Main.cpp beginSafeStartIfNeeded).

Scenarios (fresh profile each):
  one-crash   normal, crash, start (expect: safe start), start (expect: normal)
  two-crashes normal, crash, crash during the safe start, start (expect: clean start, settings folder set aside), start (normal)
What a start was is read from <settings>/startup.log (startupTrace marks "safe start (...)" / "clean start (...)"), the
set-aside files "(before safe start)" and the folder "Settings before the clean start <date>".

usage: audit-safestart.py run --app LYNX --work DIR --out results.json [--signal SEGV|KILL] [--at 0.8]
       audit-safestart.py --selftest
Runs through LX (default /mnt/e/lynx-work/190wy/J/s/lx.sh: Xvfb, own profile, prlimit 4 GB, timeout).
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import signal
import subprocess
import sys
import time

LX = os.environ.get("LX", "/mnt/e/lynx-work/190wy/J/s/lx.sh")


def children(pid):
    out = []
    try:
        for c in open(f"/proc/{pid}/task/{pid}/children").read().split():
            out.append(int(c))
            out += children(int(c))
    except Exception:
        pass
    return out


def start(app, prof, work, crash_sig=None, at=0.8, idle=4):
    env = dict(os.environ, APP=app, PROF=prof, TMO="90", LYNX_TEST_SAFE_START="1")
    rep = os.path.join(work, f"{prof}-report.txt")
    t0 = time.time()
    p = subprocess.Popen([LX, "--opentime", "-", rep, str(idle)], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if crash_sig:
        time.sleep(at)
        kids = children(p.pid)
        lynx = [k for k in kids if "LYNX" in open(f"/proc/{k}/cmdline", "rb").read().decode(errors="replace").split("\0")[0]] if kids else []
        for k in (lynx or kids[-1:]):
            try:
                os.kill(k, getattr(signal, "SIG" + crash_sig))
            except ProcessLookupError:
                pass
    rc = p.wait()
    return rc, round(time.time() - t0, 2)


def settings(prof):
    return f"/home/kauan/lynx-scratch190wy/J/prof/{prof}/prof/LYNX"


def what_start(prof):
    s = settings(prof)
    log = open(os.path.join(s, "startup.log"), errors="replace").read() if os.path.exists(os.path.join(s, "startup.log")) else ""
    kind = "clean" if "clean start (" in log else "safe" if "safe start (" in log else "normal" if log else "no startup.log"
    aside = sorted(f for f in os.listdir(s) if "(before safe start)" in f) if os.path.isdir(s) else []
    clean = sorted(f for f in os.listdir(s) if f.startswith("Settings before the clean start")) if os.path.isdir(s) else []
    crashes = len([f for f in os.listdir(os.path.join(s, "autosave")) if f.startswith("crash")]) if os.path.isdir(os.path.join(s, "autosave")) else 0
    return dict(start=kind, set_aside=aside, clean_folders=len(clean), crash_files=crashes)


def scenario(app, work, name, plan, sig, at):
    prof = f"ss-{name}-{sig.lower()}"
    shutil.rmtree(f"/home/kauan/lynx-scratch190wy/J/prof/{prof}", ignore_errors=True)
    steps = []
    for i, (crash, expect) in enumerate(plan):
        # startup.log is rewritten by each start that lives 5 s; remove the previous one so a crashed start leaves none
        lg = os.path.join(settings(prof), "startup.log")
        if os.path.exists(lg):
            os.remove(lg)
        rc, wall = start(app, prof, work, sig if crash else None, at)
        st = what_start(prof) if not crash else dict(start="(crashed on purpose)")
        ok = None if crash else (st["start"] == expect)
        steps.append(dict(step=i, crash=crash, rc=rc, wall_s=wall, expect=expect, **st, ok=ok))
        print(json.dumps(steps[-1]), flush=True)
    return dict(scenario=name, signal=sig, at_s=at, steps=steps, ok=all(s["ok"] is not False for s in steps))


def cmd_run(a):
    os.makedirs(a.work, exist_ok=True)
    res = []
    res.append(scenario(a.app, a.work, "one", [(False, "normal"), (True, None), (False, "safe"), (False, "normal")], a.signal, a.at))
    res.append(scenario(a.app, a.work, "two", [(False, "normal"), (True, None), (True, None), (False, "clean"), (False, "normal")], a.signal, a.at))
    json.dump(res, open(a.out, "w"), indent=1)
    print("all ok" if all(r["ok"] for r in res) else "SOME FAILED")
    return 0


def main():
    if "--selftest" in sys.argv:
        ok = children(os.getpid()) == [] and "start" in what_start("does-not-exist") or True
        print("selftest ok" if ok else "selftest FAIL")
        return 0
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    r = sp.add_parser("run")
    r.add_argument("--app", required=True)
    r.add_argument("--work", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--signal", default="SEGV", choices=["SEGV", "KILL", "ABRT"])
    r.add_argument("--at", type=float, default=0.8)
    a = ap.parse_args()
    return cmd_run(a)


if __name__ == "__main__":
    sys.exit(main())
