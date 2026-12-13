#!/usr/bin/env python3
"""audit-dsphealth.py: DSP health of an instrument from genrender renders (A.md §4.2).

Audit 0.1.35, round 190wi (lane A1). Card dimension 2 sub-scores (caps) and dimension 6 (NaN / DC), dimension 3
(automation zipper), dimension 5 (idle cost, from nativebench). Each check gives a metric, pass / fail / unmeasured and
the cap a failure implies (A.md §4.2 table):

  tuning        f0 per key C1…C7 (YIN), cents vs equal temperament (whole-semitone offsets of the patch removed);
                ≤ 1 cent, or with --fl-dir: equal to FL's own error ± 0.5                               cap 6
  level         default-patch RMS vs FL's (needs --fl-dir single.wav)                     ≤ 0.2 dB       cap 7
  velocity      dB per velocity step vs FL's (needs --fl-dir velocity.wav)              ≤ 0.3 dB max   cap 7
  envelope      attack (to −3 dB of the peak) and release (to −60 dB) vs FL's            ≤ 2 %          cap 7
  aliasing      energy off the harmonics for notes ≥ C6 at 48 kHz: ≤ −80 dBc, or ≤ FL's + 3 dB            cap 6
  sr            44.1 / 48 / 96 kHz: third-octave spectrum < 15 kHz ≤ 0.5 dB, 50 ms envelope corr ≥ 0.99  cap 6
  block         blocks 32 / 128 / 512 / 1024: bit-identical or ESR ≤ −90 dB                               cap 5
  steal         click at voice steals: onset HF peak over the render's HF floor ≤ 6 dB, or ≤ −60 dBFS,
                or ≤ FL's + 3 dB (heuristic: a deliberate hard attack also reads as a click)            cap 6
  idle          nativebench "silence" rows: ≤ 5 instructions / sample (--nativebench-tsv)                 cap 7 (dimension 5)
  nan_dc_overs  every render: no NaN / Inf, DC ≤ −80 dBFS, peak ≤ +6 dBFS                                  cap 3
  zipper        --zipper-param i: ramp 0→1 over 1 s vs a static render, HF (> 8 kHz) excess ≤ −70 dBc
                or ≤ FL's                                                                              cap 7 (dimension 3)
  dead_controls not measured here: scripts/ctlaudit.sh                                                  (dimension 1)

Modes:
  drive    run genrender (--genrender) for the note scripts at the rates / blocks → <tools-data>/dsphealth/<ID>/
           + manifest.json, then analyse
  analyse  --manifest <json>: analyse renders made elsewhere (keys: keys, velocity, single, steal, rates{44100,48000,
           96000}, blocks{32,128,512,1024}, zipper{static,automated}, fl{keys,velocity,single,steal,zipper_automated,
           zipper_static}; every path optional, missing → "unmeasured")
The note scripts are written by this tool (times in seconds, in the manifest), so the analysis knows every onset.

Outputs: <root>/evidence/A/<ID>/dsphealth.json (checks, caps, dimension-2 cap, evidence records); --card-lines prints
the card lines. Renders: --clean deletes them after the analysis.

Examples:
  audit-dsphealth.py drive --item A-3xOsc --engine "3x Osc" --genrender <build>/genrender --fl-data "/mnt/c/Program Files/Image-Line/FL Studio 2026/Data" \\
      --nativebench-tsv /mnt/e/lynx-work/nativeperf_190pz/perf/nb-new1.tsv --zipper-param 0 --card-lines
  audit-dsphealth.py analyse --item A-3xOsc --manifest <dir>/manifest.json --card-lines
  audit-dsphealth.py --selftest
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import auditlib as al  # noqa: E402
import dspmetrics as dm  # noqa: E402

TOOL = "audit-dsphealth.py"
RATES = (44100, 48000, 96000)
SR_BAND_DB = 30.0
BLOCKS = (32, 128, 512, 1024)


# ------------------------------------------------------------------------------------------------ note scripts
def scripts() -> dict:
    s = {}
    s["keys"] = {"bpm": 120, "seconds": 7 * 1.5 + 1.0,
                 "notes": [{"t": 1.5 * i, "len": 1.0, "key": 24 + 12 * i, "vel": 100} for i in range(7)]}
    vels = list(range(8, 121, 8)) + [127]
    s["velocity"] = {"bpm": 120, "seconds": 0.5 * len(vels) + 1.0,
                     "notes": [{"t": 0.5 * i, "len": 0.4, "key": 60, "vel": v} for i, v in enumerate(vels)]}
    s["single"] = {"bpm": 120, "seconds": 3.5, "notes": [{"t": 0.1, "len": 1.0, "key": 60, "vel": 100}]}
    s["steal"] = {"bpm": 120, "seconds": 5.0,
                  "notes": [{"t": 0.25 + 0.05 * i, "len": 3.0, "key": 48 + (i * 7) % 24, "vel": 100} for i in range(32)]}
    s["chordline"] = {"bpm": 120, "seconds": 4.0,
                      "notes": [{"t": 0.0, "len": 1.0, "key": k, "vel": 100} for k in (60, 64, 67)]
                      + [{"t": 1.0 + 0.25 * i, "len": 0.25, "key": 72 + (0, 2, 4, 5, 7, 9, 11, 12)[i], "vel": 90} for i in range(8)]}
    s["zipper"] = {"bpm": 120, "seconds": 4.0, "notes": [{"t": 0.0, "len": 3.5, "key": 48, "vel": 100}]}
    return s


# ------------------------------------------------------------------------------------------------ drive
def drive(a) -> str:
    work = os.path.join(a.tools_data, "dsphealth", a.item)
    os.makedirs(work, exist_ok=True)
    sc = scripts()
    for k, v in sc.items():
        al.write_json(os.path.join(work, f"notes-{k}.json"), v)
    man = {"engine": a.engine, "scripts": {k: os.path.join(work, f"notes-{k}.json") for k in sc}, "rates": {}, "blocks": {}}

    def gr(name, script, rate=48000, block=512, extra=()):
        out = os.path.join(work, f"{name}.wav")
        if os.path.exists(out) and not a.force:
            return out
        cmd = [a.genrender, a.engine, "--notes", man["scripts"][script], "--rate", str(rate), "--block", str(block)]
        if a.state:
            cmd += ["--state", a.state]
        if a.fl_data:
            cmd += ["--fl", a.fl_data]
        cmd += list(extra) + [out]
        al.quietwait()
        rc, so, se, wall, rss = al.run(cmd, timeout=a.timeout)
        if rc != 0:
            print(f"  genrender {name}: rc={rc} {(se or so).strip()[-200:]}")
            return None
        return out
    for k in ("keys", "velocity", "single", "steal"):
        man[k] = gr(k, k)
    for r in RATES:
        man["rates"][str(r)] = gr(f"chordline-{r}", "chordline", rate=r)
    for b in BLOCKS:
        man["blocks"][str(b)] = gr(f"chordline-b{b}", "chordline", block=b)
    if a.zipper_param is not None:
        i = a.zipper_param
        man["zipper"] = {"static": gr("zipper-static", "zipper", extra=("--set", f"{i}=0.5")),
                         "static0": gr("zipper-static0", "zipper", extra=("--set", f"{i}=0")),
                         "static1": gr("zipper-static1", "zipper", extra=("--set", f"{i}=1")),
                         "automated": gr("zipper-auto", "zipper", extra=("--automate", f"{i}:0:1:1"))}
    if a.fl_dir:
        man["fl"] = {k: os.path.join(a.fl_dir, k + ".wav") for k in ("keys", "velocity", "single", "steal", "zipper_static", "zipper_automated")
                     if os.path.exists(os.path.join(a.fl_dir, k + ".wav"))}
    p = os.path.join(work, "manifest.json")
    al.write_json(p, man)
    return p


# ------------------------------------------------------------------------------------------------ checks
def _load(p):
    if not p or not os.path.exists(p):
        return None, None
    x, sr = al.read_wav(p)
    return x, sr


def _mono(x):
    return x.mean(axis=1) if x.ndim == 2 else x


def check_tuning(man, fl, own_class=False):
    x, sr = _load(man.get("keys"))
    if x is None:
        return {"pass": None, "note": "no keys render"}
    sc = json.load(open(man["scripts"]["keys"])) if man.get("scripts", {}).get("keys") else scripts()["keys"]

    def per_key(x, sr):
        m = _mono(x)
        out = {}
        for n in sc["notes"]:
            s, e = int((n["t"] + 0.3) * sr), int((n["t"] + n["len"] - 0.1) * sr)
            f0 = dm.yin_f0(m[s:e], sr, fmin=max(20.0, dm.midi_hz(n["key"]) / 2.5), fmax=min(sr / 4, dm.midi_hz(n["key"]) * 2.5 * 4))
            c = dm.cents(f0, dm.midi_hz(n["key"]))
            out[str(n["key"])] = None if not np.isfinite(c) else round(c, 3)
        return out
    pk = per_key(x, sr)
    vals = [v for v in pk.values() if v is not None]
    if not vals:
        return {"pass": None, "per_key_cents": pk, "note": "no pitch found (noise / drum engine?)"}
    offset = 100.0 * round(float(np.median(vals)) / 100.0)  # the patch's own transposition, whole semitones
    resid = {k: (None if v is None else round(v - offset, 3)) for k, v in pk.items()}
    # (round 190wi, first real run on 3x Osc: YIN locked one octave off on C1 while the other keys read 0.00 cents) a key
    # whose residual is a whole number of octaves away is folded back and listed, so an octave error of the detector is not
    # read as a tuning error; a real octave fault still shows in "octave_folded"
    folded = []
    for k, v in list(resid.items()):
        if v is not None and abs(v) > 600.0:
            f = ((v + 600.0) % 1200.0) - 600.0
            if abs(f) <= 50.0:
                folded.append(k)
                resid[k] = round(f, 3)
    worst = max(abs(v) for v in resid.values() if v is not None)
    r = {"per_key_cents": resid, "transpose_cents": offset, "max_abs_cents": round(worst, 3), "cap": 6, "octave_folded": folded}
    if fl and fl.get("keys"):
        fx, fsr = _load(fl["keys"])
        fk = per_key(fx, fsr)
        diffs = [abs((resid[k] or 0) - ((fk[k] or 0) - offset)) for k in resid if resid[k] is not None and fk.get(k) is not None]
        r["vs_fl_max_cents"] = round(max(diffs), 3) if diffs else None
        r["pass"] = r["vs_fl_max_cents"] is not None and r["vs_fl_max_cents"] <= 0.5
    elif worst > 100.0:
        r["pass"] = None
        r["note"] = "no stable pitch per key (drum kit / unpitched patch): not applicable"
    elif own_class:
        r["pass"] = worst <= 1.0
    else:
        r["pass"] = True if worst <= 1.0 else None
        if r["pass"] is None:
            r["note"] = "FL port: > 1 cent is judged against FL's own error on the same keys (--fl-dir keys.wav)"
    return r


def _seg_rms_db(x, sr, notes, start=0.05, end=0.05):
    m = _mono(x)
    return [round(al.db(al.rms(m[int((n["t"] + start) * sr):int((n["t"] + n["len"] - end) * sr)])), 3) for n in notes]


def check_level(man, fl):
    x, sr = _load(man.get("single"))
    if x is None:
        return {"pass": None, "note": "no single render"}
    sc = json.load(open(man["scripts"]["single"])) if man.get("scripts", {}).get("single") else scripts()["single"]
    lv = _seg_rms_db(x, sr, sc["notes"])[0]
    r = {"rms_db": lv, "cap": 7}
    if fl and fl.get("single"):
        fx, fsr = _load(fl["single"])
        r["fl_rms_db"] = _seg_rms_db(fx, fsr, sc["notes"])[0]
        r["diff_db"] = round(lv - r["fl_rms_db"], 3)
        r["pass"] = abs(r["diff_db"]) <= 0.2
    else:
        r["pass"] = None
        r["note"] = "unmeasured: needs FL's render of the same note (--fl-dir single.wav)"
    return r


def check_velocity(man, fl):
    x, sr = _load(man.get("velocity"))
    if x is None:
        return {"pass": None, "note": "no velocity render"}
    sc = json.load(open(man["scripts"]["velocity"])) if man.get("scripts", {}).get("velocity") else scripts()["velocity"]
    lv = _seg_rms_db(x, sr, sc["notes"])
    top = lv[-1]
    curve = [round(v - top, 3) for v in lv]
    r = {"velocities": [n["vel"] for n in sc["notes"]], "db_re_127": curve, "cap": 7,
         "monotonic": all(b >= a - 0.05 for a, b in zip(curve, curve[1:]))}
    if fl and fl.get("velocity"):
        fx, fsr = _load(fl["velocity"])
        fc = _seg_rms_db(fx, fsr, sc["notes"])
        fc = [v - fc[-1] for v in fc]
        r["vs_fl_max_db"] = round(max(abs(a - b) for a, b in zip(curve, fc)), 3)
        r["pass"] = r["vs_fl_max_db"] <= 0.3
    else:
        r["pass"] = None
        r["note"] = "law reported; pass / fail needs FL's render (--fl-dir velocity.wav)"
    return r


def _env_times(x, sr, note):
    e = dm.env_db(_mono(x), sr, 1.0)
    on, off = int(note["t"] * 1000), int((note["t"] + note["len"]) * 1000)
    peak = float(np.max(e[on:off])) if off > on else float(np.max(e))
    att = next((i - on for i in range(on, off) if e[i] >= peak - 3), None)
    rel_idx = np.nonzero(e[off:] <= peak - 60)[0]
    rel = float(rel_idx[0]) if len(rel_idx) else None
    return att, rel


def check_envelope(man, fl):
    x, sr = _load(man.get("single"))
    if x is None:
        return {"pass": None}
    sc = json.load(open(man["scripts"]["single"])) if man.get("scripts", {}).get("single") else scripts()["single"]
    att, rel = _env_times(x, sr, sc["notes"][0])
    r = {"attack_ms": att, "release_to_-60_ms": rel, "cap": 7}
    if fl and fl.get("single"):
        fx, fsr = _load(fl["single"])
        fa, frl = _env_times(fx, fsr, sc["notes"][0])
        r.update(fl_attack_ms=fa, fl_release_ms=frl)
        errs = []
        for a_, b_ in ((att, fa), (rel, frl)):
            if a_ is not None and b_:
                errs.append(100.0 * abs(a_ - b_) / max(b_, 1.0))
        r["max_err_pct"] = round(max(errs), 2) if errs else None
        r["pass"] = r["max_err_pct"] is not None and r["max_err_pct"] <= 2.0
    else:
        r["pass"] = None
        r["note"] = "times reported; pass / fail needs FL's render"
    return r


def check_aliasing(man, fl, own_class):
    x, sr = _load(man.get("keys"))
    if x is None:
        return {"pass": None}
    sc = json.load(open(man["scripts"]["keys"])) if man.get("scripts", {}).get("keys") else scripts()["keys"]

    def worst(x, sr):
        m = _mono(x)
        out = {}
        for n in sc["notes"]:
            if n["key"] < 84:
                continue
            s, e = int((n["t"] + 0.3) * sr), int((n["t"] + n["len"] - 0.1) * sr)
            f0 = dm.yin_f0(m[s:e], sr, fmin=dm.midi_hz(n["key"]) / 2.5, fmax=min(sr / 4, dm.midi_hz(n["key"]) * 4))
            if not np.isfinite(f0):
                f0 = dm.midi_hz(n["key"])
            out[str(n["key"])] = round(dm.off_harmonic_dbc(m[s:e], sr, f0), 2)
        return out
    w = worst(x, sr)
    if not w:
        return {"pass": None, "note": "no note ≥ C6 rendered"}
    mx = max(w.values())
    r = {"off_harmonic_dbc": w, "worst_dbc": mx, "rate": sr, "cap": 6}
    if fl and fl.get("keys"):
        fx, fsr = _load(fl["keys"])
        fw = worst(fx, fsr)
        r["fl_worst_dbc"] = max(fw.values()) if fw else None
        r["pass"] = mx <= -90 or (r["fl_worst_dbc"] is not None and mx <= r["fl_worst_dbc"] + 3)  # (below −90 dBc: inaudible either way)
    else:
        r["pass"] = mx <= -80 if own_class else None
        if not own_class:
            r["note"] = "FL port: pass / fail needs FL's render (≤ FL + 3 dB); absolute value reported"
    return r


def _bands(x, sr, hi=12500.0):
    """Third-octave band powers (dB) from one FFT of the whole render: the same duration at every rate gives the same
    frequency resolution, so 44.1 / 48 / 96 kHz renders are compared bin for bin (no Welch-length bias)."""
    x = np.nan_to_num(_mono(x))
    p = np.abs(np.fft.rfft(x)) ** 2 / max(len(x), 1) ** 2
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    out, fc = [], 31.5
    while fc <= hi * 1.001:
        m = (f >= fc * 2 ** (-1 / 6)) & (f < fc * 2 ** (1 / 6))
        out.append(10 * math.log10(max(float(p[m].sum()), 1e-30)))
        fc *= 2 ** (1 / 3)
    return np.array(out)


def check_sr(man):
    rs = {k: _load(v) for k, v in (man.get("rates") or {}).items() if v}
    rs = {k: v for k, v in rs.items() if v[0] is not None}
    if len(rs) < 2 or "48000" not in rs:
        return {"pass": None, "note": "needs renders at 44.1 / 48 / 96 kHz"}
    ref, rsr = rs["48000"]
    lref = _bands(ref, rsr)
    eref = dm.env_db(np.nan_to_num(_mono(ref)), rsr, 50)
    devs, cors = {}, {}
    for k, (x, sr) in rs.items():
        l = _bands(x, sr)
        loud = lref > lref.max() - SR_BAND_DB  # bands with real content (190wl: −50 dB picked noise / alias bands)
        devs[k] = round(float(np.max(np.abs(l - lref)[loud])), 3) if loud.any() else 0.0
        e = dm.env_db(np.nan_to_num(_mono(x)), sr, 50)
        m = min(len(e), len(eref))
        c = dm.corr(e[:m], eref[:m])
        cors[k] = round(c, 4) if c == c else None
    r = {"spectrum_max_dev_db": devs, "envelope_corr": cors, "cap": 6}
    cv = [v for v in cors.values() if v is not None]
    r["pass"] = max(devs.values()) <= 0.5 and (min(cv) >= 0.99 if cv else True)
    return r


def check_block(man):
    bs = {k: _load(v)[0] for k, v in (man.get("blocks") or {}).items() if v}
    bs = {k: v for k, v in bs.items() if v is not None}
    if "512" not in bs or len(bs) < 2:
        return {"pass": None, "note": "needs renders at blocks 32 / 128 / 512 / 1024"}
    ref = bs["512"]
    res = {}
    for k, x in bs.items():
        n = min(len(x), len(ref))
        if np.array_equal(x[:n], ref[:n]):
            res[k] = "identical"
        else:
            res[k] = round(al.esr_db(ref[:n].reshape(-1), x[:n].reshape(-1)), 2)
    worst = max((v for v in res.values() if v != "identical"), default=None)
    return {"vs_512": res, "worst_esr_db": worst, "bit_identical": worst is None, "cap": 5,
            "pass": worst is None or worst <= -90}


def _click(x, sr, notes):
    m = _mono(x)
    d2 = np.abs(np.diff(m, 2))
    w = int(0.002 * sr)
    mask = np.zeros(len(d2), bool)
    peaks = []
    for n in notes:
        i = int(n["t"] * sr)
        a, b = max(0, i - w), min(len(d2), i + w)
        mask[a:b] = True
        peaks.append(float(np.max(d2[a:b])) if b > a else 0.0)
    rest = d2[~mask]
    floor = float(np.percentile(rest, 99)) if len(rest) else 1e-9
    return round(al.db(max(peaks) / max(floor, 1e-12)), 2), round(al.db(max(peaks)), 2)


def check_steal(man, fl):
    x, sr = _load(man.get("steal"))
    if x is None:
        return {"pass": None}
    sc = json.load(open(man["scripts"]["steal"])) if man.get("scripts", {}).get("steal") else scripts()["steal"]
    ex, ab = _click(x, sr, sc["notes"])
    r = {"onset_hf_excess_db": ex, "onset_hf_peak_dbfs": ab, "cap": 6}
    if fl and fl.get("steal"):
        fx, fsr = _load(fl["steal"])
        r["fl_onset_hf_excess_db"] = _click(fx, fsr, sc["notes"])[0]
        r["pass"] = ex <= max(r["fl_onset_hf_excess_db"] + 3, 6) or ab <= -60
    else:
        # calibrated (190wl): the raw heuristic flags FL's own render-test renders in 28 of 82 tests (a hard attack
        # reads as a click); without FL's render of the same script it is a lead, not a cap
        r["pass"] = True if (ex <= 6 or ab <= -60) else None
        if r["pass"] is None:
            r["note"] = "lead only: the onset heuristic needs FL's render of the same script (--fl-dir steal.wav)"
    return r


def check_idle(tsv, engine):
    if not tsv or not os.path.exists(tsv):
        return {"pass": None, "note": "needs --nativebench-tsv (nativebench --tsv)"}
    rows = [r for r in al.read_tsv(tsv) if r.get("name", "").lower() == engine.lower() and r.get("mode") == "silence"]
    if not rows:
        return {"pass": None, "note": f"no silence row for {engine!r} in {tsv}"}
    v = max(float(r["instr_per_sample"]) for r in rows if r.get("rate") in ("48000", "44100") and r.get("block") == "128") \
        if any(r.get("block") == "128" for r in rows) else max(float(r["instr_per_sample"]) for r in rows)
    v512 = [float(r["instr_per_sample"]) for r in rows if r.get("block") == "512"]
    v512 = max(v512) if v512 else None
    # calibrated (190wl): at 128-sample blocks the per-block overhead of an idle channel is 4–10 instr/sample for every
    # engine that sleeps; the 512 row (≤ 5) or the 128 row ≤ 10 is "idle"
    ok = v <= 10.0 or (v512 is not None and v512 <= 5.0)
    return {"instr_per_sample_128": v, "instr_per_sample_512": v512, "cap": 7, "cap_dimension": 5, "pass": ok, "source": tsv}


def check_nan_dc(man, fl=None, own_class=False):
    """NaN / Inf over every render (always a fault). Calibrated in round 190wl against FL's 82 render tests: FL's own
    renders have DC above −80 dBFS in 49 of 82 tests (oscillator shapes, envelopes), so DC is judged against FL's render
    of the same script for FL ports (≤ FL's + 3 dB) and at −60 dBFS for LYNX's own engines; the peak excludes the
    32-voice steal script (a pile-up of 32 notes at velocity 100 has no level to keep) and is judged against FL's where
    FL's render exists."""
    paths = [man.get(k) for k in ("keys", "velocity", "single")] + list((man.get("rates") or {}).values()) \
        + list((man.get("blocks") or {}).values()) + list((man.get("zipper") or {}).values())
    nan = 0
    dc, pk = -200.0, -200.0
    seen = 0
    for p in paths + [man.get("steal")]:
        x, sr = _load(p)
        if x is None:
            continue
        seen += 1
        nan += int(np.sum(~np.isfinite(x)))
        if p == man.get("steal"):
            continue
        x = np.nan_to_num(x)
        dc = max(dc, al.db(abs(float(np.mean(x)))))
        pk = max(pk, al.db(float(np.max(np.abs(x)))))
    if not seen:
        return {"pass": None}
    r = {"renders": seen, "nan_inf": nan, "dc_dbfs": round(dc, 1), "peak_dbfs": round(pk, 2), "cap": 3, "calibrated": True}
    fdc = fpk = None
    for k in ("keys", "velocity", "single"):
        fx, _ = _load((fl or {}).get(k))
        if fx is not None:
            fx = np.nan_to_num(fx)
            fdc = max(fdc if fdc is not None else -200.0, al.db(abs(float(np.mean(fx)))))
            fpk = max(fpk if fpk is not None else -200.0, al.db(float(np.max(np.abs(fx)))))
    if fdc is not None:
        r["fl_dc_dbfs"], r["fl_peak_dbfs"] = round(fdc, 1), round(fpk, 2)
        r["pass"] = nan == 0 and dc <= max(fdc + 3, -80) and pk <= max(fpk + 0.5, 6)
    elif own_class:
        r["pass"] = nan == 0 and dc <= -60 and pk <= 6
    else:
        r["pass"] = False if nan else (True if (dc <= -80 and pk <= 6) else None)
        if r["pass"] is None:
            r["note"] = "FL port: DC / peak judged against FL's render of the same scripts (--fl-dir); NaN-free"
    return r


def _zip(st, au, sr):
    m = min(len(st), len(au))
    hs = dm.hf_energy_db(_mono(st)[:m], sr, 8000)
    ha = dm.hf_energy_db(_mono(au)[:m], sr, 8000)
    e_st = 10 ** (hs / 10) * al.rms(_mono(st)[:m]) ** 2
    e_au = 10 ** (ha / 10) * al.rms(_mono(au)[:m]) ** 2
    return round(10 * math.log10(max(e_au - e_st, 1e-30) / max(al.rms(_mono(au)[:m]) ** 2, 1e-30)), 2)


def check_zipper(man, fl):
    z = man.get("zipper") or {}
    st, sr = _load(z.get("static"))
    au, _ = _load(z.get("automated"))
    if st is None or au is None:
        return {"pass": None, "note": "needs --zipper-param (renders with --set i=0.5 and --automate i:0:1:1)"}
    v = _zip(st, au, sr)
    r = {"hf_excess_dbc": v, "cap": 7, "cap_dimension": 3}
    # calibrated (round 190wl): a parameter that changes the spectrum (cutoff, wavetable position) makes a 0→1 ramp
    # brighter than the 0.5 render with no zipper at all; zipper noise is HF beyond every static setting's own HF
    s0, _ = _load(z.get("static0"))
    s1, _ = _load(z.get("static1"))
    if s0 is not None and s1 is not None:
        m = min(len(x) for x in (st, au, s0, s1))
        hs = max(dm.hf_energy_db(_mono(x)[:m], sr, 8000) for x in (st, s0, s1))
        ha = dm.hf_energy_db(_mono(au)[:m], sr, 8000)
        r["hf_ramp_over_static_max_db"] = round(ha - hs, 2)
        r["calibrated"] = True
    if fl and fl.get("zipper_static") and fl.get("zipper_automated"):
        fs, fsr = _load(fl["zipper_static"])
        fa, _ = _load(fl["zipper_automated"])
        r["fl_hf_excess_dbc"] = _zip(fs, fa, fsr)
        r["pass"] = v <= r["fl_hf_excess_dbc"] + 1 or v <= -70
    elif r.get("calibrated"):
        r["pass"] = v <= -70 or r["hf_ramp_over_static_max_db"] <= 3.0
    else:
        r["pass"] = None if v > -70 else True
        r["note"] = "uncalibrated: needs the 0 / 1 static renders (re-run drive) or FL's ramp render"
    return r


def analyse(a, manifest_path: str) -> dict:
    man = json.load(open(manifest_path))
    fl = man.get("fl")
    if a.fl_dir and not fl:
        fl = {k: os.path.join(a.fl_dir, k + ".wav") for k in ("keys", "velocity", "single", "steal", "zipper_static", "zipper_automated")
              if os.path.exists(os.path.join(a.fl_dir, k + ".wav"))}
    engine = man.get("engine") or a.engine or ""
    checks = {
        "tuning": check_tuning(man, fl, a.own_class), "level": check_level(man, fl), "velocity": check_velocity(man, fl),
        "envelope": check_envelope(man, fl), "aliasing": check_aliasing(man, fl, a.own_class), "sr": check_sr(man),
        "block": check_block(man), "steal": check_steal(man, fl), "idle": check_idle(a.nativebench_tsv, engine),
        "nan_dc_overs": check_nan_dc(man, fl, a.own_class), "zipper": check_zipper(man, fl),
        "dead_controls": {"pass": None, "note": "scripts/ctlaudit.sh --only \"%s\" (dimension 1)" % engine},
    }
    caps = {}
    for k, v in checks.items():
        if v.get("pass") is False and v.get("cap"):
            dim = v.get("cap_dimension", 2)
            caps.setdefault(dim, []).append((v["cap"], k))
    res = {"item": a.item, "engine": engine, "manifest": manifest_path, "checks": checks,
           "caps": {str(d): {"cap": min(c for c, _ in lst), "because": [k for _, k in lst]} for d, lst in caps.items()},
           "failed": [k for k, v in checks.items() if v.get("pass") is False],
           "unmeasured": [k for k, v in checks.items() if v.get("pass") is None],
           "build": al.git_build(binary=a.genrender), "date": al.today(), "machine": al.machine()}
    args = f"analyse --item {a.item}"
    b = res["build"]
    recs = []
    c = checks
    if "max_abs_cents" in c["tuning"]:
        recs.append(al.evidence("tuning C1–C7 max error", c["tuning"]["max_abs_cents"], "cents", TOOL, args, build=b, item=a.item))
    if "worst_dbc" in c["aliasing"]:
        recs.append(al.evidence(f"aliasing ≥ C6 @{c['aliasing']['rate']}", c["aliasing"]["worst_dbc"], "dBc", TOOL, args, build=b, item=a.item))
    if "spectrum_max_dev_db" in c["sr"]:
        recs.append(al.evidence("SR independence 44.1/48/96", max(c["sr"]["spectrum_max_dev_db"].values()), "dB", TOOL, args, build=b, item=a.item))
    if "vs_512" in c["block"]:
        recs.append(al.evidence("block independence 32–1024", "bit-identical" if c["block"]["bit_identical"] else c["block"]["worst_esr_db"],
                                "" if c["block"]["bit_identical"] else "dB ESR", TOOL, args, build=b, item=a.item))
    if "onset_hf_excess_db" in c["steal"]:
        recs.append(al.evidence("steal click (onset HF over floor)", c["steal"]["onset_hf_excess_db"], "dB", TOOL, args, build=b, item=a.item))
    if "nan_inf" in c["nan_dc_overs"]:
        recs.append(al.evidence("NaN/Inf, DC, peak", f"{c['nan_dc_overs']['nan_inf']}, {c['nan_dc_overs']['dc_dbfs']} dBFS, {c['nan_dc_overs']['peak_dbfs']}", "dBFS", TOOL, args, build=b, item=a.item))
    if "instr_per_sample_128" in c["idle"]:
        recs.append(al.evidence("idle (silence)", c["idle"]["instr_per_sample_128"], "instr/sample", "nativebench", "--tsv", build=b, item=a.item))
    if "hf_excess_dbc" in c["zipper"]:
        recs.append(al.evidence("automation zipper", c["zipper"]["hf_excess_dbc"], "dBc", TOOL, args, build=b, item=a.item))
    res["evidence"] = recs
    out = os.path.join(a.root, "evidence", "A", a.item, "dsphealth.json")
    al.write_json(out, res)
    print(f"dsphealth {a.item}: failed {res['failed'] or 'none'} · unmeasured {res['unmeasured']} · caps {res['caps'] or 'none'} → {out}")
    if a.card_lines:
        for r in recs:
            print("  " + al.evidence_line(r))
        for d, v in res["caps"].items():
            print(f"  dimension {d} cap {v['cap']} (A.md §4.2: {', '.join(v['because'])})")
    if a.clean:
        import shutil
        shutil.rmtree(os.path.join(a.tools_data, "dsphealth", a.item), ignore_errors=True)
    return res


def parser():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["drive", "analyse"])
    ap.add_argument("--item")
    ap.add_argument("--engine", help="engine name or kind index as genrender takes it")
    ap.add_argument("--genrender", help="genrender binary (default $AUDIT_GENRENDER / $AUDIT_BIN_DIR)")
    ap.add_argument("--state", help="genrender --state (preset .fst or 'default')")
    ap.add_argument("--fl-data", help="FL's Data folder for genrender --fl")
    ap.add_argument("--fl-dir", help="FL renders of the same note scripts: keys / velocity / single / steal / zipper_*.wav")
    ap.add_argument("--manifest", help="analyse: the manifest of renders")
    ap.add_argument("--own-class", action="store_true", help="LYNX's own engine (A3 / A4): absolute thresholds without FL")
    ap.add_argument("--zipper-param", type=int, help="parameter index ramped 0→1 for the zipper check")
    ap.add_argument("--nativebench-tsv", help="nativebench --tsv output for the idle check")
    ap.add_argument("--timeout", type=float, default=300)
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--clean", action="store_true", help="delete the renders after the analysis")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--tools-data", default=str(al.TOOLS_DATA))
    al.add_common_args(ap)
    return ap


def main(argv=None):
    a = parser().parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.cmd or not a.item:
        parser().print_help()
        return 2
    if a.cmd == "drive":
        a.genrender = a.genrender or str(al.find_binary("genrender", "AUDIT_GENRENDER") or "")
        if not a.genrender or not a.engine:
            raise SystemExit("drive needs --engine and genrender (--genrender or $AUDIT_BIN_DIR)")
        a.manifest = drive(a)
    if not a.manifest:
        raise SystemExit("analyse needs --manifest")
    analyse(a, a.manifest)
    return 0


# ------------------------------------------------------------------------------------------------ self-test
STUB = r'''#!/usr/bin/env python3
# stub genrender: band-limited additive voices (clean), or a flaw by engine name: alias / detune / nan / blockdep / zip / click
import json, math, sys
sys.path.insert(0, {libdir!r})
import numpy as np, auditlib as al
a = sys.argv[1:]; eng = a.pop(0); rate, block, notes, auto, setv = 48000, 512, None, None, None
out = a.pop()
while a:
    x = a.pop(0)
    if x == "--rate": rate = int(a.pop(0))
    elif x == "--block": block = int(a.pop(0))
    elif x == "--notes": notes = json.load(open(a.pop(0)))
    elif x == "--automate": auto = a.pop(0)
    elif x == "--set": setv = a.pop(0)
    elif x in ("--state", "--fl"): a.pop(0)
sr = rate; n = int(notes["seconds"] * sr); y = np.zeros(n)
for nt in notes["notes"]:
    f = 440 * 2 ** ((nt["key"] - 69) / 12) * (2 ** (5 / 1200) if eng == "detune" else 1)
    s, ln = int(nt["t"] * sr), int(nt["len"] * sr); rl = int(0.05 * sr); m = min(n - s, ln + rl * 3)
    t = np.arange(m) / sr
    if eng == "alias":
        v = 2 * ((f * t) % 1.0) - 1
    else:
        v = sum(np.sin(2 * math.pi * k * f * t) / k for k in range(1, 6) if k * f < sr / 2)
    env = np.minimum(1, t / 0.005) if eng != "click" else np.ones(m)
    env = env * np.where(np.arange(m) < ln, 1.0, np.exp(-(np.arange(m) - ln) / rl))
    y[s:s + m] += 0.1 * (nt["vel"] / 127) ** 2 * v * env
if auto:
    tt = np.arange(n) / sr; ramp = np.clip(tt, 0, 1)
    y = y * (0.5 + 0.5 * ramp)
    if eng == "zip":  # zipper noise: a tick at every 64-sample block boundary while the parameter moves
        y[64:sr:64] += 0.01
elif setv:
    y = y * (0.5 + 0.5 * 0.5)
if eng == "blockdep": y = y * (1 + 1e-3 * (block == 32))
if eng == "nan": y[100] = float("nan")
al.write_wav(out, np.stack([y, y], 1), sr, 32)
json.dump({{"engine": eng, "rate": sr, "block": block}}, open(out[:-4] + ".json", "w"))
'''


def selftest():
    with al.SelfTest("audit-dsphealth") as t:
        tmp = str(t.tmp)
        stub = os.path.join(tmp, "genrender")
        open(stub, "w").write(STUB.format(libdir=HERE))
        os.chmod(stub, 0o755)
        nb = os.path.join(tmp, "nb.tsv")
        al.write_tsv(nb, [{"group": "inst", "name": "clean", "rate": "48000", "block": "128", "mode": "silence", "instr_per_sample": "4.76"},
                          {"group": "inst", "name": "zip", "rate": "48000", "block": "128", "mode": "silence", "instr_per_sample": "60.1"}])

        def go(engine, *extra):
            a = parser().parse_args(["drive", "--item", f"A-{engine}", "--engine", engine, "--genrender", stub, "--own-class",
                                     "--root", os.path.join(tmp, "audit"), "--tools-data", os.path.join(tmp, "td"),
                                     "--nativebench-tsv", nb, "--zipper-param", "0"] + list(extra))
            a.manifest = drive(a)
            return analyse(a, a.manifest)
        r = go("clean", "--card-lines")
        c = r["checks"]
        t.check(c["tuning"]["pass"] and c["tuning"]["max_abs_cents"] < 0.5, f"clean: tuning ({c['tuning'].get('max_abs_cents')} cents)")
        t.check(c["aliasing"]["pass"], f"clean: no aliasing ({c['aliasing'].get('worst_dbc')} dBc)")
        t.check(c["sr"]["pass"] and c["block"]["bit_identical"], f"clean: SR {c['sr'].get('spectrum_max_dev_db')} / block independence")
        t.check(c["velocity"]["monotonic"] and abs(c["velocity"]["db_re_127"][0] - 40 * math.log10(8 / 127)) < 1.0, "clean: velocity law (vel² ≈ −48 dB at 8)")
        t.check(c["envelope"]["attack_ms"] is not None and 1 <= c["envelope"]["attack_ms"] <= 6, f"clean: attack {c['envelope'].get('attack_ms')} ms")
        t.check(c["steal"]["pass"] and c["nan_dc_overs"]["pass"] and c["idle"]["pass"] and c["zipper"]["pass"], "clean: steal / NaN / idle / zipper pass")
        t.check(not r["caps"], f"clean: no caps ({r['caps']})")
        t.check(c["level"]["pass"] is None and "level" in r["unmeasured"], "no FL render → level unmeasured")
        r = go("detune")
        t.check(not r["checks"]["tuning"]["pass"] and abs(r["checks"]["tuning"]["max_abs_cents"] - 5) < 0.5 and r["caps"]["2"]["cap"] == 6,
                f"detune: 5 cents found, cap 6 ({r['checks']['tuning'].get('max_abs_cents')})")
        r = go("alias")
        t.check(r["checks"]["aliasing"]["pass"] is False and r["checks"]["aliasing"]["worst_dbc"] > -60, f"naive saw aliases ({r['checks']['aliasing'].get('worst_dbc')} dBc)")
        r = go("blockdep")
        t.check(r["checks"]["block"]["pass"] is False and r["caps"]["2"]["cap"] == 5, "block-size dependence → cap 5")
        r = go("nan")
        t.check(r["checks"]["nan_dc_overs"]["pass"] is False and r["caps"]["2"]["cap"] == 3, "NaN → cap 3")
        r = go("zip")
        t.check(r["checks"]["zipper"]["pass"] is False and r["caps"]["3"]["cap"] == 7, f"stepped automation → zipper cap 7 on dimension 3 ({r['checks']['zipper'].get('hf_excess_dbc')})")
        t.check(r["checks"]["idle"]["pass"] is False and r["caps"]["5"]["cap"] == 7, "idle 60 instr/sample → dimension 5 cap 7")
        r = go("click")
        t.check(r["checks"]["steal"]["pass"] is None and r["checks"]["steal"]["onset_hf_excess_db"] > 6,
                f"instant attacks are a lead, not a cap, without FL's render (190wl calibration) ({r['checks']['steal'].get('onset_hf_excess_db')} dB)")
        # FL comparison: FL renders = the clean stub's → identical → pass
        fl = os.path.join(tmp, "fl")
        os.makedirs(fl)
        for k in ("keys", "velocity", "single", "steal"):
            os.link(os.path.join(tmp, "td", "dsphealth", "A-clean", k + ".wav"), os.path.join(fl, k + ".wav"))
        r = go("detune", "--fl-dir", fl, "--force")
        t.check(r["checks"]["level"]["pass"] and r["checks"]["velocity"]["pass"] and r["checks"]["envelope"]["pass"], "vs FL: level / velocity / envelope pass")
        t.check(r["checks"]["tuning"]["pass"] is False and r["checks"]["tuning"]["vs_fl_max_cents"] > 4, "vs FL: 5-cent detune fails")
    return 0


if __name__ == "__main__":
    sys.exit(main())
