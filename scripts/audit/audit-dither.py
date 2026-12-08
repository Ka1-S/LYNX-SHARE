#!/usr/bin/env python3
"""audit-dither.py: dither / requantisation of an export, measured on files and on a model of LYNX's core/Dither.h
(audit 0.1.35, protocol E §4 "Dither", round 190wu).

    audit-dither.py measure <file.wav> [--sine 1000] [--from S --to S] [--silence-from S --silence-to S] [--name CASE]
    audit-dither.py model [--bits 16] [--mode shaped|tpdf|none] [--level -80,-90] [--rate 44100] [--seconds 4] [--name CASE]
    audit-dither.py --selftest

``measure`` reads an integer-PCM file (16 / 24 bit; FL's `/R` renders, a LYNX 16-bit export) and reports for the window
[from, to): whether the values sit on the bit grid, the RMS of (x − the fitted sine) = the requantisation error, its
spectrum in octave bands against the two theories (flat TPDF ±1 LSB: RMS = LSB / 2 = −96.3 dBFS at 16 bits; plain
rounding: LSB / √12 = −101.1 dBFS; the 2nd-order shaped TPDF of core/Dither.h: × (1 − z⁻¹)², +7.8 dB in total), the
error's distribution (kurtosis: TPDF ±1 LSB + rounding = three uniforms ≈ 2.6, rounding alone 1.8), the harmonics of the sine (truncation
distortion: H2–H9 above the error floor) and, with --silence-*, whether digital silence stays exactly zero.

``model`` runs a line-by-line transliteration of LYNX's ``lynx::Dither`` (float32 arithmetic, xorshift32 seed 0x9E3779B9,
std::round half away from zero, the writer bias and JUCE's (2³¹ − 1)·x → int32 → >> (32 − bits) conversion) on a 1 kHz
sine at each --level (dBFS peak) plus a silent second, writes nothing, and reports the same numbers. It is a model, not
the binary: the export route of the 0.1.34 LYNX (`--export`) writes 24-bit WAV only, so a 16-bit dithered LYNX file
needs the Export window; the card says so.

Score (E.md §4, dimension 2): error floor within ±0.5 dB of the theory of the chosen mode and no harmonic above the
floor → 10; ±1 → 8; ±2 → 6; audible distortion (harmonics ≥ 10 dB over the floor) → 4.
Output: <root>/evidence/<D>/<ID>/dither-<CASE>.json.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as A  # noqa: E402

import numpy as np  # noqa: E402

F = np.float32


class LynxDither:
    """Transliteration of src/core/Dither.h (round 160 form)."""

    def __init__(self, bits=16, shaping=True):
        self.scale = F(1 << (bits - 1))
        self.shaping = shaping
        self.bias = F(0.5) / self.scale
        self.e1 = [F(0), F(0)]
        self.e2 = [F(0), F(0)]
        self.state = 0x9E3779B9

    def random(self):
        s = self.state
        s ^= (s << 13) & 0xFFFFFFFF
        s ^= s >> 17
        s ^= (s << 5) & 0xFFFFFFFF
        self.state = s
        return F(s >> 8) * F(1.0 / 16777216.0)

    def process(self, x, ch=0):
        out = np.empty(len(x), np.float32)
        e1, e2 = self.e1[ch & 1], self.e2[ch & 1]
        sc = self.scale
        top = F(1) - F(1) / sc
        two = F(2)
        for i, v in enumerate(np.asarray(x, np.float32)):
            shaped = v - (two * e1 - e2) if self.shaping else v
            r1 = self.random()
            r2 = self.random()
            tpdf = (r1 - r2) / sc
            y = (shaped + tpdf) * sc
            y = F(math.copysign(math.floor(abs(float(y)) + 0.5), float(y)))  # std::round: half away from zero
            q = y / sc
            q = top if q > top else (F(-1) if q < F(-1) else q)
            e2 = e1
            e1 = q - shaped
            out[i] = q + self.bias
        self.e1[ch & 1], self.e2[ch & 1] = e1, e2
        return out


def juce_write(x, bits):
    """JUCE's float → int conversion: int32 = round((2³¹ − 1)·x) (clamped), then the low (32 − bits) bits dropped."""
    x = np.asarray(x, np.float64)
    i32 = np.where(x >= 1.0, 2147483647, np.floor(2147483647.0 * x + 0.5)).astype(np.int64)
    i32 = np.clip(i32, -2147483648, 2147483647)
    return (i32 >> (32 - bits)).astype(np.int64)


def theory(bits, mode):
    lsb = 2.0 ** (1 - bits)
    if mode == "none":
        return 20 * math.log10(lsb / math.sqrt(12))
    flat = 20 * math.log10(lsb / 2)
    return flat + (10 * math.log10(6) if mode == "shaped" else 0.0)


def band_theory(bits, mode, lo, hi, rate):
    """Error power (dBFS) in [lo, hi) Hz of the mode's theory (white, or × |1 − e^-jw|^4 shaped)."""
    lsb = 2.0 ** (1 - bits)
    var = lsb * lsb / (12.0 if mode == "none" else 4.0)
    f = np.linspace(lo, hi, 2000)
    w = 2 * np.pi * f / rate
    g = (2 - 2 * np.cos(w)) ** 2 if mode == "shaped" else np.ones_like(w)
    p = var * np.trapezoid(g, f) / (rate / 2)
    return 10 * math.log10(p)


def analyse(ints, bits, rate, sine_hz, a, b, mode_guess=None):
    q = np.asarray(ints[a:b], np.float64) * 2.0 ** (1 - bits)
    n = len(q)
    t = np.arange(a, b) / rate
    M = np.stack([np.sin(2 * np.pi * sine_hz * t), np.cos(2 * np.pi * sine_hz * t), np.ones(n)], 1)
    coef, *_ = np.linalg.lstsq(M, q, rcond=None)
    fit = M @ coef
    amp = float(math.hypot(coef[0], coef[1]))
    err = q - fit
    rms = float(np.sqrt(np.mean(err ** 2)))
    k = float(np.mean(err ** 4) / max(np.mean(err ** 2) ** 2, 1e-300))
    N = 1 << int(math.floor(math.log2(n)))
    seg = q[:N]
    w = np.hanning(N)
    X = np.abs(np.fft.rfft(seg * w)) ** 2 / (np.sum(w ** 2) * rate / 2)  # power density (FS² / Hz, one-sided)
    f = np.fft.rfftfreq(N, 1 / rate)
    df = rate / N
    harm = {}
    E = np.abs(np.fft.rfft(err[:N] * w)) ** 2 / (np.sum(w ** 2) * rate / 2)
    for h in range(1, 10):
        fh = h * sine_hz
        if fh >= rate / 2:
            break
        m = np.abs(f - fh) <= 3 * df
        p = X[m].sum() * df
        floor = np.mean(E[(np.abs(f - fh) > 10 * df) & (np.abs(f - fh) < 300)]) * m.sum() * df
        harm[f"H{h}"] = dict(dbfs=10 * math.log10(p + 1e-300), over_floor_db=10 * math.log10((p + 1e-300) / (floor + 1e-300)))
    bands = []
    for lo, hi in ((20, 1000), (1000, 4000), (4000, 10000), (10000, rate / 2 - 100)):
        m = (f >= lo) & (f < hi) & (np.abs(f - sine_hz) > 10 * df)
        p = E[m].sum() * df * (hi - lo) / max(m.sum() * df, 1e-9)
        bands.append(dict(lo=lo, hi=round(hi), dbfs=10 * math.log10(p + 1e-300)))
    on_grid = bool(np.all(np.asarray(ints[a:b]) == np.round(ints[a:b])))
    return dict(sine_peak_dbfs=20 * math.log10(amp + 1e-300), error_rms_dbfs=20 * math.log10(rms + 1e-300), kurtosis=k,
                harmonics=harm, bands=bands, on_grid=on_grid, max_harmonic_over_floor_db=max(
                    (v["over_floor_db"] for k2, v in harm.items() if k2 != "H1"), default=0.0))


def read_int(path):
    """Integer samples of channel 0 and the bit depth (PCM 16 / 24)."""
    raw = open(path, "rb").read()
    i = raw.find(b"fmt ")
    fmt, ch, rate, _, _, bits = __import__("struct").unpack("<HHIIHH", raw[i + 8:i + 24])
    x, r = A.read_wav(path)
    x = np.asarray(x, np.float64)
    x = x[:, 0] if x.ndim > 1 else x
    return np.round(x * 2.0 ** (bits - 1)).astype(np.int64), r, bits


def out_path(args, name):
    return A.evidence_dir(args.item, Path(args.root) if args.root else None) / f"dither-{name}.json"


def measure_cmd(args):
    ints, rate, bits = read_int(args.file)
    a = int(args.from_s * rate)
    b = int(args.to_s * rate) if args.to_s else len(ints)
    res = dict(file=args.file, bits=bits, rate=rate, window=[a, b], **analyse(ints, bits, rate, args.sine, a, b))
    if args.silence_from is not None:
        s = ints[int(args.silence_from * rate):int(args.silence_to * rate)]
        res["silence"] = dict(samples=len(s), nonzero=int(np.count_nonzero(s)), max_abs_lsb=int(np.abs(s).max()) if len(s) else 0)
    res["theory_dbfs"] = {m: theory(bits, m) for m in ("none", "tpdf", "shaped")}
    p = out_path(args, args.name)
    A.write_json(p, res)
    print(f"wrote {p}")
    print(json.dumps({k: (round(v, 3) if isinstance(v, float) else v) for k, v in res.items() if k not in ("harmonics", "bands")}))
    print("  harmonics over floor:", {k: round(v["over_floor_db"], 1) for k, v in res["harmonics"].items()})
    return 0


def model_cmd(args):
    rate, bits = args.rate, args.bits
    out = dict(model="core/Dither.h transliteration", bits=bits, mode=args.mode, rate=rate, cases=[])
    for lv in [float(v) for v in str(args.level).split(",")]:
        n = int(args.seconds * rate)
        t = np.arange(n) / rate
        x = (10 ** (lv / 20) * np.sin(2 * np.pi * 1000 * t)).astype(np.float32)
        x = np.concatenate([x, np.zeros(rate, np.float32)])
        if args.mode == "none":
            ints = juce_write(x, bits)
        else:
            d = LynxDither(bits, args.mode == "shaped")
            ints = juce_write(d.process(x), bits)
        c = dict(level_dbfs=lv, **analyse(ints, bits, rate, 1000.0, int(0.05 * rate), n))
        s = ints[n:]
        c["silence"] = dict(samples=len(s), nonzero=int(np.count_nonzero(s)), max_abs_lsb=int(np.abs(s).max()))
        c["theory_error_rms_dbfs"] = theory(bits, args.mode)
        c["error_vs_theory_db"] = c["error_rms_dbfs"] - c["theory_error_rms_dbfs"]
        c["bands_theory"] = [dict(lo=bd["lo"], hi=bd["hi"], dbfs=band_theory(bits, args.mode, bd["lo"], bd["hi"], rate)) for bd in c["bands"]]
        c["band_dev_db"] = max(abs(x1["dbfs"] - x2["dbfs"]) for x1, x2 in zip(c["bands"], c["bands_theory"]))
        out["cases"].append(c)
        print(f"{args.mode} {bits} bit, sine {lv:.0f} dBFS: error {c['error_rms_dbfs']:.2f} dBFS (theory {c['theory_error_rms_dbfs']:.2f},"
              f" {c['error_vs_theory_db']:+.2f} dB), bands max dev {c['band_dev_db']:.2f} dB, kurtosis {c['kurtosis']:.2f},"
              f" worst harmonic over floor {c['max_harmonic_over_floor_db']:.1f} dB, silence nonzero {c['silence']['nonzero']}")
    p = out_path(args, args.name)
    A.write_json(p, out)
    print(f"wrote {p}")
    return 0


def selftest():
    fails = 0
    os.environ.setdefault("AUDIT_BUILD", "selftest")
    d = tempfile.mkdtemp(prefix="dither-st-")
    rate = 44100

    def chk(name, ok):
        nonlocal fails
        print(("PASS " if ok else "FAIL ") + name)
        fails += 0 if ok else 1
    # the transliteration: grid, the writer keeps every value, flat TPDF error ±1.5 LSB (tests/DialogsTests84.inc)
    x = (0.25 * np.sin(np.arange(4096) * 0.05)).astype(np.float32)
    dd = LynxDither(16, False)
    y = dd.process(x)
    e = np.max(np.abs(y.astype(np.float64) - float(dd.bias) - 0.25 * np.sin(np.arange(4096) * 0.05)))
    chk("flat TPDF within 1.5 LSB", e <= 1.5 / 32768)
    k = (y.astype(np.float64) - float(dd.bias)) * 32768
    chk("on the 16-bit grid", np.max(np.abs(k - np.round(k))) < 1e-3)
    chk("writer keeps the grid value", np.all(juce_write(y, 16) == np.round(k).astype(np.int64)))
    # theory numbers
    chk("theory tpdf 16 = -96.33", abs(theory(16, "tpdf") + 96.33) < 0.01)
    chk("theory none 16 = -101.11", abs(theory(16, "none") + 101.11) < 0.01)
    # a rounded file without dither: harmonics stand out; with flat TPDF they do not
    n = 2 * rate
    t = np.arange(n) / rate
    s = 10 ** (-88 / 20) * np.sin(2 * np.pi * 1000 * t)
    plain = np.round(s * 32768).astype(np.int64)
    r1 = analyse(plain, 16, rate, 1000.0, 0, n)
    chk("plain rounding of a -88 dBFS sine shows harmonics", r1["max_harmonic_over_floor_db"] > 10)
    rng = np.random.default_rng(3)
    dith = np.round(s * 32768 + rng.random(n) - rng.random(n)).astype(np.int64)
    r2 = analyse(dith, 16, rate, 1000.0, 0, n)
    chk("TPDF: error -96.3 dBFS +- 0.3", abs(r2["error_rms_dbfs"] + 96.33) < 0.3)
    chk("TPDF: no harmonic over the floor (< 6 dB)", r2["max_harmonic_over_floor_db"] < 6)
    # measure on a file
    p = os.path.join(d, "f.wav")
    A.write_wav(p, (dith / 32768.0).astype(np.float32), rate, bits=16)
    rc = measure_cmd(argparse.Namespace(file=p, sine=1000.0, from_s=0.0, to_s=None, silence_from=None, silence_to=None,
                                        name="st", item="E-dither", root=os.path.join(d, "root")))
    chk("measure runs", rc == 0)
    print("selftest:", "PASS" if fails == 0 else f"FAIL ({fails})")
    return 0 if fails == 0 else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["measure", "model"])
    ap.add_argument("file", nargs="?")
    ap.add_argument("--sine", type=float, default=1000.0)
    ap.add_argument("--from", dest="from_s", type=float, default=0.0)
    ap.add_argument("--to", dest="to_s", type=float)
    ap.add_argument("--silence-from", type=float)
    ap.add_argument("--silence-to", type=float)
    ap.add_argument("--bits", type=int, default=16)
    ap.add_argument("--mode", default="shaped", choices=["shaped", "tpdf", "none"])
    ap.add_argument("--level", default="-80,-90")
    ap.add_argument("--rate", type=int, default=44100)
    ap.add_argument("--seconds", type=float, default=4.0)
    ap.add_argument("--name", default="case")
    ap.add_argument("--item", default="E-dither")
    ap.add_argument("--root")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "measure":
        return measure_cmd(a)
    if a.cmd == "model":
        return model_cmd(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
