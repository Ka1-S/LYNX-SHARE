#!/usr/bin/env python3
"""audit-pbmatrix.py: perfbench run matrices for the engine-internals cards (audit 0.1.35 W4, protocol E §4, round 190wu).

    audit-pbmatrix.py run --scenario S [--scenario S ...] [--rt-glob GLOB] [--blocks 64,256,1024] [--modes live,offline]
                          [--threads 0] [--extra "--apptransport"] [--reps 1] [--seconds S] --out <dir> [--perfbench P]
    audit-pbmatrix.py table <dir>/rows.jsonl [--md]          per scenario: hashes, nulls, instructions
    audit-pbmatrix.py --selftest

``run`` renders every scenario (perfbench names: demo, synth100, big200, idle, stream, ...; ``flp:<path>``; ``--rt-glob``
adds FL render tests as flp: scenarios) at every block size × mode × thread count, keeps one JSONL row per run
(instructions / sample, CPU ms, ns / sample, hash; resumable: a re-run skips keys already written) and, per scenario,
the comparisons that need the samples (``--raw`` dumps, deleted afterwards):

* ``offline`` vs ``live`` at the same block (``--offline`` = ``setOfflineRendering(true)``, what an export with "HQ for
  all plugins" sets, so the 13+ natives that switch algorithm on export switch): ESR (dB) at lag 0 and at the best lag
  within ± 256 samples, peak difference (dBFS);
* each mode's block sizes against the first block size (block-size independence: identical, or ESR);
* each thread count against threads 0 (thread-count independence).

Modes: ``live`` (perfbench default), ``offline`` (``--offline``), ``ahead`` (``--ahead-always``), ``app``
(``--apptransport``: the position as the app's audio callback moves it; the reference of ``ahead``). Linux instruction
counts are the calling thread's (perfbench's note: with worker threads the CPU time is the process', the instructions
are not).
"""
from __future__ import annotations

import argparse
import glob
import hashlib
import json
import math
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import auditlib  # noqa: E402

import numpy as np  # noqa: E402

PERFBENCH = os.environ.get("AUDIT_PERFBENCH", "/home/kauan/lynx-scratch190wu/bin/perfbench")
MODE_FLAGS = {"live": [], "offline": ["--offline"], "ahead": ["--ahead-always"], "app": ["--apptransport"],
              "offline-app": ["--offline", "--apptransport"]}
RE_RESULT = re.compile(r"RESULT .* block=(\d+) threads=(\d+): median cpu ([\d.]+) ms = ([\d.]+)% of a core, ([\d.]+) ns/sample, "
                       r"([\d.]+) instructions/sample, hash ([0-9a-f]+)(.*)")
RE_SCEN = re.compile(r"scenario .*?: (\d+) channels, (\d+) inserts, ([\d.]+) s at (\d+) Hz")
RE_AHEAD = re.compile(r"ahead: blocks (\d+), from ring (\d+), waited (\d+), inline (\d+)")


def build_of(pb):
    c = Path(str(pb) + ".commit")
    return c.read_text().split()[0] if c.exists() else "unknown"


def esr_db(ref, test, lag=0):
    """10 log10(sum (ref - test)^2 / sum ref^2), test shifted by lag (test[i + lag] ~ ref[i])."""
    n = min(len(ref), len(test))
    if lag > 0:
        a, b = ref[: n - lag], test[lag:n]
    elif lag < 0:
        a, b = ref[-lag:n], test[: n + lag]
    else:
        a, b = ref[:n], test[:n]
    e = float(np.sum(a.astype(np.float64) ** 2))
    d = float(np.sum((a.astype(np.float64) - b.astype(np.float64)) ** 2))
    if d == 0.0:
        return -math.inf
    if e == 0.0:
        return math.inf
    return 10.0 * math.log10(d / e)


def best_lag(ref, test, maxlag=256):
    n = min(len(ref), len(test))
    if n < 4 * maxlag:
        return 0
    a = ref[:n].astype(np.float64)
    b = test[:n].astype(np.float64)
    size = 1 << int(math.ceil(math.log2(2 * n)))
    c = np.fft.irfft(np.conj(np.fft.rfft(a, size)) * np.fft.rfft(b, size), size)
    idx = list(range(0, maxlag + 1)) + list(range(size - maxlag, size))
    k = max(idx, key=lambda i: c[i])
    return k if k <= maxlag else k - size


def load_raw(p):
    x = np.fromfile(p, dtype=np.float32)
    h = len(x) // 2
    return np.concatenate([x[:h], x[h:]])  # (left then right: one vector, ESR over both channels)


def compare(ref, test, lagsearch=True):
    out = {"identical": bool(len(ref) == len(test) and np.array_equal(ref, test))}
    if out["identical"]:
        out.update(esr0_db=None, esr_best_db=None, lag=0, peak_diff_dbfs=None)
        return out
    n = min(len(ref), len(test))
    d = np.max(np.abs(ref[:n].astype(np.float64) - test[:n].astype(np.float64))) if n else 0.0
    out["esr0_db"] = round(esr_db(ref, test), 2)
    lag = best_lag(ref[: len(ref) // 2], test[: len(test) // 2]) if lagsearch else 0
    out["lag"] = int(lag)
    out["esr_best_db"] = round(esr_db(ref, test, lag), 2) if lag else out["esr0_db"]
    out["peak_diff_dbfs"] = round(20 * math.log10(d), 1) if d > 0 else None
    out["len"] = [int(len(ref)), int(len(test))]
    return out


def key_of(scen, block, mode, threads):
    return f"{scen}|{block}|{mode}|{threads}"


def run_one(pb, scen, block, mode, threads, extra, reps, seconds, raw):
    cmd = [pb, scen, "--block", str(block), "--threads", str(threads), "--reps", str(reps), "--raw", raw] + MODE_FLAGS[mode] + extra
    if seconds:
        cmd += ["--seconds", str(seconds)]
    auditlib.quietwait()
    p = subprocess.run(["nice", "-n", "10"] + cmd, capture_output=True, text=True, timeout=3600)
    out = p.stdout
    row = {"scenario": scen, "block": block, "mode": mode, "threads": threads, "extra": " ".join(extra), "rc": p.returncode}
    m = RE_RESULT.search(out)
    if m:
        row.update(cpu_ms=float(m.group(3)), core_pct=float(m.group(4)), ns_per_sample=float(m.group(5)),
                   instr_per_sample=float(m.group(6)), hash=m.group(7), hash_varies="VARIES" in m.group(8))
    s = RE_SCEN.search(out)
    if s:
        row.update(channels=int(s.group(1)), inserts=int(s.group(2)), seconds=float(s.group(3)), rate=int(s.group(4)))
    a = RE_AHEAD.search(out)
    if a:
        row["ahead"] = dict(blocks=int(a.group(1)), from_ring=int(a.group(2)), waited=int(a.group(3)), inline=int(a.group(4)))
    if not m:
        row["error"] = (p.stderr or out)[-400:]
    return row


def cmd_run(a):
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    log = out / "rows.jsonl"
    done = {}
    if log.exists():
        for ln in log.read_text().splitlines():
            if ln.strip():
                r = json.loads(ln)
                done[r.get("key")] = r
    scen = list(a.scenario or [])
    for g in a.rt_glob or []:
        scen += ["flp:" + p for p in sorted(glob.glob(g))]
    blocks = [int(x) for x in a.blocks.split(",")]
    modes = a.modes.split(",")
    threads = [int(x) for x in a.threads.split(",")]
    extra = a.extra.split() if a.extra else []
    build = build_of(a.perfbench)
    rawdir = Path(a.rawdir or (out / "raw"))
    rawdir.mkdir(parents=True, exist_ok=True)
    with open(log, "a") as f:
        for s in scen:
            ck = f"cmp|{s}|{a.extra}"
            if ck in done and not a.force:
                continue
            raws = {}
            for b in blocks:
                for mo in modes:
                    for t in threads:
                        k = key_of(s, b, mo, t) + ("|" + a.extra if a.extra else "")
                        tag = hashlib.md5(k.encode()).hexdigest()[:12]
                        raw = str(rawdir / f"{tag}.raw")
                        r = run_one(a.perfbench, s, b, mo, t, extra, a.reps, a.seconds, raw)
                        r.update(key=k, build=build, date=auditlib.today())
                        f.write(json.dumps(r) + "\n")
                        f.flush()
                        raws[(b, mo, t)] = raw
                        print(f"{Path(s).name[:40]:40s} b{b:<5d} {mo:8s} t{t} {r.get('instr_per_sample', '?'):>10} instr/s {r.get('hash', r.get('error', ''))[:60]}",
                              flush=True)
            # comparisons
            cmp = {"key": ck, "scenario": s, "extra": a.extra, "build": build, "offline_vs_live": {}, "blocks": {}, "threads": {}, "ahead_vs_app": {}}
            data = {}

            def get(x):
                if x not in data:
                    p = raws.get(x)
                    data[x] = load_raw(p) if p and os.path.exists(p) and os.path.getsize(p) > 0 else None
                return data[x]
            for b in blocks:
                for t in threads:
                    if "live" in modes and "offline" in modes and get((b, "live", t)) is not None and get((b, "offline", t)) is not None:
                        cmp["offline_vs_live"][f"{b}/t{t}"] = compare(get((b, "live", t)), get((b, "offline", t)))
                    if "app" in modes and "ahead" in modes and get((b, "app", t)) is not None and get((b, "ahead", t)) is not None:
                        cmp["ahead_vs_app"][f"{b}/t{t}"] = compare(get((b, "app", t)), get((b, "ahead", t)))
            for mo in modes:
                for t in threads:
                    r0 = get((blocks[0], mo, t))
                    for b in blocks[1:]:
                        x = get((b, mo, t))
                        if r0 is not None and x is not None:
                            cmp["blocks"][f"{mo}/t{t}/{blocks[0]}-vs-{b}"] = compare(r0, x, lagsearch=False)
                for b in blocks:
                    r0 = get((b, mo, threads[0]))
                    for t in threads[1:]:
                        x = get((b, mo, t))
                        if r0 is not None and x is not None:
                            cmp["threads"][f"{mo}/b{b}/t{threads[0]}-vs-t{t}"] = compare(r0, x, lagsearch=False)
            f.write(json.dumps(cmp) + "\n")
            f.flush()
            if not a.keep_raw:
                for p in raws.values():
                    if os.path.exists(p):
                        os.remove(p)
            ov = cmp["offline_vs_live"]
            if ov:
                print("   offline vs live: " + ", ".join(f"{k} {'identical' if v['identical'] else str(v['esr_best_db']) + ' dB (lag ' + str(v['lag']) + ')'}"
                                                     for k, v in ov.items()), flush=True)
    return 0


def fmt(c):
    if c is None:
        return "-"
    if c.get("identical"):
        return "identical"
    return f"{c['esr_best_db']} dB" + (f" (lag {c['lag']})" if c.get("lag") else "")


def cmd_table(a):
    rows = [json.loads(x) for x in Path(a.jsonl).read_text().splitlines() if x.strip()]
    runs = [r for r in rows if not r.get("key", "").startswith("cmp|")]
    cmps = [r for r in rows if r.get("key", "").startswith("cmp|")]
    for c in cmps:
        name = Path(c["scenario"].replace("flp:", "")).stem if c["scenario"].startswith("flp:") else c["scenario"]
        rr = [r for r in runs if r["scenario"] == c["scenario"] and r.get("extra", "") == (c.get("extra") or "")]
        ins = {f"{r['mode']}/{r['block']}/t{r['threads']}": r.get("instr_per_sample") for r in rr}
        ov = c.get("offline_vs_live") or {}
        bl = c.get("blocks") or {}
        th = c.get("threads") or {}
        av = c.get("ahead_vs_app") or {}
        print("\t".join([name, "OV: " + "; ".join(f"{k} {fmt(v)}" for k, v in ov.items()),
                         "BLK: " + "; ".join(f"{k} {fmt(v)}" for k, v in bl.items()),
                         "THR: " + "; ".join(f"{k} {fmt(v)}" for k, v in th.items()),
                         "AHEAD: " + "; ".join(f"{k} {fmt(v)}" for k, v in av.items()),
                         "INSTR: " + " ".join(f"{k}={v}" for k, v in ins.items())]))
    return 0


def selftest():
    with auditlib.SelfTest("audit-pbmatrix") as t:
        x = np.sin(np.arange(4000) * 0.05).astype(np.float32)
        t.check(esr_db(x, x) == -math.inf, "esr of identical = -inf")
        t.check(abs(esr_db(x, x * np.float32(1.001)) + 60.0) < 0.1, "esr of a 0.1 % gain error = -60 dB")
        z = np.concatenate([np.zeros(7, np.float32), x[:-7]])
        t.check(best_lag(x, z, 32) == 7, "best lag finds a 7-sample delay")
        t.check(esr_db(x, z, 7) < -100, "esr at the best lag nulls")
        c = compare(x, z)
        t.check((not c["identical"]) and c["lag"] == 7, "compare reports the lag")
        p = t.tmp / "a.raw"
        np.concatenate([np.ones(10, np.float32), np.zeros(10, np.float32)]).tofile(p)
        v = load_raw(p)
        t.check(len(v) == 20 and v[0] == 1 and v[-1] == 0, "raw dump = left then right")
        m = RE_RESULT.search("RESULT flp:x block=256 threads=0: median cpu 3.0 ms = 0.15% of a core, 34.0 ns/sample, "
                             "293 instructions/sample, hash b521d3cb1080962b")
        t.check(bool(m) and m.group(6) == "293" and m.group(7) == "b521d3cb1080962b", "RESULT line parsed")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["run", "table"])
    ap.add_argument("jsonl", nargs="?")
    ap.add_argument("--scenario", action="append")
    ap.add_argument("--rt-glob", action="append")
    ap.add_argument("--blocks", default="64,256,1024")
    ap.add_argument("--modes", default="live,offline")
    ap.add_argument("--threads", default="0")
    ap.add_argument("--extra", default="")
    ap.add_argument("--reps", type=int, default=1)
    ap.add_argument("--seconds", type=float, default=0)
    ap.add_argument("--out")
    ap.add_argument("--rawdir")
    ap.add_argument("--keep-raw", action="store_true")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--perfbench", default=PERFBENCH)
    ap.add_argument("--md", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "run":
        return cmd_run(a)
    if a.cmd == "table":
        return cmd_table(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
