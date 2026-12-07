#!/usr/bin/env python3
"""audit-timing.py: note-timing accuracy from click-track renders (audit 0.1.35, protocol E §4 / §5, round 190wi).

    audit-timing.py grid <render.wav> <grid.json> [--name CASE] [--item E-noteTiming] [--card-lines]
    audit-timing.py pair <test.wav> <ref.wav> [--grid grid.json] [--name CASE] [--item ID] [--card-lines]
    audit-timing.py expect <grid.json>                 the expected onsets (sample, beat, pass) as TSV
    audit-timing.py --selftest

``grid`` compares the clicks found in a render with the ideal grid of a spec; ``pair`` compares two renders of the same
project (LYNX vs FL's ``/R`` render): every click of the reference is matched to the nearest click of the test render
(± 50 ms) and the error is test − reference, so a constant onset bias of the click sound cancels.

Grid spec (JSON; the generator of the click projects, audit-enginegen W4, writes the same spec):
  {"rate": 48000,                         render rate
   "bpm": 120,                            constant tempo, or
   "tempo": [{"beat": 0, "bpm": 120}, {"beat": 8, "bpm": 140, "ramp": "linear"}],
                                          tempo map: "ramp" of a point = how the tempo reaches it from the previous point:
                                          "step" (default: jumps at the point), "linear" (bpm linear in beats), "tick"
                                          (linear, but held constant over each 1/ppq beat, as a host that updates per tick)
   "ppq": 96,                             ticks per beat (for "tick" ramps and tick-valued events)
   "events": [0, 1, 1.5, ...]             event positions in beats, or
   "every": 0.25, "beats": 16,            a regular grid: an event every 0.25 beat for 16 beats
   "swing": 0.0,                          every odd 16th (positions k/4 with k odd) is delayed by swing × one 16th
   "loop": {"start": 4, "end": 8, "repeats": 2},  play [0, end), then [start, end) again `repeats` times
   "latency_samples": 0,                  a declared constant latency subtracted before scoring (PDC, export offset)
   "onset_bias_samples": 0}               the click sound's own detection bias (0 for single-sample impulses)

Onset detection: mono |x|; an onset is the first sample above (peak + threshold_db) after at least ``gap_ms`` below
it (defaults −30 dB, 20 ms). Clicks should be impulses or square clicks so the first sample is exact.

Score (E.md §4 "Note timing" / "Tempo map", dimension 2): max |error| after the declared latency: 0–1 sample → 10,
≤ 8 → 8, ≤ 64 → 6, else 4; a missing or extra click caps the score at 4. Jitter (max |error − median|) and the median
(constant offset) are reported beside it.

Output: <root>/evidence/<D>/<ID>/timing-<CASE>.json (per event: beat, pass, expected / found sample, error) and
evidence records; ``--card-lines`` prints them in the card's form.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402

import auditlib  # noqa: E402


# ---------------------------------------------------------------------------------------------------------- tempo map
def tempo_points(spec):
    pts = spec.get("tempo") or [{"beat": 0.0, "bpm": float(spec.get("bpm", 120.0))}]
    pts = sorted(({"beat": float(p["beat"]), "bpm": float(p["bpm"]), "ramp": p.get("ramp", "step")} for p in pts),
                 key=lambda p: p["beat"])
    if pts[0]["beat"] > 0:
        pts.insert(0, {"beat": 0.0, "bpm": pts[0]["bpm"], "ramp": "step"})
    return pts


def _seg_time(b0, b1, x, ramp, ppq):
    """Seconds to advance ``x`` beats into a segment whose tempo goes from b0 to b1 over its length (given as the
    tuple (b0, b1, length))."""
    bpm0, bpm1, length = b0, b1, ramp[1]
    kind = ramp[0]
    if kind == "step" or bpm0 == bpm1 or length <= 0:
        return 60.0 * x / bpm0
    if kind == "linear":
        k = (bpm1 - bpm0) / length
        return 60.0 / k * math.log((bpm0 + k * x) / bpm0)
    # "tick": tempo constant over each tick, at the tempo of the tick's start
    step = 1.0 / ppq
    n = int(math.floor(x / step + 1e-9))
    ks = np.arange(n)
    t = float(np.sum(60.0 * step / (bpm0 + (bpm1 - bpm0) * ks * step / length)))
    rest = x - n * step
    return t + 60.0 * rest / (bpm0 + (bpm1 - bpm0) * n * step / length)


def beat_to_seconds(beat, spec):
    pts = tempo_points(spec)
    ppq = int(spec.get("ppq", 96))
    t = 0.0
    for i, p in enumerate(pts):
        nxt = pts[i + 1] if i + 1 < len(pts) else None
        end = nxt["beat"] if nxt else math.inf
        if beat <= p["beat"]:
            break
        x = min(beat, end) - p["beat"]
        if nxt and nxt["ramp"] in ("linear", "tick"):
            t += _seg_time(p["bpm"], nxt["bpm"], x, (nxt["ramp"], end - p["beat"]), ppq)
        else:
            t += 60.0 * x / p["bpm"]
        if beat <= end:
            break
    return t


def event_beats(spec):
    if "events" in spec:
        bs = [float(b) for b in spec["events"]]
    else:
        every, beats = float(spec.get("every", 1.0)), float(spec.get("beats", 16))
        bs = [i * every for i in range(int(round(beats / every)))]
    sw = float(spec.get("swing", 0.0))
    if sw:
        out = []
        for b in bs:
            k = b * 4.0
            if abs(k - round(k)) < 1e-9 and int(round(k)) % 2 == 1:
                b = b + sw * 0.25
            out.append(b)
        bs = out
    return sorted(bs)


def expected(spec):
    """[(sample, beat, pass)] of every click the spec plays (loops unrolled)."""
    rate = int(spec.get("rate", 48000))
    bs = event_beats(spec)
    loop = spec.get("loop")
    out = []
    if loop:
        s, e, reps = float(loop["start"]), float(loop["end"]), int(loop.get("repeats", 1))
        ts, te = beat_to_seconds(s, spec), beat_to_seconds(e, spec)
        for b in bs:
            if b < e:
                out.append((beat_to_seconds(b, spec), b, 0))
        for k in range(1, reps + 1):
            for b in bs:
                if s <= b < e:
                    out.append((beat_to_seconds(b, spec) + k * (te - ts), b, k))
    else:
        out = [(beat_to_seconds(b, spec), b, 0) for b in bs]
    return [(t * rate, b, k) for t, b, k in sorted(out)]


# ---------------------------------------------------------------------------------------------------------- onsets
def detect_onsets(x, rate, threshold_db=-30.0, gap_ms=20.0):
    m = np.abs(auditlib.mono(np.asarray(x, float)))
    if not m.size or m.max() <= 0:
        return []
    thr = m.max() * 10 ** (threshold_db / 20.0)
    above = m > thr
    gap = max(1, int(gap_ms * rate / 1000.0))
    idx = np.flatnonzero(above)
    out, last = [], -10 ** 12
    for i in idx:
        if i - last > gap:
            out.append(int(i))
        last = i
    return out


def match(expected_samples, found, tol):
    """Nearest-neighbour one-to-one matching (closest pairs first) within ``tol`` samples: {expected index: found}."""
    found = np.asarray(found, float)
    pairs = []
    for i, e in enumerate(expected_samples):
        lo, hi = np.searchsorted(found, e - tol), np.searchsorted(found, e + tol, "right")
        for j in range(lo, hi):
            pairs.append((abs(found[j] - e), i, j))
    pairs.sort()
    ue, uf, out = set(), set(), {}
    for _, i, j in pairs:
        if i not in ue and j not in uf:
            ue.add(i)
            uf.add(j)
            out[i] = int(found[j])
    return out


def score(errors, missing, extra):
    if not errors:
        return None
    mx = max(abs(e) for e in errors)
    s = auditlib.score_from_thresholds(mx, 1, 8, 64, 10 ** 9)
    if missing or extra:
        s = min(s, 4)
    return s


def report(rows, missing, extra, rate, name, item, mode, args, root, card_lines):
    errs = [r["error"] for r in rows if r.get("error") is not None]
    med = float(np.median(errs)) if errs else None
    res = {"case": name, "mode": mode, "rate": rate, "events": rows, "matched": len(errs), "missing": missing, "extra": extra,
           "max_abs_error_samples": max((abs(e) for e in errs), default=None), "median_error_samples": med,
           "jitter_samples": max((abs(e - med) for e in errs), default=None) if errs else None}
    res["score"] = score(errs, missing, extra)
    build = auditlib.git_build()
    recs = []
    if errs:
        for metric, v in (("max |onset error|", res["max_abs_error_samples"]), ("median onset error", med),
                          ("jitter", res["jitter_samples"])):
            recs.append(auditlib.evidence(f"{name}: {metric}", round(float(v), 3), "samples", "audit-timing.py", args,
                                          build=build, item=item, rate=rate, events=len(errs), missing=missing, extra=extra))
    res["evidence"] = recs
    if item:
        out = auditlib.evidence_dir(item, root) / f"timing-{name}.json"
        auditlib.write_json(out, res)
        print(f"wrote {out}")
    print(f"{name}: {len(errs)} matched, {missing} missing, {extra} extra; max |error| {res['max_abs_error_samples']} samples, "
          f"median {med}, jitter {res['jitter_samples']}; dimension 2: {res['score'] if res['score'] is not None else 'unmeasured'}")
    if card_lines:
        for r in recs:
            print("  " + auditlib.evidence_line(r))
    return res


def run_grid(wav, spec_path, a):
    spec = json.loads(Path(spec_path).read_text())
    x, rate = auditlib.read_wav(wav)
    if int(spec.get("rate", rate)) != rate:
        raise SystemExit(f"render rate {rate} != spec rate {spec.get('rate')}")
    spec["rate"] = rate
    exp = expected(spec)
    found = detect_onsets(x, rate, a.threshold_db, a.gap_ms)
    lat = float(spec.get("latency_samples", 0)) + float(spec.get("onset_bias_samples", 0))
    m = match([e[0] + lat for e in exp], found, int(0.05 * rate))
    rows = []
    for i, (s, b, k) in enumerate(exp):
        f = m.get(i)
        rows.append({"beat": b, "pass": k, "expected": round(s + lat, 3), "found": f,
                     "error": None if f is None else round(f - (s + lat), 3)})
    missing = sum(1 for r in rows if r["found"] is None)
    extra = len(found) - len(m)
    return report(rows, missing, extra, rate, a.name or Path(wav).stem, a.item, "grid",
                  f"grid {Path(wav).name} {Path(spec_path).name}", a.root, a.card_lines)


def run_pair(test, ref, a):
    xt, rt = auditlib.read_wav(test)
    xr, rr = auditlib.read_wav(ref)
    if rt != rr:
        raise SystemExit(f"rates differ: {rt} vs {rr}")
    ft, fr = detect_onsets(xt, rt, a.threshold_db, a.gap_ms), detect_onsets(xr, rr, a.threshold_db, a.gap_ms)
    beats = None
    if a.grid:
        spec = json.loads(Path(a.grid).read_text())
        spec["rate"] = rr
        beats = expected(spec)
    m = match(fr, ft, int(0.05 * rr))
    rows = []
    for i, s in enumerate(fr):
        f = m.get(i)
        row = {"expected": s, "found": f, "error": None if f is None else f - s}
        if beats and i < len(beats):
            row.update(beat=beats[i][1], **{"pass": beats[i][2]})
        rows.append(row)
    missing = sum(1 for r in rows if r["found"] is None)
    extra = len(ft) - len(m)
    return report(rows, missing, extra, rr, a.name or f"{Path(test).stem}-vs-{Path(ref).stem}", a.item, "pair",
                  f"pair {Path(test).name} {Path(ref).name}", a.root, a.card_lines)


# ---------------------------------------------------------------------------------------------------------- self-test
def render_clicks(samples, n, rate):
    x = np.zeros(n)
    for s in samples:
        s = int(round(s))
        x[s:s + 3] = [0.9, -0.5, 0.2]  # an impulse-like click: the first sample is the loudest
    return np.stack([x, x], 1)


def selftest():
    with auditlib.SelfTest("audit-timing") as t:
        d = t.tmp
        # constant tempo: 120 BPM, a click per beat → 0.5 s apart
        spec = {"rate": 48000, "bpm": 120, "every": 1, "beats": 4}
        e = expected(spec)
        t.check([s for s, _, _ in e] == [0, 24000, 48000, 72000], f"constant tempo grid {e}")
        # linear ramp 120 → 180 over 4 beats: t(4) = 60·4/60·ln(1.5) = 1.6219 s
        ramp = {"rate": 48000, "tempo": [{"beat": 0, "bpm": 120}, {"beat": 4, "bpm": 180, "ramp": "linear"}], "events": [4, 5]}
        t4 = beat_to_seconds(4, ramp)
        t.check(abs(t4 - 4 * math.log(1.5)) < 1e-12 and abs(beat_to_seconds(5, ramp) - t4 - 60 / 180) < 1e-12,
                f"linear ramp t(4) = {t4:.6f}")
        tick = dict(ramp, tempo=[{"beat": 0, "bpm": 120}, {"beat": 4, "bpm": 180, "ramp": "tick"}], ppq=96)
        t.check(abs(beat_to_seconds(4, tick) - t4) < 2e-3 and beat_to_seconds(4, tick) > t4, "tick ramp slightly later than linear")
        step = {"tempo": [{"beat": 0, "bpm": 120}, {"beat": 2, "bpm": 60}]}
        t.check(abs(beat_to_seconds(3, step) - 2.0) < 1e-12, "step tempo change")
        sw = {"rate": 48000, "bpm": 120, "every": 0.25, "beats": 1, "swing": 0.5}
        t.check([b for _, b, _ in expected(sw)] == [0, 0.375, 0.5, 0.875], f"swing {[b for _, b, _ in expected(sw)]}")
        lp = {"rate": 48000, "bpm": 120, "every": 1, "beats": 4, "loop": {"start": 2, "end": 4, "repeats": 2}}
        el = expected(lp)
        t.check([s for s, _, _ in el] == [0, 24000, 48000, 72000, 96000, 120000, 144000, 168000], f"loop {el}")
        # a render of the ramp + swing grid with one click 3 samples late → max error 3 → score 8
        spec2 = {"rate": 48000, "tempo": [{"beat": 0, "bpm": 100}, {"beat": 4, "bpm": 140, "ramp": "linear"}],
                 "every": 0.25, "beats": 4, "swing": 0.3}
        es = [s for s, _, _ in expected(spec2)]
        shifted = list(es)
        shifted[5] += 3
        auditlib.write_wav(d / "r.wav", render_clicks(shifted, int(es[-1]) + 4800, 48000), 48000)
        (d / "g.json").write_text(json.dumps(spec2))
        a = argparse.Namespace(threshold_db=-30.0, gap_ms=20.0, name="ramp", item="E-noteTiming", root=str(d / "root"),
                               card_lines=True, grid=None)
        r = run_grid(d / "r.wav", d / "g.json", a)
        t.check(r["matched"] == 16 and abs(r["max_abs_error_samples"] - 3) < 0.5 and r["missing"] == 0 and r["score"] == 8,
                f"grid: matched {r['matched']}, max {r['max_abs_error_samples']}, score {r['score']}")
        t.check((d / "root" / "evidence" / "E" / "E-noteTiming" / "timing-ramp.json").exists(), "evidence file written")
        # exact render → 10; a missing click → capped at 4
        auditlib.write_wav(d / "x.wav", render_clicks(es, int(es[-1]) + 4800, 48000), 48000)
        t.check(run_grid(d / "x.wav", d / "g.json", a)["score"] == 10, "exact render scores 10")
        auditlib.write_wav(d / "m.wav", render_clicks(es[:-1], int(es[-1]) + 4800, 48000), 48000)
        rm = run_grid(d / "m.wav", d / "g.json", a)
        t.check(rm["missing"] == 1 and rm["score"] == 4, f"missing click: {rm['missing']}, score {rm['score']}")
        # pair: the test render 2 samples late everywhere → median 2, jitter 0
        auditlib.write_wav(d / "t.wav", render_clicks([s + 2 for s in es], int(es[-1]) + 4800, 48000), 48000)
        a.grid = str(d / "g.json")
        rp = run_pair(d / "t.wav", d / "x.wav", a)
        t.check(rp["median_error_samples"] == 2 and rp["jitter_samples"] == 0 and rp["score"] == 8,
                f"pair: median {rp['median_error_samples']}, jitter {rp['jitter_samples']}")
        line = auditlib.evidence_line(rp["evidence"][0])
        t.check("samples — `audit-timing.py pair t.wav x.wav`" in line, f"card line {line}")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mode", nargs="?", choices=["grid", "pair", "expect"])
    ap.add_argument("a", nargs="?", help="grid: render.wav; pair: test.wav; expect: grid.json")
    ap.add_argument("b", nargs="?", help="grid: grid.json; pair: ref.wav")
    ap.add_argument("--grid", help="pair: a grid spec to label the events with beats / passes")
    ap.add_argument("--name", help="case name (default: the file name)")
    ap.add_argument("--item", default="E-noteTiming", help="card item for the evidence file ('' = none)")
    ap.add_argument("--threshold-db", type=float, default=-30.0, help="onset threshold relative to the peak (dB)")
    ap.add_argument("--gap-ms", type=float, default=20.0, help="silence needed before a new onset (ms)")
    ap.add_argument("--card-lines", action="store_true", help="print the evidence lines for the card")
    auditlib.add_common_args(ap)
    a = ap.parse_args(argv)
    if a.selftest:
        selftest()
    if a.mode == "expect" and a.a:
        spec = json.loads(Path(a.a).read_text())
        print("sample\tseconds\tbeat\tpass")
        for s, b, k in expected(spec):
            print(f"{s:.3f}\t{s / int(spec.get('rate', 48000)):.6f}\t{b}\t{k}")
        return 0
    if a.mode == "grid" and a.a and a.b:
        run_grid(a.a, a.b, a)
        return 0
    if a.mode == "pair" and a.a and a.b:
        run_pair(a.a, a.b, a)
        return 0
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
