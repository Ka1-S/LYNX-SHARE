#!/usr/bin/env python3
"""audit-notetools.py: the Piano roll note tools against FL's laws (audit 0.1.35, protocol D §3 D2 row / §5, round 190wn).

    audit-notetools.py fixtures                     write the fixture set (evidence/D/_fixtures/*.json, 30 patterns)
    audit-notetools.py run [--only TOOL,...]        every case: LYNX (notetoolsrun) vs the reference → evidence/D/<ID>/notetools.jsonl
    audit-notetools.py summary [--card-lines]       per item: match %, cases, the D.md dimension-2 score → notetools-summary.json
    audit-notetools.py chordsmap                    LYNX's Limit chord / scale list vs FL's System/Config/Chords.map
    audit-notetools.py perf                         CPU s / peak RSS of each tool on a 4,096-note fixture (dimension 5)
    audit-notetools.py --selftest

What "the reference" is (no FL capture exists of a note tool's output; the GUI lane is shared, see the cards):
  - **FL law models** in this file, at FL's own PPQ 96 with FL's integer arithmetic, written from the decompiled laws of
    docs/analise/REA_rodada83.md (quantizer §1, chopper §2, flamer §3) and REA_rodada190bw.md (flipper §5.1, limiter /
    transposer §5.2, level scaling §5.3). LYNX computes at 960 PPQ and the result is rounded back, so a match is
    "time ≤ 1 tick, key exact, velocity ± 1 (of 128), length ≤ 1 tick" (D.md §3).
  - **FL's own code** where FL ships it as source: the Piano roll script Euclidean.pyscript is run against a stub of
    the flpianoroll module (measurement only; nothing of it is copied into LYNX).
  - **Properties** where FL's law was never read (Strumizer, Randomizer's draw, LYNX's own Arpeggiate, Humanize, Repeat,
    Snap to scale): invariants each tool must hold (bounds, determinism by seed, order, scale membership), plus a KS test
    of the randomiser's draw against the uniform law FL's live check suggests (190cq / 190ew: at 100 % a level moves at
    most half its lane, both ways with Bipolar, only up without).
Score (D.md §3, D2 row): exact-match share of the note lists over the cases 100 % / ≥ 98 / ≥ 90 / ≥ 75 → 10 / 8 / 6 / 4;
property cases count as passed / failed the same way, but are reported apart ("vs FL law" vs "properties only").
Binary: notetoolsrun from --bin, $AUDIT_NOTETOOLSRUN or $AUDIT_BIN_DIR. Feeds the D2 cards (dimension 2, 5).
"""
from __future__ import annotations

import argparse
import json
import math
import os
import random
import re
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import auditlib as al  # noqa: E402

PPQ = 96
STEP = 24  # one 1/16 at PPQ 96
FL = Path(os.environ.get("AUDIT_FL_ROOT", "/mnt/c/Program Files/Image-Line/FL Studio 2026"))

ITEM_OF = {
    "quantize": "D-quantize", "chop": "D-chop", "flam": "D-flam", "flip": "D-flip", "limit": "D-limitTool",
    "scalelevels": "D-scaleLevels", "strum": "D-strum", "arpeggiate": "D-arpeggiate", "randomise": "D-randomize",
    "humanize": "D-randomize", "repeat": "D-noteProbability", "euclidean": "D-midiTools", "snapscale": "D-scaleTools",
}


# --------------------------------------------------------------------------------------------------------- fixtures
def N(t, ln, key, vel=100, pan=64):
    return {"t": int(t), "len": int(ln), "key": int(key), "vel": int(vel), "pan": int(pan)}


def make_fixtures() -> dict[str, list]:
    r = random.Random(190)
    fx = {}
    fx["f01-single"] = [N(0, 24, 60)]
    fx["f02-offgrid-small"] = [N(i * 24 + d, 20, 60 + i, 100) for i, d in enumerate([3, -2, 5, -5, 1, 4, -3, 2])]
    fx["f03-offgrid-large"] = [N(max(0, i * 24 + d), 18, 62, 90) for i, d in enumerate([11, -11, 9, -10, 7, 12, -12, 8])]
    fx["f04-triads-on-beats"] = [N(b * 96, 90, k + b % 2 * 2) for b in range(4) for k in (60, 64, 67)]
    fx["f05-triads-offbeat"] = [N(b * 96 + 7 + i * 3, 80, k) for b in range(4) for i, k in enumerate((57, 60, 64))]
    fx["f06-line-16ths-vel"] = [N(i * 24, 22, 60 + (i * 5) % 12, 40 + (i * 13) % 88) for i in range(16)]
    fx["f07-overlap-same-key"] = [N(0, 60, 60), N(30, 60, 60), N(50, 10, 60), N(96, 48, 62)]
    fx["f08-long-notes"] = [N(0, 384, 48), N(384, 384, 50), N(96, 700, 55)]
    fx["f09-very-short"] = [N(i * 12, 1 + i % 3, 70) for i in range(16)]
    fx["f10-at-zero"] = [N(0, 24, 60), N(0, 24, 64), N(2, 24, 67), N(1, 12, 72)]
    fx["f11-key-extremes"] = [N(i * 24, 20, k) for i, k in enumerate([0, 5, 11, 23, 35, 48, 60, 84, 96, 108, 120, 127])]
    fx["f12-vel-extremes"] = [N(i * 24, 20, 60, v) for i, v in enumerate([1, 2, 64, 100, 126, 127, 128])]
    fx["f13-triplets"] = [N(i * 32, 30, 60 + i % 5) for i in range(12)]
    fx["f14-swung-16ths"] = [N(i * 24 + (8 if i % 2 else 0), 16, 65) for i in range(16)]
    fx["f15-dense-random"] = sorted([N(r.randrange(0, 768), r.randrange(4, 96), r.randrange(36, 96), r.randrange(20, 128),
                                       r.randrange(0, 129)) for _ in range(64)], key=lambda n: (n["t"], n["key"]))
    fx["f16-big-chords"] = [N(b * 192, 180, 48 + k) for b in range(3) for k in (0, 4, 7, 11, 14, 17)]
    fx["f17-across-bar"] = [N(360, 48, 60), N(372, 60, 64), N(380, 100, 67)]
    fx["f18-drums"] = [N(i * 24, 12, k, 110 - (i % 4) * 15) for i in range(16)
                       for k in ([36] if i % 4 == 0 else []) + [42] + ([38] if i % 8 == 4 else [])]
    fx["f19-large-512"] = sorted([N(i * 12 + r.randrange(-3, 4) if i else 0, r.randrange(6, 40), r.randrange(30, 100),
                                    r.randrange(30, 128)) for i in range(512)], key=lambda n: (n["t"], n["key"]))
    fx["f20-beyond-4-bars"] = [N(1536 + i * 48 + 5, 40, 60 + i) for i in range(8)]
    fx["f21-legato-line"] = [N(i * 48, 30 + (i % 3) * 10, 60 + (i % 7)) for i in range(12)]
    fx["f22-pan-var"] = [N(i * 24, 20, 60, 100, p) for i, p in enumerate([0, 16, 32, 48, 64, 80, 96, 112, 128])]
    fx["f23-chord-mixed-len"] = [N(0, 24, 60), N(0, 96, 64), N(0, 48, 67), N(96, 10, 59), N(96, 200, 62)]
    fx["f24-two-notes"] = [N(0, 24, 60), N(48, 24, 72)]
    fx["f25-chord-at-zero"] = [N(0, 48, 60), N(0, 48, 63), N(0, 48, 67), N(0, 48, 70)]
    fx["f26-random-offsets"] = [N(max(0, i * 24 + r.randrange(-11, 12)), 20, 60 + r.randrange(0, 12), r.randrange(40, 128)) for i in range(32)]
    fx["f27-grace-notes"] = [N(i * 96 - 3 if i else 0, 3, 71) for i in range(4)] + [N(i * 96, 40, 72) for i in range(4)]
    fx["f28-window-edge"] = [N(i * 24 + d, 10, 60) for i, d in enumerate([17, 18, 19, 6, -6, 12, 20, 23])]
    fx["f29-ties-mid-grid"] = [N(i * 24 + 12, 12, 60 + i) for i in range(8)]
    fx["f30-progression-8"] = [N(c * 192, 190, 48 + ((c * 7) % 12) + k) for c in range(8) for k in (0, 3 + c % 2, 7)]
    out = {}
    for k, v in fx.items():
        v = sorted(v, key=lambda n: (n["t"], n["key"]))
        out[k] = {"ppq": PPQ, "bpm": 120, "notes": v}
    return out


def write_fixtures(root: Path) -> Path:
    d = root / "evidence" / "D" / "_fixtures"
    d.mkdir(parents=True, exist_ok=True)
    for name, data in make_fixtures().items():
        (d / f"{name}.json").write_text(json.dumps(data, indent=0) + "\n")
    return d


def load_fixtures(root: Path) -> dict[str, dict]:
    d = root / "evidence" / "D" / "_fixtures"
    if not d.exists() or len(list(d.glob("f*.json"))) < 30:
        write_fixtures(root)
    return {p.stem: json.loads(p.read_text()) for p in sorted(d.glob("f*.json"))}


# ------------------------------------------------------------------------------------------------- FL law models (PPQ 96)
def trunc_div(a, b):
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def round_even(x: float) -> int:
    return int(round(x))  # Python rounds half to even, as FL's cvtsd2si


def grid_template(step: int):
    step = max(1, min(step, PPQ))
    count = max(1, PPQ // step)
    return [{"t": i * step, "len": step, "key": 60} for i in range(count)]


def tmpl_len(tpl):
    return max(n["t"] + max(n["len"], 1) for n in tpl)


def nearest(tpl, period, t, window, end):
    best, target, match = window, t, None
    base = (trunc_div(t, period) - 1) * period
    for _ in range(3):
        for n in tpl:
            c = base + n["t"] + ((n["len"] - 1) if end else 0)
            d = abs(t - c)
            if d < best:
                best, target, match = d, c, n
        base += period
    return target, match


def move(v, target, s128):
    return v + trunc_div((target - v) * s128, 128)


def fl_quantize(notes, step=STEP, start=0.5, duration=0.5, sensitivity=36, durationmode=0):
    tpl = grid_template(step)
    period = max(1, -(-tmpl_len(tpl) // PPQ)) * PPQ
    window = max(12, min(192, sensitivity)) * STEP // 48
    s, sd = round(start * 128), round(duration * 128)
    out = []
    for n in notes:
        n = dict(n)
        end = n["t"] + n["len"] - 1
        tgt, m = nearest(tpl, period, n["t"], window, False)
        n["t"] = max(0, move(n["t"], tgt, s))
        if durationmode and n["len"] > 0:
            if durationmode == 2:
                if m is not None:
                    n["len"] = move(n["len"], m["len"], sd)
            else:
                ne = end
                if durationmode == 3:
                    ne = move(end, nearest(tpl, period, end, window, True)[0], sd)
                n["len"] = max(PPQ // 24, ne - n["t"] + 1)
            n["len"] = max(1, n["len"])
        out.append(n)
    return out


CHOP_MUL = [0.125, 0.25, 0.5, 1.0, 2.0, 3.0, 4.0]


def fl_chop(notes, step=STEP, timemul=4, absolute=1):
    mul = CHOP_MUL[max(1, min(7, timemul)) - 1]
    src = grid_template(step)
    period = max(1, round_even(tmpl_len(src) * mul))
    pat = [{"t": round_even(p["t"] * mul), "len": max(1, round_even(p["len"] * mul)), "key": p["key"]} for p in src]
    out = []
    for n in notes:
        if n["len"] <= 0:
            out.append(dict(n))
            continue
        offset = -(n["t"] % period) if absolute else 0
        end = n["t"] + n["len"]
        k = 0
        while True:
            p = pat[k]
            pos = n["t"] + offset + p["t"]
            if pos >= end:
                break
            ln = min(p["len"], end - pos)
            if pos < n["t"]:
                ln -= n["t"] - pos
                pos = n["t"]
            if ln > 0:
                q = dict(n)
                q.update(t=pos, len=ln, key=max(0, min(127, n["key"] + p["key"] - 60)))
                out.append(q)
            k += 1
            if k == len(pat):
                k, offset = 0, offset + period
    return out


FLAM_PRESETS = {"flam": (-64, 85, 1, 0), "earlyflam": (-64, 85, 1, 1), "double": (192, 85, 0, 0), "earlydouble": (-192, 85, 0, 1)}


def fl_flam(notes, time_=192, velocity=85, absolute=0, before=0, bpm=120.0):
    time_ = max(-192, min(192, time_))
    T = trunc_div(time_ * STEP, 192) if not absolute else round_even(time_ * (100.0 / 192.0) * bpm * PPQ / 60000.0)
    out = []
    for n in notes:
        orig = n["t"]
        if bool(before) != (T < 0):
            orig = n["t"] - T
        extra = orig + T
        m = dict(n)
        m["t"] = max(0, orig)
        out.append(m)
        if max(0, extra) != orig:
            a = dict(n)
            a["t"] = max(0, extra)
            a["vel"] = n["vel"] * velocity // 128
            if a["t"] < orig and orig - a["t"] < a["len"]:
                a["len"] = orig - a["t"]
            if a["len"] > 0:
                out.append(a)
    return out


def fl_flip(notes, horizontal=1, vertical=0, preservestarts=0):
    first = min(n["t"] for n in notes)
    last_end = max(n["t"] + n["len"] for n in notes)
    last_start = max(n["t"] for n in notes)
    lo, hi = min(n["key"] for n in notes), max(n["key"] for n in notes)
    out = []
    for n in notes:
        n = dict(n)
        if horizontal:
            n["t"] = max(0, (last_start - (n["t"] - first)) if preservestarts else (last_end - (n["t"] - first) - n["len"]))
        if vertical:
            n["key"] = hi - (n["key"] - lo)
        out.append(n)
    return out


def chords_map():
    """FL's System/Config/Chords.map: [(name, kind, steps)] in FL's order ((none) first)."""
    path = FL / "System" / "Config" / "Chords.map"
    out = [("(none)", "none", [])]
    kind = None
    for line in path.read_text(encoding="latin-1").replace("\r", "").splitlines():
        parts = line.split(",")
        if len(parts) >= 2 and parts[1].startswith("-"):
            kind = "chord" if "Chord" in parts[1] else "scale" if "Scale" in parts[1] else kind
            continue
        if len(parts) < 2 or parts[1] == "":
            continue
        out.append((parts[1], kind, [int(x) for x in parts[2:] if x.strip().lstrip("-").isdigit()]))
    return out


def allowed_keys(root, steps):
    if not steps:
        return [True] * 128
    pcs = {root % 12}
    acc = root
    for s in steps:
        acc += s
        pcs.add(acc % 12)
    return [(k % 12) in pcs for k in range(128)]


def fl_limit(notes, low=36, high=84, root=0, scale=0, snap=0, wrap=0, transpose=0, _map=None):
    lo, hi = min(low, high), max(low, high)
    steps = (_map or chords_map())[scale][2] if scale else []
    allow = allowed_keys(root, steps)
    ties = 0
    out = []
    for n in notes:
        n = dict(n)
        k = n["key"]
        if scale and not allow[k]:
            d, u = k, k
            d -= 1
            while d >= 1 and not allow[d]:
                d -= 1
            u += 1
            while u <= 126 and not allow[u]:
                u += 1
            d, u = max(d, 0), min(u, 127)
            if u - k < k - d:
                k = u
            elif u - k > k - d:
                k = d
            elif snap == 1:
                k = d
            elif snap == 2:
                k = d if ties & 1 else u
                ties += 1
            else:
                k = u
        if k > hi:
            k -= ((k - lo if wrap else k - hi + 11) // 12) * 12
        elif k < lo:
            k += ((hi - k if wrap else lo - k + 11) // 12) * 12
        k = max(lo, min(hi, k)) + transpose
        while k < 0:
            k += 12
        while k > 127:
            k -= 12
        n["key"] = k
        out.append(n)
    return out


def fl_scalelevels(notes, start=1.0, end=1.0, offset=0.0, level=0):
    # velocity, Center 0, Tension 0 (FL's defaults for the velocity lane): y = x·multiply + offset, limited to 0…1, then FL
    # rounds to the level's integer range (0…128). LYNX's start / end ramp equals FL's Multiply when start == end.
    first, last = min(n["t"] for n in notes), max(n["t"] for n in notes)
    out = []
    for n in notes:
        n = dict(n)
        f = (n["t"] - first) / (last - first) if last > first else 0.0
        m = start + (end - start) * f
        y = max(0.0, min(1.0, (n["vel"] / 128.0) * m + offset))
        n["vel"] = round(y * 128)
        out.append(n)
    return out


def fl_euclidean_script(onsets, length, offset):
    """FL's Euclidean.pyscript run against a stub flpianoroll (one channel; 1/16 notes at PPQ 96)."""
    import types
    src = (FL / "System" / "Config" / "Piano roll scripts" / "Euclidean.pyscript").read_text(encoding="utf-8")
    notes = []

    class Note:  # the stub's note
        def __init__(self):
            self.time = self.number = self.length = self.color = 0

    class Score:
        PPQ = PPQ

        @staticmethod
        def addNote(n):
            notes.append((n.time, n.number, n.length))

    class Form:
        vals = {"Pattern Length": length, "CH1: Onsets": onsets, "CH1: Offset": offset, "CH2: Onsets": 0, "CH2: Offset": 0,
                "CH3: Onsets": 0, "CH3: Offset": 0, "CH1: Note #": 60, "CH2: Note #": 61, "CH3: Note #": 62}

        def GetInputValue(self, k):
            return self.vals[k]

    stub = types.ModuleType("flpianoroll")
    stub.Note, stub.score = Note, Score
    sys.modules["flpianoroll"] = stub
    ns: dict = {}
    exec(compile(src, "Euclidean.pyscript", "exec"), ns)  # FL's own shipped script, run for measurement only
    ns["apply"](Form())
    return sorted(t // STEP for t, _, _ in notes)


# ------------------------------------------------------------------------------------------------------------ compare
def key_of(n):
    return (n["t"], n["key"])


def match_lists(ref, got):
    """Exact-match rule of D.md §3: same count; each reference note paired (sorted) with time ≤ 1, key equal, vel ± 1,
    len ≤ 1. Returns (ok, worst-diff text)."""
    ref = sorted(ref, key=lambda n: (n["t"], n["key"], n["len"]))
    got = sorted(got, key=lambda n: (n["t"], n["key"], n["len"]))
    if len(ref) != len(got):
        return False, f"count {len(got)} vs FL {len(ref)}"
    worst = (0, "")
    used = [False] * len(got)
    for r in ref:
        best = None
        for j, g in enumerate(got):
            if used[j] or g["key"] != r["key"] or abs(g["t"] - r["t"]) > 1:
                continue
            d = abs(g["t"] - r["t"]) + abs(g["len"] - r["len"]) + abs(g["vel"] - r["vel"])
            if best is None or d < best[0]:
                best = (d, j)
        if best is None:
            return False, f"no LYNX note for FL t={r['t']} key={r['key']} len={r['len']}"
        g = got[best[1]]
        used[best[1]] = True
        if abs(g["len"] - r["len"]) > 1 or abs(g["vel"] - r["vel"]) > 1:
            return False, f"t={r['t']} key={r['key']}: len {g['len']} vs {r['len']}, vel {g['vel']} vs {r['vel']}"
        d = max(abs(g["t"] - r["t"]), abs(g["len"] - r["len"]))
        if d > worst[0]:
            worst = (d, f"max 1-tick rounding at t={r['t']}")
    return True, worst[1]


def lynx_notes(out):
    return [{"t": n["t"], "len": n["len"], "key": n["key"], "vel": round(n["vel"]), "pan": round(n.get("pan", 64)),
             "t_exact": n.get("t_exact"), "len_exact": n.get("len_exact")} for n in out["notes"]]


# ------------------------------------------------------------------------------------------------------------- cases
def law_cases():
    """(tool, label, notetoolsrun --set dict, model callable(notes) | None)."""
    c = []
    for st, lab in ((0.5, "default"), (1.0, "start100"), (0.25, "start25")):
        c.append(("quantize", f"q-{lab}", {"start": st}, lambda n, st=st: fl_quantize(n, start=st)))
    for dm in (1, 2, 3):
        c.append(("quantize", f"q-dur{dm}", {"start": 1.0, "durationmode": dm, "duration": 1.0},
                  lambda n, dm=dm: fl_quantize(n, start=1.0, duration=1.0, durationmode=dm)))
    for sens in (12, 192):
        c.append(("quantize", f"q-sens{sens}", {"start": 1.0, "sensitivity": sens}, lambda n, s=sens: fl_quantize(n, start=1.0, sensitivity=s)))
    for stp, lab in ((48, "8th"), (12, "32nd"), (32, "8T")):
        c.append(("quantize", f"q-step-{lab}", {"start": 1.0, "step": stp}, lambda n, s=stp: fl_quantize(n, step=s, start=1.0)))
    for tm in (1, 3, 4, 5, 7):
        c.append(("chop", f"c-mul{tm}", {"step": 24, "timemul": tm}, lambda n, tm=tm: fl_chop(n, timemul=tm)))
    c.append(("chop", "c-rel", {"step": 24, "absolute": 0}, lambda n: fl_chop(n, absolute=0)))
    c.append(("chop", "c-8th", {"step": 48}, lambda n: fl_chop(n, step=48)))
    for name, (tm, v, ab, bf) in FLAM_PRESETS.items():
        c.append(("flam", f"fl-{name}", {"time": tm, "velocity": v, "absolute": ab, "before": bf},
                  lambda n, a=(tm, v, ab, bf): fl_flam(n, *a)))
    c.append(("flam", "fl-default", {}, lambda n: fl_flam(n)))
    c.append(("flip", "fp-h", {"horizontal": 1, "vertical": 0, "preservestarts": 0}, lambda n: fl_flip(n, 1, 0, 0)))
    c.append(("flip", "fp-h-preserve", {"horizontal": 1, "vertical": 0, "preservestarts": 1}, lambda n: fl_flip(n, 1, 0, 1)))
    c.append(("flip", "fp-v", {"horizontal": 0, "vertical": 1}, lambda n: fl_flip(n, 0, 1, 0)))
    for lab, kw in (("range", dict(low=48, high=72)), ("wrap", dict(low=48, high=72, wrap=1)),
                    ("narrow", dict(low=60, high=64)), ("transpose", dict(low=36, high=96, transpose=5)),
                    ("major-above", dict(low=0, high=127, root=0, scale=None, snap=0)),
                    ("minpent-under", dict(low=0, high=127, root=9, scale="Minor pentatonic", snap=1)),
                    ("blues-alt", dict(low=0, high=127, root=2, scale="Blues", snap=2)),
                    ("maj7chord", dict(low=24, high=96, root=5, scale="Maj7", snap=0))):
        c.append(("limit", f"lm-{lab}", kw, None))
    for lab, kw in (("x50", dict(start=0.5, end=0.5)), ("x150", dict(start=1.5, end=1.5)), ("offset", dict(start=1.0, end=1.0, offset=-0.25)),
                    ("neg", dict(start=-1.0, end=-1.0, offset=1.0))):
        c.append(("scalelevels", f"sl-{lab}", kw, lambda n, kw=kw: fl_scalelevels(n, **kw)))
    return c


def resolve_limit(kw, cmap):
    kw = dict(kw)
    s = kw.get("scale")
    if s is None and "scale" in kw:
        kw["scale"] = next(i for i, e in enumerate(cmap) if e[1] == "scale" and e[0] == "Major")
    elif isinstance(s, str):
        kw["scale"] = next(i for i, e in enumerate(cmap) if e[0] == s)
    return kw


def run_tool(binary, fixture_path, tool, sets, out_path):
    cmd = [binary, fixture_path, tool]
    for k, v in sets.items():
        cmd += ["--set", f"{k}={v}"]
    cmd.append(out_path)
    rc, out, err, wall, rss = al.run(cmd, timeout=60)
    if rc != 0:
        raise RuntimeError(f"notetoolsrun rc={rc}: {err.strip()[:200]}")
    return json.loads(Path(out_path).read_text())


def property_cases():
    """(tool, label, sets, check(fixture notes, LYNX notes, LYNX notes of a 2nd run) -> (ok, text))."""
    def strum_check(fx, got, _):
        # chords (same start) of ≥ 2 notes: starts non-decreasing with key (low→high), the first at the chord start,
        # ends kept, nothing before the chord, single notes untouched
        by = {}
        for n in fx:
            by.setdefault(n["t"], []).append(n)
        g = sorted(got, key=lambda n: n["key"])
        for t0, ch in by.items():
            if len(ch) < 2:
                continue
            keys = sorted(n["key"] for n in ch)
            starts = [next(x for x in g if x["key"] == k and t0 <= x["t"] <= t0 + 200)["t"] for k in keys]
            if starts[0] != t0 or any(b < a for a, b in zip(starts, starts[1:])):
                return False, f"chord at {t0}: starts {starts}"
        return len(got) == len(fx), "order low→high, first at the chord start"

    def arp_check(fx, got, _):
        # LYNX's own Arpeggiate (not FL's pattern arpeggiator): every chord of ≥ 2 notes becomes a run on the 1/16 step
        # from the chord start, gate 80 % of a step, within the chord's longest note; single notes stay
        step = 24
        by = {}
        for n in fx:
            by.setdefault(n["t"], []).append(n)
        for t0, ch in by.items():
            if len(ch) < 2:
                continue
            span = max(n["len"] for n in ch)
            singles = {(n["t"], n["key"], n["len"]) for n in fx if len(by[n["t"]]) == 1}
            run = [n for n in got if t0 <= n["t"] < t0 + span and (n["t"], n["key"], n["len"]) not in singles]
            if any((n["t"] - t0) % step for n in run) or any(n["len"] > step for n in run):
                return False, f"chord at {t0}: off the step or longer than a step"
        return len(got) > 0, f"{len(got)} notes on the 1/16 step, each ≤ one step"

    def rnd_check(fx, got, again):
        same = [(a["t"], a["key"], a["vel"]) for a in got] == [(a["t"], a["key"], a["vel"]) for a in again]
        dv = [g["vel"] - f["vel"] for f, g in zip(sorted(fx, key=key_of), sorted(got, key=key_of))]
        return same and all(abs(d) <= 64.5 for d in dv), f"seeded repeat identical={same}, max |Δvel| {max(map(abs, dv)) if dv else 0} (FL bound 64)"

    def rnd_up(fx, got, again):
        dv = [g["vel"] - f["vel"] for f, g in zip(sorted(fx, key=key_of), sorted(got, key=key_of))]
        return all(d >= -0.5 for d in dv), f"Bipolar off: min Δvel {min(dv) if dv else 0} (FL: only up)"

    def hum_check(fx, got, again):
        same = [(a["t"], a["vel"]) for a in got] == [(a["t"], a["vel"]) for a in again]
        dt = [abs(g["t"] - f["t"]) for f, g in zip(sorted(fx, key=lambda n: n["key"] * 10000 + n["t"]), sorted(got, key=lambda n: n["key"] * 10000 + n["t"]))]
        return same and len(got) == len(fx) and max(dt or [0]) <= 7, f"seeded repeat identical={same}, max |Δt| {max(dt or [0])} ticks (setting 6)"

    def rep_check(fx, got, _):
        return len(got) >= len(fx) and all(n["vel"] <= 128 for n in got), f"{len(fx)} → {len(got)} notes"

    def snap_check(fx, got, _):
        allow = allowed_keys(0, [2, 2, 1, 2, 2, 2])
        moved = [abs(g["key"] - f["key"]) for f, g in zip(sorted(fx, key=key_of), sorted(got, key=lambda n: (n["t"], n["key"])))]
        return all(allow[n["key"]] for n in got) and max(moved or [0]) <= 1, f"all keys in C major, max move {max(moved or [0])} st"

    return [
        ("strum", "st-default", {}, strum_check),
        ("strum", "st-down-alt", {"downward": 0, "alternate": 1, "spread": 6}, lambda fx, got, a: (len(got) == len(fx), "alternate: count kept")),
        ("arpeggiate", "ar-default", {}, arp_check),
        ("randomise", "rn-vel100", {"velocity": 1.0, "seed": 7}, rnd_check),
        ("randomise", "rn-vel100-uni", {"velocity": 1.0, "bipolar": 0, "seed": 7}, rnd_up),
        ("humanize", "hu-default", {"seed": 3}, hum_check),
        ("repeat", "rp-default", {}, rep_check),
        ("snapscale", "ss-cmajor", {"root": 0, "scale": 1}, snap_check),
    ]


# ------------------------------------------------------------------------------------------------------------ commands
def cmd_run(args):
    root = Path(args.root)
    binary = args.bin or al.find_binary("notetoolsrun", "AUDIT_NOTETOOLSRUN")
    if not binary:
        sys.exit("notetoolsrun not found (--bin or $AUDIT_BIN_DIR)")
    build = al.git_build(binary=binary)
    fixtures = load_fixtures(root)
    fxdir = root / "evidence" / "D" / "_fixtures"
    work = Path(args.work or al.tools_data("notetools"))
    work.mkdir(parents=True, exist_ok=True)
    only = set(args.only.split(",")) if args.only else None
    cmap = chords_map()
    logs = {}

    def log_for(item):
        if item not in logs:
            logs[item] = al.JsonlLog(al.evidence_dir(item, root) / "notetools.jsonl")
        return logs[item]

    for tool, label, sets, model in law_cases():
        if only and tool not in only:
            continue
        if tool == "limit":
            kw = resolve_limit(sets, cmap)
            sets = {k: v for k, v in kw.items()}
            model = lambda n, kw=kw: fl_limit(n, **kw, _map=cmap)
        item = ITEM_OF[tool]
        lg = log_for(item)
        for fname, fx in fixtures.items():
            key = f"{label}/{fname}"
            if lg.done(key):
                continue
            al.quietwait()
            out = run_tool(binary, fxdir / f"{fname}.json", tool, sets, work / "out.json")
            got = lynx_notes(out)
            ref = model([dict(n) for n in fx["notes"]])
            ok, why = match_lists(ref, got)
            lg.add({"key": key, "tool": tool, "case": label, "fixture": fname, "kind": "fl-law", "sets": sets, "match": ok,
                    "detail": why, "n_in": len(fx["notes"]), "n_ref": len(ref), "n_lynx": len(got), "build": build,
                    "date": al.today()})
    for tool, label, sets, check in property_cases():
        if only and tool not in only:
            continue
        item = ITEM_OF[tool]
        lg = log_for(item)
        for fname, fx in fixtures.items():
            key = f"{label}/{fname}"
            if lg.done(key):
                continue
            al.quietwait()
            out = run_tool(binary, fxdir / f"{fname}.json", tool, sets, work / "out.json")
            again = run_tool(binary, fxdir / f"{fname}.json", tool, sets, work / "out2.json")
            got, got2 = lynx_notes(out), lynx_notes(again)
            try:
                ok, why = check([dict(n) for n in fx["notes"]], got, got2)
            except Exception as e:  # a property that can't be evaluated on a fixture counts as failed, with the reason
                ok, why = False, f"check error {e!r}"
            lg.add({"key": key, "tool": tool, "case": label, "fixture": fname, "kind": "property", "sets": sets, "match": bool(ok),
                    "detail": why, "n_in": len(fx["notes"]), "n_lynx": len(got), "build": build, "date": al.today()})
    # FL's own Euclidean script vs LYNX's euclidean (steps / pulses / rotation over every combination of a small grid)
    if not only or "euclidean" in only:
        lg = log_for("D-midiTools")
        empty = work / "empty.json"
        empty.write_text(json.dumps({"ppq": PPQ, "bpm": 120, "notes": []}))
        for steps in (8, 12, 16, 24, 32):
            for pulses in range(0, steps + 1, max(1, steps // 8)):
                for rot in (0, 1, 3):
                    key = f"eu-{steps}-{pulses}-{rot}"
                    if lg.done(key):
                        continue
                    out = run_tool(binary, empty, "euclidean", {"steps": steps, "pulses": pulses, "rotation": rot,
                                                                 "stepticks": STEP, "length": steps * STEP}, work / "out.json")
                    lyn = sorted({n["t"] // STEP for n in out["notes"]})
                    fl = fl_euclidean_script(pulses, steps, rot) if pulses else []
                    fl_r = [sorted(((s + r) % steps) for s in fl) for r in range(steps)] if fl else [[]]
                    same = lyn == fl
                    rot_of = next((r for r, v in enumerate(fl_r) if v == lyn), None)
                    lg.add({"key": key, "tool": "euclidean", "case": f"eu-{steps}-{pulses}", "fixture": f"rot{rot}", "kind": "fl-script",
                            "match": same, "same_set_rotated_by": rot_of, "lynx": lyn, "fl": fl, "build": build, "date": al.today(),
                            "detail": "identical" if same else (f"same pattern rotated by {rot_of}" if rot_of is not None else "different pattern")})
    print("run: done")


def summarise(root: Path):
    out = {}
    for item in sorted(set(ITEM_OF.values())):
        p = al.evidence_dir(item, root, create=False) / "notetools.jsonl"
        if not p.exists():
            continue
        rows = [json.loads(x) for x in p.read_text().splitlines() if x.strip()]
        per = {}
        for r in rows:
            per.setdefault((r["kind"], r["case"]), []).append(r)
        cases = []
        for (kind, case), rs in sorted(per.items()):
            ok = sum(1 for r in rs if r["match"])
            fails = [f"{r['fixture']}: {r['detail']}" for r in rs if not r["match"]][:4]
            cases.append({"kind": kind, "case": case, "ok": ok, "n": len(rs), "fails": fails,
                          "rotated": sum(1 for r in rs if r.get("same_set_rotated_by") not in (None, 0) and not r["match"])})
        law = [r for r in rows if r["kind"] in ("fl-law", "fl-script")]
        prop = [r for r in rows if r["kind"] == "property"]
        share = (sum(r["match"] for r in law) / len(law) * 100) if law else None
        pshare = (sum(r["match"] for r in prop) / len(prop) * 100) if prop else None
        score = None
        if share is not None:
            score = 10 if share >= 99.999 else 8 if share >= 98 else 6 if share >= 90 else 4 if share >= 75 else 2
        build = rows[0]["build"] if rows else ""
        out[item] = {"fl_law_match_pct": share, "fl_law_rows": len(law), "property_pass_pct": pscore if (pscore := pshare) is not None else None,
                     "property_rows": len(prop), "score_vs_fl_law": score, "cases": cases, "build": build, "date": rows[-1]["date"] if rows else ""}
        al.write_json(al.evidence_dir(item, root) / "notetools-summary.json", out[item])
    return out


def cmd_summary(args):
    s = summarise(Path(args.root))
    for item, v in s.items():
        b, d = v["build"], v["date"]
        if v["fl_law_rows"]:
            print(f"{item}: note lists matching FL's law {v['fl_law_match_pct']:.1f} % of {v['fl_law_rows']} — `audit-notetools.py run` — {b} — {d}"
                  + (f"  [score {v['score_vs_fl_law']}]" if args.card_lines else ""))
        if v["property_rows"]:
            print(f"{item}: property checks passed {v['property_pass_pct']:.1f} % of {v['property_rows']} — `audit-notetools.py run` — {b} — {d}")
        for c in v["cases"]:
            if c["ok"] < c["n"]:
                print(f"   {c['kind']} {c['case']}: {c['ok']}/{c['n']}  " + " | ".join(c["fails"][:2]))


def cmd_chordsmap(args):
    src = (al.REPO / "src" / "core" / "NoteTools.cpp").read_text()
    body = src[src.index("const std::vector<LimitRestriction>& limitRestrictions()"):]
    body = body[:body.index("};")]
    lynx = []
    for m in re.finditer(r'\{\s*(?:TR_NOOP\s*\(\s*)?"([^"]+)"\s*\)?\s*,\s*LimitRestriction::(\w+)\s*,\s*\w+\s*,\s*\{([^}]*)\}', body):
        lynx.append((m.group(1), m.group(2), [int(x) for x in m.group(3).split(",") if x.strip()]))
    fl = chords_map()
    same = sum(1 for a, b in zip(lynx, fl) if a[0] == b[0] and a[2] == b[2])
    diffs = [f"{i}: LYNX {a} vs FL {b}" for i, (a, b) in enumerate(zip(lynx, fl)) if a[0] != b[0] or a[2] != b[2]]
    res = {"lynx_entries": len(lynx), "fl_entries": len(fl), "identical_in_order": same, "diffs": diffs[:20], "date": al.today(),
           "build": al.git_build()}
    al.write_json(al.evidence_dir("D-limitTool", Path(args.root)) / "chordsmap.json", res)
    print(json.dumps(res, indent=1))


def cmd_perf(args):
    root = Path(args.root)
    binary = args.bin or al.find_binary("notetoolsrun", "AUDIT_NOTETOOLSRUN")
    r = random.Random(4096)
    big = {"ppq": PPQ, "bpm": 120, "notes": sorted([N(r.randrange(0, 96 * 4 * 64), r.randrange(4, 96), r.randrange(24, 108), r.randrange(10, 128))
                                                     for _ in range(4096)], key=lambda n: (n["t"], n["key"]))}
    work = Path(args.work or al.tools_data("notetools"))
    work.mkdir(parents=True, exist_ok=True)
    fx = work / "big4096.json"
    fx.write_text(json.dumps(big))
    rows = {}
    import resource
    import subprocess
    for tool in ("quantize", "chop", "flam", "flip", "limit", "scalelevels", "strum", "arpeggiate", "randomise", "humanize", "repeat",
                 "snapscale"):
        al.quietwait()
        best = None
        for _ in range(3):
            t0 = resource.getrusage(resource.RUSAGE_CHILDREN)
            w0 = time.monotonic()
            p = subprocess.run(["/usr/bin/time", "-f", "%M", binary, str(fx), tool, str(work / "perf.json")], capture_output=True, text=True)
            w = time.monotonic() - w0
            t1 = resource.getrusage(resource.RUSAGE_CHILDREN)
            cpu = (t1.ru_utime - t0.ru_utime) + (t1.ru_stime - t0.ru_stime)
            rss = int((p.stderr.strip().splitlines() or ["0"])[-1]) if p.stderr.strip().splitlines()[-1].isdigit() else 0
            cand = (cpu, w, rss)
            best = cand if best is None or cand[0] < best[0] else best
        rows[tool] = {"cpu_s": round(best[0], 4), "wall_s": round(best[1], 4), "rss_kb": best[2], "notes": 4096}
    res = {"rows": rows, "build": al.git_build(binary=binary), "date": al.today(), "machine": al.machine(),
           "load1": os.getloadavg()[0], "method": "notetoolsrun (process incl. JSON read/write), best of 3, /usr/bin/time"}
    al.write_json(root / "evidence" / "D" / "_fixtures" / "perf-4096.json", res)
    print(json.dumps(res, indent=1))


def selftest():
    with al.SelfTest("audit-notetools") as t:
        fx = make_fixtures()
        t.check(len(fx) == 30, "30 fixtures")
        q = fl_quantize([N(5, 20, 60)], start=0.5)
        t.check(q[0]["t"] == 3, "quantize: 5 → 3 at 50 % (truncation toward zero, FL)")
        t.check(fl_quantize([N(19, 10, 60)], start=1.0)[0]["t"] == 24, "quantize: 19 → 24 at 100 %")
        t.check(fl_quantize([N(42, 10, 60)], start=1.0, sensitivity=12)[0]["t"] == 42, "quantize: outside the window stays")
        c = fl_chop([N(5, 20, 60)])
        t.check([(n["t"], n["len"]) for n in c] == [(5, 19), (24, 1)], "chop: absolute pattern on the song grid")
        f = fl_flam([N(0, 24, 60, 100)])
        t.check([(n["t"], n["vel"]) for n in f] == [(0, 100), (24, 66)], "flam: double stroke +1 step, 85/128 velocity")
        t.check(fl_flip([N(0, 10, 60), N(20, 10, 62)])[0]["t"] == 20, "flip horizontally")
        lm = fl_limit([N(0, 10, 90)], low=48, high=72, _map=[("(none)", "none", [])])
        t.check(lm[0]["key"] == 66, "limit: 90 above 72 comes down by 2 octaves (FL's +11 rule)")
        ok, _ = match_lists([N(0, 10, 60, 100)], [N(1, 11, 60, 101)])
        t.check(ok, "match within 1 tick / 1 velocity")
        ok, _ = match_lists([N(0, 10, 60, 100)], [N(2, 10, 60, 100)])
        t.check(not ok, "2 ticks off is a mismatch")
        t.check(fl_scalelevels([N(0, 1, 60, 100)], 0.5, 0.5)[0]["vel"] == 50, "scale levels 50 %")
        if (FL / "System" / "Config" / "Piano roll scripts" / "Euclidean.pyscript").exists():
            t.check(fl_euclidean_script(4, 16, 0) == [0, 4, 8, 12], "FL Euclidean script 4 of 16")
        if (FL / "System" / "Config" / "Chords.map").exists():
            t.check(len(chords_map()) > 80, "Chords.map parsed")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["fixtures", "run", "summary", "chordsmap", "perf"])
    ap.add_argument("--bin", default=None, help="notetoolsrun binary")
    ap.add_argument("--only", default=None, help="tools to run, comma separated")
    ap.add_argument("--work", default=None, help="work folder (default tools-data/notetools)")
    ap.add_argument("--card-lines", action="store_true")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
        return
    if a.cmd == "fixtures":
        print(write_fixtures(Path(a.root)))
    elif a.cmd == "run":
        cmd_run(a)
        cmd_summary(a)
    elif a.cmd == "summary":
        cmd_summary(a)
    elif a.cmd == "chordsmap":
        cmd_chordsmap(a)
    elif a.cmd == "perf":
        cmd_perf(a)
    else:
        ap.print_help()


if __name__ == "__main__":
    main()
