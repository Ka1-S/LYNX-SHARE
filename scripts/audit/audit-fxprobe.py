#!/usr/bin/env python3
"""audit-fxprobe.py: an effect measured with a probe set: class metrics + the every-effect checks (B.md §4.2).

Audit 0.1.35, round 190wi (lane A1). Card dimension 2 sub-scores (class metric) and the caps of the every-effect
checks (dimension 2; a latency mismatch caps dimension 7, PDC).

Probe set (written once per rate to <tools-data>/fxprobe/_probes/<rate>/, stereo float WAVs):
  imp      impulse at 0.1 s, 2.5 s long                      latency, delay time / feedback
  sweep    log sine sweep 20 Hz–20 kHz, 2 s, −12 dBFS         magnitude / phase response, SR independence
  stairs   1 kHz, −60…0 dBFS in 3 dB steps of 0.4 s           dynamics static curve
  tc       1 kHz −40 dBFS 1 s → −6 dBFS 1 s → −40 dBFS 1.5 s  attack / release times
  lvsweep  100 Hz at −24/−18/−12/−6/0 dBFS, 0.5 s each        harmonics H2–H9 per drive point
  imd      60 Hz + 7 kHz (4:1), −6 dBFS peak, 1 s             SMPTE IMD
  tune     440 Hz, −12 dBFS, 1 s                              pitch effects: f0 (cents)
  stereo   L-only / R-only / mono / decorrelated noise, 0.5 s each   correlation, width, mono-sum loss
  noise    noise, −18 dBFS, 1 s                               block-size independence, dry / wet law

Each setting ("default" + up to 4 --setting "i=v,i=v") is rendered with ONE fxrender call (all probes as in/out
pairs): ``fxrender <effect> [--set i=v]… --rate R --block B in out [in out …]``; the reported latency is parsed from
fxrender's "latency=N". Checks on the default setting: latency reported = measured; SR independence (sweep at
44.1 / 48 / 96 kHz: response < 15 kHz within 0.5 dB); block independence (noise at 32 / 128 / 512 / 1024: identical or
ESR ≤ −90 dB); NaN / Inf / DC ≤ −80 dBFS / peak ≤ +6 dBFS; dry/wet law with --mix-param (−3 vs −6 dB centre).
Bypass / enable click: not measurable through fxrender (reported "unmeasured: needs the app's slot toggle").

Class metric (--class eq|dyn|sat|delay|pitch|stereo; B.md §4.2 thresholds 10 / 8 / 6 / 4) against a reference:
  --ref-dir DIR   reference renders of the same probes, DIR/<setting>/<probe>.wav (FL slot renders, fxmeasure
                  captures of a third-party original …); or expectations: --expect-semitones, --expect-delay-ms.
Without a reference the curves are stored and the class score is "unmeasured" (never 0).

Outputs: <root>/evidence/B/<ID>/probe.json (settings × metrics, checks, class score, caps, dimension-2 score,
evidence records); renders in <tools-data>/fxprobe/<ID>/ (--clean deletes them after scoring).
--card-lines prints the card's evidence lines and the score with its caps.

Examples:
  audit-fxprobe.py --item B-FruityLimiter --effect "Fruity Limiter" --class dyn --fxrender <build>/fxrender --card-lines
  audit-fxprobe.py --item B-FacetEQ --effect "Facet EQ" --class eq --setting "3=0.7" --ref-dir <captures> --card-lines
  audit-fxprobe.py --selftest
"""
from __future__ import annotations

import argparse
import json
import math
import os
import re
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import auditlib as al  # noqa: E402
import dspmetrics as dm  # noqa: E402

TOOL = "audit-fxprobe.py"
LAT_TOL = 4  # samples (190wl calibration: minimum-phase group delay)
PROBES = ["imp", "sweep", "stairs", "tc", "lvsweep", "imd", "tune", "stereo", "noise"]
STAIRS_DB = list(range(-60, 1, 3))
LV_DB = [-24, -18, -12, -6, 0]
THRESH = {  # B.md §4.2: (10, 8, 6, 4) upper bounds of the class error
    "eq": (0.05, 0.2, 0.5, 1.5),          # dB max magnitude error
    "dyn": (0.1, 0.3, 0.8, 2.0),          # dB static-curve error (and % attack / release below)
    "dyn_tc": (2.0, 5.0, 10.0, 25.0),
    "sat": (0.5, 1.0, 2.0, 4.0),          # dB harmonic error
    "pitch": (1.0, 3.0, 8.0, 20.0),       # cents
    "stereo": (0.01, 0.03, 0.1, 0.3),     # correlation / width error
}


# ------------------------------------------------------------------------------------------------ probes
def make_probes(rate: int) -> dict:
    sr = rate
    db = lambda d: 10 ** (d / 20)  # noqa: E731
    p = {}
    x = np.zeros(int(2.5 * sr)); x[int(0.1 * sr)] = 0.5
    p["imp"] = x
    T, f1, f2 = 2.0, 20.0, 20000.0
    t = np.arange(int(T * sr)) / sr
    k = math.log(f2 / f1)
    sw = db(-12) * np.sin(2 * math.pi * f1 * T / k * (np.exp(t * k / T) - 1))
    sw[: int(0.005 * sr)] *= np.linspace(0, 1, int(0.005 * sr))
    sw[-int(0.005 * sr):] *= np.linspace(1, 0, int(0.005 * sr))
    p["sweep"] = np.concatenate([np.zeros(int(0.1 * sr)), sw, np.zeros(int(1.0 * sr))])
    st = int(0.4 * sr); tt = np.arange(st) / sr
    p["stairs"] = np.concatenate([db(d) * np.sin(2 * math.pi * 1000 * tt) for d in STAIRS_DB] + [np.zeros(int(0.3 * sr))])
    def tone(d, s):
        n = int(s * sr)
        return db(d) * np.sin(2 * math.pi * 1000 * np.arange(n) / sr)
    p["tc"] = np.concatenate([tone(-40, 1.0), tone(-6, 1.0), tone(-40, 1.5)])  # (phase restarts: a click, same for both sides)
    ls = int(0.5 * sr); tl = np.arange(ls) / sr
    p["lvsweep"] = np.concatenate([db(d) * np.sin(2 * math.pi * 100 * tl) for d in LV_DB] + [np.zeros(int(0.2 * sr))])
    ti = np.arange(sr) / sr
    p["imd"] = db(-6) * (0.8 * np.sin(2 * math.pi * 60 * ti) + 0.2 * np.sin(2 * math.pi * 7000 * ti))
    p["tune"] = db(-12) * np.sin(2 * math.pi * 440 * ti)
    rng = np.random.default_rng(35)
    h = int(0.5 * sr)
    n1, n2 = db(-18) * rng.standard_normal(h), db(-18) * rng.standard_normal(h)
    z = np.zeros(h)
    p["stereo"] = np.stack([np.concatenate([n1, z, n1, n1]), np.concatenate([z, n2, n1, n2])], axis=1)
    p["noise"] = db(-18) * rng.standard_normal(sr)
    return p


def write_probes(rate: int, base: str) -> str:
    d = os.path.join(base, "_probes", str(rate))
    os.makedirs(d, exist_ok=True)
    if all(os.path.exists(os.path.join(d, n + ".wav")) for n in PROBES):
        return d
    for n, x in make_probes(rate).items():
        if x.ndim == 1:
            x = np.stack([x, x], axis=1)
        al.write_wav(os.path.join(d, n + ".wav"), x, rate, 32)
    return d


# ------------------------------------------------------------------------------------------------ render
def render(a, setting: str, rate: int, block: int, probes: list, outdir: str) -> dict:
    """One fxrender call for the probes; returns {"latency": N | None, "rc", "outs": {probe: path}}."""
    pdir = write_probes(rate, a.work)
    os.makedirs(outdir, exist_ok=True)
    cmd = [a.fxrender, a.effect]
    for kv in (setting.split(",") if setting and setting != "default" else []):
        cmd += ["--set", kv.strip()]
    cmd += ["--rate", str(rate), "--block", str(block)]
    outs = {}
    for n in probes:
        o = os.path.join(outdir, n + ".wav")
        outs[n] = o
        cmd += [os.path.join(pdir, n + ".wav"), o]
    if all(os.path.exists(o) for o in outs.values()) and os.path.exists(os.path.join(outdir, "latency.txt")) and not a.force:
        lat = open(os.path.join(outdir, "latency.txt")).read().strip()
        return {"latency": int(lat) if lat.lstrip("-").isdigit() else None, "rc": 0, "outs": outs}
    al.quietwait()
    rc, so, se, wall, rss = al.run(cmd, timeout=a.timeout)
    m = re.findall(r"latency=(-?\d+)", so + se)
    lat = int(m[-1]) if m else None
    with open(os.path.join(outdir, "latency.txt"), "w") as f:
        f.write("" if lat is None else str(lat))
    if rc != 0:
        print(f"  fxrender rc={rc}: {(se or so).strip()[-300:]}")
    return {"latency": lat, "rc": rc, "outs": outs}


def load(path):
    x, sr = al.read_wav(path)
    if x.shape[1] == 1:
        x = np.repeat(x, 2, axis=1)
    return x[:, :2], sr


# ------------------------------------------------------------------------------------------------ metrics
def measure(outs: dict, rate: int, latency: int | None, pdir: str) -> dict:
    """Every metric the probes give for one setting (absolute: no reference needed)."""
    m = {}
    dry = {n: load(os.path.join(pdir, n + ".wav"))[0] for n in outs}
    wet = {}
    for n, p in outs.items():
        if os.path.exists(p):
            wet[n] = load(p)[0]
    allw = np.concatenate([w.reshape(-1) for w in wet.values()]) if wet else np.zeros(1)
    m["nan"] = int(np.sum(~np.isfinite(allw)))
    finite = np.nan_to_num(allw)
    m["peak_dbfs"] = round(al.db(float(np.max(np.abs(finite)))), 2)
    nfs = [w.reshape(-1) for n, w in wet.items() if n not in ("imp", "lvsweep", "stairs")]
    if nfs:  # (190wl) probes at ≤ −4.5 dBFS input: a reverb's wet build-up on a 0 dBFS sustained sine is not an over
        m["peak_dbfs_sub_fs"] = round(al.db(float(np.max(np.abs(np.nan_to_num(np.concatenate(nfs)))))), 2)
    nimp = [w.reshape(-1) for n, w in wet.items() if n != "imp"]
    if nimp:  # (190wl calibration) a full-scale impulse through a reverb / resonant filter peaks over 0 dBFS by design
        m["peak_dbfs_noimp"] = round(al.db(float(np.max(np.abs(np.nan_to_num(np.concatenate(nimp)))))), 2)
    if "imp" in wet:  # DC: the mean of the impulse probe's last 0.5 s (the response has died away; noise means are not DC)
        tail = np.nan_to_num(wet["imp"][-int(0.5 * rate):])
        m["dc_dbfs"] = round(al.db(abs(float(np.mean(tail)))), 1)
    # latency: arrival of the impulse (first sample above half the response's peak), and the sweep's cross-correlation
    if "imp" in wet:
        w = dm_mono(wet["imp"])
        i0 = int(0.1 * rate)
        pk = float(np.max(np.abs(w)))
        if pk > 1e-6:
            first = int(np.argmax(np.abs(w) >= 0.5 * pk))
            m["latency_impulse"] = first - i0
            m["impulse_peak_db"] = round(al.db(pk / 0.5), 2)
            # echoes: peaks after the first (delay time + decay per repeat)
            env = np.abs(w[first + int(0.005 * rate):])
            echoes = []
            pos = 0
            guard = int(0.005 * rate)
            for _ in range(4):
                seg = env[pos:]
                if len(seg) < guard or float(np.max(seg)) < pk * 0.01:
                    break
                j = int(np.argmax(seg))
                echoes.append((first + guard + pos + j, float(seg[j])))
                pos += j + guard
            if echoes:
                times = [echoes[0][0] - first] + [echoes[k][0] - echoes[k - 1][0] for k in range(1, len(echoes))]
                m["delay_samples"] = int(times[0])
                m["delay_ms"] = round(1000.0 * times[0] / rate, 3)
                lv = [al.db(pk)] + [al.db(e[1]) for e in echoes]
                m["feedback_db_per_repeat"] = round(float(np.mean(np.diff(lv[1:]))) if len(lv) > 2 else lv[1] - lv[0], 2)
    if latency is not None:
        m["latency_reported"] = latency
    if "sweep" in wet:
        lag = al.find_lag(dry["sweep"], wet["sweep"], maxlag=min(8192, rate // 4))
        m["latency_xcorr"] = lag
        d = dm_mono(dry["sweep"])
        w = np.roll(dm_mono(wet["sweep"]), -lag) if lag > 0 else dm_mono(wet["sweep"])
        f, mag, ph = dm.freq_response(d, w, rate)
        m["fr_hz"] = [round(float(v), 1) for v in f]
        m["fr_db"] = [round(float(v), 3) for v in mag]
        m["phase_rad"] = [round(float(v), 4) for v in ph]
    if "stairs" in wet:
        st = int(0.4 * rate)
        w = dm_mono(wet["stairs"])
        lag = max(0, m.get("latency_impulse", 0))
        curve = []
        for i, d_in in enumerate(STAIRS_DB):
            s = i * st + st // 2 + lag
            seg = w[s:s + st // 2 - 64]
            curve.append(round(al.db(al.rms(seg) * math.sqrt(2)), 3))
        m["static_in_db"] = STAIRS_DB
        m["static_out_db"] = curve
        gains = [o - i for i, o in zip(STAIRS_DB, curve)]
        m["static_gain_db"] = [round(g, 3) for g in gains]
        # threshold / ratio estimate: slope of the top 4 steps
        top = np.polyfit(STAIRS_DB[-4:], curve[-4:], 1)[0]
        m["ratio_top"] = round(1.0 / top, 2) if top > 1e-3 else None
    if "tc" in wet:
        w = dm_mono(wet["tc"])
        e_out = dm.env_db(w, rate, 1.0)
        e_in = dm.env_db(dm_mono(dry["tc"]), rate, 1.0)
        n = min(len(e_out), len(e_in))
        g = e_out[:n] - e_in[:n]
        lat_ms = max(0, m.get("latency_impulse", 0)) * 1000.0 / rate
        g = np.roll(g, -int(round(lat_ms))) if lat_ms >= 1 else g
        m["attack_ms"] = _settle_ms(g, 1000, 2000)
        m["release_ms"] = _settle_ms(g, 2000, n - 5)
    if "lvsweep" in wet:
        ls = int(0.5 * rate)
        w = dm_mono(wet["lvsweep"])
        hs = []
        for i in range(len(LV_DB)):
            seg = w[i * ls + ls // 2: (i + 1) * ls - 32]
            h = dm.harmonic_levels(seg, rate, 100.0, 9)
            hs.append([round(x - h[0], 2) if np.isfinite(x) else None for x in h[1:]])  # H2..H9 in dBc
        m["harmonics_dbc"] = hs
    if "imd" in wet:
        m["imd_pct"] = round(dm.smpte_imd_pct(dm_mono(wet["imd"])[int(0.1 * rate):], rate), 4)
    if "tune" in wet:
        seg = dm_mono(wet["tune"])[int(0.2 * rate):int(0.9 * rate)]
        f0 = dm.peak_freq(seg, rate)
        m["tune_f0_hz"] = round(f0, 3)
        m["tune_cents"] = round(dm.cents(f0, 440.0), 3)
    if "stereo" in wet:
        h = int(0.5 * rate)
        w = wet["stereo"]
        segs = {}
        for i, name in enumerate(["left_only", "right_only", "mono", "wide"]):
            s = w[i * h + h // 8:(i + 1) * h]
            l, r = s[:, 0], s[:, 1]
            mid, side = (l + r) / 2, (l - r) / 2
            segs[name] = {"corr": round(dm.corr(l, r), 4) if np.std(l) > 1e-9 and np.std(r) > 1e-9 else None,
                          "width": round(al.rms(side) / max(al.rms(mid), 1e-12), 4),
                          "l_db": round(al.db(al.rms(l)), 2), "r_db": round(al.db(al.rms(r)), 2)}
        mono = w[2 * h + h // 8:3 * h]
        segs["mono_sum_loss_db"] = round(al.db(al.rms((mono[:, 0] + mono[:, 1]) / 2)) - al.db(np.sqrt((al.rms(mono[:, 0]) ** 2 + al.rms(mono[:, 1]) ** 2) / 2)), 3)
        m["stereo"] = segs
    return m


def dm_mono(x):
    return x.mean(axis=1) if x.ndim == 2 else x


def _settle_ms(g, start, end):
    """Time (ms, 1-ms envelope) after ``start`` until the gain has moved 63 % of the way to its value near ``end``."""
    if end <= start + 10 or end > len(g):
        return None
    g0 = float(np.median(g[max(0, start - 50):start - 2]))
    g1 = float(np.median(g[end - 100:end - 5])) if end - 100 > start else float(g[end - 5])
    if abs(g1 - g0) < 0.5:
        return 0.0  # no gain change: no attack / release to measure
    target = g0 + 0.63 * (g1 - g0)
    seg = g[start:end]
    hit = np.nonzero((seg - target) * np.sign(g1 - g0) >= 0)[0]
    return round(float(hit[0]), 1) if len(hit) else None


# ------------------------------------------------------------------------------------------------ scoring
def class_error(cls: str, m: dict, ref: dict | None, a) -> dict:
    """The class error for one setting (None = unmeasured)."""
    out = {}
    if cls == "eq" and ref and "fr_db" in m and "fr_db" in ref:
        f = np.array(m["fr_hz"])
        e = np.abs(np.array(m["fr_db"]) - np.array(ref["fr_db"]))
        use = (f >= 20) & (f <= 20000)
        out["err"] = round(float(np.max(e[use])), 3)
        out["rms_err_db"] = round(float(np.sqrt(np.mean(e[use] ** 2))), 3)
        dp = np.angle(np.exp(1j * (np.array(m["phase_rad"]) - np.array(ref["phase_rad"]))))
        out["phase_rms_deg"] = round(float(np.degrees(np.sqrt(np.mean(dp[use] ** 2)))), 2)
    elif cls == "dyn" and ref and "static_out_db" in m and "static_out_db" in ref:
        out["err"] = round(float(np.max(np.abs(np.array(m["static_out_db"]) - np.array(ref["static_out_db"])))), 3)
        pct = []
        for k in ("attack_ms", "release_ms"):
            if m.get(k) and ref.get(k):
                pct.append(100.0 * abs(m[k] - ref[k]) / max(ref[k], 1e-3))
        out["tc_err_pct"] = round(max(pct), 2) if pct else None
    elif cls == "sat" and ref and "harmonics_dbc" in m and "harmonics_dbc" in ref:
        errs = []
        for hm, hr in zip(m["harmonics_dbc"], ref["harmonics_dbc"]):
            for x, y in zip(hm, hr):
                if x is not None and y is not None and y > -80:  # harmonics under −80 dBc are noise floor
                    errs.append(abs(x - y))
        out["err"] = round(max(errs), 3) if errs else 0.0
        if "imd_pct" in m and "imd_pct" in ref:
            out["imd_diff_pct"] = round(abs(m["imd_pct"] - ref["imd_pct"]), 4)
    elif cls == "delay":
        want = ref.get("delay_samples") if ref else (round(a.expect_delay_ms * a.rate / 1000.0) if a.expect_delay_ms else None)
        if want is not None and "delay_samples" in m:
            out["err_samples"] = abs(m["delay_samples"] - want)
            if ref and "feedback_db_per_repeat" in ref and "feedback_db_per_repeat" in m:
                out["fb_err_db"] = round(abs(m["feedback_db_per_repeat"] - ref["feedback_db_per_repeat"]), 3)
    elif cls == "pitch":
        want = ref.get("tune_cents") if ref else (100.0 * a.expect_semitones if a.expect_semitones is not None else None)
        if want is not None and "tune_cents" in m:
            out["err"] = round(abs(m["tune_cents"] - want), 3)
    elif cls == "stereo" and ref and "stereo" in m and "stereo" in ref:
        errs = []
        for k in ("left_only", "right_only", "mono", "wide"):
            for q in ("corr", "width"):
                x, y = m["stereo"][k].get(q), ref["stereo"][k].get(q)
                if x is not None and y is not None:
                    errs.append(abs(x - y))
        out["err"] = round(max(errs), 4) if errs else None
    return out


def class_score(cls: str, err: dict, rate: int) -> int:
    if cls in ("eq", "sat", "pitch", "stereo"):
        return al.score_from_thresholds(err.get("err"), *THRESH[cls]) if "err" in err else -1
    if cls == "dyn":
        if "err" not in err:
            return -1
        s = al.score_from_thresholds(err["err"], *THRESH["dyn"])
        if err.get("tc_err_pct") is not None:
            s = min(s, al.score_from_thresholds(err["tc_err_pct"], *THRESH["dyn_tc"]))
        return s
    if cls == "delay":
        if "err_samples" not in err:
            return -1
        e, fb = err["err_samples"], err.get("fb_err_db", 0.0)
        if e == 0 and fb <= 0.05:
            return 10
        if e <= 1 and fb <= 0.1:
            return 8
        if e <= rate / 1000 and fb <= 0.5:
            return 6
        return 4
    return -1


def read_ref(a, setting_name: str, probes: list, rate: int) -> dict | None:
    if not a.ref_dir:
        return None
    d = os.path.join(a.ref_dir, setting_name)
    outs = {n: os.path.join(d, n + ".wav") for n in probes if os.path.exists(os.path.join(d, n + ".wav"))}
    if not outs:
        return None
    lat = None
    if os.path.exists(os.path.join(d, "latency.txt")):
        t = open(os.path.join(d, "latency.txt")).read().strip()
        lat = int(t) if t.lstrip("-").isdigit() else None
    return measure(outs, rate, lat, write_probes(rate, a.work))


def run_probe(a) -> dict:
    a.work = os.path.join(a.tools_data, "fxprobe")
    rdir = os.path.join(a.work, a.item)
    settings = ["default"] + (a.setting or [])[:4]
    res = {"item": a.item, "effect": a.effect, "class": a.cls, "rate": a.rate, "block": a.block, "settings": [],
           "checks": {}, "caps": [], "build": al.git_build(binary=a.fxrender), "date": al.today(), "machine": al.machine()}
    pdir = write_probes(a.rate, a.work)
    for i, s in enumerate(settings):
        name = "default" if s == "default" else f"set{i}"
        r = render(a, s, a.rate, a.block, PROBES, os.path.join(rdir, name))
        m = measure(r["outs"], a.rate, r["latency"], pdir) if r["rc"] == 0 else {"error": f"fxrender rc={r['rc']}"}
        ref = read_ref(a, name, PROBES, a.rate)
        err = class_error(a.cls, m, ref, a) if r["rc"] == 0 else {}
        sc = class_score(a.cls, err, a.rate) if err else -1
        res["settings"].append({"name": name, "set": s, "latency": r["latency"], "metrics": m, "ref": bool(ref),
                                "class_error": err, "class_score": sc if sc >= 0 else "unmeasured"})
    d0 = res["settings"][0]["metrics"]
    ck = res["checks"]
    # every-effect checks (default setting)
    ck["nan_inf"] = {"value": d0.get("nan", 0), "pass": d0.get("nan", 0) == 0}
    ck["dc"] = {"value_dbfs": d0.get("dc_dbfs"), "pass": (d0.get("dc_dbfs") or -200) <= -80}
    pk = d0.get("peak_dbfs_noimp", d0.get("peak_dbfs"))
    ck["overs"] = {"peak_dbfs": d0.get("peak_dbfs"), "peak_dbfs_without_impulse": d0.get("peak_dbfs_noimp"),
                   "pass": (pk if pk is not None else -200) <= 6}
    if ck["overs"]["pass"] is False and a.cls == "delay" and (d0.get("peak_dbfs_sub_fs") or -200) <= 6:
        ck["overs"].update(pass_=None, peak_dbfs_sub_fs=d0.get("peak_dbfs_sub_fs"),
                           note="only on the 0 dBFS sustained probes (lvsweep / stairs): wet build-up of a reverb; "
                                "judged against FL's / the reference's build-up on the same probe")
        ck["overs"]["pass"] = ck["overs"].pop("pass_")
    if "latency_reported" in d0:
        meas = d0.get("latency_xcorr", d0.get("latency_impulse"))
        ck["latency"] = {"reported": d0["latency_reported"], "measured_xcorr": d0.get("latency_xcorr"),
                         "measured_impulse": d0.get("latency_impulse"),
                         "pass": meas is not None and min(abs(v - d0["latency_reported"]) for v in
                                                          (d0.get("latency_xcorr"), d0.get("latency_impulse")) if v is not None) <= LAT_TOL}
        # (190wl calibration) a minimum-phase filter's impulse peaks 1–3 samples late (group delay, not PDC); a
        # time-based effect (reverb / delay) with no dry path peaks at its own delay: judged by the class metric
        if ck["latency"]["pass"] is False and a.cls == "delay" and d0["latency_reported"] == 0:
            ck["latency"]["pass"] = None
            ck["latency"]["note"] = "time-based effect: the impulse peak is its own delay / pre-delay, not a PDC report"
    else:
        ck["latency"] = {"pass": None, "note": "fxrender printed no latency"}
    ck["bypass_click"] = {"pass": None, "note": "unmeasured: needs the app's slot toggle (fxrender cannot switch bypass)"}
    if not a.no_rates:
        frs = {}
        for rt in (44100, 48000, 96000):
            r = render(a, "default", rt, a.block, ["sweep"], os.path.join(rdir, f"sr{rt}"))
            if r["rc"] == 0:
                mm = measure({"sweep": r["outs"]["sweep"]}, rt, r["latency"], write_probes(rt, a.work))
                frs[rt] = (np.array(mm["fr_hz"]), np.array(mm["fr_db"]))
        if len(frs) == 3:
            pts = dm.log_points(20, 15000)
            curves = [np.interp(pts, f, v) for f, v in frs.values()]
            dev = max(float(np.max(np.abs(c - curves[1]))) for c in curves)
            at = max(((float(np.max(np.abs(c - curves[1]))), float(pts[int(np.argmax(np.abs(c - curves[1])))])) for c in curves))[1]
            ck["sr_independence"] = {"max_dev_db": round(dev, 3), "at_hz": round(at), "pass": dev <= 0.5}
            if a.cls in ("delay", "pitch") and dev > 0.5:
                # (190wl calibration) a sweep through a time-variant effect (modulated reverb, pitch correction) gives no
                # stable transfer function: the SR check of these classes needs tail metrics per rate (taillab)
                ck["sr_independence"]["pass"] = None
                ck["sr_independence"]["note"] = "time-variant class: sweep transfer not stable; use taillab per rate"
        hashes, outs = {}, {}
        for b in (32, 128, 512, 1024):
            r = render(a, "default", 48000, b, ["noise"], os.path.join(rdir, f"blk{b}"))
            if r["rc"] == 0:
                outs[b] = load(r["outs"]["noise"])[0]
        if len(outs) == 4:
            esr = max((al.esr_db(outs[512].reshape(-1), outs[b].reshape(-1)) if not np.array_equal(outs[b], outs[512]) else -999.0)
                      for b in outs)
            ck["block_independence"] = {"worst_esr_db": round(esr, 2), "bit_identical": esr == -999.0, "pass": esr <= -90}
    if a.mix_param is not None:
        law = []
        dry_noise = load(os.path.join(pdir, "noise.wav"))[0][:, 0]
        for v in (0.0, 0.5, 1.0):
            r = render(a, f"{a.mix_param}={v}", a.rate, a.block, ["noise"], os.path.join(rdir, f"mix{v}"))
            if r["rc"] == 0:
                w = load(r["outs"]["noise"])[0][:, 0]
                n = min(len(w), len(dry_noise))
                g = float(np.dot(w[:n], dry_noise[:n]) / np.dot(dry_noise[:n], dry_noise[:n]))
                law.append(round(al.db(abs(g)), 2))
        if len(law) == 3:
            ck["dry_wet_law"] = {"dry_gain_db_at_0_0.5_1": law, "centre_db": law[1],
                                 "law": "equal-power (-3 dB)" if abs(law[1] + 3) < 1.0 else "linear (-6 dB)" if abs(law[1] + 6) < 1.0 else "other",
                                 "pass": None if not a.expect_mix_law else abs(law[1] - a.expect_mix_law) <= 0.5}
    # dimension-2 score: worst measured class score over the settings; each failed check caps it at 6
    scores = [s["class_score"] for s in res["settings"] if isinstance(s["class_score"], int)]
    dim = min(scores) if scores else "unmeasured"
    failed = [k for k, v in ck.items() if v.get("pass") is False and k != "latency"]
    if isinstance(dim, int):
        for k in failed:
            dim = al.cap(dim, 6, f"failed check {k} (B.md §4.2)", res["caps"])
        if not ck["nan_inf"]["pass"]:
            dim = al.cap(dim, 3, "NaN / Inf in the output (A.md §4.2)", res["caps"])
    if ck["latency"].get("pass") is False:
        res["caps"].append("dimension 7 cap 6: reported latency differs from the measured one (PDC)")
    res["failed_checks"] = failed + (["latency"] if ck["latency"].get("pass") is False else [])
    res["dim2"] = dim
    args = f"--item {a.item} --effect \"{a.effect}\" --class {a.cls}"
    recs = []
    for s in res["settings"]:
        for k, v in s["class_error"].items():
            if v is not None:
                recs.append(al.evidence(f"{a.cls} {k} ({s['name']})", v, _unit(k), TOOL, args, build=res["build"], item=a.item,
                                        ref=a.ref_dir or ""))
    for k, v in ck.items():
        if k == "latency" and v.get("reported") is not None:
            recs.append(al.evidence("latency reported / measured", f"{v['reported']} / {v.get('measured_xcorr')}", "samples", TOOL, args, build=res["build"], item=a.item))
        elif k == "sr_independence":
            recs.append(al.evidence("SR independence 44.1/48/96 kHz", v["max_dev_db"], "dB max", TOOL, args, build=res["build"], item=a.item))
        elif k == "block_independence":
            recs.append(al.evidence("block independence 32–1024", "bit-identical" if v["bit_identical"] else v["worst_esr_db"], "" if v["bit_identical"] else "dB ESR", TOOL, args, build=res["build"], item=a.item))
    res["evidence"] = recs
    ev = os.path.join(a.root, "evidence", "B", a.item)
    al.write_json(os.path.join(ev, "probe.json"), res)
    print(f"fxprobe {a.effect}: class {a.cls} score {dim} · failed checks {res['failed_checks'] or 'none'} → {ev}/probe.json")
    if a.card_lines:
        for r in recs:
            print("  " + al.evidence_line(r))
        print(f"  dimension 2 (class metric): {dim}" + (f" — caps: {'; '.join(res['caps'])}" if res["caps"] else ""))
    if a.clean:
        import shutil
        shutil.rmtree(rdir, ignore_errors=True)
    return res


def _unit(k):
    return {"err": "dB max" , "rms_err_db": "dB rms", "phase_rms_deg": "° rms", "tc_err_pct": "%", "imd_diff_pct": "%",
            "err_samples": "samples", "fb_err_db": "dB"}.get(k, "")


def parser():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--item", help="inventory ID, e.g. B-FruityLimiter")
    ap.add_argument("--effect", help="effect name or kind index as fxrender takes it")
    ap.add_argument("--class", dest="cls", default="eq", choices=["eq", "dyn", "sat", "delay", "pitch", "stereo"])
    ap.add_argument("--setting", action="append", help="extra setting, e.g. \"3=0.7,4=0.2\" (up to 4)")
    ap.add_argument("--fxrender", help="fxrender binary (default $AUDIT_FXRENDER / $AUDIT_BIN_DIR)")
    ap.add_argument("--rate", type=int, default=48000)
    ap.add_argument("--block", type=int, default=512)
    ap.add_argument("--ref-dir", help="reference renders: DIR/<default|set1…>/<probe>.wav (+ latency.txt)")
    ap.add_argument("--expect-semitones", type=float, help="pitch class: the expected shift")
    ap.add_argument("--expect-delay-ms", type=float, help="delay class: the expected delay time")
    ap.add_argument("--mix-param", type=int, help="parameter index of the dry/wet mix (measures the law)")
    ap.add_argument("--expect-mix-law", type=float, help="expected dry gain at mix 0.5 in dB (−3 or −6)")
    ap.add_argument("--no-rates", action="store_true", help="skip the SR / block independence renders")
    ap.add_argument("--timeout", type=float, default=300)
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--clean", action="store_true", help="delete the renders after scoring")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--tools-data", default=str(al.TOOLS_DATA))
    al.add_common_args(ap)
    return ap


def main(argv=None):
    a = parser().parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.item or not a.effect:
        parser().print_help()
        return 2
    a.fxrender = a.fxrender or (str(al.find_binary("fxrender", "AUDIT_FXRENDER") or ""))
    if not a.fxrender:
        raise SystemExit("fxrender not found: --fxrender <path> or $AUDIT_BIN_DIR")
    run_probe(a)
    return 0


# ------------------------------------------------------------------------------------------------ self-test
STUB = r'''#!/usr/bin/env python3
# stub fxrender: known effects in numpy (gain6, comp, tanh, delay, octave, nanfx); --set 0=v scales the effect amount
import sys, math
sys.path.insert(0, {libdir!r})
import numpy as np, auditlib as al
a = sys.argv[1:]
eff = a.pop(0); amt = 1.0; files = []
while a:
    x = a.pop(0)
    if x == "--set": amt = float(a.pop(0).split("=")[1])
    elif x in ("--rate", "--block"): a.pop(0)
    else: files.append(x)
lat = 64 if eff == "gain6" else 0
for i in range(0, len(files), 2):
    x, sr = al.read_wav(files[i])
    if eff == "gain6":
        y = np.concatenate([np.zeros((64, x.shape[1])), x])[:len(x)] * 10 ** (-6 * amt / 20)
    elif eff == "comp":
        thr, ratio, att, rel = -20.0, 4.0, math.exp(-1 / (0.005 * sr)), math.exp(-1 / (0.05 * sr))
        m = np.abs(x).max(axis=1); env = 0.0; g = np.ones(len(x))
        for n in range(len(x)):
            c = att if m[n] > env else rel
            env = c * env + (1 - c) * m[n]
            lv = 20 * math.log10(max(env, 1e-9))
            g[n] = 10 ** (min(0.0, (thr - lv) * (1 - 1 / ratio)) / 20)
        y = x * g[:, None]
    elif eff == "tanh":
        y = np.tanh(2 * amt * x) / math.tanh(2 * amt)
    elif eff == "delay":
        d = int(0.25 * sr); y = x.copy(); fb = 0.5
        for k in range(1, 6):
            if k * d < len(x): y[k * d:] += (fb ** (k - 1)) * 0.5 * x[:len(x) - k * d]
    elif eff == "octave":
        y = np.interp(np.arange(len(x)) * 2.0 % len(x), np.arange(len(x)), x[:, 0])[:, None].repeat(2, 1)
    elif eff == "nanfx":
        y = x.copy(); y[10] = float("nan")
    al.write_wav(files[i + 1], y, sr, 32)
    print("processed %d samples -> %s latency=%d" % (len(y), files[i + 1], lat))
'''


def selftest():
    with al.SelfTest("audit-fxprobe") as t:
        tmp = str(t.tmp)
        stub = os.path.join(tmp, "fxrender")
        open(stub, "w").write(STUB.format(libdir=HERE))
        os.chmod(stub, 0o755)
        common = ["--fxrender", stub, "--root", os.path.join(tmp, "audit"), "--tools-data", os.path.join(tmp, "td"),
                  "--rate", "16000"]

        def go(*extra):
            a = parser().parse_args(common + list(extra))
            return run_probe(a)
        # EQ class: gain6 vs a reference made by the same stub (error 0 → 10), checks pass, latency 64 = 64
        ref = os.path.join(tmp, "ref", "default")
        os.makedirs(ref)
        a = parser().parse_args(common + ["--item", "B-T", "--effect", "gain6"])
        a.work = os.path.join(a.tools_data, "fxprobe")
        render(a, "default", 16000, 512, PROBES, ref)
        r = go("--item", "B-Gain", "--effect", "gain6", "--class", "eq", "--ref-dir", os.path.join(tmp, "ref"))
        d0 = r["settings"][0]["metrics"]
        t.check(d0["latency_xcorr"] == 64 and r["checks"]["latency"]["pass"], f"latency 64 measured ({d0.get('latency_xcorr')})")
        t.check(abs(np.median(d0["fr_db"]) + 6.02) < 0.05, f"flat −6 dB response ({np.median(d0['fr_db']):.3f})")
        t.check(r["dim2"] == 10, f"EQ vs identical reference scores 10 ({r['dim2']})")
        t.check(r["checks"]["sr_independence"]["pass"] and r["checks"]["block_independence"]["bit_identical"], "SR and block independence pass")
        # a second setting (−7 dB) against a −6 dB reference: 1 dB error → 4, the worst setting sets the score
        import shutil
        shutil.copytree(ref, os.path.join(tmp, "ref", "set1"))
        r2 = go("--item", "B-Gain2", "--effect", "gain6", "--class", "eq", "--setting", "0=1.16667",
                "--ref-dir", os.path.join(tmp, "ref"), "--no-rates")
        t.check(r2["settings"][1]["class_score"] == 4 and r2["dim2"] == 4, f"1 dB off the reference scores 4 ({r2['settings'][1]['class_score']})")
        r2b = go("--item", "B-Gain3", "--effect", "gain6", "--class", "eq", "--setting", "0=1.16667", "--no-rates")
        t.check(r2b["dim2"] == "unmeasured", "settings without a reference stay unmeasured")
        # dynamics: static curve of a 4:1 compressor above −20 dBFS, attack < release
        r3 = go("--item", "B-Comp", "--effect", "comp", "--class", "dyn", "--no-rates")
        m3 = r3["settings"][0]["metrics"]
        t.check(3.0 <= (m3["ratio_top"] or 0) <= 5.0, f"compressor ratio ≈ 4 ({m3['ratio_top']})")
        t.check(m3["attack_ms"] is not None and m3["release_ms"] is not None and m3["attack_ms"] < m3["release_ms"],
                f"attack {m3['attack_ms']} ms < release {m3['release_ms']} ms")
        t.check(r3["dim2"] == "unmeasured", "no reference → unmeasured, never 0")
        # saturation: odd harmonics dominate, H3 grows with drive
        r4 = go("--item", "B-Sat", "--effect", "tanh", "--class", "sat", "--no-rates")
        h = r4["settings"][0]["metrics"]["harmonics_dbc"]
        t.check(h[-1][1] > h[-1][0] + 20 and h[-1][1] > h[0][1], "tanh: H3 ≫ H2 and grows with drive")
        t.check(r4["settings"][0]["metrics"]["imd_pct"] > 1.0, "tanh: SMPTE IMD > 1 %")
        # delay: 250 ms, −6 dB per repeat, scored against the expectation
        r5 = go("--item", "B-Delay", "--effect", "delay", "--class", "delay", "--expect-delay-ms", "250", "--no-rates")
        m5 = r5["settings"][0]["metrics"]
        t.check(m5["delay_samples"] == 4000 and abs(m5["feedback_db_per_repeat"] + 6.02) < 0.3, f"delay 4000 samples, {m5.get('feedback_db_per_repeat')} dB/repeat")
        t.check(r5["dim2"] == 10, f"delay at the expected time scores 10 ({r5['dim2']})")
        # pitch: an octave up = +1200 cents
        r6 = go("--item", "B-Oct", "--effect", "octave", "--class", "pitch", "--expect-semitones", "12", "--no-rates")
        t.check(r6["settings"][0]["class_error"].get("err", 99) < 3, f"octave shift within 3 cents ({r6['settings'][0]['class_error']})")
        # NaN check fails and caps
        r7 = go("--item", "B-Nan", "--effect", "nanfx", "--class", "pitch", "--expect-semitones", "0", "--no-rates")
        t.check(not r7["checks"]["nan_inf"]["pass"] and isinstance(r7["dim2"], int) and r7["dim2"] <= 3, f"NaN caps the score ({r7['dim2']})")
        t.check(os.path.exists(os.path.join(tmp, "audit", "evidence", "B", "B-Delay", "probe.json")), "probe.json written")
    return 0


if __name__ == "__main__":
    sys.exit(main())
