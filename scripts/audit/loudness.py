#!/usr/bin/env python3
"""loudness.py: ITU-R BS.1770-4 loudness, EBU Tech 3342 loudness range and true peak in pure numpy (round 190wi).

The one implementation the 0.1.35 audit uses for loudness (audit-smart.py's Analyse-sample metric, the Python cross-check
of tools/meterconformance, D-mastering's loudness target error):

* K-weighting: the BS.1770 pre-filter (high shelf, +4 dB above ~1.7 kHz) and RLB high-pass (~38 Hz), designed for any
  sample rate from their analog prototypes (the same formulas as libebur128; at 48 kHz the coefficients equal the
  standard's table to 1e-8), applied by FFT convolution with the filter's impulse response (1 s, error < 1e-12);
* integrated loudness: 400 ms blocks, 75 % overlap, absolute gate −70 LKFS, relative gate −10 LU;
* momentary (400 ms) and short-term (3 s) loudness every 100 ms, their maxima;
* loudness range (EBU Tech 3342): short-term values, absolute gate −70, relative gate −20 LU, 95th − 10th percentile;
* true peak (BS.1770-4 annex 2): 4× oversampling with a 192-tap windowed-sinc interpolator (below 96 kHz; 2× at 96 kHz,
  none above), max |x| in dBTP;
* channel weights: 1.0 for L / R / C (mono and stereo files), 1.41 for surround channels 4 and 5 of a 5.0 / 5.1 file
  (channel 3, LFE, excluded).

    python3 loudness.py <file.wav> [...]          one JSON line per file: I, LRA, TP, M_max, S_max, sample peak
    python3 loudness.py --gen-ebu <folder>        writes the generated EBU Tech 3341 cases 1–5 and Tech 3342 cases 1–4
                                                  (1 kHz stereo sines; expected values in <folder>/expected.json)
    python3 loudness.py --selftest

Limits: EBU 3341 cases that need the EBU's own files (authentic programme, 5.1 sets, true-peak sets 15–23) are not
generated; fetch them with audit-datasets.sh (set ebu-loudness) and run this tool on them.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402

import auditlib  # noqa: E402


# ---------------------------------------------------------------------------------------------------------- filters
def k_weighting_coeffs(rate: int):
    """((b1, a1), (b2, a2)): the pre-filter and the RLB high-pass at ``rate`` (libebur128's analog-prototype design)."""
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / rate)
    vh = 10.0 ** (g / 20.0)
    vb = vh ** 0.4996667741545416
    a0 = 1.0 + k / q + k * k
    b1 = np.array([(vh + vb * k / q + k * k) / a0, 2.0 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0])
    a1 = np.array([1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0])
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / rate)
    a0 = 1.0 + k / q + k * k
    b2 = np.array([1.0, -2.0, 1.0])
    a2 = np.array([1.0, 2.0 * (k * k - 1.0) / a0, (1.0 - k / q + k * k) / a0])
    return (b1, a1), (b2, a2)


def biquad_impulse(b, a, n: int):
    """The first ``n`` samples of a biquad's impulse response (direct form I, a short Python loop run once)."""
    h = np.zeros(n)
    x1 = x2 = y1 = y2 = 0.0
    for i in range(n):
        x0 = 1.0 if i == 0 else 0.0
        y0 = b[0] * x0 + b[1] * x1 + b[2] * x2 - a[1] * y1 - a[2] * y2
        h[i] = y0
        x2, x1, y2, y1 = x1, x0, y1, y0
    return h


_KCACHE: dict = {}


def k_impulse(rate: int):
    if rate not in _KCACHE:
        (b1, a1), (b2, a2) = k_weighting_coeffs(rate)
        n = int(rate)  # 1 s: both filters have decayed below 1e-12 well before
        h1, h2 = biquad_impulse(b1, a1, n), biquad_impulse(b2, a2, n)
        _KCACHE[rate] = fftconvolve(h1, h2)[:n]
    return _KCACHE[rate]


def fftconvolve(x, h, block: int = 1 << 18):
    """Linear convolution (len(x) + len(h) − 1 samples) by overlap-add FFT blocks (memory stays bounded)."""
    x = np.asarray(x, np.float64)
    h = np.asarray(h, np.float64)
    m = len(h)
    if len(x) == 0:
        return np.zeros(0)
    nfft = 1 << int(math.ceil(math.log2(block + m - 1)))
    hf = np.fft.rfft(h, nfft)
    out = np.zeros(len(x) + m - 1)
    for s in range(0, len(x), block):
        seg = x[s:s + block]
        y = np.fft.irfft(np.fft.rfft(seg, nfft) * hf, nfft)[:len(seg) + m - 1]
        out[s:s + len(y)] += y
    return out


def k_weight(x, rate: int):
    """K-weighted copy of ``x`` ([n] or [n, ch]), same length."""
    x = np.asarray(x, np.float64)
    h = k_impulse(rate)
    if x.ndim == 1:
        return fftconvolve(x, h)[:len(x)]
    return np.stack([fftconvolve(x[:, c], h)[:len(x)] for c in range(x.shape[1])], axis=1)


def channel_weights(nch: int):
    if nch >= 5:
        w = [1.0, 1.0, 1.0, 0.0, 1.41, 1.41] if nch >= 6 else [1.0, 1.0, 1.0, 1.41, 1.41]
        return np.array(w[:nch] + [1.0] * (nch - len(w)))
    return np.ones(nch)


# ---------------------------------------------------------------------------------------------------------- measures
def _block_powers(y, rate: int, window_s: float, hop_s: float = 0.1):
    """Weighted channel-summed mean square of every ``window_s`` window, hopping ``hop_s`` (cumulative sums)."""
    if y.ndim == 1:
        y = y[:, None]
    w = channel_weights(y.shape[1])
    p = (y * y) @ w
    n = int(round(window_s * rate))
    hop = int(round(hop_s * rate))
    if len(p) < n:
        return np.zeros(0)
    c = np.concatenate([[0.0], np.cumsum(p)])
    starts = np.arange(0, len(p) - n + 1, hop)
    return (c[starts + n] - c[starts]) / n


def _lufs(power):
    return -0.691 + 10.0 * np.log10(np.maximum(power, 1e-30))


def integrated(x, rate: int, y=None) -> float:
    y = k_weight(x, rate) if y is None else y
    z = _block_powers(y, rate, 0.4, 0.1)
    if z.size == 0:
        return float("-inf")
    l = _lufs(z)
    z1 = z[l > -70.0]
    if z1.size == 0:
        return float("-inf")
    rel = _lufs(np.mean(z1)) - 10.0
    z2 = z[(l > -70.0) & (l > rel)]
    return float(_lufs(np.mean(z2))) if z2.size else float("-inf")


def momentary(x, rate: int, y=None):
    y = k_weight(x, rate) if y is None else y
    return _lufs(_block_powers(y, rate, 0.4, 0.1))


def short_term(x, rate: int, y=None):
    y = k_weight(x, rate) if y is None else y
    return _lufs(_block_powers(y, rate, 3.0, 0.1))


def loudness_range(x, rate: int, y=None) -> float:
    """EBU Tech 3342: short-term loudness (3 s windows), gates −70 LUFS absolute and −20 LU relative, 95th − 10th
    percentile (linear interpolation between ranks, as libebur128's histogram-free mode)."""
    y = k_weight(x, rate) if y is None else y
    z = _block_powers(y, rate, 3.0, 0.1)
    if z.size == 0:
        return 0.0
    l = _lufs(z)
    keep = z[l > -70.0]
    if keep.size == 0:
        return 0.0
    rel = _lufs(np.mean(keep)) - 20.0
    s = np.sort(_lufs(keep[_lufs(keep) > rel]))
    if s.size == 0:
        return 0.0
    return float(np.percentile(s, 95) - np.percentile(s, 10))


_TPCACHE: dict = {}


def _interp_filter(factor: int, taps_per_phase: int = 48):
    key = (factor, taps_per_phase)
    if key not in _TPCACHE:
        n = factor * taps_per_phase
        t = (np.arange(n) - (n - 1) / 2.0) / factor
        h = np.sinc(t) * np.blackman(n)  # cut-off at the original Nyquist
        h *= factor / h.sum()
        _TPCACHE[key] = h
    return _TPCACHE[key]


def true_peak_db(x, rate: int) -> float:
    """BS.1770-4 annex 2 true peak in dBTP (4× below 96 kHz, 2× at 96 kHz, sample peak above)."""
    x = np.asarray(x, np.float64)
    if x.ndim == 1:
        x = x[:, None]
    factor = 4 if rate < 96000 else 2 if rate < 192000 else 1
    if factor == 1:
        return auditlib.db(np.max(np.abs(x)) if x.size else 0.0)
    h = _interp_filter(factor)
    peak = 0.0
    for c in range(x.shape[1]):
        up = np.zeros(len(x) * factor)
        up[::factor] = x[:, c]
        y = fftconvolve(up, h)
        peak = max(peak, float(np.max(np.abs(y))) if y.size else 0.0)
    return auditlib.db(peak)


def measure(x, rate: int) -> dict:
    """Every number at once: I (LUFS), LRA (LU), TP (dBTP), M_max / S_max (LUFS), peak (dBFS), length_s."""
    x = np.asarray(x, np.float64)
    y = k_weight(x, rate)
    m = momentary(x, rate, y)
    s = short_term(x, rate, y)
    return {"I": integrated(x, rate, y), "LRA": loudness_range(x, rate, y), "TP": true_peak_db(x, rate),
            "M_max": float(m.max()) if m.size else float("-inf"), "S_max": float(s.max()) if s.size else float("-inf"),
            "peak": auditlib.db(float(np.max(np.abs(x))) if x.size else 0.0), "length_s": len(x) / rate, "rate": rate}


def measure_file(path) -> dict:
    x, rate = auditlib.read_wav(path)
    r = measure(x, rate)
    r["file"] = str(path)
    return r


# ---------------------------------------------------------------------------------------------------------- EBU cases
def _tone(levels_seconds, rate=48000, freq=1000.0):
    """Stereo 1 kHz sine: a list of (dBFS peak level per channel, seconds) segments, phase continuous."""
    parts, n0 = [], 0
    for lev, sec in levels_seconds:
        n = int(round(sec * rate))
        t = (np.arange(n) + n0) / rate
        parts.append(10 ** (lev / 20.0) * np.sin(2 * math.pi * freq * t))
        n0 += n
    s = np.concatenate(parts)
    return np.stack([s, s], axis=1)


# (name, segments, metric, expected, tolerance) — EBU Tech 3341 v4 table 1 cases 1–5, Tech 3342 v4 cases 1–4
EBU_CASES = [
    ("3341-1", [(-23.0, 20.0)], "I", -23.0, 0.1),
    ("3341-2", [(-33.0, 20.0)], "I", -33.0, 0.1),
    ("3341-3", [(-36.0, 10.0), (-23.0, 60.0), (-36.0, 10.0)], "I", -23.0, 0.1),
    ("3341-4", [(-72.0, 10.0), (-36.0, 10.0), (-23.0, 60.0), (-36.0, 10.0), (-72.0, 10.0)], "I", -23.0, 0.1),
    ("3341-5", [(-26.0, 20.0), (-20.0, 20.1), (-26.0, 20.0)], "I", -23.0, 0.1),
    ("3342-1", [(-20.0, 20.0), (-30.0, 20.0)], "LRA", 10.0, 1.0),
    ("3342-2", [(-20.0, 20.0), (-15.0, 20.0)], "LRA", 5.0, 1.0),
    ("3342-3", [(-40.0, 20.0), (-20.0, 20.0)], "LRA", 20.0, 1.0),
    ("3342-4", [(-50.0, 20.0), (-35.0, 20.0), (-20.0, 20.0), (-35.0, 20.0), (-50.0, 20.0)], "LRA", 15.0, 1.0),
]


def gen_ebu(folder) -> list:
    os.makedirs(folder, exist_ok=True)
    expected = []
    for name, segs, metric, exp, tol in EBU_CASES:
        p = os.path.join(folder, f"ebu-{name}.wav")
        auditlib.write_wav(p, _tone(segs), 48000, 32)
        expected.append({"case": name, "file": os.path.basename(p), "metric": metric, "expected": exp, "tolerance": tol})
    auditlib.write_json(os.path.join(folder, "expected.json"), expected)
    return expected


# ---------------------------------------------------------------------------------------------------------- CLI
def selftest() -> None:
    with auditlib.SelfTest("loudness") as t:
        (b1, a1), (b2, a2) = k_weighting_coeffs(48000)
        # BS.1770-4 table 1 / 2 coefficients at 48 kHz
        t.check(np.allclose(b1, [1.53512485958697, -2.69169618940638, 1.19839281085285], atol=1e-8)
                and np.allclose(a1[1:], [-1.69065929318241, 0.73248077421585], atol=1e-8), "pre-filter = BS.1770 table 1")
        t.check(np.allclose(a2[1:], [-1.99004745483398, 0.99007225036621], atol=1e-8), "RLB = BS.1770 table 2")
        r1 = measure(_tone([(-23.0, 5.0)]), 48000)
        t.check(abs(r1["I"] + 23.0) <= 0.1, f"EBU 3341 case 1 (5 s): I {r1['I']:.3f} = -23.0 ± 0.1")
        r2 = measure(_tone([(-33.0, 5.0)]), 48000)
        t.check(abs(r2["I"] + 33.0) <= 0.1, f"EBU 3341 case 2 (5 s): I {r2['I']:.3f} = -33.0 ± 0.1")
        r44 = measure(_tone([(-23.0, 4.0)], 44100), 44100)
        t.check(abs(r44["I"] + 23.0) <= 0.1, f"44.1 kHz design: I {r44['I']:.3f}")
        r3 = integrated(_tone(EBU_CASES[2][1]), 48000)
        t.check(abs(r3 + 23.0) <= 0.1, f"relative gate (EBU 3341 case 3): {r3:.3f}")
        lra = loudness_range(_tone([(-20.0, 20.0), (-30.0, 20.0)]), 48000)
        t.check(abs(lra - 10.0) <= 1.0, f"EBU 3342 case 1: LRA {lra:.2f} = 10 ± 1")
        n = 48000
        ph = (np.arange(n) / 48000) * 2 * math.pi * 12000 + math.pi / 4
        s = 0.5 * np.sin(ph)
        tp = true_peak_db(np.stack([s, s], 1), 48000)
        sp = auditlib.db(np.max(np.abs(s)))
        t.check(abs(tp - auditlib.db(0.5)) < 0.3 and sp < auditlib.db(0.5) - 2.5,
                f"true peak of fs/4 at 45°: TP {tp:.2f} dBTP vs sample peak {sp:.2f}")
        exp = gen_ebu(t.tmp / "ebu")
        t.check(len(exp) == 9 and (t.tmp / "ebu" / "expected.json").exists(), "EBU case files written")
        r = measure_file(t.tmp / "ebu" / "ebu-3341-2.wav")
        t.check(abs(r["I"] + 33.0) <= 0.1, f"file round trip case 2: {r['I']:.3f}")


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*", help="WAV files to measure")
    ap.add_argument("--gen-ebu", metavar="FOLDER", help="write the generated EBU 3341 / 3342 cases and expected.json")
    ap.add_argument("--check-ebu", metavar="FOLDER", help="measure a --gen-ebu folder against expected.json (exit 1 on a miss)")
    ap.add_argument("--selftest", action="store_true", help="check the filters, gating, LRA and true peak on generated tones")
    a = ap.parse_args(argv)
    if a.selftest:
        selftest()
    if a.gen_ebu:
        for e in gen_ebu(a.gen_ebu):
            print(json.dumps(e))
    if a.check_ebu:
        bad = 0
        for e in json.load(open(os.path.join(a.check_ebu, "expected.json"))):
            r = measure_file(os.path.join(a.check_ebu, e["file"]))
            err = r[e["metric"]] - e["expected"]
            ok = abs(err) <= e["tolerance"]
            bad += not ok
            print(json.dumps({"case": e["case"], "metric": e["metric"], "expected": e["expected"],
                              "measured": round(r[e["metric"]], 3), "error": round(err, 3), "pass": ok}))
        return 1 if bad else 0
    for f in a.files:
        print(json.dumps({k: (round(v, 3) if isinstance(v, float) else v) for k, v in measure_file(f).items()}))
    if not (a.files or a.gen_ebu or a.check_ebu):
        ap.print_help()
    return 0


if __name__ == "__main__":
    sys.exit(main())
