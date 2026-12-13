#!/usr/bin/env python3
"""dspmetrics.py: signal metrics shared by audit-dsphealth.py and audit-fxprobe.py (round 190wi, lane A1).

numpy only. Every function takes float arrays (mono unless stated) and the sample rate.

  yin_f0(x, sr)                 fundamental by YIN (de Cheveigné & Kawahara 2002) with parabolic refinement
  cents(f, ref)                 1200·log2(f / ref)
  midi_hz(key)                  equal temperament, A4 = 440 Hz
  harmonic_levels(x, sr, f0, n) H1…Hn levels (dB) from a Hann-windowed FFT (peak bin ± 2)
  off_harmonic_dbc(x, sr, f0)   energy not within ±(f0/8) of a harmonic, relative to the total (dBc): aliasing / noise
  freq_response(dry, wet, sr)   transfer magnitude (dB) and phase (rad) on log-spaced points, from spectral division
  env_db(x, sr, win_ms)         RMS envelope (dB) on non-overlapping windows
  smpte_imd_pct(x, sr, lo, hi)  SMPTE intermodulation: sidebands hi ± n·lo (n = 1…4) relative to hi, %
  corr(l, r)                    Pearson correlation of two channels
  hf_energy_db(x, sr, fc)       energy above fc (FFT), dB re full scale RMS
"""
from __future__ import annotations

import math

import numpy as np


def midi_hz(key: float) -> float:
    return 440.0 * 2.0 ** ((key - 69) / 12.0)


def cents(f: float, ref: float) -> float:
    if f <= 0 or ref <= 0 or not np.isfinite(f):
        return float("nan")
    return 1200.0 * math.log2(f / ref)


def yin_f0(x, sr: int, fmin: float = 25.0, fmax: float = 4500.0, thresh: float = 0.1, frame: int | None = None) -> float:
    """YIN over one frame from the middle of ``x`` (the steady part of a note). NaN when unvoiced."""
    x = np.asarray(x, np.float64)
    tau_max = min(int(sr / fmin), len(x) // 2 - 1)
    tau_min = max(2, int(sr / fmax))
    if tau_max <= tau_min + 2:
        return float("nan")
    w = frame or min(len(x) - tau_max, max(2048, 3 * tau_max))
    if w <= 0:
        return float("nan")
    s = (len(x) - w - tau_max) // 2
    seg = x[s:s + w + tau_max]
    # difference function via FFT autocorrelation
    n = 1 << int(math.ceil(math.log2(len(seg) * 2)))
    f = np.fft.rfft(seg, n)
    acf = np.fft.irfft(f * np.conj(f), n)[:tau_max + 1]
    e = np.cumsum(seg * seg)
    e0 = e[w - 1]
    e_tau = np.array([e[t + w - 1] - (e[t - 1] if t > 0 else 0.0) for t in range(tau_max + 1)])
    # (acf over the whole segment approximates the windowed sum; YIN's cumulative normalisation tolerates it)
    acf_w = np.array([np.dot(seg[:w], seg[t:t + w]) for t in range(tau_max + 1)]) if w * tau_max < 4e7 else acf
    d = e0 + e_tau - 2 * acf_w
    d[0] = 0.0
    cmnd = np.ones_like(d)
    cs = np.cumsum(d[1:])
    cmnd[1:] = d[1:] * np.arange(1, len(d)) / np.maximum(cs, 1e-30)
    tau = -1
    for t in range(tau_min, tau_max):
        if cmnd[t] < thresh:
            while t + 1 < tau_max and cmnd[t + 1] < cmnd[t]:
                t += 1
            tau = t
            break
    if tau < 0:
        tau = int(np.argmin(cmnd[tau_min:tau_max])) + tau_min
        if cmnd[tau] > 0.5:
            return float("nan")
    if 1 <= tau < len(d) - 1:
        a, b, c = d[tau - 1], d[tau], d[tau + 1]
        den = a - 2 * b + c
        shift = 0.5 * (a - c) / den if den != 0 else 0.0
    else:
        shift = 0.0
    return sr / (tau + shift)


def _spectrum(x, sr):
    x = np.asarray(x, np.float64)
    n = len(x)
    w = np.hanning(n)
    spec = np.abs(np.fft.rfft(x * w)) / (np.sum(w) / 2)
    return spec, np.fft.rfftfreq(n, 1.0 / sr)


def peak_freq(x, sr) -> float:
    """Strongest spectral peak with parabolic interpolation on the log magnitude."""
    spec, f = _spectrum(x, sr)
    k = int(np.argmax(spec[1:])) + 1
    if 1 <= k < len(spec) - 1:
        a, b, c = np.log(spec[k - 1] + 1e-30), np.log(spec[k] + 1e-30), np.log(spec[k + 1] + 1e-30)
        den = a - 2 * b + c
        k = k + (0.5 * (a - c) / den if den != 0 else 0.0)
    return k * sr / len(x)


def harmonic_levels(x, sr: int, f0: float, n: int = 9) -> list:
    """H1…Hn amplitudes in dB (re full scale peak) from a Hann FFT; NaN above Nyquist."""
    spec, f = _spectrum(x, sr)
    df = f[1]
    out = []
    for h in range(1, n + 1):
        fh = f0 * h
        if fh >= sr / 2 - 2 * df:
            out.append(float("nan"))
            continue
        k = int(round(fh / df))
        a = float(np.max(spec[max(1, k - 2):k + 3]))
        out.append(20 * math.log10(max(a, 1e-12)))
    return out


def off_harmonic_dbc(x, sr: int, f0: float, fmax: float | None = None) -> float:
    """Energy away from the harmonics of f0 (outside ±max(f0/8, 3 bins) of each k·f0, below fmax) re the total."""
    x = np.asarray(x, np.float64)
    w = np.hanning(len(x))
    p = np.abs(np.fft.rfft(x * w)) ** 2
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    fmax = fmax or sr / 2
    use = (f > 20) & (f < fmax)
    near = np.zeros_like(use)
    tol = max(f0 / 8.0, 3 * f[1])
    k = np.round(f / f0)
    near = (k >= 1) & (np.abs(f - k * f0) <= tol)
    tot = float(p[use].sum())
    off = float(p[use & ~near].sum())
    return 10 * math.log10(max(off, 1e-30) / max(tot, 1e-30))


def log_points(lo: float = 20.0, hi: float = 20000.0, per_octave: int = 6):
    n = int(math.floor(math.log2(hi / lo) * per_octave)) + 1
    return lo * 2.0 ** (np.arange(n) / per_octave)


def freq_response(dry, wet, sr: int, points=None, smooth_oct: float = 1 / 6):
    """(freqs, magnitude dB, phase rad) of wet/dry, averaged over ±smooth_oct/2 around each point."""
    dry = np.asarray(dry, np.float64)
    wet = np.asarray(wet, np.float64)
    n = 1 << int(math.ceil(math.log2(max(len(dry), len(wet)))))
    D = np.fft.rfft(dry, n)
    W = np.fft.rfft(wet, n)
    f = np.fft.rfftfreq(n, 1.0 / sr)
    pts = log_points(20.0, min(20000.0, sr / 2 * 0.9)) if points is None else np.asarray(points)
    mags, phs = [], []
    for fc in pts:
        m = (f >= fc * 2 ** (-smooth_oct / 2)) & (f <= fc * 2 ** (smooth_oct / 2))
        if not m.any():
            m = np.zeros_like(f, bool)
            m[int(np.argmin(np.abs(f - fc)))] = True
        num = np.sum(W[m] * np.conj(D[m]))
        den = np.sum(np.abs(D[m]) ** 2)
        h = num / max(den, 1e-30)
        mags.append(20 * math.log10(max(abs(h), 1e-12)))
        phs.append(float(np.angle(h)))
    return pts, np.array(mags), np.array(phs)


def env_db(x, sr: int, win_ms: float = 5.0):
    x = np.asarray(x, np.float64)
    w = max(1, int(sr * win_ms / 1000))
    n = len(x) // w
    if n == 0:
        return np.array([])
    r = np.sqrt(np.mean(x[:n * w].reshape(n, w) ** 2, axis=1))
    return 20 * np.log10(np.maximum(r, 1e-9))


def smpte_imd_pct(x, sr: int, lo: float = 60.0, hi: float = 7000.0, n: int = 4) -> float:
    spec, f = _spectrum(x, sr)
    df = f[1]

    def amp(fr):
        k = int(round(fr / df))
        return float(np.max(spec[max(1, k - 2):k + 3]))
    a_hi = amp(hi)
    side = sum(amp(hi + s * k * lo) ** 2 for k in range(1, n + 1) for s in (-1, 1))
    return 100.0 * math.sqrt(side) / max(a_hi, 1e-12)


def corr(l, r) -> float:
    l = np.asarray(l, np.float64)
    r = np.asarray(r, np.float64)
    if np.std(l) < 1e-12 or np.std(r) < 1e-12:
        return float("nan")
    return float(np.corrcoef(l, r)[0, 1])


def hf_energy_db(x, sr: int, fc: float) -> float:
    x = np.asarray(x, np.float64)
    p = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2
    f = np.fft.rfftfreq(len(x), 1.0 / sr)
    tot = float(p.sum())
    hi = float(p[f >= fc].sum())
    return 10 * math.log10(max(hi, 1e-30) / max(tot, 1e-30))


if __name__ == "__main__":
    import os
    import sys
    if any(a in ("-h", "--help") for a in sys.argv[1:]):
        print(__doc__ + "\n  python3 dspmetrics.py [--selftest]   (a library; running it runs its self-test)")
        sys.exit(0)
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from auditlib import SelfTest
    with SelfTest("dspmetrics") as t:
        sr = 48000
        tt = np.arange(sr // 2) / sr
        x = np.sin(2 * np.pi * 261.6256 * tt) + 0.3 * np.sin(2 * np.pi * 523.25 * tt)
        t.check(abs(cents(yin_f0(x, sr), 261.6256)) < 0.5, f"YIN C4 within 0.5 cent ({cents(yin_f0(x, sr), 261.6256):.3f})")
        t.check(abs(cents(yin_f0(np.sin(2 * np.pi * 41.2 * np.arange(sr) / sr), sr), 41.2)) < 1, "YIN E1")
        h = harmonic_levels(np.tanh(3 * np.sin(2 * np.pi * 100 * tt)), sr, 100, 5)
        t.check(h[2] > h[1] + 20, "tanh: H3 ≫ H2")
        saw = sum(np.sin(2 * np.pi * k * 3100 * tt) / k for k in range(1, 30))  # aliases above Nyquist fold back (off the harmonics: 48k is no multiple of 3.1k)
        t.check(off_harmonic_dbc(saw, sr, 3100) > -40, "folded partials count as off-harmonic")
        t.check(off_harmonic_dbc(np.sin(2 * np.pi * 3000 * tt), sr, 3000) < -80, "clean sine has no off-harmonic energy")
        rng = np.random.default_rng(1)
        d = rng.standard_normal(sr)
        _, m, _ = freq_response(d, 0.5 * d, sr)
        t.check(np.max(np.abs(m + 6.0206)) < 0.01, "flat −6 dB response")
        sig = 0.8 * np.sin(2 * np.pi * 60 * tt) + 0.2 * np.sin(2 * np.pi * 7000 * tt)
        t.check(smpte_imd_pct(sig, sr) < 0.1 and smpte_imd_pct(np.tanh(2 * sig), sr) > 1, "SMPTE IMD clean vs driven")
