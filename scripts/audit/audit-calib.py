#!/usr/bin/env python3
"""audit-calib.py: calibrate the W1 detectors (audit-dsphealth.py, audit-fxprobe.py) against FL's own renders.

Audit 0.1.35, round 190wl (Wave 1). 190wi's hand-off: "calibrate before citing": a detector that flags FL's own render
of the same input is measuring a property of the FL design, not a LYNX defect. This tool runs the detectors on FL's
render and on LYNX's render of the SAME .flp (renderwav: the same channel, mixer and master chain), so the two sides
differ only by the engine under test.

Modes:
  rendertests --renderwav BIN [--out TSV]
        FL's 82 render tests (FL /R cache, made 2026-10-16) vs LYNX renderwav: per test the absolute detectors of
        dsphealth on both sides: NaN / Inf, DC (dBFS), peak (dBFS), onset click excess (dsphealth's steal heuristic at
        the project's note onsets). A detector that fails on FL's own render is "miscalibrated for FL ports".
  make-notes --item ID --template FLP [--outdir DIR]
        one .flp per dsphealth note script (keys, velocity, single, steal, chordline) from an instrument's render test:
        only the pattern notes (0xE0) change; the times are dsphealth's (seconds at the template's tempo). Writes
        fl-list.txt for scripts/flref-fl.sh (the FL render queue).
  make-probe --item ID --template EFFECT_RT.flp --sampler SAMPLER_RT.flp [--outdir DIR] [--probes imp,sweep,…]
        one .flp per fxprobe probe: the effect's render test with its generator channel replaced by FL's Sampler
        channel (from the Sampler render test) playing the probe WAV (44.1 kHz, written beside the .flp) at its root
        key, so FL and LYNX pass the same probe through the same slot.
  render-lynx --dir DIR --renderwav BIN
        renderwav on every .flp of DIR → DIR/lynx/<name>.wav (32-bit float).
  compare --item ID --dir DIR [--fl-cache C] [--kind notes|probe] [--card-lines]
        the detectors on FL's and LYNX's renders of DIR's .flp files → evidence/<D>/<ID>/calib.json
  --selftest

FL is never started here: FL renders come from the FL render-queue round (scripts/flref-fl.sh under the FL + GUI locks).
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import math
import os
import struct
import subprocess
import sys
import tempfile

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import auditlib as al  # noqa: E402
import flplib  # noqa: E402

TOOL = "audit-calib.py"
FL_ROOT = flplib.FL_ROOT_DEFAULT
RT_DIR = os.path.join(FL_ROOT, "Data", "System", "Render tests")
FL_RT_CACHE = "/mnt/c/Users/kauan/lynx-test/flref/fl/System-Render_tests"
FL_CACHE = "/mnt/e/lynx-work/audit035/tools-data/flref-bank"
EV_TEMPO, EV_NOTES, EV_NEWCHAN, EV_NEWPAT = 0x9C, 0xE0, 0x40, 0x41


def _load_mod(name):
    spec = importlib.util.spec_from_file_location(name.replace("-", "_"), os.path.join(HERE, name + ".py"))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


# ------------------------------------------------------------------------------------------------ flp helpers
def tempo_bpm(f) -> float:
    for e in f.events:
        if e.id == EV_TEMPO and e.value:
            return e.value / 1000.0
    return 120.0


def note_onsets(f) -> list:
    """Onsets (seconds) of every note of the first pattern, pattern mode at the project tempo."""
    bpm, ppq = tempo_bpm(f), f.ppq or 96
    out = []
    for e in f.events:
        if e.id == EV_NOTES:
            d = e.data
            for o in range(0, len(d) - 23, 24):
                pos = struct.unpack_from("<I", d, o)[0]
                out.append({"t": pos / ppq * 60.0 / bpm, "key": struct.unpack_from("<H", d, o + 12)[0], "vel": d[o + 21]})
            break
    return out


def note_record(pos, chan, length, key, vel, proto: bytes) -> bytes:
    r = bytearray(proto if len(proto) == 24 else bytes.fromhex("000000000040000030000000180000007800400040648080"))
    struct.pack_into("<I", r, 0, int(pos))
    struct.pack_into("<H", r, 6, int(chan))
    struct.pack_into("<I", r, 8, max(1, int(length)))
    struct.pack_into("<H", r, 12, int(key))
    r[21] = max(0, min(128, int(vel)))
    return bytes(r)


def with_notes(template, notes: list):
    """A copy of ``template`` whose first pattern's notes are ``notes`` (t / len in seconds at the template tempo)."""
    out = flplib.unscrambled_copy(template)
    bpm, ppq = tempo_bpm(out), out.ppq or 96
    tps = ppq * bpm / 60.0
    ev = next((e for e in out.events if e.id == EV_NOTES), None)
    if ev is None:
        raise ValueError("template has no pattern notes (0xE0)")
    proto = ev.data[:24]
    chan = struct.unpack_from("<H", proto, 6)[0] if len(proto) == 24 else 0
    recs = sorted(notes, key=lambda n: n["t"])
    ev.data = b"".join(note_record(round(n["t"] * tps), chan, round(n["len"] * tps), n["key"], n["vel"], proto) for n in recs)
    return out


# ------------------------------------------------------------------------------------------------ detectors
def detect(x: np.ndarray, sr: int, onsets: list) -> dict:
    """dsphealth's absolute detectors on one render (the same formulas: check_nan_dc, _click)."""
    nan = int(np.sum(~np.isfinite(x)))
    x = np.nan_to_num(x)
    dc = max(al.db(abs(float(np.mean(x[:, c] if x.ndim == 2 else x)))) for c in range(x.shape[1] if x.ndim == 2 else 1))
    pk = al.db(float(np.max(np.abs(x)))) if x.size else -200.0
    r = {"nan_inf": nan, "dc_dbfs": round(dc, 1), "peak_dbfs": round(pk, 2), "len_s": round(len(x) / sr, 3)}
    ok = [n for n in onsets if n["t"] * sr < len(x) - 0.004 * sr]
    if ok:
        dh = _load_mod("audit-dsphealth")
        ex, ab = dh._click(x, sr, ok)
        r["click_excess_db"], r["click_peak_dbfs"] = ex, ab
    return r


def verdicts(d: dict) -> dict:
    """dsphealth's absolute thresholds: DC ≤ −80 dBFS, peak ≤ +6 dBFS, onset click excess ≤ 6 dB or peak ≤ −60."""
    v = {"nan": d["nan_inf"] == 0, "dc": d["dc_dbfs"] <= -80, "overs": d["peak_dbfs"] <= 6}
    if "click_excess_db" in d:
        v["click"] = d["click_excess_db"] <= 6 or d["click_peak_dbfs"] <= -60
    return v


def aligned_16bit(ref: np.ndarray, x: np.ndarray):
    """x shifted onto ref (lag by cross-correlation: a chain latency / PDC difference), cut to ref's length and rounded
    to a 16-bit word like FL's /R renders, so a detector sees the same span, the same alignment and the same floor."""
    lag = al.find_lag(al.mono(ref), al.mono(x))
    if lag > 0:
        x = x[lag:]
    elif lag < 0:
        x = np.concatenate([np.zeros((-lag,) + x.shape[1:]), x])
    n = len(ref)
    if len(x) < n:
        x = np.concatenate([x, np.zeros((n - len(x),) + x.shape[1:])])
    return np.round(np.clip(x[:n], -1, 1) * 32767) / 32767, int(lag)


def relative_verdicts(d: dict, fl: dict) -> dict:
    """The calibrated detectors for FL ports: LYNX against FL's own value on the same input (FL's design is the
    target): DC ≤ FL's + 3 dB (or ≤ −80 dBFS), onset click excess ≤ FL's + 3 dB (or ≤ 6 dB, or peak ≤ −60 dBFS)."""
    v = {"nan": d["nan_inf"] == 0, "dc": d["dc_dbfs"] <= max(fl["dc_dbfs"] + 3, -80), "overs": d["peak_dbfs"] <= max(fl["peak_dbfs"] + 0.5, 6)}
    if "click_excess_db" in d and "click_excess_db" in fl:
        v["click"] = d["click_excess_db"] <= max(fl["click_excess_db"] + 3, 6) or d["click_peak_dbfs"] <= -60
    return v


def read_any(path):
    if path.endswith(".wav"):
        return al.read_wav(path)
    a = np.fromfile(path, "<f4").astype(np.float64)
    n = len(a) // 2
    return np.stack([a[:n], a[n:2 * n]], axis=1), 44100


def renderwav(bin_, flp, out_wav, timeout=600):
    raw = out_wav + ".raw"
    env = dict(os.environ, LYNX_RAW=raw, FL_ROOT=FL_ROOT)
    al.quietwait()
    p = subprocess.run(["nice", "-n", "10", bin_, flp, "/dev/null", "song"], env=env, capture_output=True,
                       text=True, timeout=timeout)
    if not os.path.exists(raw):
        return p.returncode, None
    x, sr = read_any(raw)
    al.write_wav(out_wav, x, sr, bits=32)
    os.remove(raw)
    return p.returncode, out_wav


# ------------------------------------------------------------------------------------------------ modes
def cmd_rendertests(a) -> int:
    rows = []
    done = {}
    if a.out and os.path.exists(a.out):
        for line in open(a.out):
            if line.startswith("test\t"):
                continue
            done[line.split("\t", 1)[0]] = line
    work = os.path.join(a.tools_data, "calib", "rendertests")
    os.makedirs(work, exist_ok=True)
    cols = ["test", "fl_dc", "lx_dc", "fl_peak", "lx_peak", "fl_click", "lx_click", "fl_fail", "lx_fail",
            "lx_dc_cal", "lx_click_cal", "lag", "lx_fail_cal", "note"]
    fh = open(a.out, "a") if a.out else None
    if fh and not done:
        fh.write("\t".join(cols) + "\n")
    for ref in sorted(os.listdir(FL_RT_CACHE)):
        if not ref.endswith(".wav"):
            continue
        name = ref[:-4]
        if name in done:
            continue
        flp = os.path.join(RT_DIR, name + ".flp")
        if not os.path.exists(flp):
            continue
        on = note_onsets(flplib.read_file(flp))
        fx, fsr = al.read_wav(os.path.join(FL_RT_CACHE, ref))
        out = os.path.join(work, name + ".wav")
        rc, lw = renderwav(a.renderwav, flp, out)
        fd = detect(fx, fsr, on)
        ld = cd = None
        lag = None
        if lw:
            lx, lsr = al.read_wav(lw)
            ld = detect(lx, lsr, on)            # raw: what dsphealth's absolute detectors see
            lxa, lag = aligned_16bit(fx, lx)    # calibrated: aligned to FL, FL's length, FL's 16-bit word
            cd = detect(lxa, lsr, on)
            os.remove(lw)
        fv = verdicts(fd)
        lv = verdicts(ld) if ld else {}
        cv = relative_verdicts(cd, fd) if cd else {}
        row = [name, fd["dc_dbfs"], ld and ld["dc_dbfs"], fd["peak_dbfs"], ld and ld["peak_dbfs"],
               fd.get("click_excess_db"), ld and ld.get("click_excess_db"),
               ",".join(k for k, ok in fv.items() if not ok), ",".join(k for k, ok in lv.items() if not ok),
               cd and cd["dc_dbfs"], cd and cd.get("click_excess_db"), lag,
               ",".join(k for k, ok in cv.items() if not ok), "" if ld else f"renderwav rc={rc}"]
        line = "\t".join("" if c is None else str(c) for c in row) + "\n"
        rows.append(row)
        if fh:
            fh.write(line)
            fh.flush()
        print(line, end="")
    return 0


DSP_SCRIPTS = ("keys", "velocity", "single", "steal", "chordline")


def cmd_make_notes(a) -> int:
    dh = _load_mod("audit-dsphealth")
    sc = dh.scripts()
    tpl = flplib.read_file(a.template)
    out = a.outdir or os.path.join(a.tools_data, "calib", a.item, "notes")
    os.makedirs(out, exist_ok=True)
    lst = []
    bpm = tempo_bpm(tpl)
    for k in DSP_SCRIPTS:
        s = sc[k]
        f = with_notes(tpl, s["notes"])
        p = os.path.join(out, f"{a.item}-{k}.flp")
        flplib.write_file(p, f)
        al.write_json(os.path.join(out, f"{a.item}-{k}.json"), dict(s, bpm=bpm))
        lst.append(p)
    with open(os.path.join(out, "fl-list.txt"), "w") as fh:
        fh.write("\n".join(lst) + "\n")
    print(f"{len(lst)} .flp in {out} (tempo {bpm} BPM); FL queue: bash scripts/flref-fl.sh {out}/fl-list.txt {FL_CACHE}")
    return 0


# probe signals at 44.1 kHz (FL's render rate here), as fxprobe's, written beside the .flp
def cmd_make_probe(a) -> int:
    fp = _load_mod("audit-fxprobe")
    probes = fp.make_probes(44100)
    want = a.probes.split(",") if a.probes else list(probes)
    out = a.outdir or os.path.join(a.tools_data, "calib", a.item, "probe")
    os.makedirs(out, exist_ok=True)
    eff = flplib.read_file(a.template)
    smp = flplib.read_file(a.sampler)
    lst = []
    for name in want:
        x = probes[name]
        wav = os.path.join(out, f"probe-{name}.wav")
        al.write_wav(wav, np.asarray(x, dtype=np.float64), 44100)
        f = splice_sampler(eff, smp, wav_windows_path(wav), len(x) / 44100.0)
        p = os.path.join(out, f"{a.item}-{name}.flp")
        flplib.write_file(p, f)
        lst.append(p)
    with open(os.path.join(out, "fl-list.txt"), "w") as fh:
        fh.write("\n".join(lst) + "\n")
    print(f"{len(lst)} .flp in {out}; FL queue: bash scripts/flref-fl.sh {out}/fl-list.txt {FL_CACHE}")
    return 0


def wav_windows_path(p: str) -> str:
    if p.startswith("/mnt/") and len(p) > 6:
        return p[5].upper() + ":\\" + p[7:].replace("/", "\\")
    return p


def _channel_span(f, idx=0):
    """[start, end) of the idx-th channel block (0x40 … before the next 0x40 or the first mixer / arrangement event)."""
    starts = [i for i, e in enumerate(f.events) if e.id == EV_NEWCHAN]
    if idx >= len(starts):
        raise ValueError("no such channel")
    s = starts[idx]
    stop_ids = {EV_NEWCHAN, 0xE9, 0xEE, 0xEC, 0xE4}  # next channel, playlist / arrangement, mixer data, (0xE4 inside: allowed)
    e = s + 1
    while e < len(f.events) and f.events[e].id not in (EV_NEWCHAN, 0xE9, 0xEC, 0xEE, 0x63, 0xC1):
        e += 1
    return s, e


EV_SAMPLE_PATH, EV_FX_NUM = 0xC4, 0x16
TEXT_EVENTS = {0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF}


def _ansi_texts(f) -> bool:
    """True when the project stores ANSI strings (an FL before the UTF-16 switch): judged on its plugin / channel names."""
    for ev in f.events:
        if ev.id in (0xC9, 0xCB, 0xC0) and len(ev.data) >= 2:
            return ev.data[1:2] != b"\x00"
    return False


def splice_sampler(eff, smp, sample_path: str, seconds: float):
    """The effect render test with its generator channel replaced by the Sampler render test's channel block (sample
    path = ``sample_path``, the insert routing of the effect test kept) and one note at the Sampler's root key (C5)
    long enough for the probe."""
    out = flplib.unscrambled_copy(eff)
    s0, e0 = _channel_span(out, 0)
    fxnum = next((ev.value for ev in out.events[s0:e0] if ev.id == EV_FX_NUM), None)
    ss, se = _channel_span(flplib.unscrambled_copy(smp), 0)
    block = [flplib.Event(ev.id, ev.value, ev.data) for ev in flplib.unscrambled_copy(smp).events[ss:se]]
    # text events follow the template's encoding (projects saved by old FL versions keep ANSI strings)
    ansi = _ansi_texts(out)
    for ev in block:
        if ev.id == EV_SAMPLE_PATH:
            ev.data = (sample_path + "\x00").encode("utf-16-le")
        if ansi and ev.id in TEXT_EVENTS and ev.data and len(ev.data) % 2 == 0 and ev.data[1:2] == b"\x00":
            ev.data = ev.data.decode("utf-16-le", "replace").encode("latin-1", "replace")
        if ev.id == EV_FX_NUM and fxnum is not None:
            ev.value = fxnum
    out.events[s0:e0] = block
    return with_notes(out, [{"t": 0.0, "len": seconds + 0.05, "key": 60, "vel": 100}])


def cmd_render_lynx(a) -> int:
    os.makedirs(os.path.join(a.dir, "lynx"), exist_ok=True)
    n = 0
    for fn in sorted(os.listdir(a.dir)):
        if not fn.endswith(".flp"):
            continue
        out = os.path.join(a.dir, "lynx", fn[:-4] + ".wav")
        if os.path.exists(out) and not a.force:
            continue
        rc, w = renderwav(a.renderwav, os.path.join(a.dir, fn), out)
        print(f"{fn}: rc={rc} {'ok' if w else 'NO RENDER'}")
        n += 1
    print(f"render-lynx: {n} rendered")
    return 0


def fl_render_of(flp: str, cache: str) -> str:
    return flplib.flref_wav_path(flp, cache)


def cmd_compare(a) -> int:
    rows = {}
    for fn in sorted(os.listdir(a.dir)):
        if not fn.endswith(".flp"):
            continue
        flp = os.path.join(a.dir, fn)
        name = fn[:-4]
        flw = fl_render_of(flp, a.fl_cache)
        lxw = os.path.join(a.dir, "lynx", name + ".wav")
        js = os.path.join(a.dir, name + ".json")
        on = json.load(open(js))["notes"] if os.path.exists(js) else note_onsets(flplib.read_file(flp))
        r = {"flp": flp}
        if os.path.exists(flw):
            x, sr = al.read_wav(flw)
            r["fl"] = detect(x, sr, on)
            r["fl_fail"] = [k for k, ok in verdicts(r["fl"]).items() if not ok]
        else:
            r["fl"] = None
        if os.path.exists(lxw):
            x, sr = al.read_wav(lxw)
            r["lynx"] = detect(x, sr, on)
            r["lynx_fail"] = [k for k, ok in verdicts(r["lynx"]).items() if not ok]
        if r.get("fl") and r.get("lynx"):
            import flref_compare as fc  # scripts/
            import fxparity as fxp
            c = fc.compare(flw, lxw)
            r["parity"] = {k: c.get(k) for k in ("esr_db", "rms_db", "spec_db", "env_corr", "lag")}
            r["parity"]["score"] = fxp.score(c)
        rows[name] = r
    ev_dir = str(al.evidence_dir(a.item, a.root))  # (round 191d, NOTES-SWEEP B46: --root, never the shared folder)
    al.write_json(os.path.join(ev_dir, f"calib-{a.kind}.json"), {"item": a.item, "rows": rows, "tool": TOOL})
    for k, r in rows.items():
        print(k, "FL fails:", r.get("fl_fail"), "LYNX fails:", r.get("lynx_fail"), "parity:", (r.get("parity") or {}).get("score"))
    return 0


# ------------------------------------------------------------------------------------------------ main
def parser():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mode", nargs="?", choices=["rendertests", "make-notes", "make-probe", "render-lynx", "compare"])
    ap.add_argument("--renderwav")
    ap.add_argument("--out")
    ap.add_argument("--item")
    ap.add_argument("--template")
    ap.add_argument("--sampler", default=os.path.join(RT_DIR, "Sampler.flp"))
    ap.add_argument("--outdir")
    ap.add_argument("--probes")
    ap.add_argument("--dir")
    ap.add_argument("--fl-cache", default=FL_CACHE)
    ap.add_argument("--kind", default="notes")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--root", default=str(al.AUDIT_ROOT))
    ap.add_argument("--tools-data", default=None)
    ap.add_argument("--selftest", action="store_true")
    return ap


def selftest() -> int:
    with al.SelfTest("audit-calib") as t:
        _selftest(t)
    return 0


def _selftest(t):
    tpl = flplib.make_fixture()
    tpl.events.insert(2, flplib.Event(EV_TEMPO, 120000))
    tpl.events.append(flplib.Event(EV_NEWPAT, 1))
    tpl.events.append(flplib.Event(EV_NOTES, data=note_record(0, 0, 48, 60, 100, b"")))
    f = with_notes(tpl, [{"t": 0.5, "len": 0.25, "key": 72, "vel": 90}, {"t": 0.0, "len": 1.0, "key": 60, "vel": 127}])
    g = flplib.read_events(flplib.write_events(f))
    on = note_onsets(g)
    t.check(len(on) == 2 and on[0]["t"] == 0.0 and abs(on[1]["t"] - 0.5) < 1e-9 and on[1]["key"] == 72, f"notes {on}")
    sr = 44100
    x = np.zeros((sr, 2))
    x[1000:, :] = 0.5 * np.sin(np.arange(sr - 1000) * 2 * np.pi * 440 / sr)[:, None]
    d = detect(x, sr, [{"t": 1000 / sr}])
    v = verdicts(d)
    t.check(d["nan_inf"] == 0 and d["peak_dbfs"] < 0 and v["overs"], f"detect {d}")
    t.check(wav_windows_path("/mnt/e/a/b.wav") == "E:\\a\\b.wav", "windows path")


def main(argv=None) -> int:
    a = parser().parse_args(argv)
    if a.selftest:
        return selftest()
    if a.tools_data is None:
        a.tools_data = os.path.join(a.root, "tools-data")
    sys.path.insert(0, os.path.join(HERE, ".."))  # scripts/ (flref_compare, fxparity)
    return {"rendertests": cmd_rendertests, "make-notes": cmd_make_notes, "make-probe": cmd_make_probe,
            "render-lynx": cmd_render_lynx, "compare": cmd_compare}[a.mode](a)


if __name__ == "__main__":
    sys.exit(main())
