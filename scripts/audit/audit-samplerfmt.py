#!/usr/bin/env python3
"""audit-samplerfmt.py: sampler instrument formats (SF2 / SF3 now; SFZ / GIG / NKI structure) against FluidSynth (audit 0.1.35 W5,
round 190ww, G-samplerFormats).

LYNX has no headless route for its SFZ / GIG / NKI / DirectWave importers (they run from the UI: ui/SamplerImportUi,
msimport::importFile) and none that dumps zones; what runs headless is the LYNX Soundfont channel (InstrumentKind
soundfont: the .sf2 path in the channel's `sample`, bank / program in modelParams, core/SoundFont.h). So:

    audit-samplerfmt.py inventory <font.sf2> [--json out]        # presets / instruments / samples of the font (own RIFF parse)
    audit-samplerfmt.py render <font.sf2> <dir> [--programs 0,24,...] [--drums]
        # per program: a .lynx project (one Soundfont channel, reverb / chorus 0, notes 48 / 60 / 72 at velocity 100, 1 s each)
        # exported by `LYNX --export` and the same notes rendered by FluidSynth (-R 0 -C 0, gain 1); per note: pitch (Hz,
        # cents vs the reference), level (dB, relative to the program's mean so the two synths' overall gains cancel),
        # envelope correlation (RMS, 10 ms frames), log-spectral distance (dB, first 0.5 s) -> <dir>/sf2-render.jsonl
    audit-samplerfmt.py summary <dir> [--json out]
    audit-samplerfmt.py --selftest

Environment: LYNX_APP / LYNX_RUN as audit-codecs.py; FLUIDSYNTH (default ~/opt/fluid190ww/root/usr/bin/fluidsynth with its
LD_LIBRARY_PATH set by the caller or FLUID_LD). numpy + the standard library only.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import importlib.util as _u  # noqa: E402

_spec = _u.spec_from_file_location("audit_codecs", HERE / "audit-codecs.py")
codecs = _u.module_from_spec(_spec)
_spec.loader.exec_module(codecs)

FLUID = os.environ.get("FLUIDSYNTH", str(Path.home() / "opt/fluid190ww/root/usr/bin/fluidsynth"))
FLUID_LD = os.environ.get("FLUID_LD", ":".join([str(Path.home() / "opt/fluid190ww/root/usr/lib/x86_64-linux-gnu"),
                                                str(Path.home() / "opt/fluid190ww/root/usr/lib/x86_64-linux-gnu/pulseaudio"),
                                                "/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu",
                                                "/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu"]))
NOTES = [48, 60, 72]
DRUM_NOTES = [36, 38, 42]
VEL = 100
NOTE_S, GAP_S, BPM, PPQ, RATE = 1.0, 1.0, 120.0, 960, 44100


# ------------------------------------------------------------------------------------------------ SF2 structure
def sf2_inventory(path: Path) -> dict:
    b = path.read_bytes()
    if b[:4] != b"RIFF" or b[8:12] != b"sfbk":
        return dict(ok=False, error="not RIFF sfbk")
    out = dict(ok=True, bytes=len(b))
    i = 12
    while i + 8 <= len(b):
        cid, ln = b[i:i + 4], struct.unpack("<I", b[i + 4:i + 8])[0]
        if cid == b"LIST":
            kind = b[i + 8:i + 12]
            j, end = i + 12, i + 8 + ln
            while j + 8 <= end:
                sid, sl = b[j:j + 4], struct.unpack("<I", b[j + 4:j + 8])[0]
                body = b[j + 8:j + 8 + sl]
                if sid == b"phdr":
                    recs = [body[k:k + 38] for k in range(0, len(body), 38)][:-1]
                    out["presets"] = [dict(name=r[:20].split(b"\0")[0].decode("latin1"), program=struct.unpack("<H", r[20:22])[0],
                                           bank=struct.unpack("<H", r[22:24])[0]) for r in recs]
                elif sid == b"inst":
                    out["instruments"] = len(body) // 22 - 1
                elif sid == b"shdr":
                    out["samples"] = len(body) // 46 - 1
                elif sid == b"smpl":
                    out["smpl_bytes"] = sl
                elif sid == b"ifil":
                    out["version"] = "%d.%d" % struct.unpack("<HH", body[:4])
                j += 8 + sl + (sl & 1)
        i += 8 + ln + (ln & 1)
    return out


# ------------------------------------------------------------------------------------------------ renders
def midi_file(path: Path, program: int, notes: list[int], drums: bool) -> None:
    """Type-0 MIDI: program change, notes NOTE_S long with GAP_S between (480 PPQ, 120 BPM)."""
    ch = 9 if drums else 0
    ev = bytearray()
    ev += b"\x00\xff\x51\x03" + (500000).to_bytes(3, "big")
    ev += bytes([0x00, 0xC0 | ch, program & 0x7F])

    def vlq(n):
        s = [n & 0x7F]
        n >>= 7
        while n:
            s.append(0x80 | (n & 0x7F))
            n >>= 7
        return bytes(reversed(s))
    t_on, t_gap = int(NOTE_S * 960), int(GAP_S * 960)
    first = True
    for n in notes:
        ev += vlq(0 if first else t_gap) + bytes([0x90 | ch, n, VEL])
        ev += vlq(t_on) + bytes([0x80 | ch, n, 0])
        first = False
    ev += vlq(t_gap) + b"\xff\x2f\x00"
    path.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, 480) + b"MTrk" + struct.pack(">I", len(ev)) + bytes(ev))


def lynx_project(path: Path, font: Path, bank: int, program: int, notes: list[int]) -> Path:
    params = [bank, program, 0, 1, 1, -1, 0, 1, 1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 1, 0, 0, 64, 1, 0, 0, 0, 0]
    step = int((NOTE_S + GAP_S) * BPM / 60 * PPQ)
    ln = int(NOTE_S * BPM / 60 * PPQ)
    pat = [[k * step, ln, 0, n, VEL / 127.0] for k, n in enumerate(notes)]
    total = step * len(notes) + PPQ * 4
    p = {"format": "lynx-project", "version": 1, "savedBy": "0.1.34", "bpm": BPM, "beatsPerBar": 4, "currentPattern": 0,
         "channels": [{"name": "sf", "instrument": "soundfont", "volume": codecs.UNITY_VOLUME, "pan": 0.0, "muted": False,
                       "sample": str(font), "mixer": 1, "modelParams": " ".join(str(x) for x in params)}],
         "patterns": [{"name": "P", "notes": pat}], "automations": [], "playlist": [[0, 0, 0, total, 0, 0, -1]],
         "mixer": [{"name": "Master", "volume": 0.800000011920929, "pan": 0.0, "muted": False, "solo": False, "effects": []},
                   {"name": "Insert 1", "volume": 0.800000011920929, "pan": 0.0, "muted": False, "solo": False, "effects": []}],
         "mode": "song"}
    path.write_text(json.dumps(p))
    return path


def f0_of(x: np.ndarray, rate: int, lo: float = 25.0, hi: float = 2500.0) -> float:
    """Fundamental by autocorrelation (parabolic peak), on 0.1–0.4 s of the note."""
    seg = x[int(0.1 * rate): int(0.4 * rate)]
    if len(seg) < 1000 or np.sqrt((seg ** 2).mean()) < 1e-5:
        return float("nan")
    seg = seg - seg.mean()
    n = 1 << int(math.ceil(math.log2(2 * len(seg))))
    ac = np.fft.irfft(np.abs(np.fft.rfft(seg, n)) ** 2, n)[: len(seg)]
    a, b = int(rate / hi), int(rate / lo)
    k = a + int(np.argmax(ac[a:b]))
    if 0 < k < len(ac) - 1:
        y0, y1, y2 = ac[k - 1], ac[k], ac[k + 1]
        d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2) if (y0 - 2 * y1 + y2) != 0 else 0.0
        return rate / (k + d)
    return rate / k


def note_metrics(a: np.ndarray, b: np.ndarray, rate: int) -> dict:
    """a = LYNX, b = reference (mono, aligned at the note's start, 2 s window: note + release)."""
    fa, fb = f0_of(a, rate), f0_of(b, rate)
    cents = 1200 * math.log2(fa / fb) if fa > 0 and fb > 0 and math.isfinite(fa) and math.isfinite(fb) else float("nan")
    fr = int(0.01 * rate)
    ea = np.sqrt(np.add.reduceat(a ** 2, np.arange(0, len(a) - fr, fr)) / fr + 1e-20)
    eb = np.sqrt(np.add.reduceat(b ** 2, np.arange(0, len(b) - fr, fr)) / fr + 1e-20)
    m = min(len(ea), len(eb))
    la, lb = 20 * np.log10(ea[:m]), 20 * np.log10(eb[:m])
    keep = (lb > lb.max() - 60) | (la > la.max() - 60)
    corr = float(np.corrcoef(la[keep], lb[keep])[0, 1]) if keep.sum() > 3 else float("nan")
    n = int(0.5 * rate) // 4096 * 4096
    w = np.hanning(4096)

    def spec(x):
        f = np.abs(np.fft.rfft(x[:n].reshape(-1, 4096) * w, axis=1)).mean(0)
        return 20 * np.log10(f / (f.max() + 1e-20) + 1e-6)
    sa, sb = spec(a), spec(b)
    band = (np.fft.rfftfreq(4096, 1 / rate) < 12000) & (sb > -60)
    lsd = float(np.sqrt(np.mean((sa[band] - sb[band]) ** 2))) if band.any() else float("nan")
    rms = lambda x: 20 * math.log10(math.sqrt(float((x[: int(0.5 * rate)] ** 2).mean())) + 1e-12)
    return dict(f0_lynx=round(fa, 2), f0_ref=round(fb, 2), cents=round(cents, 1), env_corr=round(corr, 3), lsd_db=round(lsd, 2),
                rms_lynx_db=round(rms(a), 2), rms_ref_db=round(rms(b), 2))


def onset(x: np.ndarray, start: int, rate: int) -> int:
    seg = np.abs(x[max(0, start - int(0.05 * rate)): start + int(0.3 * rate)])
    thr = max(seg.max() * 0.02, 1e-5)
    idx = np.nonzero(seg > thr)[0]
    return max(0, start - int(0.05 * rate)) + (int(idx[0]) if len(idx) else 0)


def cmd_render(a) -> int:
    font, d = Path(a.font).resolve(), Path(a.dir)
    d.mkdir(parents=True, exist_ok=True)
    progs = [int(p) for p in a.programs.split(",")]
    jobs = [(0, p, NOTES) for p in progs] + ([(128, 0, DRUM_NOTES)] if a.drums else [])
    log = d / "sf2-render.jsonl"
    done = {(r["bank"], r["program"]) for r in map(json.loads, log.read_text().splitlines())} if log.exists() and not a.force else set()
    env = dict(os.environ, LD_LIBRARY_PATH=FLUID_LD)
    for bank, prog, notes in jobs:
        if (bank, prog) in done:
            continue
        codecs.qw()
        tag = f"b{bank}p{prog}"
        mid, ref, proj, out = d / f"{tag}.mid", d / f"{tag}-fluid.wav", d / f"{tag}.lynx", d / f"{tag}-lynx.wav"
        midi_file(mid, prog, notes, bank == 128)
        t0 = time.process_time()
        r = subprocess.run([FLUID, "-ni", "-q", "-R", "0", "-C", "0", "-g", "1.0", "-r", str(RATE), "-F", str(ref), "-o", "synth.reverb.active=0",
                            "-o", "synth.chorus.active=0", str(font), str(mid)], capture_output=True, text=True, env=env, timeout=120)
        row = dict(bank=bank, program=prog, fluid_rc=r.returncode)
        lynx_project(proj, font, bank, prog, notes)
        rr = codecs.run_app(f"sf-{tag}", ["--export", str(proj), str(out), "--rate", str(RATE), "--no-warmup"])
        txt = Path(str(out) + ".txt")
        row.update(app_rc=rr["rc"], wall_s=rr["wall_s"], rss_kb=rr["rss_kb"], app_result=(txt.read_text().strip().splitlines()[-1] if txt.exists() else "")[:200])
        if out.exists() and ref.exists():
            y, _ = codecs.ffdecode(out)
            z, _ = codecs.ffdecode(ref)
            y, z = y[:, :2].mean(1), z[:, :2].mean(1)
            notes_m = []
            step = int((NOTE_S + GAP_S) * RATE)
            for k, n in enumerate(notes):
                oy, oz = onset(y, k * step, RATE), onset(z, k * step, RATE)
                seg_y, seg_z = y[oy: oy + step], z[oz: oz + step]
                if len(seg_y) < step // 2 or len(seg_z) < step // 2:
                    continue
                mm = min(len(seg_y), len(seg_z))
                nm = note_metrics(seg_y[:mm], seg_z[:mm], RATE)
                nm.update(note=n, onset_lynx=oy - k * step, onset_ref=oz - k * step)
                notes_m.append(nm)
            if notes_m:
                dy = np.array([x["rms_lynx_db"] for x in notes_m])
                dz = np.array([x["rms_ref_db"] for x in notes_m])
                rel = (dy - dy.mean()) - (dz - dz.mean())
                for x, rv in zip(notes_m, rel):
                    x["rel_level_db"] = round(float(rv), 2)
                row["gain_offset_db"] = round(float(dy.mean() - dz.mean()), 2)
            row["notes"] = notes_m
            out.unlink()
            ref.unlink()
        row.update(build=codecs.build_id(), date=time.strftime("%Y-%m-%d"), tool="audit-samplerfmt.py render", font=font.name)
        print(json.dumps({k: row.get(k) for k in ("bank", "program", "app_result", "gain_offset_db")} |
                         {"notes": [(x["note"], x["cents"], x["rel_level_db"], x["env_corr"], x["lsd_db"]) for x in row.get("notes", [])]}), flush=True)
        with open(log, "a") as f:
            f.write(json.dumps(row) + "\n")
    return 0


def score_note(x: dict) -> float:
    """0–10 per note: pitch (|cents| ≤ 5 → full), relative level (≤ 1 dB), envelope corr (≥ 0.95), LSD (≤ 3 dB)."""
    s = 0.0
    c = abs(x.get("cents", float("nan")))
    s += 2.5 if c <= 5 else 1.5 if c <= 20 else 0.0
    lv = abs(x.get("rel_level_db", 99))
    s += 2.5 if lv <= 1 else 1.5 if lv <= 3 else 0.5 if lv <= 6 else 0.0
    e = x.get("env_corr", 0) or 0
    s += 2.5 if e >= 0.95 else 1.5 if e >= 0.85 else 0.5 if e >= 0.6 else 0.0
    l = x.get("lsd_db", 99)
    s += 2.5 if l <= 3 else 1.5 if l <= 6 else 0.5 if l <= 10 else 0.0
    return s


def cmd_summary(a) -> int:
    d = Path(a.dir)
    rows = [json.loads(l) for l in (d / "sf2-render.jsonl").read_text().splitlines() if l.strip()]
    per = []
    for r in rows:
        sc = [score_note(x) for x in r.get("notes", [])]
        per.append(dict(bank=r["bank"], program=r["program"], loaded=r.get("app_rc") == 0, score=round(float(np.mean(sc)), 2) if sc else None,
                        cents=[x["cents"] for x in r.get("notes", [])], rel_level=[x["rel_level_db"] for x in r.get("notes", [])],
                        env_corr=[x["env_corr"] for x in r.get("notes", [])], lsd=[x["lsd_db"] for x in r.get("notes", [])], gain_offset_db=r.get("gain_offset_db")))
    scores = [p["score"] for p in per if p["score"] is not None]
    out = dict(programs=len(per), loaded=sum(p["loaded"] for p in per), mean_score=round(float(np.mean(scores)), 2) if scores else None, per=per)
    s = json.dumps(out, indent=1)
    if a.json:
        Path(a.json).write_text(s)
    print(s[:3000])
    return 0


def selftest() -> int:
    rate = 44100
    t = np.arange(rate * 2) / rate
    x = np.sin(2 * np.pi * 261.63 * t) * np.exp(-t * 2)
    y = np.sin(2 * np.pi * 261.63 * 2 ** (3 / 1200) * t) * np.exp(-t * 2) * 0.9
    m = note_metrics(y, x, rate)
    assert abs(m["cents"] - 3) < 1, m
    assert m["env_corr"] > 0.99 and m["lsd_db"] < 3, m
    assert score_note(dict(m, rel_level_db=0.2)) == 10.0
    with tempfile.TemporaryDirectory() as td:
        p = Path(td) / "t.mid"
        midi_file(p, 5, [60, 64], False)
        assert p.read_bytes()[:4] == b"MThd"
        # a minimal sfbk with one phdr record + terminal
        ph = b"Piano".ljust(20, b"\0") + struct.pack("<HHHIII", 0, 0, 0, 0, 0, 0) + b"EOP".ljust(20, b"\0") + struct.pack("<HHHIII", 0, 0, 0, 0, 0, 0)
        pdta = b"pdta" + b"phdr" + struct.pack("<I", len(ph)) + ph
        f = Path(td) / "t.sf2"
        f.write_bytes(b"RIFF" + struct.pack("<I", 4 + 8 + len(pdta)) + b"sfbk" + b"LIST" + struct.pack("<I", len(pdta)) + pdta)
        inv = sf2_inventory(f)
        assert inv["presets"] == [dict(name="Piano", program=0, bank=0)], inv
    print("selftest OK")
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--selftest", action="store_true")
    sub = ap.add_subparsers(dest="cmd")
    s = sub.add_parser("inventory")
    s.add_argument("font")
    s.add_argument("--json")
    s = sub.add_parser("render")
    s.add_argument("font")
    s.add_argument("dir")
    s.add_argument("--programs", default="0,24,33,40,56,73,80,88")
    s.add_argument("--drums", action="store_true")
    s.add_argument("--force", action="store_true")
    s = sub.add_parser("summary")
    s.add_argument("dir")
    s.add_argument("--json")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "inventory":
        inv = sf2_inventory(Path(a.font))
        s = json.dumps(inv, indent=1)
        if a.json:
            Path(a.json).write_text(s)
        print(s[:2000])
        return 0
    if a.cmd == "render":
        return cmd_render(a)
    if a.cmd == "summary":
        return cmd_summary(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
