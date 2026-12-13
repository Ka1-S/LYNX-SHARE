#!/usr/bin/env python3
"""audit-klm.py: Keystroke-Level Model predictions of core tasks, LYNX against FL / Live (protocols C §6, K §4.1).

No GUI: each task is written once as a list of steps per app (YAML, or JSON with the same shape), and the model of
Card, Moran & Newell (1980, "The Keystroke-Level Model for User Performance Time with Interactive Systems", CACM 23(7))
turns the operators into a predicted expert time. The numbers compare designs (how many steps / how much pointing a
task costs in each app); they are not user-test times.

Operators (seconds; CMN 1980 table 2, the "average skilled typist" K):
  K   keystroke or key chord (a chord counts once)       0.28   (Kn = n keystrokes; T"text" = one K per character)
  P   point with the mouse at a target                   1.10   (Pf = 0.8: a large / adjacent target, Fitts-light)
  B   mouse button down or up                            0.10   (BB = a click = 0.20; a double click = BBBB)
  H   home the hand between keyboard and mouse           0.40
  M   mental preparation                                 1.35   (written by the task author at CMN's rule-0 places)
  D   drag: P + B + P + B                                2.40
  W   scroll-wheel notch                                 0.15   (Wn = n notches)
  R<s> system response the user waits for                <s>    (e.g. R0.5)
Step syntax: ``"<ops> | <what the user does>"``, ops separated by spaces, e.g. ``"M P BB | click the clip"``,
``"H K3 | Ctrl+Shift+S"``, ``"T\"120\" | type the tempo"``.

Task file (YAML):
  class: playlist                 # the window / class the tasks belong to (the C or K card)
  card: C-playlist
  draft: true                     # until the steps were walked once in each app: no evidence is written
  tasks:
    - id: KLM-PL-01
      task: Split a clip at a bar
      source: WF-EDIT-xx (190wg 02-WORKFLOWS.md)
      apps:
        lynx: {layout: pattern, steps: ["M P BB | ...", ...]}
        fl:   {steps: [...]}
        live: {steps: [...]}       # optional

Output: ``evidence/<D>/<card>/klm.json`` (per task × app: time, steps, operator counts; ratio LYNX / reference) and with
``--card-lines`` the card's dimension 4 line with the K §4.1 mapping (≤ ref → 10, ≤ 1.1× → 8, ≤ 1.3× → 6, else 4 on the
mean ratio).

Usage:
  audit-klm.py /mnt/e/lynx-work/audit035/tools-data/klm/playlist-core.yaml [--ref fl] [--card-lines]
  audit-klm.py --all                       every task file in tools-data/klm/
  audit-klm.py --selftest
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from collections import Counter
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-klm.py"
TIMES = {"K": 0.28, "P": 1.10, "Pf": 0.80, "B": 0.10, "H": 0.40, "M": 1.35, "D": 2.40, "W": 0.15}
OP_RE = re.compile(r'^(T"(?P<text>[^"]*)"|R(?P<resp>\d+(\.\d+)?)|(?P<op>Pf|BB+|[KPBHMDW])(?P<n>\d+)?)$')


def parse_ops(step: str) -> tuple[Counter, float]:
    ops = step.split("|", 1)[0].split()
    count, t = Counter(), 0.0
    for o in ops:
        m = OP_RE.match(o)
        if not m:
            raise ValueError(f"unknown operator '{o}' in step '{step}'")
        if m.group("text") is not None:
            n = len(m.group("text"))
            count["K"] += n
            t += n * TIMES["K"]
        elif m.group("resp") is not None:
            count["R"] += 1
            t += float(m.group("resp"))
        else:
            op, n = m.group("op"), int(m.group("n") or 1)
            if op.startswith("BB"):
                count["B"] += len(op) * n
                t += len(op) * n * TIMES["B"]
            else:
                count[op] += n
                t += n * TIMES[op]
    return count, t


def load_tasks(path: Path) -> dict:
    text = path.read_text(encoding="utf-8")
    if path.suffix == ".json":
        return json.loads(text)
    try:
        import yaml
    except ImportError:
        sys.exit("audit-klm: PyYAML missing; write the task file as JSON")
    return yaml.safe_load(text)


def evaluate(doc: dict, ref: str) -> dict:
    out = {"class": doc.get("class", ""), "card": doc.get("card", ""), "ref": ref, "tasks": [], "draft": bool(doc.get("draft"))}
    ratios = []
    for task in doc.get("tasks", []):
        row = {"id": task["id"], "task": task["task"], "source": task.get("source", ""), "apps": {}}
        for app, spec in task.get("apps", {}).items():
            total, ops = 0.0, Counter()
            for st in spec.get("steps", []):
                c, s = parse_ops(st)
                ops.update(c)
                total += s
            row["apps"][app] = {"seconds": round(total, 2), "steps": len(spec.get("steps", [])), "ops": dict(ops),
                                "layout": spec.get("layout", "")}
        if "lynx" in row["apps"] and ref in row["apps"] and row["apps"][ref]["seconds"] > 0:
            row["ratio"] = round(row["apps"]["lynx"]["seconds"] / row["apps"][ref]["seconds"], 3)
            ratios.append(row["ratio"])
        out["tasks"].append(row)
    out["mean_ratio"] = round(sum(ratios) / len(ratios), 3) if ratios else None
    out["worst_ratio"] = max(ratios) if ratios else None
    out["score_dim4_klm"] = al.score_from_thresholds(out["mean_ratio"], 1.0, 1.1, 1.3, None) if ratios else -1
    if out["score_dim4_klm"] == 2:
        out["score_dim4_klm"] = 4  # K §4.1: "more" = 4
    return out


def report(path: Path, res: dict, root: Path, card: bool, build: str, date: str) -> None:
    for t in res["tasks"]:
        apps = "  ".join(f"{a} {v['seconds']:.2f} s / {v['steps']} steps" for a, v in t["apps"].items())
        print(f"{t['id']:12} {t['task'][:44]:44} {apps}  ratio {t.get('ratio', '-')}")
    print(f"mean LYNX / {res['ref']} = {res['mean_ratio']} (worst {res['worst_ratio']}) -> KLM part of dimension 4: {res['score_dim4_klm']}")
    if res.get("draft"):
        print("draft task file (draft: true): no evidence written; walk the steps in each app, then remove the flag")
    elif res.get("card"):
        d = al.evidence_dir(res["card"], root)
        al.write_json(d / f"klm-{path.stem}.json", dict(res, build=build, date=date, tool=TOOL, file=str(path)))
        print(f"-> {d / ('klm-' + path.stem + '.json')}")
    if card:
        rec = al.evidence(f"KLM mean time LYNX / {res['ref']}", res["mean_ratio"], "x", TOOL, path.name, build=build,
                          date=date, ref=f"{len(res['tasks'])} tasks")
        print("dim 4: " + al.evidence_line(rec) + f" (score {res['score_dim4_klm']}, K §4.1)")


def selftest() -> None:
    with al.SelfTest("audit-klm") as t:
        c, s = parse_ops('M P BB H K2 T"120" R0.5 | test')
        t.check(abs(s - (1.35 + 1.1 + 0.2 + 0.4 + 0.56 + 0.84 + 0.5)) < 1e-9, f"operator sum {s}")
        t.check(c["K"] == 5 and c["B"] == 2 and c["R"] == 1, f"operator counts {dict(c)}")
        try:
            parse_ops("X | bad")
            t.check(False, "bad operator rejected")
        except ValueError:
            t.check(True, "bad operator rejected")
        doc = {"class": "x", "card": "C-x", "tasks": [
            {"id": "T1", "task": "a", "apps": {"lynx": {"steps": ["M P BB"]}, "fl": {"steps": ["M P BB"]}}},
            {"id": "T2", "task": "b", "apps": {"lynx": {"steps": ["M P BB", "P BB"]}, "fl": {"steps": ["M P BB"]}}}]}
        res = evaluate(doc, "fl")
        t.check(res["tasks"][0]["ratio"] == 1.0 and res["tasks"][1]["ratio"] > 1.4, "ratios")
        t.check(res["score_dim4_klm"] == 6, f"mean ratio {res['mean_ratio']} -> 6 ({res['score_dim4_klm']})")
        p = t.tmp / "x.json"
        p.write_text(json.dumps(doc))
        os.environ["AUDIT_BUILD"] = "selftest"
        report(p, evaluate(load_tasks(p), "fl"), t.tmp / "audit", True, "selftest", "2026-12-06")
        t.check((t.tmp / "audit/evidence/C/C-x/klm-x.json").exists(), "evidence written")
        for f in sorted((al.TOOLS_DATA / "klm").glob("*.yaml")) if (al.TOOLS_DATA / "klm").exists() else []:
            d = load_tasks(f)
            r = evaluate(d, d.get("ref") or "fl")  # (round 190wq: a file names its own reference app, e.g. live / bandlab)
            t.check(r["tasks"] and r["mean_ratio"] is not None, f"shipped task file {f.name} evaluates")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*", help="task files (.yaml / .json)")
    ap.add_argument("--all", action="store_true", help="every task file in tools-data/klm/")
    ap.add_argument("--ref", default=None, help="reference app key in the task files (fl, live, bandlab…); default: the file's own "
                    "`ref:` key, else fl")
    ap.add_argument("--card-lines", action="store_true", help="print the card's dimension 4 evidence line")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    files = [Path(f) for f in a.files]
    if a.all:
        files += sorted((al.TOOLS_DATA / "klm").glob("*.yaml")) + sorted((al.TOOLS_DATA / "klm").glob("*.json"))
    if not files:
        ap.error("give task files or --all")
    build, date = al.git_build(), al.today()
    for f in files:
        print(f"== {f}")
        d = load_tasks(f)
        report(f, evaluate(d, a.ref or d.get("ref") or "fl"), Path(a.root), a.card_lines, build, date)


if __name__ == "__main__":
    main()
