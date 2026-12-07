#!/usr/bin/env python3
"""audit-nullrender.py: committed audio against the live render for D-freeze / D-consolidate (audit 0.1.35, protocol D §3 / §5,
round 190wn W2 workflow lane).

    audit-nullrender.py run   <case> [<project.flp|.lynx>] [--lynx PATH] [--name NAME] [--mode perchannel] [--timeout S]
    audit-nullrender.py parse <report.txt> [--case freeze|track] [--name NAME]
    audit-nullrender.py --selftest

Cases and the LYNX routes they run (headless, test mode, own profile; the routes do the renders and the nulls themselves):
  freeze   ``LYNX --freezetest <prefix> [project] [mode]`` (round 190ay / 190rp: freeze every channel that can be frozen,
           render live and frozen, null the mixes; then selection / pattern exports, out-of-date and missing-audio paths,
           Unfreeze; mode ``perchannel`` = each frozen channel alone against itself live, with the lag and where they part)
  track    ``LYNX --trackfreezetest <prefix>`` (round 190ff, the Clip-launch workflow's built-in song: Freeze Track,
           Flatten, Bounce Track in Place, Bounce to New Track, Consolidate; each nulled against the live render)

What is scored (D.md §3, D-consolidate / D-freeze): every ``null`` line of the report (dB under the live mix's peak;
-200 = bit-identical) → the worst one per run; 10 / 8 / 6 / 4 at <= -90 / -70 / -55 / -40 dB. Also kept: the freeze time,
files and MB, the live / frozen render times and working sets, the check counts and the FAIL lines.

Output: ``<root>/evidence/D/<ID>/nullrender.jsonl`` (one row per run, resumable by --name), ``nullrender-summary.json``.
Item: freeze → D-freeze, track → D-freeze + D-consolidate (the Consolidate / Bounce rows go to D-consolidate).
The LYNX binary: --lynx, $LYNX_BIN or $AUDIT_BIN_DIR/LYNX; it needs a display (DISPLAY, e.g. a private Xvfb) and the
linux-devroot LD_LIBRARY_PATH (set by the caller, as /mnt/e/lynx-work/190wn/workflow/run-app.sh does).
"""
from __future__ import annotations

import argparse
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import auditlib as al  # noqa: E402

NULL_RE = re.compile(r"^(?P<what>.*?)(?::| vs [^:]*:|,)?\s*(?:null\s+)?(?P<db>-?\d+(?:\.\d+)?) dB(?: \(peak (?P<peak>[\d.]+))?")
THRESH = (-90.0, -70.0, -55.0, -40.0)


def parse_report(text: str) -> dict:
    """The numbers of a --freezetest / --trackfreezetest report."""
    nulls, fails, oks = [], [], 0
    out = {"nulls": nulls, "fails": fails}
    for raw in text.splitlines():
        line = raw.strip()
        if line.startswith("ok "):
            oks += 1
            continue
        if line.startswith("FAIL"):
            fails.append(line[4:].strip())
            continue
        m = re.match(r"failures=(\d+)", line)
        if m:
            out["failures"] = int(m.group(1))
            continue
        m = re.match(r"freeze: ([\d.]+) s for (\d+) channels, (\d+) files, ([\d.]+) MB on disk", line)
        if m:
            out.update(freeze_s=float(m.group(1)), freeze_channels=int(m.group(2)), freeze_files=int(m.group(3)), freeze_mb=float(m.group(4)))
            continue
        m = re.match(r"(live|frozen|unfrozen)\s*:\s*working set ([\d.]+) MB.*render ([\d.]+) s for ([\d.]+) s of audio", line)
        if m:
            out[f"{m.group(1)}_ws_mb"], out[f"{m.group(1)}_render_s"], out["audio_s"] = float(m.group(2)), float(m.group(3)), float(m.group(4))
            continue
        m = re.match(r"(live|frozen): render ([\d.]+) s", line)
        if m:
            out[f"{m.group(1)}_render_s"] = float(m.group(2))
        # a null: "<what> ... -129.1 dB (peak ...)" — only lines that compare two renders
        if " dB" in line and (" vs " in line or line.startswith("null ") or "null " in line):
            m = re.search(r"(-?\d+(?:\.\d+)?) dB", line)
            what = line[: m.start()].rstrip(" :,").replace("null ", "")
            samples = re.search(r"(\d+) / (\d+) samples", line)
            row = {"what": what, "db": float(m.group(1))}
            if samples:
                row["samples"] = [int(samples.group(1)), int(samples.group(2))]
            nulls.append(row)
    out["ok"] = oks
    out["worst_db"] = max((n["db"] for n in nulls), default=None)
    return out


def score(worst_db) -> int | None:
    if worst_db is None:
        return None
    return al.score_from_thresholds(worst_db, *THRESH, higher_is_better=False)


def items_for(case: str) -> list[str]:
    return ["D-freeze"] if case == "freeze" else ["D-freeze", "D-consolidate"]


def record(case: str, name: str, parsed: dict, build: str, args: str, root: Path, wall=None, rss_kb=None) -> list[dict]:
    rows = []
    for item in items_for(case):
        nulls = parsed["nulls"]
        if item == "D-consolidate":
            nulls = [n for n in nulls if re.search(r"(?i)consolidat|bounce", n["what"])]
        worst = max((n["db"] for n in nulls), default=None)
        row = dict(key=f"{case}:{name}", case=case, name=name, item=item, build=build, date=al.today(), machine=al.machine(),
                   args=args, worst_db=worst, score=score(worst), nulls=nulls, fails=parsed["fails"],
                   failures=parsed.get("failures"), ok=parsed.get("ok"), wall_s=wall, rss_mb=(rss_kb or 0) / 1024 or None,
                   **{k: v for k, v in parsed.items() if k not in ("nulls", "fails", "failures", "ok", "worst_db")})
        log = al.JsonlLog(al.evidence_dir(item, root) / "nullrender.jsonl")
        if not log.done(row["key"]):
            log.add(row)
        rows.append(row)
        summ = {"item": item, "runs": [], "thresholds_db": THRESH}
        for r in log.rows:
            summ["runs"].append({k: r.get(k) for k in ("key", "worst_db", "score", "failures", "fails", "build", "date",
                                                         "freeze_s", "audio_s", "live_render_s", "frozen_render_s")})
            summ.setdefault("evidence", []).append(al.evidence(f"worst null ({r['name']})", r.get("worst_db"), "dB",
                                                               "audit-nullrender.py run", r.get("args", ""), r.get("build"),
                                                               r.get("date"), item=item))
        al.write_json(al.evidence_dir(item, root) / "nullrender-summary.json", summ)
    return rows


def cmd_run(a) -> int:
    lynx = Path(a.lynx) if a.lynx else (Path(os.environ["LYNX_BIN"]) if os.environ.get("LYNX_BIN") else al.find_binary("LYNX"))
    if not lynx or not lynx.exists():
        print("audit-nullrender: no LYNX binary (--lynx, $LYNX_BIN or $AUDIT_BIN_DIR/LYNX)")
        return 2
    name = a.name or (Path(a.project).stem if a.project else "builtin") + (f"-{a.mode}" if a.mode else "")
    work = al.tools_data("nullrender", a.case, name)
    prefix = work / "run"
    route = "--freezetest" if a.case == "freeze" else "--trackfreezetest"
    cmd = [lynx, route, str(prefix)] + ([a.project] if a.project and a.case == "freeze" else []) + ([a.mode] if a.mode and a.case == "freeze" else [])
    env = {"LYNX_TEST_MODE": "1", "LYNX_PROFILE_DIR": str(work / "profile"), "HOME": str(work / "home")}
    (work / "home").mkdir(parents=True, exist_ok=True)
    al.quietwait()
    rc, out, err, wall, rss = al.run(cmd, timeout=a.timeout, env=env, cwd=str(work))
    report = Path(str(prefix) + "-report.txt")
    if not report.exists():
        print(f"audit-nullrender: no report (rc {rc}): {err[-400:]}")
        return 1
    parsed = parse_report(report.read_text(errors="replace"))
    build = os.environ.get("AUDIT_BUILD") or al.git_build(binary=lynx)
    rows = record(a.case, name, parsed, build, f"{route} {a.project or ''} {a.mode or ''}".strip(), Path(a.root), wall, rss)
    for r in rows:
        print(f"{r['item']} {name}: worst null {r['worst_db']} dB → score {r['score']}; failures {r['failures']}; "
              f"freeze {r.get('freeze_s')} s; wall {wall:.1f} s")
    # the frozen audio of a big project is hundreds of MB: keep the report, drop the data folder
    data = Path(str(prefix) + "-data")
    if data.exists() and not a.keep:
        import shutil
        shutil.rmtree(data, ignore_errors=True)
    return 0 if rc == 0 else 1


def cmd_parse(a) -> int:
    parsed = parse_report(Path(a.report).read_text(errors="replace"))
    if a.record:
        build = a.build or os.environ.get("AUDIT_BUILD") or "unknown"
        for r in record(a.case, a.name or Path(a.report).stem, parsed, build, a.args or "", Path(a.root)):
            print(f"{r['item']}: worst null {r['worst_db']} dB → score {r['score']}; failures {r['failures']}")
    else:
        import json
        print(json.dumps(parsed, indent=1))
    return 0


def selftest() -> int:
    sample = """ok    render live
live     : working set 101.9 MB, private 101.9 MB, render 0.84 s for 33.27 s of audio (2.5 % of real time)
freeze: 18.82 s for 4 channels, 12 files, 65.6 MB on disk
frozen   : working set 208.9 MB, private 208.9 MB, render 1.04 s for 33.27 s of audio (3.1 % of real time)
null frozen vs live: -129.1 dB (peak 0.6792, 1467326 / 1467326 samples)
export of a selection (bars 5-10), frozen vs live: -200.0 dB (peak 0.6792, 12.50 s), channels rendered live: 4
consolidated vs live: -2.5 dB (peak 0.4247, 617400 / 617400 samples)
FAIL  the frozen mix nulls against the live mix (below -90 dB)
failures=1
"""
    with al.SelfTest("audit-nullrender") as t:
        p = parse_report(sample)
        t.check(p["freeze_s"] == 18.82 and p["freeze_channels"] == 4 and p["freeze_mb"] == 65.6, "freeze time / channels / MB")
        t.check(p["live_render_s"] == 0.84 and p["audio_s"] == 33.27 and p["frozen_ws_mb"] == 208.9, "render times and working sets")
        t.check(len(p["nulls"]) == 3 and p["nulls"][0]["db"] == -129.1 and p["nulls"][0]["samples"] == [1467326, 1467326], "null lines")
        t.check(p["worst_db"] == -2.5 and p["failures"] == 1 and len(p["fails"]) == 1 and p["ok"] == 1, "worst, failures, FAIL lines")
        t.check(score(-129.1) == 10 and score(-75) == 8 and score(-2.5) is not None and score(-2.5) < 4, "D.md thresholds")
        root = t.tmp / "audit"
        (root / "evidence").mkdir(parents=True)
        rows = record("track", "fixture", p, "abc123", "--trackfreezetest", root)
        t.check({r["item"] for r in rows} == {"D-freeze", "D-consolidate"}, "track case feeds freeze and consolidate")
        cons = [r for r in rows if r["item"] == "D-consolidate"][0]
        t.check(cons["worst_db"] == -2.5 and len(cons["nulls"]) == 1, "consolidate keeps only its own nulls")
        again = record("track", "fixture", p, "abc123", "--trackfreezetest", root)
        lines = (root / "evidence" / "D" / "D-freeze" / "nullrender.jsonl").read_text().strip().splitlines()
        t.check(len(lines) == 1 and again, "resumable: the same run is not added twice")
        t.check((root / "evidence" / "D" / "D-consolidate" / "nullrender-summary.json").exists(), "summary written")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    al.add_common_args(ap)
    sub = ap.add_subparsers(dest="cmd")
    r = sub.add_parser("run")
    r.add_argument("case", choices=["freeze", "track"])
    r.add_argument("project", nargs="?")
    r.add_argument("--lynx")
    r.add_argument("--name")
    r.add_argument("--mode", help="freeze only: perchannel | keep | measure")
    r.add_argument("--timeout", type=float, default=1800)
    r.add_argument("--keep", action="store_true", help="keep the frozen audio folder")
    p = sub.add_parser("parse")
    p.add_argument("report")
    p.add_argument("--case", default="freeze", choices=["freeze", "track"])
    p.add_argument("--name")
    p.add_argument("--record", action="store_true", help="write the evidence rows (else print the parsed JSON)")
    p.add_argument("--build")
    p.add_argument("--args")
    for s in (r, p):
        s.add_argument("--root", default=str(al.AUDIT_ROOT))
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if a.cmd == "run":
        return cmd_run(a)
    if a.cmd == "parse":
        return cmd_parse(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
