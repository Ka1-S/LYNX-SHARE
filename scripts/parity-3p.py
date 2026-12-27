#!/usr/bin/env python3
"""parity-3p.py: LYNX's third-party parity table as data (round 191d, NOTES-SWEEP C24; REA-AUDIT 190wf next step 6).

One file, docs/data/parity-3p.json, holds every third-party plugin of the 190wf audit (vendor, plugin, LYNX counterpart,
REA status, the latest measured fxparity score with its round and evidence) and the "inspired by" pairs of
docs/PARITY.md's "Current scores" table (config / design / sound grade / stability). The table in PARITY.md is then
written FROM the json: its "Measured" column shows the latest fxparity number next to the hand-given Sound grade, so the
two can no longer drift apart unseen (190wf: "the Sound column vs later fxparity"). scripts/quality-scorecard.py reads the
json for its third-party block.

    parity-3p.py build [--tsv PARITY-3P.tsv] [--md docs/PARITY.md] [--out docs/data/parity-3p.json]
        read the 190wf audit table (default $LYNX_WORK/audit035_190wf/PARITY-3P.tsv) + PARITY.md's pairs, apply the
        later measurements in UPDATES (each with its round), write the json
    parity-3p.py table [--json docs/data/parity-3p.json] [--md docs/PARITY.md] [--check]
        rewrite PARITY.md's "Current scores" table from the json (--check: exit 1 when the file would change)
    parity-3p.py summary [--json ...]        vendor means and counts (what quality-scorecard.py reports)
    parity-3p.py --selftest

A parity round that measures a pair adds its number to UPDATES below (plugin, score, metric, round, evidence), runs
`build` then `table`, and commits the three files.
"""
from __future__ import annotations

import argparse
import collections
import datetime
import json
import os
import re
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF_TSV = os.path.join(os.environ.get("LYNX_WORK", "$LYNX_WORK"), "audit035_190wf", "PARITY-3P.tsv")
DEF_MD = os.path.join(REPO, "docs", "PARITY.md")
DEF_JSON = os.path.join(REPO, "docs", "data", "parity-3p.json")

# measurements after the 190wf table (2026-12-06), newest last: (plugin as in the table, score, metric, round, evidence)
UPDATES = [
    ("FabFilter Pro-R 2", "3.77", "fxparity", "190lz", "docs/PARITY.md 'Round 190lz' (merged in 0.1.30, b9e2a58548; NOTES-SWEEP A15f)"),
    ("SSL Native Bus Compressor 2", "6.55", "fxparity", "190zj", "plugrest3035_190zj HANDOFF:111 (prog182 6.05 -> 6.55, tp172c 5.94 -> 6.44; Bus style translator)"),
]

# PARITY.md's name of an original -> the audit table's (where the two spell it differently)
ALIASES = {"Slate VCC Channel": "VM VCC Channel", "SSL Native Drumstrip": "SSL Native Drumstrip v6",
           "Doubler2 / Doubler4 (Waves)": "Doubler", "Renaissance Compressor (Waves)": "RComp"}

TABLE_HEAD = "| LYNX engine | Original | Config | Design | Sound | Stability | Since | Round 165 |"
NEW_HEAD = "| LYNX engine | Original | Config | Design | Sound | Measured (fxparity, round) | Stability | Since | Notes |"


def norm(s: str) -> str:
    s = s.lower().replace("(waves)", "").replace("fabfilter", "").replace("_", " ")
    return re.sub(r"[^a-z0-9]+", "", s)


def num(s: str):
    m = re.search(r"\d+(?:\.\d+)?", s or "")
    return float(m.group(0)) if m else None


def read_tsv(path):
    lines = [l.rstrip("\n").split("\t") for l in open(path, encoding="utf-8") if l.strip()]
    head = lines[0]
    return [dict(zip(head, r + [""] * (len(head) - len(r)))) for r in lines[1:]]


def table_bounds(md_lines):
    """(start, end) line indexes of the Current scores table: its header row .. the last table row."""
    for i, l in enumerate(md_lines):
        if l.startswith(TABLE_HEAD) or l.startswith(NEW_HEAD):
            j = i + 2
            while j < len(md_lines) and md_lines[j].startswith("|"):
                j += 1
            return i, j
    raise SystemExit("PARITY.md: the 'Current scores' table header was not found")


def split_row(l):
    cells = [c.strip() for c in re.split(r"(?<!\\)\|", l.strip())[1:-1]]
    return cells


def read_pairs(md_path):
    lines = open(md_path, encoding="utf-8").read().split("\n")
    a, b = table_bounds(lines)
    new = lines[a].startswith(NEW_HEAD)
    pairs = []
    for l in lines[a + 2:b]:
        c = split_row(l)
        if new:
            eng, orig, conf, des, snd, _meas, stab, since, notes = (c + [""] * 9)[:9]
        else:
            eng, orig, conf, des, snd, stab, since, notes = (c + [""] * 8)[:8]
        pairs.append({"engine": eng, "original": orig, "config": conf, "design": des, "sound": snd, "stability": stab,
                      "since": since, "notes": notes})
    return pairs


def match_plugin(original: str, by_norm: dict):
    n = norm(ALIASES.get(original, original))
    if n in by_norm:
        return by_norm[n]
    for k, v in by_norm.items():  # "Pro-Q 4" ~ "FabFilter Pro-Q 4", "CLA-2A (Waves)" ~ "CLA-2A"
        if n and (n == k or (len(n) >= 5 and (k.endswith(n) or n.endswith(k)))):
            return v
    return None


def build(tsv, md, out, updates=UPDATES, today=None):
    rows = read_tsv(tsv)
    plugins = []
    for r in rows:
        if not r.get("plugin"):
            continue
        plugins.append({"id": r.get("id"), "vendor": r.get("vendor"), "plugin": r["plugin"], "counterpart": r.get("lynx_counterpart"),
                        "rea_status": r.get("rea_status"), "protection": r.get("protection"), "reference_today": r.get("reference_today"),
                        "score": r.get("score"), "metric": r.get("metric"), "round": r.get("round"), "evidence": r.get("evidence"),
                        "gaps": r.get("gaps"), "next": r.get("next"), "history": []})
    by_plugin = {p["plugin"]: p for p in plugins}
    for name, score, metric, rnd, ev in updates:
        p = by_plugin.get(name)
        if p is None:
            continue
        p["history"].append({"score": p["score"], "metric": p["metric"], "round": p["round"]})
        p.update(score=score, metric=metric, round=rnd, evidence=ev)
    by_norm = {norm(p["plugin"]): p for p in plugins}
    pairs = read_pairs(md)
    for q in pairs:
        p = match_plugin(q["original"], by_norm)
        q["measured"] = ({"plugin": p["plugin"], "score": p["score"], "metric": p["metric"], "round": p["round"]}
                         if p and p.get("metric") == "fxparity" and num(p.get("score")) is not None else None)
    data = {"made": today or datetime.date.today().isoformat(), "by": "scripts/parity-3p.py build (round 191d)",
            "sources": {"tsv": tsv, "pairs": "docs/PARITY.md Current scores"}, "updates": [list(u) for u in updates],
            "plugins": plugins, "pairs": pairs, "summary": summary(plugins)}
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1, ensure_ascii=False)
        f.write("\n")
    return data


def summary(plugins):
    v = collections.defaultdict(lambda: {"plugins": 0, "measured": 0, "scores": []})
    for p in plugins:
        d = v[p["vendor"] or "?"]
        d["plugins"] += 1
        s = num(p["score"]) if p.get("metric") == "fxparity" else None
        if s is not None:
            d["measured"] += 1
            d["scores"].append(s)
    out = {}
    allscores = []
    for k, d in sorted(v.items()):
        allscores += d["scores"]
        out[k] = {"plugins": d["plugins"], "measured": d["measured"],
                  "mean": round(sum(d["scores"]) / len(d["scores"]), 2) if d["scores"] else None}
    out["all"] = {"plugins": sum(d["plugins"] for d in v.values()), "measured": len(allscores),
                  "mean": round(sum(allscores) / len(allscores), 2) if allscores else None}
    return out


def table_lines(data):
    L = [NEW_HEAD, "|---|---|---|---|---|---|---|---|---|"]
    for q in data["pairs"]:
        m = q.get("measured")
        meas = f"{m['score']} ({m['round']})" if m else "-"
        L.append("| " + " | ".join([q["engine"], q["original"], q["config"], q["design"], q["sound"], meas, q["stability"],
                                    q["since"], q["notes"]]) + " |")
    return L


def table(jpath, md, check=False):
    data = json.load(open(jpath, encoding="utf-8"))
    text = open(md, encoding="utf-8").read()
    lines = text.split("\n")
    a, b = table_bounds(lines)
    new = "\n".join(lines[:a] + table_lines(data) + lines[b:])
    if check:
        return 0 if new == text else 1
    if new != text:
        open(md, "w", encoding="utf-8").write(new)
    return 0


def selftest():
    d = tempfile.mkdtemp(prefix="parity3p-st-")
    tsv = os.path.join(d, "p.tsv")
    with open(tsv, "w") as f:
        f.write("id\tdomain\tvendor\tplugin\tlynx_counterpart\trea_status\tprotection\treference_today\tbanks\tscore\tmetric\t"
                "config_design\tverb_tail\tevidence\tround\tgaps\tnext\n")
        f.write("3P-FF-Q\tB\tFF\tFabFilter Pro-Q 4\tFacet EQ\tREA Full\t-\ttrial\t\t8.76\tfxparity\t\t\tev\t190lg\t\t\n")
        f.write("3P-FF-R\tB\tFF\tFabFilter Pro-R 2\tLuxeVerb\tREA Full\t-\ttrial\t\t3.69\tfxparity\t\t\tev\t190lp\t\t\n")
        f.write("3P-WV-X\tB\tWV\tCLA-2A\tGlow Leveler\tblack-box\t-\texpired\t\tunmeasured\t\t\t\t\t\t\t\n")
    md = os.path.join(d, "P.md")
    with open(md, "w") as f:
        f.write("# P\n\n## Current scores\n\n" + TABLE_HEAD + "\n|---|---|---|---|---|---|---|---|\n"
                "| Facet EQ | Pro-Q 4 | 9 | 8 | 8 | 7 | 152c | note a |\n| LuxeVerb (Space engine) | Pro-R 2 | 7 | 7 | 8 | 8 | tp172b | b |\n"
                "| Glow Leveler | CLA-2A (Waves) | 10 | 8 | 6 (ref expired) | 8 | 165x | c \\| d |\n\nafter\n")
    out = os.path.join(d, "data", "p.json")
    data = build(tsv, md, out, updates=[("FabFilter Pro-R 2", "3.77", "fxparity", "190lz", "x")], today="2026-12-18")
    ok = True

    def check(c, what):
        nonlocal ok
        print(("ok   " if c else "FAIL ") + what)
        ok = ok and c
    check(data["pairs"][0]["measured"]["score"] == "8.76", "Pro-Q 4 pair gets its fxparity score")
    check(data["pairs"][1]["measured"] == {"plugin": "FabFilter Pro-R 2", "score": "3.77", "metric": "fxparity", "round": "190lz"},
          "a later measurement (UPDATES) wins, with its round")
    check(data["pairs"][2]["measured"] is None, "an unmeasured original shows no number")
    check(data["summary"]["FF"] == {"plugins": 2, "measured": 2, "mean": round((8.76 + 3.77) / 2, 2)}, "vendor mean")
    check(table(out, md, check=True) == 1 and table(out, md) == 0 and table(out, md, check=True) == 0, "table written, then stable")
    text = open(md).read()
    check(NEW_HEAD in text and "| 3.77 (190lz) |" in text and text.endswith("\nafter\n") and "c \\| d" in text, "table content, escaped pipe kept")
    again = build(tsv, md, out, updates=[("FabFilter Pro-R 2", "3.77", "fxparity", "190lz", "x")], today="2026-12-18")
    check([q["notes"] for q in again["pairs"]] == ["note a", "b", "c \\| d"], "the new table reads back")
    print("selftest parity-3p:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["build", "table", "summary"])
    ap.add_argument("--tsv", default=DEF_TSV)
    ap.add_argument("--md", default=DEF_MD)
    ap.add_argument("--out", default=DEF_JSON)
    ap.add_argument("--json", default=DEF_JSON)
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if a.cmd == "build":
        if not os.path.exists(a.tsv):
            ap.error(f"no {a.tsv}: set LYNX_WORK to the work folder, or give --tsv")
        d = build(a.tsv, a.md, a.out)
        s = d["summary"]["all"]
        print(f"{len(d['plugins'])} plugins ({s['measured']} measured, mean {s['mean']}), {len(d['pairs'])} pairs -> {a.out}")
        return 0
    if a.cmd == "table":
        return table(a.json, a.md, a.check)
    if a.cmd == "summary":
        for k, v in json.load(open(a.json, encoding="utf-8"))["summary"].items():
            print(f"{k:6} {v['plugins']:4} plugins, {v['measured']:3} measured, mean {v['mean']}")
        return 0
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
