#!/usr/bin/env python3
"""audit-livesweep.py: Live devices (A4 / A6, B6) — LYNX's translation of Live sets against Live's own renders.

Audit 0.1.35, round 190wi (lane A1). Card dimension 2 (A.md §4.4: min(sound score, translation coverage)) and
dimension 7 (.als / .adv load).

BANK-ONLY MODE. Live 12's trial ENDED on 2026-12-06 (COMMON-RULES): Live is never started by this tool and no new
Live renders can be made. Every Live reference is an EXISTING capture: a Live set (.als) and the WAVs Live exported from
it ("All Individual Tracks", named "<set prefix> <track name>.wav"), e.g. /mnt/e/lynx-work/fm190hs/sets/f1-render.als
with /mnt/e/lynx-work/fm190hs/renders/f1 *.wav (190hs, Operator / Tetra). Cards using it say "bank-limited".

Commands:
  score     --als SET --live-dir DIR [--live-prefix P] : LYNX renders the set with tools/alsrender (one WAV per MIDI
            track, the LYNX side), each track is paired with Live's export of the same name and scored (flref_compare +
            fxparity 0-10, phase-blind for LFO free-run devices with --phase-blind); "unsupported:" lines of alsrender
            are the import's not-reproduced list; --import-report <convert190rm .txt> gives the parameter coverage
  manifest  --manifest TSV (columns: item, als, live_dir, live_prefix[, phase_blind]) : score every row
  make-als  --template SET --adv DIR|FILE --out DIR [--n N] : LYNX-side sets only: each .adv device preset (read-only,
            from Live's installed library) put on the template's first MIDI track (gzip XML) → <out>/<preset>.als,
            for load / translation-coverage checks with alsrender (no Live reference: those cards stay bank-only)

Outputs: <root>/evidence/<domain>/<ID>/livesweep.jsonl (one row per track: key, als, track, score, metrics,
unsupported) and livesweep.json (mean, coverage, dimension 2 + reason, evidence records); --card-lines.

Examples:
  audit-livesweep.py score --item A-LiveOperator --als /mnt/e/lynx-work/fm190hs/sets/f1-render.als \\
      --live-dir /mnt/e/lynx-work/fm190hs/renders --live-prefix f1 --alsrender <build>/alsrender --card-lines
  audit-livesweep.py make-als --template "/mnt/c/ProgramData/Ableton/Live 12 Trial/Resources/Core Library/Templates/8-Track Template.als" \\
      --adv "/mnt/c/ProgramData/Ableton/Live 12 Trial/Resources/Core Library/Defaults/Audio Effects" --out /mnt/e/lynx-work/audit035/tools-data/livesweep/sets
  audit-livesweep.py --selftest
"""
from __future__ import annotations

import argparse
import gzip
import os
import re
import sys
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.dirname(HERE))
import auditlib as al  # noqa: E402

TOOL = "audit-livesweep.py"


def _scorers():
    import flref_compare as fc
    import fxparity as fx
    return fc, fx


# ------------------------------------------------------------------------------------------------ make-als
def read_gz_xml(path):
    raw = open(path, "rb").read()
    if raw[:2] == b"\x1f\x8b":
        raw = gzip.decompress(raw)
    return ET.ElementTree(ET.fromstring(raw))


def adv_device(path):
    """The device element of an .adv preset (the first child of <Ableton>)."""
    root = read_gz_xml(path).getroot()
    for c in root:
        return c
    raise ValueError(f"{path}: no device element")


def put_device(template_tree, device, track_kind="MidiTrack"):
    """A copy of the template with ``device`` as the only device of its first ``track_kind`` (audio effects go on a
    MIDI track after its instrument would; the sets made here are LYNX-side load / coverage checks only)."""
    import copy
    tree = copy.deepcopy(template_tree)
    tr = tree.getroot().find(f".//Tracks/{track_kind}")
    if tr is None and track_kind == "MidiTrack":
        tr = tree.getroot().find(".//Tracks/AudioTrack")  # (an audio-only template still carries an audio effect)
    if tr is None:
        raise ValueError(f"template has no {track_kind} / AudioTrack")
    devs = tr.find("./DeviceChain/DeviceChain/Devices")
    if devs is None:
        raise ValueError("template track has no DeviceChain/DeviceChain/Devices")
    for c in list(devs):
        devs.remove(c)
    devs.append(copy.deepcopy(device))
    return tree


def cmd_make_als(a):
    tpl = read_gz_xml(a.template)
    files = [a.adv] if os.path.isfile(a.adv) else sorted(
        os.path.join(r, f) for r, _, fs in os.walk(a.adv) for f in fs if f.lower().endswith(".adv"))
    if a.n:
        files = files[:a.n]
    os.makedirs(a.out, exist_ok=True)
    made = []
    for f in files:
        name = re.sub(r"[^A-Za-z0-9._-]+", "_", os.path.splitext(os.path.basename(f))[0])
        out = os.path.join(a.out, name + ".als")
        try:
            tree = put_device(tpl, adv_device(f))
            data = ET.tostring(tree.getroot(), encoding="utf-8", xml_declaration=True)
            with open(out, "wb") as fh:
                fh.write(gzip.compress(data))
            made.append(out)
        except (ValueError, ET.ParseError, OSError) as e:
            print(f"  skip {f}: {e}")
    print(f"make-als: {len(made)} sets → {a.out} (LYNX side only; Live's trial is over: no Live reference)")
    return made


# ------------------------------------------------------------------------------------------------ score
def lynx_render(a, als, outdir, prefix="lynx"):
    os.makedirs(outdir, exist_ok=True)
    binp = a.alsrender or al.find_binary("alsrender", "AUDIT_ALSRENDER")
    if not binp:
        raise SystemExit("alsrender not found: --alsrender <path> or $AUDIT_BIN_DIR (built by scripts/build-local.sh)")
    al.quietwait()
    rc, so, se, wall, rss = al.run([binp, als, outdir, prefix, str(a.seconds)], timeout=a.timeout)
    unsupported = re.findall(r"^unsupported: (.+?) \((\d+)\)", so, re.M)
    tracks = {}
    for fn in os.listdir(outdir):
        if fn.startswith(prefix + " ") and fn.endswith(".wav"):
            tracks[fn[len(prefix) + 1:-4]] = os.path.join(outdir, fn)
    return rc, tracks, [(n, int(c)) for n, c in unsupported], (se or so)[-300:]


def parse_import_report(path):
    """convert190rm's report: import.<class>= lines with " xN" counts → converted / approximated / not reproduced."""
    if not path or not os.path.exists(path):
        return None
    cnt = {}
    for line in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r"import\.(\w+)=(.*)", line.strip())
        if m:
            nums = re.findall(r" x(\d+)", m.group(2))
            cnt[m.group(1)] = sum(int(x) for x in nums) if nums else (len([p for p in m.group(2).split(",") if p.strip()]))
    return cnt


def coverage_score(pct):
    if pct is None:
        return None
    return 10 if pct >= 100 else 8 if pct >= 90 else 6 if pct >= 75 else 4 if pct >= 50 else 2


def sound_dim(scores, phase_blind_rows=None):
    if not scores:
        return None
    mean = sum(scores) / len(scores)
    return 10 if min(scores) >= 10 else 9 if mean >= 9 else 8 if mean >= 8 else (7 if mean >= 7.25 else 6) if mean >= 6.5 else \
        (5 if mean >= 5.25 else 4) if mean >= 4.5 else (3 if mean >= 3 else 2)


def cmd_score(a, item=None, als=None, live_dir=None, live_prefix=None, phase_blind=None):
    item = item or a.item
    als = als or a.als
    live_dir = live_dir or a.live_dir
    live_prefix = live_prefix if live_prefix is not None else (a.live_prefix or "")
    phase_blind = a.phase_blind if phase_blind is None else phase_blind
    fc, fx = _scorers()
    dom = al.domain_of(item)
    ev = os.path.join(a.root, "evidence", dom, item)
    work = os.path.join(a.tools_data, "livesweep", item, os.path.splitext(os.path.basename(als))[0])
    rc, tracks, unsupported, tail = lynx_render(a, als, work)
    log = al.JsonlLog(os.path.join(ev, "livesweep.jsonl"))
    build = al.git_build(binary=a.alsrender)
    pre = (live_prefix + " ") if live_prefix else ""
    live = {fn[len(pre):-4]: os.path.join(live_dir, fn) for fn in os.listdir(live_dir)
            if fn.endswith(".wav") and fn.startswith(pre)}
    rows = []
    for name in sorted(set(live) | set(tracks)):
        key = f"{os.path.basename(als)}::{name}"
        if log.done(key) and not a.force:
            rows.append(next(r for r in log.rows if r["key"] == key))
            continue
        row = {"key": key, "als": als, "track": name, "build": build, "date": al.today(), "bank": "bank-only (Live trial over)"}
        if name not in live:
            row.update(score=None, why="no Live export of this track")
        elif name not in tracks:
            row.update(score=0, why="LYNX rendered no such track", silent="lynx")
        else:
            al.quietwait()
            fc.SR = fx.rate_of(live[name])
            m = fc.compare(live[name], tracks[name])
            row.update({k: m.get(k) for k in ("lag", "esr_db", "gesr_db", "rms_db", "spec_db", "env_corr", "silent")})
            row["score"] = fx.score(m)
            if phase_blind:
                ok = abs(m.get("rms_db", 9)) <= 0.5 and m.get("spec_db", 9) <= 0.6 and (m.get("env_corr") or 0) >= 0.98
                row["score"] = 8 if ok else min(row["score"] or 0, 6)
                row["phase_blind"] = True
        log.add(row)
        rows.append(row)
    scores = [r["score"] for r in rows if isinstance(r.get("score"), (int, float))]
    rep = parse_import_report(a.import_report)
    cov = None
    if rep:
        conv = rep.get("converted", 0)
        tot = conv + rep.get("approximated", 0) + rep.get("notReproduced", 0) + rep.get("unsupported", 0)
        cov = round(100.0 * (conv + 0.5 * rep.get("approximated", 0)) / tot, 1) if tot else None
    sd = sound_dim(scores)
    cs = coverage_score(cov)
    dim = min(x for x in (sd, cs) if x is not None) if (sd is not None or cs is not None) else "unmeasured"
    summ = {"item": item, "als": als, "tracks": len(rows), "scored": len(scores), "alsrender_rc": rc,
            "mean": round(sum(scores) / len(scores), 2) if scores else None, "sound_dim": sd,
            "coverage_pct": cov, "coverage_dim": cs, "unsupported": unsupported, "dim2": dim,
            "reason": "A.md §4.4: min(sound score over the set's tracks, translation coverage)" + ("" if cs is not None else "; coverage unmeasured (needs --import-report)"),
            "bank": "bank-only: Live 12 trial over (2026-12-06), captured references only", "build": build, "date": al.today()}
    args = f"score --item {item} --als {os.path.basename(als)}"
    recs = [al.evidence("Live-set sound mean", summ["mean"] if scores else "unmeasured", "/10", TOOL, args, build=build, item=item, ref="Live 12 export (captured, bank-only)"),
            al.evidence("tracks scored", len(scores), f"of {len(rows)}", TOOL, args, build=build, item=item)]
    if cov is not None:
        recs.append(al.evidence("translation coverage", cov, "%", TOOL, args, build=build, item=item))
    if unsupported:
        recs.append(al.evidence("not reproduced (alsrender)", len(unsupported), "kinds", TOOL, args, build=build, item=item))
    summ["evidence"] = recs
    al.write_json(os.path.join(ev, "livesweep.json"), summ)
    print(f"livesweep {item}: {len(scores)}/{len(rows)} tracks scored, mean {summ['mean']}, coverage {cov}, dimension 2 → {dim}")
    if a.card_lines:
        for r in recs:
            print("  " + al.evidence_line(r))
        print(f"  dimension 2: {dim} — {summ['reason']} (bank-limited)")
    return summ


def cmd_manifest(a):
    out = []
    for r in al.read_tsv(a.manifest):
        out.append(cmd_score(a, r["item"], r["als"], r["live_dir"], r.get("live_prefix", ""),
                             r.get("phase_blind", "").lower() in ("1", "yes", "true")))
    return out


def parser():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["score", "manifest", "make-als"])
    ap.add_argument("--item")
    ap.add_argument("--als")
    ap.add_argument("--live-dir")
    ap.add_argument("--live-prefix", default="")
    ap.add_argument("--manifest")
    ap.add_argument("--import-report", help="LYNX --convert190rm report of the same set (parameter coverage)")
    ap.add_argument("--phase-blind", action="store_true")
    ap.add_argument("--alsrender")
    ap.add_argument("--seconds", type=float, default=16)
    ap.add_argument("--template")
    ap.add_argument("--adv")
    ap.add_argument("--out")
    ap.add_argument("--n", type=int, default=0)
    ap.add_argument("--timeout", type=float, default=600)
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--tools-data", default=str(al.TOOLS_DATA))
    al.add_common_args(ap)
    return ap


def main(argv=None):
    a = parser().parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "make-als":
        if not (a.template and a.adv and a.out):
            raise SystemExit("make-als needs --template, --adv and --out")
        cmd_make_als(a)
    elif a.cmd == "score":
        if not (a.item and a.als and a.live_dir):
            raise SystemExit("score needs --item, --als and --live-dir")
        cmd_score(a)
    elif a.cmd == "manifest":
        cmd_manifest(a)
    else:
        parser().print_help()
        return 2
    return 0


# ------------------------------------------------------------------------------------------------ self-test
STUB = r'''#!/usr/bin/env python3
# stub alsrender: one WAV per MIDI track of the set (a tone per track index), "unsupported:" for <Unknown> devices
import gzip, sys, xml.etree.ElementTree as ET
sys.path.insert(0, {libdir!r})
import numpy as np, auditlib as al
als, out, prefix = sys.argv[1], sys.argv[2], sys.argv[3]
root = ET.fromstring(gzip.decompress(open(als, "rb").read()))
for i, tr in enumerate(root.iter("MidiTrack")):
    name = tr.find("./Name/EffectiveName").get("Value")
    t = np.arange(48000) / 48000.0
    x = 0.3 * np.sin(2 * np.pi * (220 * (i + 1)) * t)
    al.write_wav(f"{{out}}/{{prefix}} {{name}}.wav", np.stack([x, x], 1), 48000, 32)
    for d in tr.iter("Unknown"):
        print("unsupported: Unknown device (1)")
'''


def selftest():
    import numpy as np
    with al.SelfTest("audit-livesweep") as t:
        tmp = str(t.tmp)
        stub = os.path.join(tmp, "alsrender")
        open(stub, "w").write(STUB.format(libdir=HERE))
        os.chmod(stub, 0o755)
        # a template set with two MIDI tracks, an .adv preset, a made set
        xml = ('<Ableton><LiveSet><Tracks>'
               '<MidiTrack Id="1"><Name><EffectiveName Value="A-Lead"/></Name><DeviceChain><DeviceChain><Devices><Old/></Devices></DeviceChain></DeviceChain></MidiTrack>'
               '<MidiTrack Id="2"><Name><EffectiveName Value="B-Bass"/></Name><DeviceChain><DeviceChain><Devices/></DeviceChain></DeviceChain></MidiTrack>'
               '</Tracks></LiveSet></Ableton>')
        tpl = os.path.join(tmp, "tpl.als")
        open(tpl, "wb").write(gzip.compress(xml.encode()))
        advd = os.path.join(tmp, "adv")
        os.makedirs(advd)
        open(os.path.join(advd, "Warm Pad.adv"), "wb").write(gzip.compress(b'<Ableton><Operator Id="0"><On Value="true"/></Operator></Ableton>'))
        open(os.path.join(advd, "Odd.adv"), "wb").write(gzip.compress(b'<Ableton><Unknown Id="0"/></Ableton>'))
        a = parser().parse_args(["make-als", "--template", tpl, "--adv", advd, "--out", os.path.join(tmp, "sets"),
                                 "--root", os.path.join(tmp, "audit"), "--tools-data", os.path.join(tmp, "td"), "--alsrender", stub])
        made = cmd_make_als(a)
        t.check(len(made) == 2, "make-als: one set per .adv")
        root = read_gz_xml(made[1]).getroot()
        devs = root.find(".//MidiTrack/DeviceChain/DeviceChain/Devices")
        t.check([c.tag for c in devs] == ["Operator"], "make-als: the preset's device replaces the template's first track's devices")
        # Live's exports: A-Lead identical, B-Bass an octave off
        live = os.path.join(tmp, "live")
        os.makedirs(live)
        tt = np.arange(48000) / 48000.0
        for name, f in (("A-Lead", 220), ("B-Bass", 880)):
            x = 0.3 * np.sin(2 * np.pi * f * tt)
            al.write_wav(os.path.join(live, f"set1 {name}.wav"), np.stack([x, x], 1), 48000, 32)
        rep = os.path.join(tmp, "conv.txt")
        open(rep, "w").write("result=OK\nimport.converted=Operator x9\nimport.approximated=Filter x1\nimport.notReproduced=Shaper x0\n")
        a = parser().parse_args(["score", "--item", "A-LiveOperator", "--als", made[1], "--live-dir", live, "--live-prefix", "set1",
                                 "--import-report", rep, "--card-lines", "--alsrender", stub,
                                 "--root", os.path.join(tmp, "audit"), "--tools-data", os.path.join(tmp, "td")])
        s = cmd_score(a)
        log = {r["track"]: r for r in al.JsonlLog(os.path.join(tmp, "audit", "evidence", "A", "A-LiveOperator", "livesweep.jsonl")).rows}
        t.check(log["A-Lead"]["score"] >= 9 and log["B-Bass"]["score"] <= 3, f"identical track ≥ 9, wrong octave ≤ 3 ({log['A-Lead']['score']}, {log['B-Bass']['score']})")
        t.check(s["coverage_pct"] == 95.0 and s["coverage_dim"] == 8, f"coverage 9 + ½ of 1 over 10 = 95 % → 8 ({s['coverage_pct']})")
        t.check(s["dim2"] == min(s["sound_dim"], 8) and "bank-only" in s["bank"], "dimension 2 = min(sound, coverage), bank-only")
        a.import_report = None
        a.force = True
        s2 = cmd_score(a)
        t.check(s2["coverage_dim"] is None and s2["dim2"] == s2["sound_dim"], "without a report coverage is unmeasured")
    return 0


if __name__ == "__main__":
    sys.exit(main())
