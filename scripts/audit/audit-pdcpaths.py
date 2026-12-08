#!/usr/bin/env python3
"""audit-pdcpaths.py: latency compensation on parallel paths, measured in LYNX's own export (audit 0.1.35 W4, E.md §4 PDC).

    audit-pdcpaths.py gen <base.json> <impulse.wav> <outdir> [--fx kind,kind ...] [--fxjson kind=file.json ...]
    audit-pdcpaths.py run <outdir> --app "<command prefix>"         (each project: <prefix> --export <p.lynx> <p.wav>)
    audit-pdcpaths.py score <outdir> [--json out.json] [--card-lines]
    audit-pdcpaths.py --selftest

``gen`` writes, from a project as ``LYNX --projectjson`` gives it (one Sampler channel playing an impulse, any FL probe
project), one ``.lynx`` per (effect, topology, solo) case. Two channels play the same impulse at the same time:

* ``parallel``  path A: ch0 → insert 1 → Master;  path B: ch1 → insert 2 [effect] → Master
* ``send``      path A: ch0 → insert 1 → Master;  path B: ch1 → insert 2 (not to Master) → send → insert 3 [effect] → Master
* ``group``     path A: ch0 → insert 1 → Master;  path B: ch1 → insert 2 → insert 4 [effect] (a bus) → Master
* ``chain2``    path A: ch0 → insert 1 [effect] → Master;  path B: ch1 → insert 2 [the same effect twice] → Master

and each case three times: both channels, ch0 alone, ch1 alone (the other channel muted: the mixer graph, so the latency
plan, stays the same). ``score`` finds the impulse peak of each solo render; the alignment error is (peak B − peak A)
samples (0 = PDC aligned the paths), and the export's own trim is peak A − the impulse's position in the source.
``--fxjson kind=file`` takes an effect entry (JSON object, e.g. from a --projectjson of an FL project, with its FL state)
instead of the effect's LYNX defaults.
"""
from __future__ import annotations

import argparse
import copy
import json
import os
import shlex
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import auditlib  # noqa: E402

TOPOLOGIES = ("parallel", "send", "group", "chain2")


def _track(base, name):
    t = copy.deepcopy(base)
    t["effects"] = []
    t["name"] = name
    for k in ("sends", "preSends", "toMaster", "latencyMs"):
        t.pop(k, None)
    return t


def make_case(base, impulse, fx, topo, solo):
    d = copy.deepcopy(base)
    ch0 = d["channels"][0]
    ch0["sample"] = impulse
    ch0["mixer"] = 1
    ch0["muted"] = solo == "B"
    ch1 = copy.deepcopy(ch0)
    ch1["name"] = "Path B"
    ch1["uid"] = "00000100000000f1"
    ch1["mixer"] = 2
    ch1["muted"] = solo == "A"
    d["channels"] = [ch0, ch1]
    mix = d["mixer"]
    tmpl = mix[1]
    for i in (1, 2, 3, 4):
        mix[i] = _track(tmpl, f"Insert {i}")
    fxe = lambda: copy.deepcopy(fx) if fx else None  # noqa: E731
    if topo == "parallel":
        if fx:
            mix[2]["effects"] = [fxe()]
    elif topo == "send":
        mix[2]["toMaster"] = False
        mix[2]["sends"] = [[3, 1.0]]
        if fx:
            mix[3]["effects"] = [fxe()]
    elif topo == "group":
        mix[2]["toMaster"] = False
        mix[2]["sends"] = [[4, 1.0]]
        if fx:
            mix[4]["effects"] = [fxe()]
    elif topo == "chain2":
        if fx:
            mix[1]["effects"] = [fxe()]
            a, b = fxe(), fxe()
            a["row"], b["row"] = 0, 1
            mix[2]["effects"] = [a, b]
    # every pattern note on both channels
    for p in d.get("patterns", []):
        notes = [n for n in p.get("notes", []) if n[2] == 0]
        p["notes"] = notes + [[n[0], n[1], 1] + list(n[3:]) for n in notes]
    return d


def cmd_gen(a):
    base = json.load(open(a.base))
    out = Path(a.outdir)
    out.mkdir(parents=True, exist_ok=True)
    fxjson = dict(x.split("=", 1) for x in (a.fxjson or []))
    kinds = [k for k in (a.fx or "").split(",") if k] + list(fxjson)
    cases = []
    for kind in ["none"] + kinds:
        fx = None if kind == "none" else (json.load(open(fxjson[kind])) if kind in fxjson else {"kind": kind, "on": True})
        for topo in TOPOLOGIES:
            for solo in ("AB", "A", "B"):
                name = f"{kind}-{topo}-{solo}"
                p = out / f"{name}.lynx"
                p.write_text(json.dumps(make_case(base, os.path.abspath(a.impulse), fx, topo, solo)))
                cases.append(name)
    (out / "cases.txt").write_text("\n".join(cases) + "\n")
    print(f"audit-pdcpaths gen: {len(cases)} projects -> {out}")
    return 0


def cmd_run(a):
    out = Path(a.outdir)
    prefix = shlex.split(a.app)
    for name in (out / "cases.txt").read_text().split():
        wav = out / f"{name}.wav"
        if wav.exists() and wav.stat().st_size > 1000:
            continue
        auditlib.quietwait()
        r = subprocess.run(prefix + [f"run-{name}", "--export", str(out / f"{name}.lynx"), str(wav)], capture_output=True, text=True)
        print(name, r.returncode, (r.stdout or "").strip()[-80:], flush=True)
    return 0


def peak_of(x, thr=0.5):
    np = auditlib._np()
    m = np.abs(x).max(axis=1) if x.ndim > 1 else np.abs(x)
    if m.max() <= 0:
        return None
    i = int(np.argmax(m >= thr * m.max()))  # first sample within 6 dB of the peak (the impulse's arrival)
    return i


def cmd_score(a):
    out = Path(a.outdir)
    names = (out / "cases.txt").read_text().split()
    src = None
    rows = {}
    for name in names:
        if not name.endswith("-A") and not name.endswith("-B"):
            continue
        wav = out / f"{name}.wav"
        if not wav.exists():
            continue
        x, sr = auditlib.read_wav(wav)
        kind, topo, solo = name.rsplit("-", 2)
        rows.setdefault((kind, topo), {})[solo] = peak_of(x)
    res = []
    for (kind, topo), v in sorted(rows.items()):
        pa, pb = v.get("A"), v.get("B")
        err = (pb - pa) if pa is not None and pb is not None else None
        res.append(dict(effect=kind, topology=topo, peak_a=pa, peak_b=pb, alignment_error=err))
        print(f"{kind:22s} {topo:9s} A {pa}  B {pb}  error {err}")
    if a.json:
        auditlib.write_json(a.json, dict(tool="audit-pdcpaths.py", date=auditlib.today(), rows=res))
    if a.card_lines:
        bad = [r for r in res if r["alignment_error"] not in (0, None)]
        print(f"PDC alignment: {len(res) - len(bad)} / {len(res)} path pairs at 0 samples; misaligned: "
              + ", ".join(f"{r['effect']} {r['topology']} {r['alignment_error']:+d}" for r in bad))
    return 0


def selftest():
    with auditlib.SelfTest("audit-pdcpaths") as t:
        np = auditlib._np()
        base = {"channels": [{"name": "S", "mixer": 1, "muted": False, "sample": "x", "uid": "1"}],
                "mixer": [{"name": "Master", "effects": []}] + [{"name": f"Insert {i}", "effects": []} for i in range(1, 6)],
                "patterns": [{"notes": [[0, 100, 0, 60, 0.8]]}]}
        d = make_case(base, "/imp.wav", {"kind": "fruityLimiter"}, "send", "A")
        t.check(len(d["channels"]) == 2 and d["channels"][1]["muted"] and not d["channels"][0]["muted"], "solo A mutes channel 1")
        t.check(d["mixer"][2].get("toMaster") is False and d["mixer"][2]["sends"] == [[3, 1.0]], "send topology routes 2 -> 3")
        t.check(d["mixer"][3]["effects"][0]["kind"] == "fruityLimiter", "effect on the send target")
        t.check(len(d["patterns"][0]["notes"]) == 2 and d["patterns"][0]["notes"][1][2] == 1, "the note plays on both channels")
        g = make_case(base, "/imp.wav", {"kind": "x"}, "chain2", "AB")
        t.check(len(g["mixer"][2]["effects"]) == 2 and len(g["mixer"][1]["effects"]) == 1, "chain2: one vs two instances")
        x = np.zeros((1000, 2))
        x[400, 0] = 1.0
        x[401, 0] = 0.3
        t.check(peak_of(x) == 400, "peak finder")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["gen", "run", "score"])
    ap.add_argument("args", nargs="*")
    ap.add_argument("--fx")
    ap.add_argument("--fxjson", action="append")
    ap.add_argument("--app")
    ap.add_argument("--json")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "gen":
        a.base, a.impulse, a.outdir = a.args[:3]
        return cmd_gen(a)
    if a.cmd == "run":
        a.outdir = a.args[0]
        return cmd_run(a)
    if a.cmd == "score":
        a.outdir = a.args[0]
        return cmd_score(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
