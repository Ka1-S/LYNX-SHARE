#!/usr/bin/env python3
"""audit-profilefuzz.py: does a damaged profile file stop LYNX from starting? (round 190wy, audit 0.1.35 W6: L-fuzz,
J-profile, J-safeStart, J-crashReports). A power cut or a full disk can leave any file of the profile truncated, empty or
full of zeros; LYNX reads many of them at every start (settings, window places, recent files, plugin list, browser index,
plugin database, session markers, crash files of the last run). This fuzzer damages ONE file of a seed profile per run,
starts LYNX normally (window on a private X server, test mode) with a project, lets it run, ends it with SIGTERM and
records whether it crashed (signal other than our TERM, or a new crash file), hung at the end, or started cleanly.

    audit-profilefuzz.py --app <LYNX> --seed <profile dir: prof/ cfg/ home/ …> --work <scratch> --out runs.jsonl
                         [--project P] [--wait 10] [--files glob,glob] [--mutations a,b] [--seed-rng 1]
    audit-profilefuzz.py --summary runs.jsonl
    audit-profilefuzz.py --selftest

Runs go through `startq.sh` (env START_SCRIPT; default /mnt/e/lynx-work/190wy/L/startq.sh: prlimit --as=4G, timeout,
SIGTERM then SIGKILL). Resumable: (file, mutation) pairs already in runs.jsonl are skipped. One LYNX at a time (~0.5 GB).
"""
from __future__ import annotations

import argparse
import fnmatch
import json
import os
import random
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

MUTATIONS = ["empty", "trunc_half", "trunc_1", "random_same", "bitflip8", "zeros_same", "longline_2m", "garbage_64k",
             "bignum", "deep_nest"]


def mutate(path: Path, how: str, rng: random.Random):
    b = path.read_bytes() if path.exists() else b""
    if how == "empty":
        out = b""
    elif how == "trunc_half":
        out = b[: len(b) // 2]
    elif how == "trunc_1":
        out = b[:1]
    elif how == "random_same":
        out = bytes(rng.randrange(256) for _ in range(max(len(b), 16)))
    elif how == "bitflip8":
        ba = bytearray(b or b"x")
        for _ in range(8):
            i = rng.randrange(len(ba))
            ba[i] ^= 1 << rng.randrange(8)
        out = bytes(ba)
    elif how == "zeros_same":
        out = b"\0" * max(len(b), 16)
    elif how == "longline_2m":
        out = b"A" * (2 << 20)
    elif how == "garbage_64k":
        out = bytes(rng.randrange(256) for _ in range(65536))
    elif how == "bignum":
        import re
        out = re.sub(rb"-?\d+(\.\d+)?", b"99999999999999999999999", b) if b else b"99999999999999999999999"
        out = out.replace(b"99999999999999999999999", b"-2147483649", 3)
    elif how == "deep_nest":
        s = path.suffix.lower()
        if s in (".xml",):
            out = b"<?xml version='1.0'?>" + b"<a>" * 200000 + b"</a>" * 200000
        elif s in (".lynx", ".json", ".index") or (b[:1] in (b"{", b"[")):
            out = b"[" * 200000 + b"]" * 200000
        else:
            out = b"{" * 200000 + b"\n" + b"}" * 200000
    else:
        raise ValueError(how)
    path.write_bytes(out)


def targets(seed: Path, globs):
    out = []
    for p in sorted(seed.rglob("*")):
        if not p.is_file():
            continue
        rel = str(p.relative_to(seed))
        if "/JSFX pack/" in rel or "/Presets/" in rel:
            continue
        if "/Plugin database/" in rel and not (rel.endswith(".index") or rel.endswith("Sytrus.lynxplugin")):
            continue
        if globs and not any(fnmatch.fnmatch(rel, g) for g in globs):
            continue
        out.append(rel)
    return out


def run_one(app, seed, work, rel, how, project, wait, rng, start_script):
    d = Path(work) / "run"
    if d.exists():
        shutil.rmtree(d)
    shutil.copytree(seed, d, symlinks=True)
    mutate(d / rel, how, rng)
    env = dict(os.environ, APP=app, WAIT_S=str(wait))
    try:
        p = subprocess.run([start_script, str(d), str(Path(work) / "last")] + ([project] if project else []), capture_output=True,
                           text=True, env=env, timeout=wait + 60)
    except subprocess.TimeoutExpired:
        # (round 190wy) the start script did not return: keep the input, record it, go on with the next case
        keep = Path(work) / "crashes"
        keep.mkdir(exist_ok=True)
        shutil.copy(d / rel, keep / f"{rel.replace('/', '_')}.{how}.timeout.input")
        return {"file": rel, "mutation": how, "verdict": "harness_timeout", "crash_files": [], "frames": "",
                "stderr_tail": f"start script still running after {wait + 60} s"}
    line = (p.stdout.strip().splitlines() or ["?"])[-1]
    kv = dict(x.split("=", 1) for x in line.split() if "=" in x)
    crashes = sorted(str(x.relative_to(d)) for x in d.rglob("crash *.txt") if "autosave" in str(x) and (seed / x.relative_to(d)).exists() is False)
    sig = kv.get("signal", "-")
    verdict = "ok"
    if crashes or (sig not in ("-", "15") and not (sig == "9" and kv.get("alive_at_term") == "1")):
        verdict = "crash"
    elif sig == "9" and kv.get("alive_at_term") == "1":
        verdict = "hang_at_quit"
    elif kv.get("alive_at_term") == "0" and kv.get("rc") not in ("0",):
        verdict = "exit_early"
    first_frames = ""
    if crashes:
        t = (d / crashes[0]).read_text(errors="replace")
        i = t.find("--- frames")
        first_frames = " | ".join(l.strip() for l in t[i:].splitlines()[1:9]) if i >= 0 else t[:300]
        keep = Path(work) / "crashes"
        keep.mkdir(exist_ok=True)
        shutil.copy(d / crashes[0], keep / f"{rel.replace('/', '_')}.{how}.txt")
        shutil.copy(d / rel, keep / f"{rel.replace('/', '_')}.{how}.input")
    tail = ""
    try:
        tail = (Path(work) / "last.out").read_text(errors="replace")[-400:]
    except OSError:
        pass
    return {"file": rel, "mutation": how, "verdict": verdict, **kv, "crash_files": crashes, "frames": first_frames,
            "stderr_tail": tail if verdict != "ok" else ""}


def summary(path):
    rows = [json.loads(l) for l in open(path)]
    by = {}
    for r in rows:
        by.setdefault(r["verdict"], []).append(r)
    print(f"runs {len(rows)}: " + ", ".join(f"{k} {len(v)}" for k, v in sorted(by.items())))
    for k in ("crash", "hang_at_quit", "exit_early"):
        for r in by.get(k, []):
            print(f"  {k}: {r['file']} [{r['mutation']}] rc={r.get('rc')} sig={r.get('signal')} {r.get('frames', '')[:200]}")
    return rows


def selftest():
    d = Path(tempfile.mkdtemp(prefix="pf-st-"))
    f = d / "a.txt"
    rng = random.Random(1)
    ok = True
    for m in MUTATIONS:
        f.write_bytes(b"width=1200\nheight=800\n")
        mutate(f, m, rng)
        ok = ok and f.exists()
    f.write_bytes(b"x=12\n")
    mutate(f, "bignum", rng)
    ok = ok and b"-2147483649" in f.read_bytes()
    shutil.rmtree(d)
    print("selftest", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("--app")
    ap.add_argument("--seed")
    ap.add_argument("--work")
    ap.add_argument("--out")
    ap.add_argument("--project")
    ap.add_argument("--wait", type=int, default=10)
    ap.add_argument("--files", default="")
    ap.add_argument("--mutations", default=",".join(MUTATIONS))
    ap.add_argument("--seed-rng", type=int, default=1)
    ap.add_argument("--summary")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.summary:
        summary(a.summary)
        return 0
    rng = random.Random(a.seed_rng)
    seed = Path(a.seed)
    done = set()
    if os.path.exists(a.out):
        done = {(r["file"], r["mutation"]) for r in map(json.loads, open(a.out))}
    start_script = os.environ.get("START_SCRIPT", "/mnt/e/lynx-work/190wy/L/startq.sh")
    files = targets(seed, [g for g in a.files.split(",") if g])
    print(f"{len(files)} files x {len(a.mutations.split(','))} mutations", flush=True)
    for rel in files:
        for how in a.mutations.split(","):
            if (rel, how) in done:
                continue
            subprocess.run(["/mnt/e/lynx-work/coord-scripts/quietwait.sh"], check=False)
            r = run_one(a.app, seed, a.work, rel, how, a.project, a.wait, rng, start_script)
            with open(a.out, "a") as fo:
                fo.write(json.dumps(r) + "\n")
            print(f"{r['verdict']:12s} {rel} [{how}] rc={r.get('rc')} sig={r.get('signal')}", flush=True)
    summary(a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
