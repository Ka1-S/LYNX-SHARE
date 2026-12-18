#!/usr/bin/env python3
"""audit-stretch.py (round 190wu, audit 0.1.35 Wave 4, protocol E.md §3-§6): LYNX's time-stretch / warp modes scored by
mode x material x ratio x metric, against Ableton Live 12.4's existing warp renders (élastique, black box), Rubber Band R3
(GPL CLI, a measurement reference only, never linked) and reference-free ground truths.

    audit-stretch.py materials [--mat DIR]                    build the 9 test materials (<= 8 s each) + mat/manifest.json
    audit-stretch.py run --phase rb|lynx|live|all [--budget-min 28] [--workers 3] [--only words] [--no-visqol]
    audit-stretch.py cpu [--seconds 32]                       instructions retired (perf) per mode, vs Rubber Band R3
    audit-stretch.py s2                                       the 190ug real set: Complex Pro +3 st 25 ct level, Live vs LYNX
    audit-stretch.py table                                    results.jsonl -> grid.tsv, live.tsv, summary.json, tables.md
    audit-stretch.py --selftest                               metric checks on synthetic signals (no binaries, no ViSQOL)
    audit-stretch.py --replay                                 materials + run --phase all (repeated until done) + cpu + s2 + table

Paths (env overrides): STRETCHRENDER (bin-190wi), RUBBERBAND (Ubuntu 26.04 rubberband-cli 4.0.0, extracted without root),
AUDIT_STRETCH_WORK (WAV scratch, default /home/kauan/lynx-scratch190wu/stretch), AUDIT_STRETCH_OUT (JSON / TSV, default
evidence/E/E-timeStretch). Every case renders, scores and deletes its WAVs at once (results.jsonl is resumable).

Metrics (mono, 48 kHz for the comparisons; ratio R = output length / input length, st = transposition):
  length_ms     output length minus R x input length (ms)
  loud_db       integrated loudness (BS.1770, loudness.py) output minus source (stretch should keep it: ideal 0)
  ltas_db       long-term spectrum deviation from the source, 24 log bands 60 Hz-16 kHz, mean removed (st = 0 only)
  onset_corr    correlation of the spectral-flux onset curve with the source's, time-scaled by R (1 = same attacks)
  sharp_db      attack sharpness loss at the source's onsets (peak 0-12 ms over the 3-25 ms before; source minus output,
                positive = duller / pre-echo), drums / click / mix / piano
  click_*       click probe: smear_ms (90 % energy width minus the source's), pre_db (energy 2-30 ms before the click
                over the click), timing_ms (median |onset error|)
  pitch_c       sweep: median |cents| of the frame-wise peak frequency against the exact law f(t / R) 2^(st / 12) (and p95);
                tonal materials: the global pitch offset (cents) that best aligns the output's harmonic comb with the
                source's moved by st
  formant_st    vocal / speech / vowel with st != 0: the log-frequency lag (semitones) of the long-term spectral envelope
                against the source (0 = formants kept, st = formants moved with the pitch)
  mos_rt        ViSQOL v3 audio mode MOS (visqol-python 3.8.0, Apache-2.0, a port of Google's C++; libsvm's prediction
                re-implemented in numpy below) of the round trip: the engine's render (R, st) rendered back (1 / R, -st) by
                the same engine, against the source: the reference-free quality number (both legs' artefacts)
  *_rb / *_live LSD (dB), level (dB), envelope correlation, spectrum (dB), formant shift (st), smear (dB), ViSQOL MOS of
                LYNX against Rubber Band R3 / Live, and of Rubber Band against Live (who is nearer to whom)
"""
from __future__ import annotations

import argparse
import json
import math
import os
import subprocess
import sys
import time
import types
from pathlib import Path

for _v in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS", "NUMBA_NUM_THREADS"):
    os.environ.setdefault(_v, "1")          # one thread per worker (machine rule: <= 3 threads in all)
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import numpy as np  # noqa: E402

import auditlib  # noqa: E402

BIN = Path(os.environ.get("STRETCHRENDER", str(auditlib.TOOLS_DATA / "bin-190wi" / "stretchrender")))
RB = Path(os.environ.get("RUBBERBAND", "/home/kauan/opt/rubberband190wu/root/usr/bin/rubberband"))
RB_LIB = str(RB.parent.parent / "lib" / "x86_64-linux-gnu")
LYNX_LIBS = "/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu"
PERF = os.environ.get("PERF", "/home/kauan/opt/perf190ge/perf.sh")
WORK = Path(os.environ.get("AUDIT_STRETCH_WORK", "/home/kauan/lynx-scratch190wu/stretch"))
OUT = Path(os.environ.get("AUDIT_STRETCH_OUT", str(auditlib.AUDIT_ROOT / "evidence" / "E" / "E-timeStretch")))
MAT = WORK / "mat"
FLP = Path("/mnt/c/Program Files/Image-Line/FL Studio 2026/Data/Patches/Packs")
SR = 48000

MODES = ["general", "transients", "mono", "beats", "tones", "texture", "complex", "complexpro"]
BAKES = {"beats", "texture", "complexpro"}          # stretchBakesPitch (TimeStretch.cpp:1155) with the default laws
RATIOS = [0.5, 0.8, 0.95, 1.05, 1.25, 2.0]
PITCHES = [-7, 7]
RT_MODES = ["general", "transients", "mono", "tones", "complex"]   # (round 190zq-C: phase rt, transposed in real time)
RT_RATIOS = [0.5, 1.0, 2.0]
MATERIALS = ["speech", "vocal", "drums", "piano", "mix", "chords", "vowel", "click", "sweep"]
TONAL = {"vocal", "piano", "chords", "vowel", "speech", "mix"}
VOICED = {"vocal", "speech", "vowel"}
ONSETY = {"drums", "click", "mix", "piano"}
LIVE_MODES = {0: "beats", 1: "tones", 2: "texture", 4: "complex", 6: "complexpro"}
LIVE_SETS = [("/mnt/e/lynx-work/live190gu/renders/w1 ", "/mnt/e/lynx-work/live190gu/sets/w1-cases.json"),
             ("/mnt/e/lynx-work/warp190ik/live/renders/w2 ", "/mnt/e/lynx-work/warp190ik/live/w2-cases.json")]
LIVE_SRC = {"voice": "vocal", "drums": "drums", "vowel": "vowel", "chords": "chords"}


# ------------------------------------------------------------------------------------------------------------- signal
def resample(x, n2):
    """FFT resampling along axis 0 to n2 frames (band-limited; used only for measurement)."""
    x = np.asarray(x, np.float64)
    n = len(x)
    if n == n2:
        return x.copy()
    X = np.fft.rfft(x, axis=0)
    Y = np.zeros((n2 // 2 + 1,) + X.shape[1:], complex)
    m = min(len(X), len(Y))
    Y[:m] = X[:m]
    return np.fft.irfft(Y, n2, axis=0) * (n2 / n)


def mono48(x, sr):
    x = np.asarray(x, np.float64)
    m = x.mean(1) if x.ndim == 2 else x
    return m if sr == SR else resample(m, int(round(len(m) * SR / sr)))


def load48(path, n=None):
    x, sr = auditlib.read_wav(path)
    m = mono48(x, sr)
    if n is not None:
        m = np.pad(m, (0, max(0, n - len(m))))[:n]
    return m


def stft_mag(x, n=2048, hop=512):
    m = (len(x) - n) // hop
    if m <= 0:
        return np.zeros((0, n // 2 + 1))
    idx = np.arange(n)[None, :] + hop * np.arange(m)[:, None]
    return np.abs(np.fft.rfft(x[idx] * np.hanning(n), axis=1))


EDGES = np.geomspace(60, 16000, 25)


def bands(x, sr=SR):
    X = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2
    f = np.fft.rfftfreq(len(x), 1 / sr)
    v = np.array([10 * np.log10(X[(f >= a) & (f < b)].mean() + 1e-20) for a, b in zip(EDGES[:-1], EDGES[1:])])
    return np.maximum(v, v.max() - 60)              # (empty bands floored 60 dB under the loudest)


FB = np.geomspace(60, 16000, 41)


def _bandmat(sr=SR, n=2048):
    f = np.fft.rfftfreq(n, 1 / sr)
    M = np.zeros((40, len(f)))
    for i, (a, b) in enumerate(zip(FB[:-1], FB[1:])):
        sel = (f >= a) & (f < b)
        if not sel.any():
            sel = np.abs(f - np.sqrt(a * b)) == np.abs(f - np.sqrt(a * b)).min()
        M[i, sel] = 1.0 / sel.sum()
    return M


BM = _bandmat()


def lsd(A, B):
    """frame-wise log-spectral distance (dB), 40 log bands 60 Hz-16 kHz, each frame's mean removed (190ik's m.py law)."""
    n = min(len(A), len(B))
    if n == 0:
        return float("nan")
    A, B = A[:n], B[:n]
    ea = 10 * np.log10(A ** 2 @ BM.T + 1e-12)
    eb = 10 * np.log10(B ** 2 @ BM.T + 1e-12)
    la, lb = ea.mean(1), eb.mean(1)
    top = max(la.max(), lb.max())
    keep = (la > top - 40) | (lb > top - 40)
    if not keep.any():
        return float("nan")
    da = ea[keep] - la[keep, None]
    db = eb[keep] - lb[keep, None]
    return float(np.mean(np.abs(np.maximum(da, -50) - np.maximum(db, -50))))


def env(x, sr=SR, hop=0.01):
    h = int(sr * hop)
    n = len(x) // h
    return np.sqrt((x[:n * h].reshape(n, h) ** 2).mean(1) + 1e-14)


LOGF = np.geomspace(100, 6000, 200)


def cepenv(S, sr=SR, n=2048, lifter=1.6e-3):
    L = np.log(S + 1e-9)
    c = np.fft.irfft(L, n=n, axis=-1)
    q = int(lifter * sr)
    c[..., q:n - q] = 0
    E = np.fft.rfft(c, axis=-1).real
    f = np.fft.rfftfreq(n, 1 / sr)
    E = np.atleast_2d(E)
    return np.array([np.interp(LOGF, f, e) for e in E])


def _best_lag(ea, eb, lags):
    ea = ea - ea.mean()
    eb = eb - eb.mean()
    best, bl = -2.0, 0
    for l in lags:
        a, b = (ea[l:], eb[:len(eb) - l]) if l >= 0 else (ea[:l], eb[-l:])
        q = np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-12)
        if q > best:
            best, bl = q, l
    return bl


STEP_ST = 12 * np.log2(LOGF[1] / LOGF[0])


def fshift(A, B):
    """frame-wise formant shift (190ik): |lag| (st) aligning the cepstral envelopes of the loud frames; (mean |.|, mean)."""
    n = min(len(A), len(B))
    A, B = A[:n], B[:n]
    la = 20 * np.log10(np.sqrt((A ** 2).mean(1)) + 1e-12)
    lb = 20 * np.log10(np.sqrt((B ** 2).mean(1)) + 1e-12)
    gate = os.environ.get("AUDIT_FSH_GATE", "joint")
    if gate == "ref":
        # round 191g: the frames are the reference's (A's) own loud frames (within 25 dB of A's loudest): which frames count
        # no longer depends on the render under test at all
        keep = la > la.max() - 25
    elif gate == "own":
        # round 191g: each render's frames within 25 dB of its OWN loudest frame (gain-invariant: a level change of one
        # render no longer moves which frames of the other one count; 191a-A's click row: one frame of R3 admitted by
        # 0.03 dB because LYNX's top fell 1.2 dB)
        keep = (la > la.max() - 25) & (lb > lb.max() - 25)
    else:
        top = max(la.max(), lb.max())
        keep = (la > top - 25) & (lb > top - 25)
    if keep.sum() < 3:
        return float("nan"), float("nan")
    Ea, Eb = cepenv(A[keep]), cepenv(B[keep])
    out = [_best_lag(ea, eb, range(-34, 35)) * STEP_ST for ea, eb in zip(Ea, Eb)]
    return float(np.mean(np.abs(out))), float(np.mean(out))


def formant_global(x, y):
    """long-term envelope lag (st, signed: + = the output's formants sit higher) between loud frames of x and y."""
    A, B = stft_mag(x), stft_mag(y)
    if len(A) < 3 or len(B) < 3:
        return float("nan")

    def lt(S):
        l = 20 * np.log10(np.sqrt((S ** 2).mean(1)) + 1e-12)
        k = l > l.max() - 25
        return np.sqrt((S[k] ** 2).mean(0))
    ea, eb = cepenv(lt(A))[0], cepenv(lt(B))[0]
    # lag l > 0 aligns ea[l:] with eb[:-l]: the output's envelope sits l steps LOWER, so the sign is flipped
    return float(-_best_lag(ea, eb, range(-50, 51)) * STEP_ST)


def onsets(x, sr=SR):
    e = env(x, sr, 0.002)
    d = 20 * np.log10(e + 1e-9)
    out = []
    for i in range(10, len(d) - 5):
        if d[i + 2] - d[i - 3:i].max() > 9 and d[i + 2] > d.max() - 30 and (not out or i - out[-1] > 40):
            out.append(i)
    return [i * 0.002 for i in out]


def sharp(x, ts, sr=SR):
    v = []
    for t in ts:
        o = int(t * sr)
        a, b = o - int(0.025 * sr), o - int(0.003 * sr)
        if a < 0 or o + int(0.012 * sr) > len(x):
            v.append(np.nan)
            continue
        pk = np.max(np.abs(x[o:o + int(0.012 * sr)])) + 1e-9
        pre = np.sqrt(np.mean(x[a:b] ** 2)) + 1e-9
        v.append(min(20 * np.log10(pk / pre), 40.0))     # (capped: digital silence before a hit is not "sharper")
    return np.array(v)


def flux_curve(x, hop=128.0, n=512):
    """spectral-flux onset curve: positive log-magnitude steps summed over 300 Hz-12 kHz of 512-point frames every `hop`."""
    x = np.asarray(x, np.float64)
    m = int((len(x) - n) // hop)
    if m < 4:
        return np.zeros(0)
    st = np.round(np.arange(m) * hop).astype(int)
    S = np.abs(np.fft.rfft(x[st[:, None] + np.arange(n)[None, :]] * np.hanning(n), axis=1))
    f = np.fft.rfftfreq(n, 1 / SR)
    S = S[:, (f >= 300) & (f <= 12000)]
    L = 20 * np.log10(S + 1e-9)
    L = np.maximum(L, L.max() - 80)
    return np.concatenate([[0.0], np.maximum(np.diff(L, axis=0), 0).sum(1)])


def onset_corr(x, y, R, hop=128):
    """correlation of the output's onset curve with the ideal one: the source resampled to R x its length (its attacks
    exactly where an ideal stretch puts them), both on the same 2.7 ms grid, each smoothed ±5 ms."""
    xr = resample(x, int(round(len(x) * R)))
    fx, fy = flux_curve(xr, hop), flux_curve(y, hop)
    n = min(len(fx), len(fy))
    if n < 4:
        return float("nan")
    sm = np.ones(5) / 5
    a, b = np.convolve(fx[:n], sm, mode="same"), np.convolve(fy[:n], sm, mode="same")
    a, b = a - a.mean(), b - b.mean()
    return float(np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-12))


def env_lag(x, z, max_ms=20):
    """samples z is late against x, from the 1 ms onset curves (a waveform cross-correlation locks onto periods of tonal
    material): searched within ±max_ms."""
    fx, fz = flux_curve(x, 48.0), flux_curve(z, 48.0)
    n = min(len(fx), len(fz))
    if n < 8:
        return 0
    sm = np.ones(3) / 3
    a, b = np.convolve(fx[:n], sm, mode="same"), np.convolve(fz[:n], sm, mode="same")
    a, b = a - a.mean(), b - b.mean()
    best, bl = -np.inf, 0
    for l in range(-max_ms, max_ms + 1):
        q = np.dot(a[:n - l], b[l:]) if l >= 0 else np.dot(a[-l:], b[:n + l])
        if q > best:
            best, bl = q, l
    return bl * 48


def click_metrics(y, times, R, sr=SR):
    """per click at R x t: 90 % energy width (ms), pre-echo (dB), onset timing error (ms)."""
    e = np.convolve(y * y, np.ones(24) / 24, mode="same")
    widths, pres, tim = [], [], []
    for t in times:
        p = int(round(t * R * sr))
        a, b = p - int(0.03 * sr), p + int(0.04 * sr)
        if a < 0 or b > len(y):
            continue
        w = e[a:b]
        if w.sum() <= 0:
            continue
        c = np.cumsum(w) / w.sum()
        i5, i95 = np.searchsorted(c, 0.05), np.searchsorted(c, 0.95)
        widths.append((i95 - i5) / sr * 1000)
        pre = w[:int(0.028 * sr)].sum()
        main = w[int(0.028 * sr):int(0.04 * sr)].sum()
        pres.append(10 * np.log10((pre + 1e-15) / (main + 1e-15)))
        on = np.argmax(w > 0.1 * w.max())
        tim.append(abs((a + on - p) / sr * 1000 + 0.0))
    if not widths:
        return {}
    return dict(width_ms=float(np.median(widths)), pre_db=float(np.median(pres)), timing_ms=float(np.median(tim)))


def sweep_law(t, f0, f1, T):
    return f0 * (f1 / f0) ** (np.clip(t, 0, T) / T)


def sweep_pitch(y, R, st, f0, f1, T, sr=SR, n=4096, hop=1024):
    S = stft_mag(y, n, hop)
    if len(S) == 0:
        return float("nan"), float("nan")
    f = np.fft.rfftfreq(n, 1 / sr)
    lo, hi = np.searchsorted(f, 150), np.searchsorted(f, 4000)
    errs = []
    for i, row in enumerate(S):
        tau = (i * hop + n / 2) / sr
        ts = tau / R
        if ts < 0.25 or ts > T - 0.25:
            continue
        L = 20 * np.log10(row[lo:hi] + 1e-12)
        k = int(np.argmax(L))
        if L[k] < L.max() - 1 or k == 0 or k >= len(L) - 1:
            continue
        a, b, c = L[k - 1], L[k], L[k + 1]
        den = a - 2 * b + c
        d = 0.5 * (a - c) / den if den != 0 else 0.0
        fr = (lo + k + d) * sr / n
        fe = sweep_law(ts, f0, f1, T) * 2 ** (st / 12)
        errs.append(1200 * np.log2(fr / fe))
    if not errs:
        return float("nan"), float("nan")
    a = np.abs(errs)
    return float(np.median(a)), float(np.percentile(a, 95))


CENT_F = 2 ** (np.arange(int(1200 * np.log2(5000 / 80) / 5)) * 5 / 1200) * 80   # 5-cent grid 80 Hz-5 kHz


def comb(x, n=8192, hop=2048):
    """long-term log spectrum on a 5-cent grid with its smooth envelope removed (the harmonic comb)."""
    S = stft_mag(x, n, hop)
    if len(S) == 0:
        return None
    l = 20 * np.log10(np.sqrt((S ** 2).mean(1)) + 1e-12)
    S = S[l > l.max() - 30]
    P = np.log(np.sqrt((S ** 2).mean(0)) + 1e-9)
    f = np.fft.rfftfreq(n, 1 / SR)
    c = np.interp(CENT_F, f, P)
    k = 60                                      # 3-semitone moving average = the envelope
    sm = np.convolve(np.pad(c, k, mode="edge"), np.ones(2 * k + 1) / (2 * k + 1), mode="same")[k:-k]
    return c - sm


def tonal_pitch(x, y, st):
    """the pitch offset (cents) of y's harmonic comb against x's comb moved by st (search ±100 cents in 5-cent steps)."""
    cx, cy = comb(x), comb(y)
    if cx is None or cy is None:
        return float("nan")
    base = int(round(st * 100 / 5))
    lags = list(range(base - 20, base + 21))
    qs = []
    for l in lags:
        a, b = (cx[:len(cx) - l], cy[l:]) if l >= 0 else (cx[-l:], cy[:l])
        a, b = a - a.mean(), b - b.mean()
        qs.append(np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-12))
    k = int(np.argmax(qs))
    d = 0.0
    if 0 < k < len(qs) - 1:
        den = qs[k - 1] - 2 * qs[k] + qs[k + 1]
        d = 0.5 * (qs[k - 1] - qs[k + 1]) / den if den != 0 else 0.0
    return float((lags[k] + d - base) * 5)


def lufs(x, sr):
    import loudness
    v = loudness.integrated(np.asarray(x, np.float64), sr)
    return v if np.isfinite(v) else float("nan")


def vs_ref(a, b, transient):
    """b against reference a (both mono 48 kHz, cut to the same length): 190ik's metric set."""
    n = min(len(a), len(b))
    a, b = a[:n], b[:n]
    m = dict(lvl=float(20 * np.log10((np.sqrt(np.mean(b ** 2)) + 1e-12) / (np.sqrt(np.mean(a ** 2)) + 1e-12))))
    ea, eb = 20 * np.log10(env(a)), 20 * np.log10(env(b))
    top = max(ea.max(), eb.max())
    ea, eb = np.maximum(ea, top - 60), np.maximum(eb, top - 60)
    m["corr"] = float(np.corrcoef(ea, eb)[0, 1])
    m["edev"] = float(np.mean(np.abs(ea - eb)))
    sp = bands(a) - bands(b)
    m["spec"] = float(np.mean(np.abs(sp - sp.mean())))
    A, B = stft_mag(a), stft_mag(b)
    m["lsd"] = lsd(A, B)
    fs = fshift(A, B)
    m["fsh"] = fs[0]
    if transient:
        ts = onsets(a)
        sa, sb = sharp(a, ts), sharp(b, ts)
        ok = np.isfinite(sa) & np.isfinite(sb)
        m["smear"] = float(np.mean(np.abs(sa[ok] - sb[ok]))) if ok.any() else float("nan")
    return m


# ------------------------------------------------------------------------------------------------------------- ViSQOL
_VQ = None


def _svm_shim():
    """libsvm's svmutil, the three calls visqol-python makes (load + RBF nu-SVR predict), in numpy: libsvm-official
    has no wheel here (it needs a compiler). Prediction = sum_i coef_i exp(-gamma |x - sv_i|^2) - rho (svm_predict_values)."""
    mod = types.ModuleType("svmutil")

    class Model:
        pass

    def svm_load_model(path):
        m = Model()
        coef, rows, head = [], [], True
        for ln in open(path):
            ln = ln.strip()
            if head:
                k = ln.split()
                if k and k[0] == "svm_type":
                    assert k[1] in ("nu_svr", "epsilon_svr"), ln
                elif k and k[0] == "kernel_type":
                    assert k[1] == "rbf", ln
                elif k and k[0] == "gamma":
                    m.gamma = float(k[1])
                elif k and k[0] == "rho":
                    m.rho = float(k[1])
                elif ln == "SV":
                    head = False
                continue
            if ln:
                p = ln.split()
                coef.append(float(p[0]))
                rows.append({int(a): float(b) for a, b in (t.split(":") for t in p[1:])})
        dim = max(max(r) for r in rows if r)
        m.sv = np.zeros((len(rows), dim))
        for i, r in enumerate(rows):
            for k, v in r.items():
                m.sv[i, k - 1] = v
        m.coef = np.array(coef)
        return m

    def svm_predict(y, xs, model, opts=""):
        out = []
        for x in xs:
            v = np.zeros(model.sv.shape[1])
            for k, val in x.items():
                if k - 1 < len(v):
                    v[k - 1] = val
            out.append(float(model.coef @ np.exp(-model.gamma * ((model.sv - v) ** 2).sum(1)) - model.rho))
        return out, (0, 0, 0), [[o] for o in out]
    mod.svm_load_model, mod.svm_predict, mod.toPyModel = svm_load_model, svm_predict, (lambda m: m)
    return mod


def visqol_ok():
    try:
        import visqol  # noqa: F401
        return True
    except Exception:
        return False


def mos(ref, deg):
    """ViSQOL v3 audio-mode MOS-LQO of deg against ref (mono 48 kHz, same length); NaN without visqol-python."""
    global _VQ
    if os.environ.get("AUDIT_STRETCH_NO_VISQOL") == "1":
        return float("nan")
    if _VQ is None:
        try:
            import importlib
            sys.modules.setdefault("svmutil", _svm_shim())
            VisqolApi = importlib.import_module("visqol").VisqolApi
            _VQ = VisqolApi()
            _VQ.create(mode="audio")
        except Exception as e:  # visqol-python missing: the other metrics still run
            print(f"audit-stretch: no ViSQOL ({e!r})", file=sys.stderr)
            _VQ = False
    if _VQ is False:
        return float("nan")
    n = min(len(ref), len(deg))
    if n < SR:
        return float("nan")
    try:
        return float(_VQ.measure_from_arrays(np.asarray(ref[:n], np.float64), np.asarray(deg[:n], np.float64), sample_rate=SR).moslqo)
    except Exception as e:
        print(f"audit-stretch: ViSQOL failed ({e!r})", file=sys.stderr)
        return float("nan")


# ------------------------------------------------------------------------------------------------------------- materials
def _ogg_wav(path, scratch):
    """FL's pack WAVs often hold Ogg Vorbis (format 0x674F): the Ogg stream is cut out and decoded by ffmpeg."""
    d = Path(path).read_bytes()
    tag = int.from_bytes(d[20:22], "little")
    if tag != 0x674F:
        return auditlib.read_wav(path)
    i = d.find(b"OggS")
    scratch.mkdir(parents=True, exist_ok=True)
    o, w = scratch / "x.ogg", scratch / "x.wav"
    o.write_bytes(d[i:])
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(o), "-c:a", "pcm_f32le", str(w)], check=True)
    x, sr = auditlib.read_wav(w)
    o.unlink()
    w.unlink()
    return x, sr


def _at(buf, x, t, sr, gain=1.0):
    i = int(round(t * sr))
    x = x if x.ndim == 2 else x[:, None]
    x = x if x.shape[1] == buf.shape[1] else np.repeat(x.mean(1, keepdims=True), buf.shape[1], 1)
    n = min(len(x), len(buf) - i)
    if n > 0:
        buf[i:i + n] += gain * x[:n]


NOTE = {"C": 0, "C#": 1, "D": 2, "D#": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "A#": 10, "B": 11}


def _piano_note(name, scratch):
    p = FLP / "Legacy/Instruments/Piano/Piano 1" / f"CHANGPIANOHARD_{name}OGG.WAV"
    x, sr = _ogg_wav(p, scratch)
    assert sr == 44100, (p, sr)
    return x


def _piano_phrase(scratch, sr=44100, secs=8.0):
    """a 120 BPM phrase: an eighth-note melody (right hand) over half-note dyads (left hand), FL's legacy Piano 1 notes."""
    buf = np.zeros((int(secs * sr), 1))
    mel = ["E4", "G4", "C5", "G4", "A4", "G4", "E4", "D4", "C4", "E4", "G4", "E4", "F4", "A4", "C5", "A4",
           "G4", "B4", "D5", "B4", "C5", "G4", "E4", "C4", "D4", "F4", "A4", "F4", "E4", "G4", "C5", "C5"]
    for k, nm in enumerate(mel):
        _at(buf, _piano_note(nm, scratch) * 0.5, 0.25 * k, sr)
    lh = [("C3", "G3"), ("A2", "E3"), ("F2", "C3"), ("G2", "D3"), ("C3", "G3"), ("A2", "E3"), ("F2", "C3"), ("G2", "D3")]
    for k, (a, b) in enumerate(lh):
        for nm in (a, b):
            _at(buf, _piano_note(nm, scratch) * 0.3, 1.0 * k, sr)
    return buf


def build_materials(mat=MAT):
    mat.mkdir(parents=True, exist_ok=True)
    scratch = mat / "tmp"
    man = {}

    def save(name, x, sr, src, note=""):
        x = np.asarray(x, np.float64)
        x = x[:int(8.0 * sr)]
        pk = np.abs(x).max()
        if pk > 0.95:
            x = x * (0.9 / pk)
        auditlib.write_wav(mat / f"{name}.wav", x, sr)
        man[name] = dict(file=f"{name}.wav", rate=sr, channels=1 if x.ndim == 1 else x.shape[1], seconds=round(len(x) / sr, 4),
                         source=src, note=note)

    # speech: LYNX's own site narration (two lines), 22.05 kHz -> 44.1 kHz
    a, sa = auditlib.read_wav("/mnt/e/lynx-work/site190nt/work/voice-line.wav")
    b, sb = auditlib.read_wav("/mnt/e/lynx-work/site190nt/work/voice-line-pt.wav")
    sp = np.concatenate([a.mean(1), np.zeros(int(0.25 * sa)), b.mean(1)])
    sp = resample(sp, int(round(len(sp) * 44100 / sa)))
    save("speech", sp, 44100, "site190nt/work/voice-line.wav + voice-line-pt.wav (LYNX site narration)", "22.05 kHz source resampled")
    for nm, p in (("vocal", "/mnt/e/lynx-work/livefacts190gx/warp/src/voice.wav"), ("drums", "/mnt/e/lynx-work/livefacts190gx/warp/src/drums.wav"),
                  ("chords", "/mnt/e/lynx-work/warp190ik/live/chords.wav"), ("vowel", "/mnt/e/lynx-work/warp190ik/live/vowel.wav")):
        x, sr = auditlib.read_wav(p)
        save(nm, x if x.shape[1] > 1 else x[:, 0], sr, p, "the source of Live's W1 / W2 renders (first 8 s)")
    piano = _piano_phrase(scratch)
    save("piano", piano[:, 0], 44100, "FL Studio 2026 Packs/Legacy/Instruments/Piano/Piano 1 (CHANGPIANOHARD_*), own phrase",
         "measurement only; FL's sample content is not redistributed")
    # mix: FL's DL_Housetime loop + the piano phrase + a saw bass + Laurie Webb vocal chops (FL packs), stereo 44.1 kHz
    sr = 44100
    mix = np.zeros((int(8.0 * sr), 2))
    loop, lsr = _ogg_wav(FLP / "Legacy/Loops/DL_Housetime.wav", scratch)
    assert lsr == sr
    L = len(loop)
    for k in range(int(len(mix) / L) + 1):
        _at(mix, loop * 0.55, k * L / sr, sr)
    _at(mix, piano * 0.6, 0.0, sr)
    t = np.arange(int(0.45 * sr)) / sr
    roots = [48, 45, 41, 43, 48, 45, 41, 43]
    for k, r in enumerate(roots):
        f = 440 * 2 ** ((r - 12 - 69) / 12)
        saw = 2 * ((f * t) % 1.0) - 1
        saw = np.convolve(saw, np.ones(12) / 12, mode="same") * np.exp(-t * 3.0) * 0.35
        for h in (0.0, 0.5):
            _at(mix, saw, k * 1.0 + h, sr)
    for k, nm in enumerate(("Laurie Webb Hey", "Laurie Webb Come On A", "Laurie Webb Feel It", "Laurie Webb Jump Up")):
        v, vsr = _ogg_wav(FLP / f"Vocals/{nm}.wav", scratch)
        if vsr != sr:
            v = resample(v, int(round(len(v) * sr / vsr)))
        _at(mix, v * 0.5, 0.5 + 2.0 * k, sr)
    save("mix", mix, sr, "FL Studio 2026 Packs: Legacy/Loops/DL_Housetime, Legacy Piano 1, Vocals/Laurie Webb *, + a generated saw bass",
         "own arrangement; measurement only")
    # click probe: 3 ms decaying noise bursts at irregular spacing (180-420 ms), 48 kHz
    rng = np.random.default_rng(190)
    times, tt = [], 0.15
    while tt < 7.6:
        times.append(round(tt, 5))
        tt += float(rng.uniform(0.18, 0.42))
    x = np.zeros(int(8.0 * SR))
    burst = rng.standard_normal(int(0.003 * SR)) * np.exp(-np.arange(int(0.003 * SR)) / (0.0007 * SR)) * 0.6
    for tk in times:
        i = int(round(tk * SR))
        x[i:i + len(burst)] += burst
    save("click", x, SR, "generated (seed 190)", "3 ms exp-decay noise bursts")
    man["click"]["times"] = times
    # sine sweep: log 220 -> 1760 Hz over 8 s, -12 dBFS, 20 ms fades, 44.1 kHz
    T, f0, f1, sr = 8.0, 220.0, 1760.0, 44100
    t = np.arange(int(T * sr)) / sr
    k = math.log(f1 / f0)
    ph = 2 * math.pi * f0 * T / k * (np.exp(t / T * k) - 1)
    s = 0.25 * np.sin(ph)
    fade = int(0.02 * sr)
    s[:fade] *= np.linspace(0, 1, fade)
    s[-fade:] *= np.linspace(1, 0, fade)
    save("sweep", s, sr, "generated", "log sweep 220-1760 Hz, 8 s, -12 dBFS")
    man["sweep"].update(f0=f0, f1=f1, T=T)
    if scratch.exists():
        for p in scratch.iterdir():
            p.unlink()
        scratch.rmdir()
    auditlib.write_json(mat / "manifest.json", man)
    print(f"audit-stretch: {len(man)} materials in {mat}")
    return man


def manifest():
    return json.load(open(MAT / "manifest.json"))


# ------------------------------------------------------------------------------------------------------------- engines
def lynx_render(src, out, mode, R, st=0.0, extra=()):
    env_ = dict(os.environ, LD_LIBRARY_PATH=LYNX_LIBS)
    # (round 190zq-C: STRETCH_EXTRA = options added to every LYNX render, e.g. "--rev 23" or "--transients")
    cmd = [str(BIN), str(src), str(out), "--mode", mode, "--ratio", "%.9f" % R] + (["--pitch", "%g" % st] if st else []) + list(extra) \
        + os.environ.get("STRETCH_EXTRA", "").split()
    r = subprocess.run(cmd, capture_output=True, text=True, env=env_, timeout=900)
    if r.returncode != 0:
        raise RuntimeError(f"stretchrender rc {r.returncode}: {r.stderr.strip()[:300]}")
    j = json.load(open(str(out)[:-4] + ".json"))
    os.unlink(str(out)[:-4] + ".json")
    return j


def rb_render(src, out, R, st=0.0, formant=False):
    env_ = dict(os.environ, LD_LIBRARY_PATH=RB_LIB)
    cmd = [str(RB), "-3", "-q", "--ignore-clipping", "-t", "%.9f" % R] + (["-p", "%g" % st] if st else []) + (["-F"] if formant else []) + [str(src), str(out)]
    t0 = time.perf_counter()
    r = subprocess.run(cmd, capture_output=True, text=True, env=env_, timeout=900)
    if r.returncode != 0:
        raise RuntimeError(f"rubberband rc {r.returncode}: {r.stderr.strip()[:300]}")
    return {"ms": (time.perf_counter() - t0) * 1000}


def render(engine, src, out, mode, R, st, formant=False, extra=()):
    if engine == "lynx":
        return lynx_render(src, out, mode, R, st, extra)
    return rb_render(src, out, R, st, formant)


# ------------------------------------------------------------------------------------------------------------- cases
def rb_formant(mode, st):
    return bool(st) and mode == "complexpro"


def grid_cases():
    cs = []
    for mat in MATERIALS:
        for R in RATIOS + [1.0]:
            for st in [0] + PITCHES:
                if R == 1.0 and st == 0:
                    continue
                for F in ([False, True] if st else [False]):
                    cs.append(dict(phase="rb", engine="rb", mat=mat, mode="r3" + ("F" if F else ""), R=R, st=st, F=F))
                for mode in MODES:
                    if st and mode not in BAKES:
                        continue
                    cs.append(dict(phase="lynx", engine="lynx", mat=mat, mode=mode, R=R, st=st, F=rb_formant(mode, st)))
                if st and R in RT_RATIOS:     # (round 190zq-C: the real-time transposition of the modes that do not bake one)
                    for mode in RT_MODES:
                        cs.append(dict(phase="rt", engine="lynx", mat=mat, mode=mode, R=R, st=st, F=False, extra=["--realtime"]))
    return cs


def live_cases():
    cs = []
    for prefix, cfile in LIVE_SETS:
        for name, src, r, mode, kw in json.load(open(cfile)):
            if mode not in LIVE_MODES or src not in LIVE_SRC:
                continue
            lm = LIVE_MODES[mode]
            st = kw.get("PitchCoarse", 0)
            extra, ok = [], True
            for k, v in kw.items():
                if k == "PitchCoarse":
                    continue
                if k == "TransientResolution":
                    extra += ["--preserve", str(int(v))]
                elif k in ("GranularityTones", "GranularityTexture"):
                    extra += ["--grain", str(v)]
                elif k == "FluctuationTexture":
                    extra += ["--flux", str(v)]
                elif k == "ComplexProFormants":     # (round 190zq-C)
                    extra += ["--formants", str(v)]
                elif k == "ComplexProEnvelope":
                    extra += ["--envelope", str(v)]
                else:
                    ok = False          # Formants / Envelope / loop / Transient Envelope: not stretchrender options
            if st and lm not in BAKES:
                ok = False              # Complex with a transposition: the real-time shifter, not an offline render
            cs.append(dict(phase="live", engine="lynx+rb", mat=LIVE_SRC[src], mode=lm, R=1.0 / r, st=st, F=bool(st) and lm == "complexpro",
                           name=name, live=prefix + name + ".wav", extra=extra, reproducible=ok, r=r))
    return cs


def key(c):
    return f"{c['phase']}|{c['engine']}|{c['mat']}|{c['mode']}|{c['R']:.6f}|{c['st']:+d}|{c.get('name', '')}"


def _tmp(c, tag):
    d = WORK / "wav"
    d.mkdir(parents=True, exist_ok=True)
    return d / f"{abs(hash(key(c))) % 10**10}-{tag}-{os.getpid()}.wav"


def rb_keep_path(mat, R, st, F):
    d = WORK / "rbkeep"
    d.mkdir(parents=True, exist_ok=True)
    return d / f"{mat}_{R:.4f}_{st:+d}_{'F' if F else 'n'}.wav"


def intrinsic(c, src_x, src_sr, y, ysr, man):
    """reference-free metrics of one render y (original rate) of source x."""
    R, st = c["R"], c["st"]
    m = {}
    m["length_ms"] = float((len(y) - R * len(src_x)) / ysr * 1000)
    m["loud_db"] = lufs(y, ysr) - lufs(src_x, src_sr)
    x48, y48 = mono48(src_x, src_sr), mono48(y, ysr)
    if st == 0:
        bx, by = bands(x48), bands(y48)
        d = by - bx
        m["ltas_db"] = float(np.mean(np.abs(d - d.mean())))
    m["onset_corr"] = onset_corr(x48, y48, R)
    mat = c["mat"]
    if mat in ONSETY:
        ts = onsets(x48)
        sx, sy = sharp(x48, ts), sharp(y48, [t * R for t in ts])
        ok = np.isfinite(sx) & np.isfinite(sy)
        m["sharp_db"] = float(np.mean(sx[ok] - sy[ok])) if ok.any() else float("nan")
    if mat == "click":
        times = man["click"]["times"]
        cy, cx = click_metrics(y48, times, R), click_metrics(x48, times, 1.0)
        if cy and cx:
            m["click_smear_ms"] = cy["width_ms"] - cx["width_ms"]
            m["click_pre_db"] = cy["pre_db"]
            m["click_pre_src_db"] = cx["pre_db"]
            m["click_timing_ms"] = cy["timing_ms"]
    if mat == "sweep":
        s = man["sweep"]
        m["pitch_c"], m["pitch_p95_c"] = sweep_pitch(y48, R, st, s["f0"], s["f1"], s["T"])
    elif mat in TONAL and mat != "mix":
        m["pitch_c"] = tonal_pitch(x48, y48, st)
    if st and mat in VOICED:
        m["formant_st"] = formant_global(x48, y48)
    return m, x48, y48


def run_case(c):
    """one case: render(s), score, delete the WAVs. Returns the JSON row."""
    t0 = time.time()
    man = manifest()
    row = dict(c, key=key(c))
    try:
        if c["phase"] in ("rb", "lynx", "rt"):
            src = MAT / man[c["mat"]]["file"]
            x, xsr = auditlib.read_wav(src)
            xs = x[:, 0] if x.shape[1] == 1 else x
            fwd = rb_keep_path(c["mat"], c["R"], c["st"], c["F"]) if c["phase"] == "rb" else _tmp(c, "fwd")
            back = _tmp(c, "back")
            j = render(c["engine"], src, fwd, c["mode"], c["R"], c["st"], c["F"], c.get("extra", ()))
            row["ms"] = j.get("ms")
            y, ysr = auditlib.read_wav(fwd)
            ys = y[:, 0] if y.shape[1] == 1 else y
            m, x48, y48 = intrinsic(c, xs, xsr, ys, ysr, man)
            row.update(m)
            # round trip: back to the source's length and pitch with the same engine and mode
            render(c["engine"], fwd, back, c["mode"], len(x) / len(y), -c["st"], c["F"], c.get("extra", ()))
            z48 = load48(back, len(x48))
            lag = env_lag(x48, z48)                          # (a round trip may come back shifted: aligned, reported)
            row["rt_lag_ms"] = lag / SR * 1000
            z48 = np.roll(z48, -lag)
            if lag > 0:
                z48[-lag:] = 0
            elif lag < 0:
                z48[:-lag] = 0
            row["lsd_rt"] = lsd(stft_mag(x48), stft_mag(z48))
            row["mos_rt"] = mos(x48, z48)
            back.unlink()
            if c["phase"] in ("lynx", "rt"):
                rbp = rb_keep_path(c["mat"], c["R"], c["st"], c["F"])
                if not rbp.exists():
                    rb_render(src, rbp, c["R"], c["st"], c["F"])
                r48 = load48(rbp)
                v = vs_ref(r48, y48, c["mat"] in ONSETY)
                row.update({k + "_rb": val for k, val in v.items()})
                row["mos_rb"] = mos(r48[:len(y48)], y48[:len(r48)])
                fwd.unlink()
        elif c["phase"] == "live":
            live = load48(c["live"])
            src = MAT / man[c["mat"]]["file"]
            x, xsr = auditlib.read_wav(src)
            secs = min(len(x) / xsr, 8.0)
            lim = min(len(live), int(round(SR * secs / c["r"])))
            live = live[:lim]
            row["live_rms_db"] = auditlib.db(np.sqrt(np.mean(live ** 2)))
            tr = c["mat"] == "drums" or c["mode"] == "beats"
            outs = {}
            if c["reproducible"]:
                p = _tmp(c, "lynx")
                j = lynx_render(src, p, c["mode"], c["R"], c["st"], c["extra"] + ["--sourcebeats", "%.6f" % (2 * secs / c["r"])])
                row["ms"] = j.get("ms")
                outs["lynx"] = load48(p, lim)
                p.unlink()
            p = _tmp(c, "rb")
            rb_render(src, p, c["R"], c["st"], c["F"])
            outs["rb"] = load48(p, lim)
            p.unlink()
            for eng, y in outs.items():
                v = vs_ref(live, y, tr)
                row.update({f"{k}_{eng}": val for k, val in v.items()})
                row[f"mos_{eng}"] = mos(live, y)
            if "lynx" in outs:
                row["mos_lynx_vs_rb"] = mos(outs["rb"], outs["lynx"])
        row["ok"] = True
    except Exception as e:
        row["ok"] = False
        row["error"] = repr(e)[:400]
    row["secs"] = round(time.time() - t0, 2)
    return row


def _init_worker():
    os.environ.setdefault("NUMBA_NUM_THREADS", "1")
    try:
        os.nice(10)
    except OSError:
        pass


def cmd_run(args):
    OUT.mkdir(parents=True, exist_ok=True)
    done = set()
    res = OUT / "results.jsonl"
    if res.exists():
        for ln in open(res):
            try:
                r = json.loads(ln)
                if r.get("ok"):
                    done.add(r["key"])
            except Exception:
                pass
    phases = ["rb", "lynx", "live"] if args.phase == "all" else [args.phase]
    cases = []
    for ph in phases:
        cases += [c for c in (grid_cases() if ph in ("rb", "lynx", "rt") else live_cases()) if c["phase"] == ph]
    if args.only:
        cases = [c for c in cases if all(w in key(c) for w in args.only.split(","))]
    todo = [c for c in cases if key(c) not in done]
    print(f"audit-stretch: {len(cases)} cases, {len(todo)} to do, phases {phases}", flush=True)
    if args.no_visqol:
        os.environ["AUDIT_STRETCH_NO_VISQOL"] = "1"
    os.environ.setdefault("NUMBA_NUM_THREADS", "1")
    import multiprocessing as mp
    t0 = time.time()
    n = 0
    with mp.get_context("spawn").Pool(args.workers, initializer=_init_worker, maxtasksperchild=40) as pool, open(res, "a") as f:
        pending = []
        it = iter(todo)
        stop = False
        while True:
            while not stop and len(pending) < 2 * args.workers:
                if (time.time() - t0) / 60 > args.budget_min:
                    stop = True
                    break
                c = next(it, None)
                if c is None:
                    stop = True
                    break
                if args.quietwait:
                    auditlib.quietwait()
                pending.append(pool.apply_async(run_case, (c,)))
            if not pending:
                break
            pending[0].wait()
            r = pending.pop(0).get()
            f.write(json.dumps(r, default=float) + "\n")
            f.flush()
            n += 1
            if n % 20 == 0 or not r.get("ok"):
                print(f"  {n}/{len(todo)} {time.time() - t0:.0f} s  {r['key']} ok={r.get('ok')} {r.get('error', '')}", flush=True)
    left = len(todo) - n
    print(f"audit-stretch: wrote {n} rows in {time.time() - t0:.0f} s; {left} left", flush=True)
    return 0 if left == 0 else 3


# ------------------------------------------------------------------------------------------------------------- CPU
def perf_instr(cmd, env_):
    r = subprocess.run([PERF, "stat", "-x", ",", "-e", "instructions:u,task-clock"] + cmd, capture_output=True, text=True, env=env_)
    ins = ms = None
    for ln in r.stderr.splitlines():
        p = ln.split(",")
        if len(p) > 2 and p[2].startswith("instructions"):
            ins = float(p[0])
        if len(p) > 2 and p[2].startswith("task-clock"):
            ms = float(p[0])
    return ins, ms, r.returncode


def cmd_cpu(args):
    man = manifest()
    x, sr = auditlib.read_wav(MAT / man["mix"]["file"])
    reps = int(math.ceil(args.seconds / (len(x) / sr)))
    long = np.concatenate([x] * reps)[:int(args.seconds * sr)]
    src = WORK / "cpu-mix.wav"
    auditlib.write_wav(src, long, sr)
    out = WORK / "cpu-out.wav"
    rows = []
    env_l = dict(os.environ, LD_LIBRARY_PATH=LYNX_LIBS)
    env_r = dict(os.environ, LD_LIBRARY_PATH=RB_LIB)
    R = 1.25
    base_i, base_ms, _ = perf_instr([str(BIN), str(src), str(out), "--mode", "general", "--ratio", "1"], env_l)
    rows.append(dict(engine="lynx", mode="copy (ratio 1: read + write only)", instr=base_i, task_ms=base_ms))
    for mode in MODES:
        for st in ([0, 7] if mode in BAKES else [0]):
            auditlib.quietwait()
            cmd = [str(BIN), str(src), str(out), "--mode", mode, "--ratio", str(R)] + (["--pitch", str(st)] if st else [])
            i, ms, rc = perf_instr(cmd, env_l)
            j = json.load(open(str(out)[:-4] + ".json"))
            rows.append(dict(engine="lynx", mode=mode, st=st, instr=i, task_ms=ms, render_ms=j["ms"], rc=rc,
                             instr_net=(i - base_i) if i and base_i else None))
    for st, F in ((0, False), (7, False), (7, True)):
        auditlib.quietwait()
        cmd = [str(RB), "-3", "-q", "--ignore-clipping", "--no-threads", "-t", str(R)] + (["-p", str(st)] if st else []) + (["-F"] if F else []) + [str(src), str(out)]
        i, ms, rc = perf_instr(cmd, env_r)
        rows.append(dict(engine="rubberband-r3", mode="r3" + ("F" if F else ""), st=st, instr=i, task_ms=ms, rc=rc))
    out_s = args.seconds * R
    ch = long.shape[1]
    for r in rows:
        r["seconds_out"] = out_s
        r["channels"] = ch
        if r.get("instr"):
            r["minstr_per_s"] = r["instr"] / out_s / 1e6
            r["instr_per_frame"] = r["instr"] / (out_s * sr)
        if r.get("task_ms"):
            r["cpu_ms_per_s"] = r["task_ms"] / out_s
    for p in (src, out, Path(str(out)[:-4] + ".json")):
        if p.exists():
            p.unlink()
    meta = dict(date=auditlib.today(), build=auditlib.git_build(binary=BIN), machine=auditlib.machine(), input=f"mix x{reps}, {args.seconds} s, {sr} Hz, {ch} ch",
                ratio=R, load=open("/proc/loadavg").read().split()[:3], rubberband="4.0.0 (Ubuntu 26.04 rubberband-cli) -3 --no-threads")
    auditlib.write_json(OUT / "cpu.json", dict(meta=meta, rows=rows))
    for r in rows:
        print(f"{r['engine']:14s} {r['mode']:34s} st {r.get('st', 0):+d}  {r.get('minstr_per_s', 0):9.1f} Minstr/s-out  {r.get('cpu_ms_per_s', 0):7.2f} ms/s-out")
    return 0


# ------------------------------------------------------------------------------------------------------------- s2
def cmd_s2(args):
    """190ug's real set s2, track Voice: Complex Pro +3 st 25 ct clip at bar 5 (beat 16, 120 BPM): Live 12.4 vs LYNX (190ug)."""
    d = Path("/mnt/e/lynx-work/ableton034_190ug/live")
    lv, ly = load48(d / "renders/s2-voice-live.wav"), load48(d / "lynxr/s2-voice-head.wav")
    n = min(len(lv), len(ly), int(16.0 * SR))          # the clip: beats 16-32 at 120 BPM = 8-16 s
    t0 = int(8.0 * SR)
    rows = []
    for a in range(t0, n - SR // 2, SR // 2):
        b = a + SR // 2
        ra, rb = np.sqrt(np.mean(lv[a:b] ** 2)), np.sqrt(np.mean(ly[a:b] ** 2))
        if ra > 1e-5 and rb > 1e-5:
            rows.append(dict(t=a / SR, live_db=auditlib.db(ra), lynx_db=auditlib.db(rb), diff_db=auditlib.db(rb) - auditlib.db(ra)))
    seg_l, seg_y = lv[t0:n], ly[t0:n]
    whole = auditlib.db(np.sqrt(np.mean(seg_y ** 2))) - auditlib.db(np.sqrt(np.mean(seg_l ** 2)))
    v = vs_ref(seg_l, seg_y, False)
    # the two renders drift apart from ~3.75 s (the bent two-rate Beats clip before it, which overlaps this clip's start):
    # the best envelope match within ±1 s, then the level over 8.3-15.8 s
    el, ey = 20 * np.log10(env(lv) + 1e-9), 20 * np.log10(env(ly) + 1e-9)
    a = np.maximum(el[830:1580], -60)
    best = max((float(np.corrcoef(a, np.maximum(ey[830 + L:1580 + L], -60))[0, 1]), L) for L in range(-100, 101))
    L = best[1] * 480
    al, ay = lv[int(8.3 * SR):int(15.8 * SR)], ly[int(8.3 * SR) + L:int(15.8 * SR) + L]
    aligned = dict(lag_s=L / SR, env_corr=best[0], level_diff_db=auditlib.db(np.sqrt(np.mean(ay ** 2))) - auditlib.db(np.sqrt(np.mean(al ** 2))),
                   metrics=vs_ref(al, ay, False))
    res = dict(aligned=aligned, meta=dict(date=auditlib.today(), live="ableton034_190ug/live/renders/s2-voice-live.wav (Live 12.4 trial, 12-03)",
                         lynx="ableton034_190ug/live/lynxr/s2-voice-head.wav (LYNX 089c520e4 = 0.1.34 content)", region_s=[8.0, n / SR]),
               level_diff_db=whole, metrics=v, mos=mos(seg_l, seg_y), windows=rows)
    auditlib.write_json(OUT / "s2.json", res)
    print(f"s2 Complex Pro +3.25 st region: LYNX - Live level {whole:+.2f} dB, lsd {v['lsd']:.2f}, fsh {v['fsh']:.2f}, mos {res['mos']:.2f}")
    print(f"   best-aligned (lag {aligned['lag_s']:+.2f} s, env corr {aligned['env_corr']:.2f}): level {aligned['level_diff_db']:+.2f} dB, "
          f"lsd {aligned['metrics']['lsd']:.2f}")
    return 0


# ------------------------------------------------------------------------------------------------------------- tables
def _rows():
    rows = {}
    for ln in open(OUT / "results.jsonl"):
        r = json.loads(ln)
        if r.get("ok"):
            rows[r["key"]] = r
    return list(rows.values())


def _f(v, d=2):
    return "" if v is None or (isinstance(v, float) and not math.isfinite(v)) else (f"{v:.{d}f}" if isinstance(v, float) else str(v))


def cmd_table(args):
    rows = _rows()
    grid = [r for r in rows if r["phase"] in ("rb", "lynx")]
    live = [r for r in rows if r["phase"] == "live"]
    gcols = ["engine", "mat", "mode", "R", "st", "length_ms", "loud_db", "ltas_db", "onset_corr", "sharp_db", "click_smear_ms", "click_pre_db",
             "click_timing_ms", "pitch_c", "pitch_p95_c", "formant_st", "lsd_rt", "mos_rt", "lsd_rb", "lvl_rb", "corr_rb", "fsh_rb", "smear_rb", "mos_rb", "ms"]
    with open(OUT / "grid.tsv", "w") as f:
        f.write("\t".join(gcols) + "\n")
        for r in sorted(grid, key=lambda r: (r["mat"], r["engine"], r["mode"], r["st"], r["R"])):
            f.write("\t".join(_f(r.get(k), 3) if isinstance(r.get(k), float) else str(r.get(k, "")) for k in gcols) + "\n")
    lcols = ["name", "mat", "mode", "R", "st", "reproducible", "lvl_lynx", "lvl_rb", "lsd_lynx", "lsd_rb", "corr_lynx", "corr_rb", "spec_lynx", "spec_rb",
             "fsh_lynx", "fsh_rb", "smear_lynx", "smear_rb", "mos_lynx", "mos_rb", "mos_lynx_vs_rb"]
    with open(OUT / "live.tsv", "w") as f:
        f.write("\t".join(lcols) + "\n")
        for r in sorted(live, key=lambda r: (r["mode"], r["mat"], r["R"], r["st"])):
            f.write("\t".join(_f(r.get(k), 3) if isinstance(r.get(k), float) else str(r.get(k, "")) for k in lcols) + "\n")

    def mean(xs):
        xs = [x for x in xs if isinstance(x, (int, float)) and math.isfinite(x)]
        return float(np.mean(xs)) if xs else float("nan")

    # summary: per LYNX mode and per material, LYNX vs RB (same material / ratio / pitch)
    rb = {(r["mat"], round(r["R"], 6), r["st"], r["F"]): r for r in grid if r["engine"] == "rb"}
    summ = dict(meta=dict(date=auditlib.today(), build=auditlib.git_build(binary=BIN), rows=len(rows), grid=len(grid), live=len(live)))
    metrics = ["mos_rt", "lsd_rt", "loud_db", "ltas_db", "onset_corr", "sharp_db", "click_smear_ms", "click_pre_db", "pitch_c", "formant_st", "mos_rb", "lsd_rb"]
    per = {}
    for r in grid:
        if r["engine"] != "lynx":
            continue
        b = rb.get((r["mat"], round(r["R"], 6), r["st"], r["F"]))
        for grp in (("mode", r["mode"]), ("mode_mat", f"{r['mode']}|{r['mat']}"), ("mode_R", f"{r['mode']}|{r['R']:g}"),
                    ("mode_st", f"{r['mode']}|{r['st']:+d}"), ("mat", r["mat"])):
            d = per.setdefault(grp[0], {}).setdefault(grp[1], {m: [] for m in metrics} | {m + "@rb": [] for m in metrics} | {"n": []})
            d["n"].append(1)
            for m in metrics:
                v = r.get(m)
                d[m].append(abs(v) if m in ("loud_db", "pitch_c") and isinstance(v, float) else v)
                if b is not None and m in b:
                    bv = b.get(m)
                    d[m + "@rb"].append(abs(bv) if m in ("loud_db", "pitch_c") and isinstance(bv, float) else bv)
    summ["grid"] = {g: {k: {m: (len(v) if m == "n" else mean(v)) for m, v in d.items()} for k, d in gd.items()} for g, gd in per.items()}
    lv = {}
    for r in live:
        g = f"{r['mode']}|{'transposed' if r['st'] else 'time'}"
        d = lv.setdefault(g, {})
        for k in ("lvl_lynx", "lvl_rb", "lsd_lynx", "lsd_rb", "corr_lynx", "corr_rb", "spec_lynx", "spec_rb", "fsh_lynx", "fsh_rb", "smear_lynx", "smear_rb",
                  "mos_lynx", "mos_rb", "mos_lynx_vs_rb"):
            v = r.get(k)
            d.setdefault(k, []).append(abs(v) if k.startswith("lvl") and isinstance(v, float) else v)
        d.setdefault("n", []).append(1)
        d.setdefault("n_repro", []).append(1 if r.get("reproducible") else 0)
    summ["live"] = {g: {k: (int(sum(v)) if k.startswith("n") else mean(v)) for k, v in d.items()} for g, d in lv.items()}
    cpu = OUT / "cpu.json"
    if cpu.exists():
        summ["cpu"] = json.load(open(cpu))
    s2 = OUT / "s2.json"
    if s2.exists():
        s = json.load(open(s2))
        summ["s2"] = {k: s.get(k) for k in ("level_diff_db", "metrics", "mos", "aligned", "meta")}
    auditlib.write_json(OUT / "summary.json", summ)
    # markdown
    L = ["# E-timeStretch tables (audit-stretch.py table)", ""]
    L.append("## Per mode: LYNX | Rubber Band R3 on the same material / ratio / pitch (means over the grid)")
    L.append("| mode | n | MOS rt | MOS rt RB | LSD rt | LSD rt RB | onset corr | RB | sharp loss dB | RB | click smear ms | RB | pitch c | RB | |loud| dB | RB | MOS vs RB | LSD vs RB |")
    L.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for mode in MODES:
        d = summ["grid"].get("mode", {}).get(mode)
        if not d:
            continue
        L.append(f"| {mode} | {d['n']} | " + " | ".join(_f(d[m]) for m in ("mos_rt", "mos_rt@rb", "lsd_rt", "lsd_rt@rb", "onset_corr", "onset_corr@rb", "sharp_db", "sharp_db@rb",
                                                                       "click_smear_ms", "click_smear_ms@rb", "pitch_c", "pitch_c@rb", "loud_db", "loud_db@rb",
                                                                       "mos_rb", "lsd_rb")) + " |")
    L += ["", "## Mode x material: round-trip MOS, LYNX / RB (MOS rt; the cell's worst ratio in brackets)", ""]
    L.append("| mode | " + " | ".join(MATERIALS) + " |")
    L.append("|---|" + "---|" * len(MATERIALS))
    for mode in MODES:
        cells = []
        for mat in MATERIALS:
            d = summ["grid"].get("mode_mat", {}).get(f"{mode}|{mat}")
            cells.append(f"{_f(d['mos_rt'])} / {_f(d['mos_rt@rb'])}" if d else "")
        L.append(f"| {mode} | " + " | ".join(cells) + " |")
    L += ["", "## vs Live 12.4 (190gu W1 + 190ik W2 renders): LYNX | Rubber Band R3 against Live", ""]
    L.append("| group | cases (LYNX reproducible) | |level| dB | RB | LSD dB | RB | env corr | RB | spectrum dB | RB | formant st | RB | smear dB | RB | MOS vs Live | RB | MOS LYNX vs RB |")
    L.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for g, d in sorted(summ["live"].items()):
        L.append(f"| {g} | {d['n']} ({d['n_repro']}) | " + " | ".join(_f(d.get(k)) for k in ("lvl_lynx", "lvl_rb", "lsd_lynx", "lsd_rb", "corr_lynx", "corr_rb", "spec_lynx",
                                                                                         "spec_rb", "fsh_lynx", "fsh_rb", "smear_lynx", "smear_rb", "mos_lynx", "mos_rb",
                                                                                         "mos_lynx_vs_rb")) + " |")
    (OUT / "tables.md").write_text("\n".join(L) + "\n")
    print("\n".join(L))
    return 0


# ------------------------------------------------------------------------------------------------------------- selftest
def selftest():
    os.environ["AUDIT_STRETCH_NO_VISQOL"] = "1"
    with auditlib.SelfTest("audit-stretch") as t:
        rng = np.random.default_rng(1)
        x = rng.standard_normal(SR * 3) * 0.1
        A = stft_mag(x)
        t.check(lsd(A, A) < 1e-9, "LSD of a signal against itself is 0")
        t.check(lsd(A, stft_mag(x * 0.5)) < 1e-6, "LSD ignores a gain change (frame means removed)")
        t.check(lsd(A, stft_mag(np.convolve(x, [1, 0.9], mode="same"))) > 0.3, "LSD sees a spectral tilt")
        # sweep pitch: an exact sweep stretched x2 and moved +7 st, synthesised from the law
        T, f0, f1 = 4.0, 220.0, 1760.0
        k = math.log(f1 / f0)
        for R, st in ((1.0, 0), (2.0, 7), (0.5, -7)):
            tt = np.arange(int(T * R * SR)) / SR
            ph = 2 * math.pi * f0 * 2 ** (st / 12) * T * R / k * (np.exp(tt / (T * R) * k) - 1)
            med, p95 = sweep_pitch(0.25 * np.sin(ph), R, st, f0, f1, T)
            t.check(med < 2.0 and p95 < 6.0, f"sweep pitch exact at R {R} st {st}: median {med:.2f} c, p95 {p95:.2f} c")
            med2, _ = sweep_pitch(0.25 * np.sin(ph * 2 ** (20 / 1200)), R, st, f0, f1, T)
            t.check(abs(med2 - 20) < 3, f"sweep pitch sees +20 cents: {med2:.1f}")
        # tonal pitch: a harmonic tone and the same moved +7 st and +7 st 30 cents
        tt = np.arange(SR * 2) / SR

        def tone(f):
            return sum(np.sin(2 * math.pi * f * h * tt) / h for h in range(1, 8)) * 0.1
        t.check(abs(tonal_pitch(tone(220), tone(220 * 2 ** (7 / 12)), 7)) <= 5, "tonal pitch: exact +7 st = 0 cents")
        e = tonal_pitch(tone(220), tone(220 * 2 ** (7.3 / 12)), 7)
        t.check(abs(e - 30) <= 10, f"tonal pitch: +7.3 st reads +30 cents ({e:.0f})")
        # clicks: the source against itself, a smeared copy
        times = [0.2, 0.6, 1.1, 1.5]
        c = np.zeros(SR * 2)
        b = rng.standard_normal(144) * np.exp(-np.arange(144) / 34)
        for tk in times:
            c[int(tk * SR):int(tk * SR) + 144] += b
        m0 = click_metrics(c, times, 1.0)
        sm = np.convolve(c, np.hanning(960) / 480, mode="same")
        m1 = click_metrics(sm, times, 1.0)
        t.check(m0["width_ms"] < 3.5, f"click width of the source {m0['width_ms']:.2f} ms")
        t.check(m1["width_ms"] - m0["width_ms"] > 5, f"a 20 ms smear widens the click ({m1['width_ms']:.1f} ms)")
        t.check(m1["pre_db"] > m0["pre_db"] + 10, "the symmetric smear shows as pre-echo")
        # stretched clicks at R = 2 land at 2 t
        c2 = np.zeros(SR * 4)
        for tk in times:
            c2[int(2 * tk * SR):int(2 * tk * SR) + 144] += b
        m2 = click_metrics(c2, times, 2.0)
        t.check(m2["timing_ms"] < 0.5 and m2["width_ms"] < 3.5, "an ideal x2 click train scores like the source")
        t.check(onset_corr(c, c2, 2.0) > 0.8, f"onset curve correlation follows R ({onset_corr(c, c2, 2.0):.2f})")
        t.check(onset_corr(c, c2, 1.0) < 0.5, "a wrong R decorrelates the onset curves")
        t.check(abs(env_lag(c, np.roll(c, 240)) - 240) <= 48, f"env_lag finds a 5 ms delay ({env_lag(c, np.roll(c, 240))})")
        # formant: a vowel-like comb with its envelope moved
        def vowel(f0_, shift):
            s = np.zeros_like(tt)
            for h in range(1, 40):
                fh = f0_ * h
                g = math.exp(-((math.log(fh) - math.log(700 * shift)) ** 2) / 0.1) + 0.5 * math.exp(-((math.log(fh) - math.log(1800 * shift)) ** 2) / 0.05)
                s += g * np.sin(2 * math.pi * fh * tt)
            return s * 0.05
        fk = formant_global(vowel(150, 1.0), vowel(150 * 2 ** (7 / 12), 1.0))
        fm = formant_global(vowel(150, 1.0), vowel(150 * 2 ** (7 / 12), 2 ** (7 / 12)))
        t.check(abs(fk) < 1.2, f"formants kept read ~0 st ({fk:.2f})")
        t.check(abs(fm - 7) < 1.5, f"formants moved +7 st read ~7 ({fm:.2f})")
        # vs_ref identity and the svm shim on a toy model
        v = vs_ref(x, x, True)
        t.check(abs(v["lvl"]) < 1e-9 and v["lsd"] < 1e-9 and v["corr"] > 0.999, "vs_ref of a signal against itself")
        p = t.tmp / "m.txt"
        p.write_text("svm_type nu_svr\nkernel_type rbf\ngamma 0.5\nnr_class 2\ntotal_sv 2\nrho 0.25\nSV\n1 1:0 2:0\n-0.5 1:1 2:1\n")
        sh = _svm_shim()
        mdl = sh.svm_load_model(str(p))
        pr = sh.svm_predict([0], [{1: 0.0, 2: 1.0}], mdl)[0][0]
        exp = 1 * math.exp(-0.5 * 1) - 0.5 * math.exp(-0.5 * 1) - 0.25
        t.check(abs(pr - exp) < 1e-12, f"svm shim prediction {pr:.6f} = {exp:.6f}")
        t.check(len(grid_cases()) > 500, f"grid has {len(grid_cases())} cases")
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["materials", "run", "cpu", "s2", "table"])
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--replay", action="store_true")
    ap.add_argument("--phase", default="all", choices=["rb", "lynx", "live", "rt", "all"])
    ap.add_argument("--budget-min", type=float, default=28.0)
    ap.add_argument("--workers", type=int, default=3)
    ap.add_argument("--only", default="")
    ap.add_argument("--no-visqol", action="store_true")
    ap.add_argument("--quietwait", action="store_true", help="call coord-scripts/quietwait.sh before each case")
    ap.add_argument("--seconds", type=float, default=32.0)
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.replay:
        build_materials()
        while cmd_run(a) == 3:
            pass
        cmd_cpu(a)
        cmd_s2(a)
        return cmd_table(a)
    if a.cmd == "materials":
        build_materials()
        return 0
    if a.cmd == "run":
        return cmd_run(a)
    if a.cmd == "cpu":
        return cmd_cpu(a)
    if a.cmd == "s2":
        return cmd_s2(a)
    if a.cmd == "table":
        return cmd_table(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
