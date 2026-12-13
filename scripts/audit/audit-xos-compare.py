#!/usr/bin/env python3
"""audit-xos-compare.py: compares the cross-OS render sets of scripts/audit/xos-render.sh (round 190wi, audit 0.1.35,
protocol E.md "Determinism": hash equality run to run, block sizes, thread counts and cross-OS).

  audit-xos-compare.py <ref folder> <other folder> [<other folder> ...] [--names linux,macos,windows] [--json out.json]
                       [--md out.md] [--item E-determinism] [--card-lines]
  audit-xos-compare.py --selftest

Each folder holds hashes.tsv and the WAVs. For every render of the reference: equal hash → "identical"; else the
error-to-signal ratio of the other OS's render against the reference (aligned at lag 0, common length) and the peak
difference. Score (E.md thresholds): all identical → 10; worst cross-OS ESR ≤ −120 dB → 8; ≤ −90 dB → 6; else 4; a render
missing on one OS counts as "differs". Output: a Markdown table (stdout or --md, also appended to $GITHUB_STEP_SUMMARY when
set) and a JSON with auditlib evidence records.
"""
from __future__ import annotations

import argparse
import json
import math
import os
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402


def load_hashes(folder: Path) -> dict:
    p = folder / "hashes.tsv"
    return {r["file"]: r for r in al.read_tsv(p)} if p.exists() else {}


def compare(ref: Path, others: list[Path], names: list[str]) -> dict:
    np = al._np()
    rh = load_hashes(ref)
    rows = []
    for f, r in sorted(rh.items()):
        row = {"file": f, "per_os": {}}
        for name, o in zip(names[1:], others):
            oh = load_hashes(o).get(f)
            if oh is None:
                row["per_os"][name] = {"state": "missing", "esr_db": None}
                continue
            if oh["sha256"] == r["sha256"]:
                row["per_os"][name] = {"state": "identical", "esr_db": None}
                continue
            try:
                a, _ = al.read_wav(ref / f)
                b, _ = al.read_wav(o / f)
                n = min(len(a), len(b))
                e = al.esr_db(a[:n].reshape(-1), b[:n].reshape(-1))
                peak = float(np.max(np.abs(a[:n] - b[:n]))) if n else float("nan")
                row["per_os"][name] = {"state": "differs", "esr_db": round(e, 2), "peak_diff": peak, "len_ref": len(a), "len": len(b)}
            except Exception as ex:  # a WAV not uploaded or unreadable: the hash alone says it differs
                row["per_os"][name] = {"state": "differs", "esr_db": None, "error": type(ex).__name__}
        rows.append(row)
    worst = None
    all_identical = True
    for row in rows:
        for v in row["per_os"].values():
            if v["state"] != "identical":
                all_identical = False
                e = v.get("esr_db")
                e = 0.0 if e is None else e
                worst = e if worst is None else max(worst, e)
    if not rows:
        score = -1
    elif all_identical:
        score = 10
    else:
        score = al.score_from_thresholds(worst, None, -120.0, -90.0, -40.0)
        score = min(score, 8)
    return {"reference": names[0], "others": names[1:], "renders": len(rows), "rows": rows, "all_identical": all_identical,
            "worst_esr_db": worst, "score": score}


def markdown(res: dict) -> str:
    L = [f"### Cross-OS renders ({res['renders']} renders, reference {res['reference']})", "",
         "| Render | " + " | ".join(res["others"]) + " |", "|---|" + "---|" * len(res["others"])]
    for row in res["rows"]:
        cells = []
        for name in res["others"]:
            v = row["per_os"].get(name, {})
            if v.get("state") == "identical":
                cells.append("identical")
            elif v.get("state") == "missing":
                cells.append("**missing**")
            else:
                cells.append(f"ESR {v.get('esr_db')} dB" if v.get("esr_db") is not None else "**differs**")
        L.append(f"| {row['file']} | " + " | ".join(cells) + " |")
    ident = sum(1 for r in res["rows"] if all(v["state"] == "identical" for v in r["per_os"].values()))
    L += ["", f"identical on every OS: {ident} / {res['renders']}; worst ESR {res['worst_esr_db']} dB; score {res['score']}"]
    return "\n".join(L) + "\n"


def selftest() -> None:
    with al.SelfTest("audit-xos-compare") as t:
        np = al._np()
        x = np.stack([al.sine(220, 0.2, 48000), al.sine(330, 0.2, 48000)], axis=1)
        dirs = {}
        for name, y in (("linux", x), ("macos", x), ("windows", x + 1e-7)):
            d = t.tmp / name
            d.mkdir()
            al.write_wav(d / "inst-0.wav", y, 48000)
            import hashlib
            h = hashlib.sha256((d / "inst-0.wav").read_bytes()).hexdigest()
            (d / "hashes.tsv").write_text(f"file\tsha256\tbytes\ninst-0.wav\t{h}\t1\n")
            dirs[name] = d
        res = compare(dirs["linux"], [dirs["macos"], dirs["windows"]], ["linux", "macos", "windows"])
        t.check(res["rows"][0]["per_os"]["macos"]["state"] == "identical", "identical hash")
        e = res["rows"][0]["per_os"]["windows"]["esr_db"]
        t.check(e is not None and e < -100, f"tiny difference measured: {e}")
        t.check(res["score"] in (6, 8), f"score {res['score']}")
        t.check("identical on every OS: 0 / 1" in markdown(res), "markdown summary")
        # a missing render
        (dirs["macos"] / "hashes.tsv").write_text("file\tsha256\tbytes\n")
        res = compare(dirs["linux"], [dirs["macos"]], ["linux", "macos"])
        t.check(res["rows"][0]["per_os"]["macos"]["state"] == "missing" and res["score"] <= 4, "missing render scores low")


def main() -> int:
    if "--selftest" in sys.argv:
        selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("folders", nargs="+", help="reference folder first, then the other OSes' folders")
    ap.add_argument("--names", help="comma-separated names (default: folder names)")
    ap.add_argument("--json", help="write the result JSON here")
    ap.add_argument("--md", help="write the Markdown table here")
    ap.add_argument("--item", default="E-determinism", help="inventory item the evidence belongs to")
    ap.add_argument("--card-lines", action="store_true", help="print the card's evidence line and score")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    folders = [Path(f) for f in a.folders]
    if len(folders) < 2:
        ap.error("need a reference and at least one other folder")
    names = a.names.split(",") if a.names else [f.name for f in folders]
    res = compare(folders[0], folders[1:], names)
    md = markdown(res)
    print(md)
    if a.md:
        Path(a.md).write_text(md)
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a") as f:
            f.write(md)
    rec = al.evidence("cross-OS renders identical", sum(1 for r in res["rows"] if all(v["state"] == "identical" for v in r["per_os"].values())),
                      f"of {res['renders']}", "audit-xos-compare.py", " ".join(names), item=a.item,
                      worst_esr_db=res["worst_esr_db"])
    res["evidence"] = [rec]
    if a.json:
        al.write_json(a.json, res)
    if a.card_lines:
        print(al.evidence_line(rec) + f"; worst ESR {res['worst_esr_db']} dB")
        print(f"score {res['score']} (E.md determinism: all identical 10 / cross-OS ≤ -120 dB 8 / ≤ -90 dB 6)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
