#!/usr/bin/env python3
"""audit-smart.py: runs a smart tool over a labelled set and scores it (audit 0.1.35, protocol D §3 / §5, round 190wi).

    audit-smart.py <tool> <manifest.tsv> [--system lynx|NAME] [--lynx PATH] [--ref-cmd TEMPLATE] [--jobs 3]
                   [--set NAME] [--item ID] [--work DIR] [--keep-outputs] [--score-only] [--card-lines]

Tools, the LYNX route each one runs (INTERFACES.md) and the card item it scores (dimension 2, D.md §3 thresholds):

| tool       | LYNX route                         | item            | metric (10 / 8 / 6 / 4)                                          |
|------------|------------------------------------|-----------------|------------------------------------------------------------------|
| stems      | --stemsplit <in> <dir> ["stems=…"] | D-stems         | uSDR mean of the stems' medians; gap to the best system ≤ 0.3 / 1 / 2 / 3 dB |
| audio2midi | --audio2midi <in> <mode> <out.csv> | D-audioToMidi   | note F1 (onset ± 50 ms); gap to the best ≤ 0.02 / 0.05 / 0.10 / 0.15 |
| tempo      | --analyse <in> <out.json>          | D-tempoDetect   | Acc1 (± 4 %) ≥ 90 / 85 / 75 / 65 %, Acc2 reported                |
| key        | --analyse                          | D-keyDetect     | MIREX weighted score ≥ 0.75 / 0.68 / 0.6 / 0.5                   |
| loudness   | --analyse                          | D-analyseSample | max |I error| ≤ 0.1 / 0.2 / 0.5 / 1 LU and TP error ≤ 0.2 / 0.4 / 1 / 2 dB |
| warp       | --autowarp <in> <out.json>         | D-warp          | beat F (± 70 ms) ≥ 0.9 & p95 ≤ 15 ms / 0.85 & 25 / 0.75 & 40 / 0.65 |
| chords     | --chords <in> <out.json>           | D-chordTools    | majmin weighted chord-symbol recall ≥ 0.9 / 0.8 / 0.7 / 0.6       |
| slices     | --slices <in> <out.json>           | D-slicing       | onset F1 (± 25 ms) ≥ 0.95 / 0.9 / 0.8 / 0.7                        |

Manifest: a TSV with a header row ``audio<TAB>reference[<TAB>mode]`` (extra columns are kept in the rows). ``audio`` is a
WAV path; ``reference`` depends on the tool:
  stems       a folder with one WAV per reference stem (vocals.wav, drums.wav, bass.wav, other.wav …)
  audio2midi  a .mid / .midi file, or a .json note list [{"t","len","key"}] (seconds); column ``mode`` = melody|harmony|drums
  tempo       a BPM number, or a file holding one (GiantSteps .bpm)
  key         a key label ("A minor", "F# major", "Ebm"), or a file holding one (GiantSteps .key)
  loudness    "I=-23;LRA=10;TP=-1", a JSON file with I / LRA / TP, or "-" (= this script's BS.1770-4 of the audio, loudness.py)
  warp        a beat file: one time in seconds per line (extra columns ignored; Ballroom / GiantSteps format)
  chords      a .lab file: "start end label" per line (Harte syntax: C:maj, A:min, N …)
  slices      an onset file: one time in seconds per line
Relative paths are relative to the manifest's folder.

Existing LYNX routes (round 190wi interface note): ``--stemsplit`` writes the stem WAVs into the folder, each named after
the input plus the stem (drums, bass, instruments = other, vocals; matched by suffix, 6-stem guitar / piano are summed
into "other" when the reference has no such stem) and ``stemsplit.txt`` beside the folder (``result=OK|FAIL …``);
``--audio2midi`` writes CSV lines ``start_s,end_s,key,vel`` (bend lines ignored) and ``audio2midi.txt`` beside it.
``--route-args "stems=111111 model=1"`` (or "poly=1 bends=0" …) is appended to the LYNX route as given.

Systems: ``lynx`` (default) runs the LYNX binary (--lynx, $LYNX_BIN or $AUDIT_BIN_DIR/LYNX) headless with its own
profile (LYNX_TEST_MODE=1, no DISPLAY). Any other system runs ``--ref-cmd``, a command template with {in} {out} {outdir}
{mode} {stems} placeholders that must write the same output as the LYNX route (e.g. a small adapter around Demucs or
Basic Pitch). ``--system bs1770`` for ``loudness`` measures in-process with loudness.py (the reference implementation).
Every run is wrapped in /usr/bin/time: wall s, CPU s (user + sys), peak RSS; speed is reported as CPU-seconds per
audio-minute (stable under load), wall seconds with the load average, and peak RSS (COMMON §3).

Output (resumable: a re-run skips rows already in the JSONL; ``--score-only`` only re-scores):
  <root>/evidence/D/<ID>/<set>.jsonl          one row per system × file: metrics, wall_s, cpu_s, rss_mb, load1
  <root>/evidence/D/<ID>/<set>-summary.json   per system aggregates, the "best" system, LYNX's dimension-2 score,
                                              evidence records (auditlib.evidence) for the card
  tool outputs under <root>/tools-data/smart/<set>/<system>/ (stems WAVs are deleted after scoring unless --keep-outputs)
``--card-lines`` prints the evidence lines in the card's form (value unit — tool args — build — date).

Metrics are pure numpy re-implementations of mir_eval / museval conventions (onset ± 50 ms notes, ± 70 ms beats,
± 25 ms onsets; one-to-one greedy matching by distance, which equals mir_eval's maximum matching unless tolerance
windows overlap); BSSEval v4 (museval) is used only when the module is importable (``bss_v4`` column), otherwise uSDR,
SI-SDR and the 1 s chunk SDR median stand in (190wg's three numbers).
"""
from __future__ import annotations

import argparse
import concurrent.futures as cf
import json
import math
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np  # noqa: E402

import auditlib  # noqa: E402
import loudness  # noqa: E402

TOOLS = {
    "stems": {"item": "D-stems", "route": "--stemsplit", "out": "dir"},
    "audio2midi": {"item": "D-audioToMidi", "route": "--audio2midi", "out": "mid"},
    "tempo": {"item": "D-tempoDetect", "route": "--analyse", "out": "analyse"},
    "key": {"item": "D-keyDetect", "route": "--analyse", "out": "analyse"},
    "loudness": {"item": "D-analyseSample", "route": "--analyse", "out": "analyse"},
    "warp": {"item": "D-warp", "route": "--autowarp", "out": "json"},
    "chords": {"item": "D-chordTools", "route": "--chords", "out": "json"},
    "slices": {"item": "D-slicing", "route": "--slices", "out": "json"},
}
LYNX_ENV_DEFAULT = {
    "LYNX_TEST_MODE": "1",
    "LYNX_FL_INSTALL": "/mnt/c/Program Files/Image-Line/FL Studio 2026",
    "LD_LIBRARY_PATH": "/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu:/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu",
}


# ====================================================================================================== metrics
def _match(ref, est, tol, cost=None):
    """One-to-one greedy matching of sorted time lists: pairs within ``tol``, closest first. Returns [(i, j)]."""
    pairs = []
    est = np.asarray(est, float)
    for i, r in enumerate(ref):
        lo, hi = np.searchsorted(est, r - tol, "left"), np.searchsorted(est, r + tol, "right")
        for j in range(lo, hi):
            d = abs(est[j] - r) if cost is None else cost(i, j)
            if d is not None and d <= tol + 1e-12:
                pairs.append((d, i, j))
    pairs.sort()
    used_r, used_e, out = set(), set(), []
    for _, i, j in pairs:
        if i not in used_r and j not in used_e:
            used_r.add(i)
            used_e.add(j)
            out.append((i, j))
    return out


def prf(n_match, n_ref, n_est):
    p = n_match / n_est if n_est else (1.0 if n_ref == 0 else 0.0)
    r = n_match / n_ref if n_ref else (1.0 if n_est == 0 else 0.0)
    f = 2 * p * r / (p + r) if p + r > 0 else 0.0
    return p, r, f


def onset_f(ref, est, tol):
    ref, est = sorted(float(x) for x in ref), sorted(float(x) for x in est)
    m = _match(ref, est, tol)
    p, r, f = prf(len(m), len(ref), len(est))
    errs = [abs(est[j] - ref[i]) for i, j in m]
    return {"precision": p, "recall": r, "f": f, "matched": len(m), "n_ref": len(ref), "n_est": len(est), "errors_s": errs}


def note_f1(ref_notes, est_notes, onset_tol=0.05, with_offsets=False, offset_ratio=0.2, offset_min=0.05):
    """mir_eval.transcription conventions: same pitch (± 0.5 semitone), onset within ± 50 ms; with offsets the offset
    must be within max(50 ms, 20 % of the reference note's length)."""
    ref = sorted(ref_notes, key=lambda n: n["t"])
    est = sorted(est_notes, key=lambda n: n["t"])
    et = [n["t"] for n in est]

    def cost(i, j):
        a, b = ref[i], est[j]
        if abs(a["key"] - b["key"]) > 0.5:
            return None
        if with_offsets:
            tol = max(offset_min, offset_ratio * a["len"])
            if abs((a["t"] + a["len"]) - (b["t"] + b["len"])) > tol:
                return None
        return abs(a["t"] - b["t"])

    m = _match([n["t"] for n in ref], et, onset_tol, cost)
    p, r, f = prf(len(m), len(ref), len(est))
    return {"precision": p, "recall": r, "f": f, "matched": len(m), "n_ref": len(ref), "n_est": len(est)}


def sdr_metrics(ref, est, rate, chunk_s=1.0):
    """uSDR (whole excerpt), SI-SDR and the median SDR of 1 s chunks (chunks where the reference is silent skipped)."""
    n = min(len(ref), len(est))
    r, e = np.asarray(ref[:n], float), np.asarray(est[:n], float)
    usdr = 10 * math.log10((np.sum(r ** 2) + 1e-8) / (np.sum((r - e) ** 2) + 1e-8))
    rv, ev = r.ravel(), e.ravel()
    a = float(np.dot(ev, rv) / (np.dot(rv, rv) + 1e-12))
    tgt = a * rv
    sisdr = 10 * math.log10((np.sum(tgt ** 2) + 1e-12) / (np.sum((tgt - ev) ** 2) + 1e-12))
    w = int(chunk_s * rate)
    chunks = []
    for s in range(0, n - w + 1, w):
        rr, ee = r[s:s + w], e[s:s + w]
        er = np.sum(rr ** 2)
        if er < 1e-8:
            continue
        chunks.append(10 * math.log10(er / (np.sum((rr - ee) ** 2) + 1e-12)))
    return {"usdr": usdr, "sisdr": sisdr, "chunk_sdr": float(np.median(chunks)) if chunks else float("nan")}


PC = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}


def parse_pc(text):
    m = re.match(r"\s*([A-Ga-g])([#b♯♭]*)", text)
    if not m:
        return None, text
    pc = PC[m.group(1).lower()] + sum(1 if c in "#♯" else -1 for c in m.group(2))
    return pc % 12, text[m.end():]


def parse_key(text):
    """(pitch class, 'major'|'minor') of "A minor", "A:min", "Am", "F# major", "Ebm", "c" (lower case = minor)."""
    t = str(text).strip()
    if not t:
        return None
    pc, rest = parse_pc(t)
    if pc is None:
        return None
    rest = rest.strip(" :\t").lower()
    if rest.startswith("min") or rest == "m" or rest.startswith("m ") or rest == "-":
        return pc, "minor"
    if rest.startswith("maj") or rest == "":
        return pc, ("minor" if rest == "" and t[0].islower() else "major")
    return None


def key_score(ref, est):
    """MIREX weighted key score (mir_eval.key): same 1, fifth above (same mode) 0.5, relative 0.3, parallel 0.2."""
    if ref is None or est is None:
        return 0.0
    (rp, rm), (ep, em) = ref, est
    if rp == ep and rm == em:
        return 1.0
    if rm == em and ep == (rp + 7) % 12:
        return 0.5
    if rm == "major" and em == "minor" and ep == (rp + 9) % 12:
        return 0.3
    if rm == "minor" and em == "major" and ep == (rp + 3) % 12:
        return 0.3
    if rp == ep and rm != em:
        return 0.2
    return 0.0


def chord_majmin(label):
    """A Harte label reduced to the majmin vocabulary: 'N', (root pc, 'maj'|'min'), or None (excluded: X, sus, dim,
    aug, power chords)."""
    s = str(label).strip()
    if s in ("N", ""):
        return "N"
    if s.startswith("X"):
        return None
    s = s.split("/")[0]
    pc, rest = parse_pc(s)
    if pc is None:
        return None
    q = rest.lstrip(":").strip()
    ql = q.lower()
    if ql.startswith(("sus", "dim", "aug", "hdim")) or ql in ("5", "1") or ql.startswith("("):
        return None
    if ql.startswith("min") or q.startswith("m") and not ql.startswith("maj"):
        return (pc, "min")
    return (pc, "maj")


def chord_recall(ref_segs, est_segs):
    """Duration-weighted majmin recall over the reference's valid segments: [(start, end, label)]."""
    bounds = sorted({b for s in ref_segs for b in s[:2]} | {b for s in est_segs for b in s[:2]})
    ref_r = [(s, e, chord_majmin(l)) for s, e, l in ref_segs]
    est_r = [(s, e, chord_majmin(l)) for s, e, l in est_segs]

    def at(segs, t):
        for s, e, l in segs:
            if s <= t < e:
                return l
        return "N"

    total = good = 0.0
    for a, b in zip(bounds, bounds[1:]):
        mid = (a + b) / 2
        rl = None
        for s, e, l in ref_r:
            if s <= mid < e:
                rl = l
                break
        else:
            continue
        if rl is None:
            continue
        total += b - a
        if at(est_r, mid) == rl:
            good += b - a
    return {"recall": good / total if total else float("nan"), "duration_s": total}


# ====================================================================================================== file readers
def read_vlq(b, i):
    v = 0
    while True:
        c = b[i]
        i += 1
        v = (v << 7) | (c & 0x7F)
        if c < 0x80:
            return v, i


def read_midi(path):
    """Notes [{"t","len","key","vel"}] (seconds) of a standard MIDI file (format 0 / 1, PPQ division, tempo map)."""
    b = Path(path).read_bytes()
    if b[:4] != b"MThd":
        raise ValueError(f"{path}: not a MIDI file")
    hl = struct.unpack(">I", b[4:8])[0]
    _, ntr, div = struct.unpack(">HHH", b[8:14])
    if div & 0x8000:
        raise ValueError("SMPTE division not supported")
    pos = 8 + hl
    events, tempos = [], [(0, 500000)]
    for _ in range(ntr):
        if b[pos:pos + 4] != b"MTrk":
            break
        ln = struct.unpack(">I", b[pos + 4:pos + 8])[0]
        i, end, tick, status = pos + 8, pos + 8 + ln, 0, 0
        while i < end:
            d, i = read_vlq(b, i)
            tick += d
            c = b[i]
            if c == 0xFF:
                typ = b[i + 1]
                ml, i = read_vlq(b, i + 2)
                if typ == 0x51 and ml == 3:
                    tempos.append((tick, int.from_bytes(b[i:i + 3], "big")))
                i += ml
                continue
            if c in (0xF0, 0xF7):
                ml, i = read_vlq(b, i + 1)
                i += ml
                continue
            if c & 0x80:
                status = c
                i += 1
            kind = status & 0xF0
            n = 1 if kind in (0xC0, 0xD0) else 2
            data = b[i:i + n]
            i += n
            if kind in (0x80, 0x90):
                events.append((tick, kind == 0x90 and data[1] > 0, status & 15, data[0], data[1]))
        pos = end
    tempos.sort()

    def sec(tk):
        s, last_t, us = 0.0, 0, 500000
        for t0, u in tempos:
            if t0 >= tk:
                break
            s += (t0 - last_t) * us / div / 1e6
            last_t, us = t0, u
        return s + (tk - last_t) * us / div / 1e6

    events.sort(key=lambda e: (e[0], e[1]))
    open_, notes = {}, []
    for tick, on, ch, key, vel in events:
        k = (ch, key)
        if on:
            open_.setdefault(k, []).append((tick, vel))
        elif open_.get(k):
            t0, v = open_[k].pop(0)
            notes.append({"t": sec(t0), "len": sec(tick) - sec(t0), "key": key, "vel": v, "ch": ch})
    return sorted(notes, key=lambda n: (n["t"], n["key"]))


def write_midi(path, notes, ppq=480, bpm=120.0):
    """A format-0 MIDI file of [{"t","len","key","vel"}] (seconds) at a fixed tempo (used by the self-test)."""
    us = int(round(60e6 / bpm))
    ev = []
    for n in notes:
        ev.append((int(round(n["t"] * 1e6 / us * ppq)), 0x90, n["key"], n.get("vel", 100)))
        ev.append((int(round((n["t"] + n["len"]) * 1e6 / us * ppq)), 0x80, n["key"], 0))
    ev.sort(key=lambda e: (e[0], e[1] == 0x90))

    def vlq(v):
        out = [v & 0x7F]
        v >>= 7
        while v:
            out.insert(0, (v & 0x7F) | 0x80)
            v >>= 7
        return bytes(out)

    trk, last = bytearray(b"\x00\xFF\x51\x03" + us.to_bytes(3, "big")), 0
    for t, s, k, v in ev:
        trk += vlq(t - last) + bytes([s, k, v])
        last = t
    trk += b"\x00\xFF\x2F\x00"
    Path(path).write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, ppq) + b"MTrk" + struct.pack(">I", len(trk)) + trk)


STEM_ALIAS = {"other": ["other", "instruments"], "vocals": ["vocals", "vocal"], "drums": ["drums"], "bass": ["bass"]}
EXTRA_OTHER = ["guitar", "piano"]


def find_stem_file(folder, name):
    for f in sorted(Path(folder).glob("*.wav")):
        b = f.stem.lower()
        if b == name or b.endswith((" - " + name, "_" + name, "-" + name, " " + name, "." + name)):
            return f
    return None


def est_stem(folder, name, ref_names):
    """The estimated stem for reference stem ``name``: suffix match through the aliases (instruments = other); for
    "other", a 6-stem model's guitar / piano are added unless the reference has them as stems of their own."""
    x = None
    names = STEM_ALIAS.get(name, [name]) + ([n for n in EXTRA_OTHER if n not in ref_names] if name == "other" else [])
    for a in names:
        f = find_stem_file(folder, a)
        if f:
            y, _ = auditlib.read_wav(f)
            if x is None:
                x = y
            else:
                n = min(len(x), len(y))
                x = x[:n] + y[:n]
    return x


def read_times(path):
    out = []
    for line in Path(path).read_text(errors="replace").splitlines():
        p = line.replace(",", " ").split()
        if p and not p[0].startswith("#"):
            try:
                out.append(float(p[0]))
            except ValueError:
                pass
    return sorted(out)


def read_lab(path):
    segs = []
    for line in Path(path).read_text(errors="replace").splitlines():
        p = line.split(None, 2)
        if len(p) == 3:
            segs.append((float(p[0]), float(p[1]), p[2].strip()))
    return segs


def read_value(ref, base):
    p = resolve(ref, base)
    return p.read_text(errors="replace").strip() if p and p.is_file() else str(ref).strip()


def resolve(p, base):
    if p in (None, "", "-"):
        return None
    q = Path(p)
    return q if q.is_absolute() else Path(base) / q


def read_loudness_ref(ref, base, audio):
    if ref in ("", "-", None):
        return loudness.measure_file(audio)
    p = resolve(ref, base)
    if p and p.is_file():
        d = json.loads(p.read_text())
        return {k: float(d[k]) for k in ("I", "LRA", "TP") if k in d}
    out = {}
    for part in str(ref).split(";"):
        if "=" in part:
            k, v = part.split("=", 1)
            out[k.strip()] = float(v)
    return out


def read_notes_csv(path):
    """LYNX --audio2midi CSV: ``start_s,end_s,key,vel`` lines (``bend,…`` lines and headers skipped)."""
    notes = []
    for line in Path(path).read_text(errors="replace").splitlines():
        p = [v.strip() for v in line.split(",")]
        if len(p) >= 3:
            try:
                s, e, k = float(p[0]), float(p[1]), float(p[2])
            except ValueError:
                continue
            notes.append({"t": s, "len": e - s, "key": k, "vel": float(p[3]) if len(p) > 3 else 100})
    return notes


def load_notes(path):
    p = Path(path)
    if p.suffix.lower() == ".csv":
        return read_notes_csv(p)
    if p.suffix.lower() == ".json":
        d = json.loads(p.read_text())
        return d["notes"] if isinstance(d, dict) else d
    side = Path(str(p) + ".json")
    if side.exists():
        d = json.loads(side.read_text())
        return d["notes"] if isinstance(d, dict) else d
    return read_midi(p)


# ====================================================================================================== running
class Runner:
    def __init__(self, a, tool, rows, base):
        self.a, self.tool, self.rows, self.base = a, tool, rows, base
        self.spec = TOOLS[tool]
        self.set = a.set or Path(a.manifest).stem
        self.item = a.item or self.spec["item"]
        self.ev_dir = Path(a.root) / "evidence" / "D" / self.item
        self.work = Path(a.work) if a.work else Path(a.root) / "tools-data" / "smart" / self.set
        self.log = auditlib.JsonlLog(self.ev_dir / f"{self.set}.jsonl")
        self.lock = threading.Lock()
        self.lynx = None
        if a.system == "lynx":
            self.lynx = Path(a.lynx) if a.lynx else auditlib.find_binary("LYNX", "LYNX_BIN")

    def key(self, row):
        return f"{self.a.system}|{self.tool}|{row['audio']}"

    def out_paths(self, row):
        stem = Path(row["audio"]).stem
        d = self.work / self.a.system
        kind = self.spec["out"]
        if kind == "dir":
            return d / "stems" / stem / "stems"  # (one parent per file: stemsplit.txt is written beside the folder)
        if kind == "mid":
            return d / "midi" / stem / "notes.csv"  # (audio2midi.txt is written beside the CSV)
        if kind == "analyse":
            return d / "analyse" / f"{stem}.json"
        return d / self.tool / f"{stem}.json"

    def command(self, row, audio, out):
        mode = row.get("mode") or "melody"
        if self.a.system == "lynx":
            if not self.lynx:
                raise SystemExit("no LYNX binary: --lynx PATH, $LYNX_BIN or $AUDIT_BIN_DIR/LYNX")
            if self.tool == "audio2midi":
                cmd = [str(self.lynx), "--audio2midi", str(audio), mode, str(out)]
            else:
                cmd = [str(self.lynx), self.spec["route"], str(audio), str(out)]
            if self.a.route_args:
                cmd += shlex.split(self.a.route_args) if self.tool == "audio2midi" else [self.a.route_args]
            return cmd
        if not self.a.ref_cmd:
            raise SystemExit(f"system {self.a.system!r} needs --ref-cmd")
        t = self.a.ref_cmd.format(**{"in": shlex.quote(str(audio)), "out": shlex.quote(str(out)),
                                     "outdir": shlex.quote(str(out if self.spec["out"] == "dir" else out.parent)),
                                     "mode": mode, "stems": self.a.stems})
        return ["bash", "-c", t]

    def env(self):
        if self.a.system != "lynx":
            return {}
        prof = self.work / "profile"
        prof.mkdir(parents=True, exist_ok=True)
        e = dict(LYNX_ENV_DEFAULT)
        e.update({"HOME": str(prof / "home"), "XDG_CONFIG_HOME": str(prof / "cfg"), "LYNX_PROFILE_DIR": str(prof / "prof"),
                  "DISPLAY": "", "WAYLAND_DISPLAY": ""})
        return e

    def run_one(self, row):
        """Run the system on one file (if its output is missing) and score it; returns the JSONL row."""
        audio = resolve(row["audio"], self.base)
        out = self.out_paths(row)
        res = {"key": self.key(row), "system": self.a.system, "tool": self.tool, "audio": row["audio"],
               "reference": row.get("reference", ""), "set": self.set}
        try:
            x, rate = auditlib.read_wav(audio)
            res["audio_s"] = len(x) / rate
        except Exception as ex:  # noqa: BLE001
            res.update(rc=-1, error=f"audio: {ex}")
            return res
        if self.a.system == "bs1770":
            t0 = time.process_time()
            m = loudness.measure(x, rate)
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(json.dumps({"lufs": m["I"], "lra": m["LRA"], "true_peak_db": m["TP"], "peak_db": m["peak"],
                                       "length_s": m["length_s"], "rate": rate}))
            res.update(rc=0, wall_s=time.process_time() - t0, cpu_s=time.process_time() - t0, rss_mb=None)
        elif not (out.exists() and (self.spec["out"] != "dir" or any(out.glob("*.wav")))):
            auditlib.quietwait()
            out.parent.mkdir(parents=True, exist_ok=True)
            if self.spec["out"] == "dir":
                out.mkdir(parents=True, exist_ok=True)
            tf = out.parent / f".{out.name}.time"
            cmd = ["/usr/bin/time", "-f", "%e %U %S %M", "-o", str(tf)] + self.command(row, audio, out)
            env = dict(os.environ)
            env.update(self.env())
            for k in ("DISPLAY", "WAYLAND_DISPLAY"):
                if env.get(k) == "":
                    env.pop(k)
            try:
                p = subprocess.run(["timeout", str(self.a.timeout), "nice", "-n", "10"] + cmd, capture_output=True,
                                   text=True, env=env, errors="replace")
                res["rc"] = p.returncode
                if p.returncode != 0:
                    res["stderr"] = (p.stderr or p.stdout)[-400:]
                rep = out.parent / ("stemsplit.txt" if self.tool == "stems" else "audio2midi.txt")
                if self.a.system == "lynx" and self.tool in ("stems", "audio2midi") and rep.exists():
                    txt = rep.read_text(errors="replace")
                    m = re.search(r"^result=(.*)$", txt, re.M)
                    if m and not m.group(1).startswith("OK"):
                        res.update(rc=res["rc"] or 1, error=f"route: {m.group(1)[:200]}")
                    res["route_report"] = txt[-300:]
            except FileNotFoundError as ex:
                res.update(rc=127, error=str(ex))
            try:
                wall, us, sy, kb = tf.read_text().split()[-4:]
                res.update(wall_s=float(wall), cpu_s=float(us) + float(sy), rss_mb=round(int(kb) / 1024, 1))
                tf.unlink()
            except Exception:  # noqa: BLE001
                pass
            res["load1"] = float(open("/proc/loadavg").read().split()[0]) if os.path.exists("/proc/loadavg") else None
        else:
            res["rc"] = 0
            res["cached_output"] = True
        if res.get("audio_s") and res.get("cpu_s") is not None:
            res["cpu_s_per_audio_min"] = res["cpu_s"] / res["audio_s"] * 60
        if res.get("rc", 0) == 0:
            try:
                res.update(self.score_one(row, audio, out, x, rate))
            except Exception as ex:  # noqa: BLE001
                res["error"] = f"score: {type(ex).__name__}: {ex}"
        if self.tool == "stems" and not self.a.keep_outputs and out.is_dir():
            shutil.rmtree(out, ignore_errors=True)
        return res

    # ---------------------------------------------------------------------------------------------- per-file scoring
    def score_one(self, row, audio, out, x, rate):
        ref = row.get("reference", "")
        t = self.tool
        if t == "stems":
            rdir = resolve(ref, self.base)
            per, est_sum = {}, None
            ref_names = {rf.stem.lower() for rf in rdir.glob("*.wav")}
            for rf in sorted(rdir.glob("*.wav")):
                e = est_stem(out, rf.stem.lower(), ref_names)
                if e is None:
                    per[rf.stem] = {"missing": True}
                    continue
                r, _ = auditlib.read_wav(rf)
                per[rf.stem] = sdr_metrics(r, e, rate)
                try:
                    import museval  # noqa: F401  (optional)
                    per[rf.stem]["bss_v4"] = None  # left to museval users: not required by the cards
                except ImportError:
                    pass
            for ef in out.glob("*.wav"):
                e, _ = auditlib.read_wav(ef)
                n = min(len(e), len(x))
                est_sum = e[:n] if est_sum is None else est_sum[:n] + e[:n]
            resid = auditlib.esr_db(x[:len(est_sum)], est_sum) if est_sum is not None else None
            vals = [v["usdr"] for v in per.values() if "usdr" in v]
            return {"stems": per, "usdr_mean": float(np.mean(vals)) if vals else None, "sum_residual_db": resid}
        if t == "audio2midi":
            refn = load_notes(resolve(ref, self.base))
            estn = load_notes(out)
            if (row.get("mode") or "") == "drums":
                # drum transcription: the 3-class convention of the DT literature (kick / snare / hi-hat, GM keys folded:
                # 35-36 -> 36, 37-40 -> 38, 42 / 44 / 46 -> 42; toms and cymbals left out of both lists), onset only
                # (a hit has no offset); "f1_anyclass" = every reference hit against every estimated onset, class ignored
                fold = {35: 36, 36: 36, 37: 38, 38: 38, 39: 38, 40: 38, 42: 42, 44: 42, 46: 42}
                hits = lambda ns: [dict(n, key=fold[int(n["key"])], len=0.05) for n in ns if int(n["key"]) in fold]
                r3, e3 = hits(refn), hits(estn)
                on = note_f1(r3, e3)
                anyc = note_f1([dict(n, key=0, len=0.05) for n in refn], [dict(n, key=0, len=0.05) for n in estn])
                per = {}
                for k, nm in ((36, "kick"), (38, "snare"), (42, "hihat")):
                    per[nm] = note_f1([n for n in r3 if n["key"] == k], [n for n in e3 if n["key"] == k])["f"]
                return {"f1": on["f"], "precision": on["precision"], "recall": on["recall"], "f1_offset": None,
                        "f1_anyclass": anyc["f"], "per_class": per, "n_ref": on["n_ref"], "n_est": on["n_est"]}
            on = note_f1(refn, estn)
            off = note_f1(refn, estn, with_offsets=True)
            return {"f1": on["f"], "precision": on["precision"], "recall": on["recall"], "f1_offset": off["f"],
                    "n_ref": on["n_ref"], "n_est": on["n_est"]}
        if t in ("tempo", "key", "loudness"):
            est = json.loads(out.read_text())
            if t == "tempo":
                rb = float(read_value(ref, self.base).split()[0])
                eb = float(est.get("bpm") or 0)
                acc1 = abs(eb - rb) <= 0.04 * rb
                acc2 = any(abs(eb - rb * f) <= 0.04 * rb * f for f in (1, 2, 0.5, 3, 1 / 3))
                return {"ref_bpm": rb, "est_bpm": eb, "acc1": acc1, "acc2": acc2}
            if t == "key":
                rk, ek = parse_key(read_value(ref, self.base)), parse_key(str(est.get("key", "")))
                return {"ref_key": read_value(ref, self.base), "est_key": est.get("key"), "mirex": key_score(rk, ek)}
            r = read_loudness_ref(ref, self.base, audio)
            out_ = {"ref": {k: r.get(k) for k in ("I", "LRA", "TP")}}
            for k, ek in (("I", "lufs"), ("LRA", "lra"), ("TP", "true_peak_db")):
                if r.get(k) is not None and est.get(ek) is not None:
                    out_[f"err_{k}"] = float(est[ek]) - float(r[k])
            return out_
        if t == "warp":
            refb = read_times(resolve(ref, self.base))
            est = json.loads(out.read_text())
            o = onset_f(refb, est.get("beats", []), 0.07)
            e = np.array(o.pop("errors_s")) * 1000
            return {"beat_f": o["f"], "err_ms_median": float(np.median(e)) if e.size else None,
                    "err_ms_p95": float(np.percentile(e, 95)) if e.size else None, "errors_ms": [round(v, 3) for v in e],
                    "n_ref": o["n_ref"], "n_est": o["n_est"]}
        if t == "chords":
            est = json.loads(out.read_text())
            segs = [(c["t"], c["end"], c["label"]) for c in est.get("chords", [])]
            return chord_recall(read_lab(resolve(ref, self.base)), segs)
        if t == "slices":
            est = json.loads(out.read_text())
            o = onset_f(read_times(resolve(ref, self.base)), est.get("onsets", []), 0.025)
            o.pop("errors_s")
            return {"onset_f1": o["f"], "precision": o["precision"], "recall": o["recall"], "n_ref": o["n_ref"], "n_est": o["n_est"]}
        raise ValueError(t)

    def run(self):
        todo = [r for r in self.rows if not self.log.done(self.key(r))]
        if self.a.score_only:
            todo = []
        jobs = max(1, min(3, self.a.jobs))
        with cf.ThreadPoolExecutor(jobs) as ex:
            for res in ex.map(self.run_one, todo):
                with self.lock:
                    self.log.add(res)
                print(f"{res['system']} {Path(res['audio']).name}: rc={res.get('rc')} "
                      + " ".join(f"{k}={auditlib.fmt_value(v)}" for k, v in res.items()
                                 if k in ("usdr_mean", "f1", "acc1", "mirex", "err_I", "beat_f", "recall", "onset_f1", "cpu_s")))


# ====================================================================================================== summary + score
def aggregate(tool, rows):
    ok = [r for r in rows if r.get("rc") == 0 and "error" not in r]
    agg = {"files": len(rows), "scored": len(ok)}
    if tool == "stems":
        stems = sorted({s for r in ok for s in r.get("stems", {})})
        med = {}
        for s in stems:
            v = [r["stems"][s]["usdr"] for r in ok if "usdr" in r.get("stems", {}).get(s, {})]
            if v:
                med[s] = float(np.median(v))
        agg.update(usdr_median_per_stem=med, metric=float(np.mean(list(med.values()))) if med else None,
                   sisdr_median=float(np.median([r["stems"][s]["sisdr"] for r in ok for s in r["stems"] if "sisdr" in r["stems"][s]]))
                   if ok else None,
                   sum_residual_db_median=float(np.median([r["sum_residual_db"] for r in ok if r.get("sum_residual_db") is not None]))
                   if ok else None, metric_name="uSDR mean of stem medians", unit="dB")
    elif tool == "audio2midi":
        f = [r["f1"] for r in ok]
        agg.update(metric=float(np.mean(f)) if f else None, f1_offset=float(np.mean([r["f1_offset"] for r in ok if r.get("f1_offset") is not None])) if any(r.get("f1_offset") is not None for r in ok) else None,
                   metric_name="note F1 (onset ± 50 ms)", unit="")
    elif tool == "tempo":
        agg.update(metric=100.0 * np.mean([r["acc1"] for r in ok]) if ok else None,
                   acc2=100.0 * np.mean([r["acc2"] for r in ok]) if ok else None, metric_name="tempo Acc1", unit="%")
    elif tool == "key":
        agg.update(metric=float(np.mean([r["mirex"] for r in ok])) if ok else None, metric_name="MIREX key score", unit="")
    elif tool == "loudness":
        ei = [abs(r["err_I"]) for r in ok if "err_I" in r]
        et = [abs(r["err_TP"]) for r in ok if "err_TP" in r]
        el = [abs(r["err_LRA"]) for r in ok if "err_LRA" in r]
        agg.update(metric=max(ei) if ei else None, tp_err_max=max(et) if et else None, lra_err_max=max(el) if el else None,
                   metric_name="max |integrated loudness error|", unit="LU")
    elif tool == "warp":
        errs = [e for r in ok for e in r.get("errors_ms", [])]
        agg.update(metric=float(np.mean([r["beat_f"] for r in ok])) if ok else None,
                   p95_ms=float(np.percentile(errs, 95)) if errs else None,
                   median_ms=float(np.median(errs)) if errs else None, metric_name="beat F-measure (± 70 ms)", unit="")
    elif tool == "chords":
        d = sum(r["duration_s"] for r in ok)
        agg.update(metric=sum(r["recall"] * r["duration_s"] for r in ok) / d if d else None,
                   metric_name="majmin weighted chord recall", unit="")
    elif tool == "slices":
        agg.update(metric=float(np.mean([r["onset_f1"] for r in ok])) if ok else None, metric_name="onset F1 (± 25 ms)", unit="")
    cpu = [r["cpu_s_per_audio_min"] for r in ok if r.get("cpu_s_per_audio_min") is not None]
    rss = [r["rss_mb"] for r in ok if r.get("rss_mb") is not None]
    wall = [r["wall_s"] for r in ok if r.get("wall_s") is not None]
    agg.update(cpu_s_per_audio_min=float(np.median(cpu)) if cpu else None, rss_mb_max=max(rss) if rss else None,
               wall_s_median=float(np.median(wall)) if wall else None,
               load1_median=float(np.median([r["load1"] for r in ok if r.get("load1") is not None]))
               if any(r.get("load1") is not None for r in ok) else None)
    return agg


HIGHER_BETTER = {"stems": True, "audio2midi": True, "tempo": True, "key": True, "loudness": False, "warp": True,
                 "chords": True, "slices": True}


def dimension2(tool, lynx, best):
    """(score or None, reason). Relative tools need the best other system's aggregate."""
    m = lynx.get("metric")
    if m is None:
        return None, "unmeasured: no scored file"
    if tool in ("stems", "audio2midi"):
        if best is None:
            return None, "no reference system run yet (score needs the best open model on the same set)"
        gap = best["metric"] - m
        t = (0.3, 1, 2, 3) if tool == "stems" else (0.02, 0.05, 0.10, 0.15)
        return auditlib.score_from_thresholds(gap, *t), f"gap to {best['system']} {gap:+.3f}"
    if tool == "tempo":
        return auditlib.score_from_thresholds(m, 90, 85, 75, 65, True), "Acc1"
    if tool == "key":
        return auditlib.score_from_thresholds(m, 0.75, 0.68, 0.6, 0.5, True), "MIREX"
    if tool == "loudness":
        s1 = auditlib.score_from_thresholds(m, 0.1, 0.2, 0.5, 1.0)
        tp = lynx.get("tp_err_max")
        s2 = auditlib.score_from_thresholds(tp, 0.2, 0.4, 1.0, 2.0) if tp is not None else 10
        return min(s1, s2), "min(I error score, true-peak error score)"
    if tool == "warp":
        p95 = lynx.get("p95_ms") if lynx.get("p95_ms") is not None else 1e9
        for s, (f, p) in ((10, (0.9, 15)), (8, (0.85, 25)), (6, (0.75, 40))):
            if m >= f and p95 <= p:
                return s, "beat F and p95 marker error"
        return (4 if m >= 0.65 else 2), "beat F and p95 marker error"
    if tool == "chords":
        return auditlib.score_from_thresholds(m, 0.9, 0.8, 0.7, 0.6, True), "majmin recall"
    if tool == "slices":
        return auditlib.score_from_thresholds(m, 0.95, 0.9, 0.8, 0.7, True), "onset F1"
    return None, "?"


def summarise(runner, a):
    tool = runner.tool
    by = {}
    for r in runner.log.rows:
        if r.get("tool") == tool:
            by.setdefault(r["system"], []).append(r)
    systems = {s: dict(aggregate(tool, rows), system=s) for s, rows in by.items()}
    lynx = systems.get("lynx")
    others = [v for k, v in systems.items() if k != "lynx" and v.get("metric") is not None]
    best = None
    if others:
        pick = (max if HIGHER_BETTER[tool] else min)
        best = pick(others, key=lambda v: v["metric"])
        if a.best_system and a.best_system in systems:
            best = systems[a.best_system]
    build = auditlib.git_build(binary=runner.lynx) if runner.lynx else auditlib.git_build()
    args = f"{tool} {Path(a.manifest).name}"
    recs = []
    for s, v in sorted(systems.items()):
        if v.get("metric") is None:
            continue
        recs.append(auditlib.evidence(f"{s}: {v['metric_name']}", round(v["metric"], 4), v["unit"], "audit-smart.py", args,
                                      build=build if s == "lynx" else s, item=runner.item, set=runner.set, files=v["scored"]))
        if v.get("cpu_s_per_audio_min") is not None:
            recs.append(auditlib.evidence(f"{s}: CPU per audio minute", round(v["cpu_s_per_audio_min"], 2), "CPU-s", "audit-smart.py",
                                          args, build=build if s == "lynx" else s, item=runner.item,
                                          rss_mb_max=v.get("rss_mb_max"), wall_s_median=v.get("wall_s_median"),
                                          load1_median=v.get("load1_median")))
    score, why = dimension2(tool, lynx, best) if lynx else (None, "LYNX not run on this set")
    summary = {"tool": tool, "item": runner.item, "set": runner.set, "manifest": str(a.manifest), "systems": systems,
               "best": best["system"] if best else None, "dimension2": {"score": score, "reason": why,
                                                                       "thresholds": "D.md §3"},
               "evidence": recs}
    auditlib.write_json(runner.ev_dir / f"{runner.set}-summary.json", summary)
    print(f"summary: {runner.ev_dir / (runner.set + '-summary.json')}")
    print(f"dimension 2 ({runner.item}): {score if score is not None else 'unmeasured'} — {why}")
    if a.card_lines:
        for r in recs:
            print("  " + auditlib.evidence_line(r))
    return summary


def read_manifest(path):
    rows = auditlib.read_tsv(path)
    if rows and "audio" not in rows[0]:
        raise SystemExit("manifest needs a header row with columns audio<TAB>reference")
    return [r for r in rows if r.get("audio") and not r["audio"].startswith("#")]


# ====================================================================================================== self-test
STUB = r'''#!/usr/bin/env python3
# a stand-in LYNX for audit-smart.py's self-test: answers from <in>.truth.json with known errors
import json, sys, os
sys.path.insert(0, os.environ["AUDITLIB_DIR"])
import auditlib, numpy as np
a = sys.argv[1:]
route, src, out = a[0], a[1], a[2]
tr = json.load(open(src + ".truth.json"))
noise = float(os.environ.get("STUB_NOISE", "0.1"))
if route == "--analyse":
    json.dump({"bpm": tr["est_bpm"], "key": tr["est_key"], "lufs": tr["lufs"] + 0.05, "lra": 0.0,
               "true_peak_db": tr["tp"] + 0.1, "length_s": 2.0, "rate": 16000}, open(out, "w"))
elif route == "--stemsplit":
    rng = np.random.default_rng(1)
    base = os.path.splitext(os.path.basename(src))[0]
    for s, o in (("vocals", "vocals"), ("bass", "bass"), ("other", "instruments")):
        x, r = auditlib.read_wav(tr["stems"] + "/" + s + ".wav")
        auditlib.write_wav(out + "/" + base + " - " + o + ".wav", x + noise * auditlib.rms(x) * rng.standard_normal(x.shape), r)
    open(os.path.join(os.path.dirname(out.rstrip("/")), "stemsplit.txt"), "w").write("result=OK\n")
elif route == "--audio2midi":
    out = a[3]
    with open(out, "w") as f:
        for n in tr["est_notes"]:
            f.write("%.6f,%.6f,%d,%d\n" % (n["t"], n["t"] + n["len"], n["key"], 100))
        f.write("bend,0,0.1,12\n")
    open(os.path.join(os.path.dirname(out), "audio2midi.txt"), "w").write("result=OK\n")
elif route == "--autowarp":
    json.dump({"bpm": 120, "beats": tr["est_beats"]}, open(out, "w"))
elif route == "--chords":
    json.dump({"chords": tr["est_chords"]}, open(out, "w"))
elif route == "--slices":
    json.dump({"onsets": tr["est_onsets"], "slices": len(tr["est_onsets"])}, open(out, "w"))
'''


def selftest():
    with auditlib.SelfTest("audit-smart") as t:
        d = t.tmp
        here = os.path.dirname(os.path.abspath(__file__))
        stub = d / "LYNX"
        stub.write_text(STUB)
        stub.chmod(0o755)
        os.environ["AUDITLIB_DIR"] = here
        os.environ["AUDIT_BUILD"] = "selftest"
        rate = 16000
        # --- pure metrics
        t.check(key_score(parse_key("A minor"), parse_key("Am")) == 1.0, "key: same")
        t.check(key_score(parse_key("C major"), parse_key("G major")) == 0.5, "key: fifth")
        t.check(key_score(parse_key("C major"), parse_key("A minor")) == 0.3, "key: relative")
        t.check(key_score(parse_key("C major"), parse_key("C minor")) == 0.2, "key: parallel")
        t.check(key_score(parse_key("Eb major"), parse_key("D# major")) == 1.0, "key: enharmonic")
        o = onset_f([1.0, 2.0, 3.0], [1.02, 2.2, 3.0, 4.0], 0.025)
        t.check(o["matched"] == 2 and abs(o["f"] - 2 * (0.5 * 2 / 3) / (0.5 + 2 / 3)) < 1e-9, f"onset F: {o['f']:.3f}")
        rn = [{"t": 0.0, "len": 0.5, "key": 60}, {"t": 0.5, "len": 0.5, "key": 62}, {"t": 1.0, "len": 1.0, "key": 64}]
        en = [{"t": 0.03, "len": 0.5, "key": 60}, {"t": 0.5, "len": 0.2, "key": 62}, {"t": 1.0, "len": 1.0, "key": 65}]
        f = note_f1(rn, en)
        fo = note_f1(rn, en, with_offsets=True)
        t.check(abs(f["f"] - 2 / 3) < 1e-9 and abs(fo["f"] - 1 / 3) < 1e-9, f"note F1 {f['f']:.3f} / with offsets {fo['f']:.3f}")
        cr = chord_recall([(0, 2, "C:maj"), (2, 4, "A:min"), (4, 5, "C:sus4")], [(0, 2, "C"), (2, 3, "Am"), (3, 5, "F:maj")])
        t.check(abs(cr["recall"] - 0.75) < 1e-9, f"chord recall {cr['recall']}")
        ref = auditlib.sine(440, 1.0, rate)
        m = sdr_metrics(ref, ref + 0.1 * ref, rate)
        t.check(abs(m["usdr"] - 20.0) < 0.01 and m["sisdr"] > 60, f"SDR of a 10 % gain error: uSDR {m['usdr']:.2f}, SI-SDR {m['sisdr']:.1f}")
        write_midi(d / "n.mid", rn)
        back = read_midi(d / "n.mid")
        t.check(len(back) == 3 and abs(back[2]["t"] - 1.0) < 1e-3 and abs(back[2]["len"] - 1.0) < 1e-3, "MIDI round trip")
        # --- harness: two files per tool through the stub
        stems = d / "refstems"
        stems.mkdir()
        auditlib.write_wav(stems / "vocals.wav", auditlib.sine(440, 2, rate, 0.3), rate)
        auditlib.write_wav(stems / "bass.wav", auditlib.sine(55, 2, rate, 0.3), rate)
        auditlib.write_wav(stems / "other.wav", auditlib.sine(1500, 2, rate, 0.1), rate)
        mix = auditlib.sine(440, 2, rate, 0.3) + auditlib.sine(55, 2, rate, 0.3) + auditlib.sine(1500, 2, rate, 0.1)
        truths = [
            {"est_bpm": 121.0, "bpm": 120, "est_key": "A minor", "key": "A minor", "lufs": -20.0, "tp": -3.0},
            {"est_bpm": 180.0, "bpm": 90, "est_key": "C major", "key": "A minor", "lufs": -20.0, "tp": -3.0},
        ]
        man = {k: ["audio\treference" + ("\tmode" if k == "audio2midi" else "")] for k in TOOLS}
        for i, tr in enumerate(truths):
            a = d / f"a{i}.wav"
            auditlib.write_wav(a, mix, rate)
            tr.update(stems=str(stems), est_notes=en, est_beats=[0.0, 0.51, 1.0, 1.5],
                      est_chords=[{"t": 0, "end": 2, "label": "C:maj"}, {"t": 2, "end": 3, "label": "A:min"}, {"t": 3, "end": 5, "label": "F:maj"}],
                      est_onsets=[0.005, 0.5, 0.75, 1.0])
            (d / f"a{i}.wav.truth.json").write_text(json.dumps(tr))
            json.dump(rn, open(d / f"n{i}.json", "w"))
            (d / f"b{i}.txt").write_text("0.0\n0.5\n1.0\n1.5\n")
            (d / f"c{i}.lab").write_text("0 2 C:maj\n2 4 A:min\n4 5 C:sus4\n")
            (d / f"o{i}.txt").write_text("0.0\n0.5\n1.0\n")
            man["stems"].append(f"a{i}.wav\trefstems")
            man["audio2midi"].append(f"a{i}.wav\tn{i}.json\tmelody")
            man["tempo"].append(f"a{i}.wav\t{tr['bpm']}")
            man["key"].append(f"a{i}.wav\t{tr['key']}")
            man["loudness"].append(f"a{i}.wav\tI={tr['lufs']};TP={tr['tp']}")
            man["warp"].append(f"a{i}.wav\tb{i}.txt")
            man["chords"].append(f"a{i}.wav\tc{i}.lab")
            man["slices"].append(f"a{i}.wav\to{i}.txt")
        res = {}
        for k, lines in man.items():
            (d / f"{k}.tsv").write_text("\n".join(lines) + "\n")
            rc = main([k, str(d / f"{k}.tsv"), "--root", str(d / "root"), "--lynx", str(stub), "--jobs", "2"])
            res[k] = json.loads((d / "root" / "evidence" / "D" / TOOLS[k]["item"] / f"{k}-summary.json").read_text())
            t.check(rc == 0, f"{k}: exit 0")
        s = res["tempo"]["systems"]["lynx"]
        t.check(s["metric"] == 50.0 and s["acc2"] == 100.0, f"tempo Acc1 {s['metric']} Acc2 {s['acc2']}")
        t.check(abs(res["key"]["systems"]["lynx"]["metric"] - 0.65) < 1e-9, "key MIREX mean 0.65")
        lo = res["loudness"]["systems"]["lynx"]
        t.check(abs(lo["metric"] - 0.05) < 1e-9 and abs(lo["tp_err_max"] - 0.1) < 1e-9 and res["loudness"]["dimension2"]["score"] == 10,
                f"loudness errors {lo['metric']}, TP {lo['tp_err_max']}, score {res['loudness']['dimension2']['score']}")
        t.check(abs(res["audio2midi"]["systems"]["lynx"]["metric"] - 2 / 3) < 1e-9, "audio2midi F1 2/3")
        t.check(res["audio2midi"]["dimension2"]["score"] is None, "audio2midi: no best system → unmeasured")
        w = res["warp"]["systems"]["lynx"]
        t.check(w["metric"] == 1.0 and abs(w["p95_ms"] - 10 * 0.95 + 0) < 2 and res["warp"]["dimension2"]["score"] == 10,
                f"warp F {w['metric']}, p95 {w['p95_ms']}")
        t.check(abs(res["chords"]["systems"]["lynx"]["metric"] - 0.75) < 1e-9, "chords recall 0.75")
        sl = res["slices"]["systems"]["lynx"]["metric"]
        t.check(abs(sl - 2 * 0.75 * 1.0 / 1.75) < 1e-9, f"slices F1 {sl:.3f}")
        st = res["stems"]["systems"]["lynx"]
        t.check(abs(st["metric"] - 20.0) < 0.3, f"stems uSDR {st['metric']:.2f} (noise at -20 dB)")
        # a reference system through --ref-cmd: cleaner stems (−30 dB) → LYNX 10 dB behind → score 2
        os.environ["STUB_NOISE"] = "0.0316"
        rc = main(["stems", str(d / "stems.tsv"), "--root", str(d / "root"), "--system", "demucs",
                   "--ref-cmd", f"{stub} --stemsplit {{in}} {{outdir}}"])
        os.environ.pop("STUB_NOISE")
        sm = json.loads((d / "root" / "evidence" / "D" / "D-stems" / "stems-summary.json").read_text())
        t.check(rc == 0 and sm["best"] == "demucs" and sm["dimension2"]["score"] == 2, f"best system {sm['best']}, score {sm['dimension2']}")
        # resumable: a re-run adds no rows
        n0 = len((d / "root" / "evidence" / "D" / "D-keyDetect" / "key.jsonl").read_text().splitlines())
        main(["key", str(d / "key.tsv"), "--root", str(d / "root"), "--lynx", str(stub)])
        n1 = len((d / "root" / "evidence" / "D" / "D-keyDetect" / "key.jsonl").read_text().splitlines())
        t.check(n0 == n1 == 2, f"resume: {n0} → {n1} rows")
        # in-process BS.1770 system on a -23 dBFS stereo sine
        auditlib.write_wav(d / "ebu1.wav", np.stack([auditlib.sine(1000, 3, 48000, 10 ** (-23 / 20))] * 2, 1), 48000)
        (d / "ld.tsv").write_text("audio\treference\nebu1.wav\tI=-23\n")
        main(["loudness", str(d / "ld.tsv"), "--root", str(d / "root"), "--system", "bs1770", "--set", "ebu"])
        sm = json.loads((d / "root" / "evidence" / "D" / "D-analyseSample" / "ebu-summary.json").read_text())
        t.check(sm["systems"]["bs1770"]["metric"] < 0.1, f"bs1770 on EBU case 1: error {sm['systems']['bs1770']['metric']:.3f}")
        lines = [auditlib.evidence_line(r) for r in res["key"]["evidence"]]
        t.check(lines and " — `audit-smart.py key key.tsv` — selftest — " in lines[0], f"card line: {lines[:1]}")


# ====================================================================================================== CLI
def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("tool", nargs="?", choices=sorted(TOOLS))
    ap.add_argument("manifest", nargs="?")
    ap.add_argument("--system", default="lynx", help="lynx (default), bs1770 (loudness only, in-process) or any name with --ref-cmd")
    ap.add_argument("--lynx", help="LYNX binary (default $LYNX_BIN or $AUDIT_BIN_DIR/LYNX)")
    ap.add_argument("--ref-cmd", help="command template for a reference system: {in} {out} {outdir} {mode} {stems}")
    ap.add_argument("--best-system", help="the system the relative score compares with (default: the best other system)")
    ap.add_argument("--set", help="set name (default: the manifest's file name)")
    ap.add_argument("--item", help="card item (default: the tool's item, see the table)")
    ap.add_argument("--work", help="folder for the tools' outputs (default <root>/tools-data/smart/<set>)")
    ap.add_argument("--stems", type=int, default=4, help="stem count, for the {stems} placeholder of --ref-cmd")
    ap.add_argument("--route-args", default="", help='extra argument(s) of the LYNX route, e.g. "stems=111111 model=1" or "poly=1 bends=0"')
    ap.add_argument("--jobs", type=int, default=1, help="files in parallel (max 3; one stem model at a time: keep 1 for stems)")
    ap.add_argument("--timeout", type=int, default=1800, help="seconds per file")
    ap.add_argument("--keep-outputs", action="store_true", help="keep the stems WAVs after scoring")
    ap.add_argument("--score-only", action="store_true", help="run nothing, re-score the JSONL")
    ap.add_argument("--card-lines", action="store_true", help="print the evidence lines for the card")
    auditlib.add_common_args(ap)
    a = ap.parse_args(argv)
    if a.selftest:
        selftest()
    if not a.tool or not a.manifest:
        ap.error("tool and manifest are required")
    if a.system == "bs1770" and a.tool != "loudness":
        ap.error("--system bs1770 measures loudness only")
    rows = read_manifest(a.manifest)
    runner = Runner(a, a.tool, rows, Path(a.manifest).resolve().parent)
    runner.run()
    summarise(runner, a)
    return 0


if __name__ == "__main__":
    sys.exit(main())
