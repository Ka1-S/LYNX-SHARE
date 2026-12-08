#!/usr/bin/env python3
"""audit-exportnull.py: export vs playback nulls from the WAVs `LYNX --round190uztest <report> <project>` keeps
(audit 0.1.35 W4, E.md §4 "Export parity", round 190wu).

    LYNX_190UZ_KEEP=<dir> LYNX --round190uztest report.txt project.flp      (the app route; keeps <tag>-live48.wav, ...)
    audit-exportnull.py <dir> [--seconds S] [--start 0.05] [--json out.json]
    audit-exportnull.py --selftest

The route's own project report nulls a fixed window (0.1 s to 5.6 s): for a project shorter than that (FL's render
tests are 2 s) the playback runs on past the song's end (it loops) while the export stops, so its figures are wrong. This
tool nulls only [start, S) seconds (S = the song's length; perfbench prints it), after aligning each pair by
cross-correlation (± 4096 samples, sub-sample not needed: the same engine), and reports per pair ESR (dB), lag and the
level difference:

* ``exp48draft`` vs ``live48`` / ``exp44draft`` vs ``live44``: the export without "HQ for all plugins" against playback
  (the engine's export = playback parity, 48 / 44.1 kHz, device blocks of 512);
* ``exp48hq`` vs ``live48`` / ``exp44hq`` vs ``live44``: the Export window's default (HQ on) against playback;
* ``exp48hq`` vs ``exp48draft``: the HQ switch alone (no device, no alignment question).
"""
from __future__ import annotations

import argparse
import glob
import json
import math
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import auditlib  # noqa: E402

PAIRS = [("exp48draft", "live48"), ("exp44draft", "live44"), ("exp48hq", "live48"), ("exp44hq", "live44"), ("exp48hq", "exp48draft"),
         ("exp44hq", "exp44draft")]


def null(ref, test, rate, start, seconds):
    np = auditlib._np()
    a = ref.mean(axis=1) if ref.ndim > 1 else ref
    b = test.mean(axis=1) if test.ndim > 1 else test
    n = min(len(a), len(b), int(seconds * rate))
    lag = auditlib.find_lag(a[:n], b[:n], 4096) if n > 8192 else 0
    i0 = int(start * rate)
    i1 = n - abs(lag)
    if i1 <= i0:
        return None
    ra = ref[i0:i1]
    tb = test[i0 + lag:i1 + lag] if lag >= 0 else test[i0 + lag:i1 + lag]
    if lag < 0 and i0 + lag < 0:
        ra = ref[-lag + i0:i1]
        tb = test[i0:i1 + lag]
    e = float(np.sum(ra.astype(np.float64) ** 2))
    d = float(np.sum((ra.astype(np.float64) - tb.astype(np.float64)) ** 2))
    esr = -math.inf if d == 0 else (math.inf if e == 0 else 10 * math.log10(d / e))
    lvl = 10 * math.log10(max(float(np.sum(tb.astype(np.float64) ** 2)), 1e-30) / max(e, 1e-30))
    return dict(esr_db=round(esr, 2) if math.isfinite(esr) else (-999.0 if esr < 0 else 999.0), lag=int(lag), level_db=round(lvl, 3),
                identical=d == 0)


def score_dir(d, seconds, start):
    files = {}
    for p in glob.glob(os.path.join(d, "*.wav")):
        stem = Path(p).stem
        for k in ("live48", "live44", "exp48hq", "exp48draft", "exp44hq", "exp44draft"):
            if stem.endswith("-" + k):
                files[k] = p
    out = {}
    cache = {}

    def get(k):
        if k not in cache:
            cache[k] = auditlib.read_wav(files[k])
        return cache[k]
    for a, b in PAIRS:
        if a in files and b in files:
            x, rate = get(b)
            y, _ = get(a)
            out[f"{a} vs {b}"] = null(x, y, rate, start, seconds)
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("dirs", nargs="*")
    ap.add_argument("--seconds", type=float, default=1.95)
    ap.add_argument("--start", type=float, default=0.05)
    ap.add_argument("--json")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        with auditlib.SelfTest("audit-exportnull") as t:
            np = auditlib._np()
            rate = 48000
            x = np.stack([auditlib.sine(440, 1.0, rate), auditlib.sine(660, 1.0, rate)], axis=1)
            y = np.concatenate([np.zeros((37, 2)), x[:-37]])
            auditlib.write_wav(t.tmp / "p-live48.wav", y, rate)
            auditlib.write_wav(t.tmp / "p-exp48draft.wav", x, rate)
            auditlib.write_wav(t.tmp / "p-exp48hq.wav", x * 1.001, rate)
            r = score_dir(str(t.tmp), 0.9, 0.05)
            t.check(r["exp48draft vs live48"]["esr_db"] < -100 and r["exp48draft vs live48"]["lag"] == -37, "aligned null of a delayed copy")
            t.check(abs(r["exp48hq vs exp48draft"]["esr_db"] + 60) < 0.2, "0.1 % gain = -60 dB")
        return 0
    res = {}
    for d in a.dirs:
        res[Path(d).name] = score_dir(d, a.seconds, a.start)
        print(Path(d).name, json.dumps(res[Path(d).name]))
    if a.json:
        auditlib.write_json(a.json, dict(tool="audit-exportnull.py", date=auditlib.today(), seconds=a.seconds, rows=res))
    return 0


if __name__ == "__main__":
    sys.exit(main())
