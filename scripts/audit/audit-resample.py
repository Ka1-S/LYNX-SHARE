#!/usr/bin/env python3
"""audit-resample.py: resampling quality of a pitched sampler render (audit 0.1.35, protocol E §4 "Resampling", round 190wu).

    audit-resample.py score <render.wav> <project.json> [--ref <fl.wav>] [--name CASE] [--item E-resampling] [--card-lines]
    audit-resample.py ideal <project.json> <out.wav> [--rate 44100] [--taps 64] [--beta 12]
    audit-resample.py --selftest

Input: a render of an ``flpgen sampler-pitch`` style project whose source WAV is a sum of equal-amplitude sines (the
project's JSON ``variant``: ``tones_hz``, ``amp_each``, ``seconds``, ``root_key``; events with ``t`` seconds and ``key``).
Each note plays the source at ratio r = 2^((key − root) / 12), so tone f should come out at r·f, and only where r·f is
below the output's Nyquist frequency.

Per note (one analysis window inside the note's sounding time, 7-term Blackman–Harris, ≈ −180 dB side lobes):
- ``spur_dbc``: energy of everything that is not a wanted tone (aliases of tones pushed above Nyquist, images of a
  pitch-down, interpolation noise), 20 Hz … Nyquist, relative to the wanted tones' energy (dB);
- ``max_spur_dbc``: the strongest single spurious peak relative to the strongest wanted tone (dB);
- ``ripple_db``: wanted tones ≤ 20 kHz, level relative to the lowest tone's (the source's are equal): max |deviation|;
- with ``--ref``: ``null_esr_db`` = ESR of the render against the reference render over the same window (FL's own render
  of the same project: the FL-null), after a lag search (reported).
Score (E.md §4, dimension 2): FL-null ≤ −70 dB and spurs ≤ ideal + 3 dB → 10; spurs ≤ the reference's → 8; ≤ ref + 6
dB → 6; worse → 4 (the card applies it; this tool reports the numbers and, with --ref, the per-note comparison).

``ideal`` renders the same project with a numpy Kaiser-windowed sinc resampler (``--taps`` zero crossings each side,
cutoff scaled by min(1, 1/step) × 0.97, β ``--beta``): the high-quality reference (r8brain / SoX VHQ class) the score
compares against when no such binary is on the PC.

Output: <root>/evidence/<D>/<ID>/resample-<CASE>.json (per note: key, ratio, window, spur / max spur / ripple / null).
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as A  # noqa: E402

import numpy as np  # noqa: E402


BH7 = [0.27105140069342, -0.43329793923448, 0.21812299954311, -0.06592544638803, 0.01081174209837, -0.00077658482522,
       0.00001388721735]


def bh7(n):
    """7-term Blackman-Harris window (side lobes about -180 dB, main lobe +-7 bins)."""
    k = 2 * np.pi * np.arange(n) / (n - 1)
    return sum(c * np.cos(i * k) for i, c in enumerate(BH7))


def note_windows(spec, rate, render_len):
    v = spec["variant"]
    root = v.get("root_key", 60)
    sec = float(v.get("seconds", 10.0))
    evs = spec["events"]
    out = []
    for i, e in enumerate(evs):
        r = 2.0 ** ((e["key"] - root) / 12.0)
        t0 = float(e["t"])
        nxt = float(evs[i + 1]["t"]) if i + 1 < len(evs) else t0 + 60.0
        end = min(t0 + sec / r, nxt) - 0.01
        a = int((t0 + 0.015) * rate)
        b = min(int(end * rate), render_len)
        n = b - a
        if n < 1024:
            out.append(dict(key=e["key"], ratio=r, start=a, n=0))
            continue
        n = 1 << int(math.floor(math.log2(min(n, 32768))))
        a = a + ((b - a) - n) // 2  # centred in the sounding time
        out.append(dict(key=e["key"], ratio=r, start=a, n=n))
    return out


def analyse(seg, rate, tones, ratio, amp):
    n = len(seg)
    w = bh7(n)
    X = np.abs(np.fft.rfft(seg * w)) ** 2
    f = np.fft.rfftfreq(n, 1.0 / rate)
    df = rate / n
    half = 10 * df  # BH7 main lobe ±7 bins, a margin for frequency error
    nyq = rate / 2.0
    band = (f > 20.0) & (f < nyq - 2 * df)
    wanted = np.zeros_like(f, dtype=bool)
    lev = []
    for t in tones:
        fo = t * ratio
        if fo < nyq - 4 * half:
            m = np.abs(f - fo) <= half
            wanted |= m
            lev.append((fo, X[m].sum()))
    pw = sum(p for _, p in lev)
    spur = X[band & ~wanted]
    total_spur = spur.sum()
    maxw = max((p for _, p in lev), default=1e-30)
    # strongest spurious peak: integrate ±4 bins around the largest spurious bin
    if spur.size:
        idx = np.where(band & ~wanted)[0]
        k = idx[np.argmax(X[idx])]
        nb = np.arange(max(0, k - 7), min(len(X), k + 8))
        pk = X[nb[~wanted[nb]]].sum()
        pk_f = float(f[k])
    else:
        pk, pk_f = 1e-30, 0.0
    rip = [10 * math.log10(p / lev[0][1]) for fo, p in lev if fo <= 20000.0 and lev[0][1] > 0]
    return dict(spur_dbc=10 * math.log10(max(total_spur, 1e-30) / max(pw, 1e-30)),
                max_spur_dbc=10 * math.log10(max(pk, 1e-30) / maxw), max_spur_hz=round(pk_f, 1),
                ripple_db=max((abs(x) for x in rip), default=0.0), wanted=len(lev),
                level_dbfs=10 * math.log10(max(pw, 1e-30) / (np.sum(w ** 2) * n / 2) + 1e-30))


def score_cmd(args):
    spec = json.load(open(args.project))
    x, rate = A.read_wav(args.render)
    x = A.mono(np.asarray(x, np.float64)) if np.ndim(x) > 1 else np.asarray(x, np.float64)
    ref = None
    lag = 0
    if args.ref:
        y, rr = A.read_wav(args.ref)
        y = A.mono(np.asarray(y, np.float64)) if np.ndim(y) > 1 else np.asarray(y, np.float64)
        if rr != rate:
            raise SystemExit(f"--ref rate {rr} != render rate {rate}")
        lag = A.find_lag(y, x, 2048)
        ref = y
    v = spec["variant"]
    tones = v["tones_hz"] if "tones_hz" in v else [v["sine_hz"]]
    amp = v.get("amp_each", v.get("peak", 0.1))
    rows = []
    for wnd in note_windows(spec, rate, len(x)):
        row = dict(key=wnd["key"], semitones=wnd["key"] - v.get("root_key", 60), ratio=round(wnd["ratio"], 6),
                   start=wnd["start"], n=wnd["n"])
        if wnd["n"]:
            seg = x[wnd["start"]:wnd["start"] + wnd["n"]]
            row.update(analyse(seg, rate, tones, wnd["ratio"], amp))
            if ref is not None:
                a = wnd["start"] - lag
                r = ref[a:a + wnd["n"]]
                if len(r) == wnd["n"]:
                    row["null_esr_db"] = A.esr_db(r, seg)
                    row["ref"] = analyse(r, rate, tones, wnd["ratio"], amp)
        rows.append(row)
    ok = [r for r in rows if r["n"]]
    out = dict(case=args.name, render=args.render, project=args.project, ref=args.ref, rate=rate, lag_samples=lag,
               notes=rows,
               worst_spur_dbc=max(r["spur_dbc"] for r in ok), worst_max_spur_dbc=max(r["max_spur_dbc"] for r in ok),
               worst_ripple_db=max(r["ripple_db"] for r in ok))
    if ref is not None:
        out["worst_null_esr_db"] = max(r.get("null_esr_db", -999) for r in ok)
        out["ref_worst_spur_dbc"] = max(r["ref"]["spur_dbc"] for r in ok if "ref" in r)
    build = A.git_build(binary=None)
    out["evidence"] = [A.evidence("worst spur (alias + image + noise)", round(out["worst_spur_dbc"], 2), "dBc", "audit-resample.py score",
                                  f"{os.path.basename(args.render)} {os.path.basename(args.project)}", build=build)]
    path = A.evidence_dir(args.item, Path(args.root) if args.root else None) / f"resample-{args.name}.json"
    A.write_json(path, out)
    print(f"wrote {path}")
    for r in ok:
        s = f"  {r['semitones']:+3d} st: spur {r['spur_dbc']:7.2f} dBc, max spur {r['max_spur_dbc']:7.2f} dBc @ {r['max_spur_hz']:.0f} Hz, ripple {r['ripple_db']:.3f} dB"
        if "null_esr_db" in r:
            s += f", null {r['null_esr_db']:.2f} dB (ref spur {r['ref']['spur_dbc']:.2f})"
        print(s)
    if args.card_lines:
        for e in out["evidence"]:
            print(A.evidence_line(e))
    return 0


def sinc_resample(src, step, n_out, taps=64, beta=12.0, start=0.0):
    """y[n] = Σ src[k] h(p − k), p = start + n·step; Kaiser-windowed sinc, cutoff min(1, 1/step) × 0.97."""
    c = min(1.0, 1.0 / step) * 0.97
    L = int(math.ceil(taps / c))
    y = np.zeros(n_out)
    p = start + np.arange(n_out) * step
    i0 = np.floor(p).astype(np.int64)
    fr = p - i0
    srcp = np.concatenate([np.zeros(L + 1), src, np.zeros(L + 2)])
    norm = np.i0(beta)
    for k in range(-L, L + 1):
        t = fr - k  # distance from tap i0 + k
        h = c * np.sinc(c * t) * np.i0(beta * np.sqrt(np.clip(1 - (t / (L + 1)) ** 2, 0, 1))) / norm
        idx = i0 + k + L + 1
        valid = (idx >= 0) & (idx < len(srcp))
        y[valid] += h[valid] * srcp[idx[valid]]
    return y


def ideal_cmd(args):
    spec = json.load(open(args.project))
    v = spec["variant"]
    src, srate = A.read_wav(spec["sample"])
    src = np.asarray(src, np.float64)
    if src.ndim > 1:
        src = src[:, 0]
    rate = args.rate
    root = v.get("root_key", 60)
    total = int((float(spec["events"][-1]["t"]) + 4.0 * float(v.get("seconds", 1.0)) + 1.0) * rate)
    y = np.zeros(total)
    for e in spec["events"]:
        r = 2.0 ** ((e["key"] - root) / 12.0)
        step = r * srate / rate
        n = int(len(src) / step)
        a = int(round(float(e["t"]) * rate))
        seg = sinc_resample(src, step, n, args.taps, args.beta)
        y[a:a + n] += seg[:max(0, min(n, total - a))]
    A.write_wav(args.out, y.astype(np.float32), rate, bits=32)
    print(f"wrote {args.out} ({total} samples at {rate} Hz)")
    return 0


def selftest():
    t = A.SelfTest("audit-resample.py") if hasattr(A, "SelfTest") else None
    fails = 0
    d = tempfile.mkdtemp(prefix="resample-st-")
    rate = 44100
    tones = [1000.0, 7000.0, 13000.0, 17000.0, 19500.0]
    src = sum(0.12 * np.sin(2 * np.pi * f * np.arange(int(0.45 * rate)) / rate) for f in tones)
    sp = os.path.join(d, "src.wav")
    A.write_wav(sp, src.astype(np.float32), rate, bits=32)
    keys = [60, 72, 48]
    spec = dict(case="st", sample=sp, variant=dict(tones_hz=tones, amp_each=0.12, seconds=0.45, root_key=60),
                events=[dict(t=float(i), key=k) for i, k in enumerate(keys)])
    pj = os.path.join(d, "p.json")
    json.dump(spec, open(pj, "w"))
    ideal = os.path.join(d, "ideal.wav")
    ns = argparse.Namespace(project=pj, out=ideal, rate=rate, taps=32, beta=12.0)
    ideal_cmd(ns)
    y, _ = A.read_wav(ideal)
    y = np.asarray(y, np.float64)
    y = y[:, 0] if y.ndim > 1 else y
    # a bad render: the ideal plus an alias tone at -40 dBc on the +12 note (where 13 kHz → 26 kHz would fold to 18.1 kHz)
    bad = y.copy()
    a, b = int(1.0 * rate), int(1.0 * rate + 0.225 * rate)
    bad[a:b] += 0.0012 * np.sin(2 * np.pi * 18100 * np.arange(b - a) / rate)
    bp = os.path.join(d, "bad.wav")
    A.write_wav(bp, bad.astype(np.float32), rate, bits=32)
    os.environ.setdefault("AUDIT_BUILD", "selftest")
    root = os.path.join(d, "root")
    rc = score_cmd(argparse.Namespace(render=ideal, project=pj, ref=bp, name="st-ideal", item="E-resampling", card_lines=False, root=root))
    res = json.load(open(os.path.join(root, "evidence", "E", "E-resampling", "resample-st-ideal.json")))
    up = [n for n in res["notes"] if n["semitones"] == 12][0]
    checks = [
        ("ideal spur below -90 dBc on every note", res["worst_spur_dbc"] < -90.0),
        ("ideal ripple below 0.05 dB", res["worst_ripple_db"] < 0.05),
        ("+12 st keeps 2 wanted tones (2 and 14 kHz)", up["wanted"] == 2),
        ("bad ref shows the alias near -40 dBc", -45.0 < up["ref"]["max_spur_dbc"] < -35.0 and abs(up["ref"]["max_spur_hz"] - 18100) < 30),
        ("null of ideal vs bad is the alias level", -45.0 < up["null_esr_db"] < -30.0),
        ("lag 0", res["lag_samples"] == 0),
    ]
    for name, ok in checks:
        print(("PASS " if ok else "FAIL ") + name)
        fails += 0 if ok else 1
    print("selftest:", "PASS" if fails == 0 and rc == 0 else f"FAIL ({fails})")
    return 0 if fails == 0 else 1


from pathlib import Path  # noqa: E402


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["score", "ideal"])
    ap.add_argument("a", nargs="?")
    ap.add_argument("b", nargs="?")
    ap.add_argument("--ref")
    ap.add_argument("--name", default="case")
    ap.add_argument("--item", default="E-resampling")
    ap.add_argument("--rate", type=int, default=44100)
    ap.add_argument("--taps", type=int, default=64)
    ap.add_argument("--beta", type=float, default=12.0)
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--root")
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args(argv)
    if args.selftest:
        return selftest()
    if args.cmd == "score":
        return score_cmd(argparse.Namespace(render=args.a, project=args.b, ref=args.ref, name=args.name, item=args.item,
                                            card_lines=args.card_lines, root=args.root))
    if args.cmd == "ideal":
        return ideal_cmd(argparse.Namespace(project=args.a, out=args.b, rate=args.rate, taps=args.taps, beta=args.beta))
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
