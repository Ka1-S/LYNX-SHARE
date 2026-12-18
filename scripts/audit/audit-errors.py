#!/usr/bin/env python3
"""audit-errors.py: user-facing error texts and whether they name a next step (protocol K §4.5, round 190wi).

Scans the user-facing string literals of ``src/`` (``tr ("…")``, ``trKeys ("…", { … })``, ``TR_NOOP ("…")``, ``TRANS ("…")``) and keeps the ones
that report a failure (could not / can't / failed / not found / missing / invalid / unsupported / denied / corrupt …).
Each distinct text is then checked for a NEXT STEP: an imperative or advice that tells the user what to do (try,
check, choose, open, install, rescan, restart, save, update, enable, connect, free, move, select, drag, see, make sure,
"you can", "to fix", a menu path with "›"). The 190sc / 190we baseline was 119 of 210 texts without a next step.

Grep-level classification (COMMON §3: a lead; FL's own message texts stay as FL's — pass them in ``--fl-texts``, a file
with one text per line, to list them apart). Every row names its file:line and the inventory item that owns the file
(the C / D / G … item whose ``code`` column names the file), so the per-window cards can cite their own rows.

Score for K-errors dimension 2 (and the error-prevention line of C cards' dimension 4): share of error texts with a
next step: ≥ 98 % → 10, ≥ 95 % → 8 (K §4.5), ≥ 85 % → 6, ≥ 70 % → 4, else 2.

Outputs: ``evidence/K/K-errors/errors.tsv`` (text, next_step, verb, occurrences, files, items), ``errors-summary.json``
(per item / file counts, overall share, score); ``--card-lines``.

Usage:
  audit-errors.py [--repo ~/projetos/lynx] [--card-lines] [--item C-playlist] [--list-missing]
  audit-errors.py --selftest
"""
from __future__ import annotations

import argparse
import os
import re
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-errors.py"
ITEM = "K-errors"
# (round 191d, NOTES-SWEEP B33: trKeys ("… {0} …", { keys }) and tr ("… {0} …", value) texts count too: the literal may be
# followed by a comma. Before this, 66 formatted texts were never read: 152 -> 219 texts, 31 -> 68 without a next step)
LIT = re.compile(r'(?:\btr|\btrKeys|TR_NOOP|TRANS|NEEDS_TRANS)\s*\(\s*((?:"(?:[^"\\\n]|\\.)*"\s*)+)[),]')
ERROR = re.compile(
    r"\b(could ?n[o']t|can ?n[o']t|can't|cannot|unable to|failed|fails|failure|not found|was not found|were not found|"
    r"is missing|are missing|missing:|invalid|not supported|unsupported|denied|corrupt\w*|damaged|is not installed|"
    r"no longer exists|doesn't exist|does not exist|isn't available|is not available|not available|out of (?:disk|memory|space)|"
    r"too (?:large|big|long)|error)\b", re.I)
NOT_ERROR = re.compile(r"^\s*(nothing is missing|no errors?\b)|\berror (?:correction|feedback|margin)|\bcan't be undone\b", re.I)
NEXT_VERBS = (r"try|retry|check|choose|select|pick|open|install|reinstall|re-?scan|restart|reopen|save|update|use|enable|"
              r"turn on|turn off|switch|connect|reconnect|plug|close|free|move|rename|set|add|remove|delete|drag|drop|click|"
              r"press|see|run|contact|allow|grant|go to|look in|make sure|download|re-?export|export|convert|load|locate|"
              r"find|point|copy|wait|reduce|lower|raise|increase|disable|unblock|sign in|log in|ask|report|keep|start|"
              r"replace|relink|browse|repair|right-click|double-click")
NEXT = re.compile(
    rf"(?:^|[.:;!?]\s+|\(|—\s*|-\s+|,\s+then\s+|\n)\s*(?:please\s+)?(?:{NEXT_VERBS})\b"
    rf"|\byou (?:can|may|might|need to|have to|should)\b|\bto (?:fix|solve|repair|resolve) (?:this|it)\b|\binstead\b"
    rf"|›|\bin (?:Settings|Options|the Plugin manager|the Browser)\b|\bfrom (?:Settings|Options)\b", re.I)


def literal_text(group: str) -> str:
    parts = re.findall(r'"((?:[^"\\\n]|\\.)*)"', group)
    s = "".join(parts)
    return s.replace('\\"', '"').replace("\\n", "\n").replace("\\t", "\t").replace("\\\\", "\\")


def file_items(root: Path) -> dict:
    """basename stem → [item IDs] from the inventory's ``code`` column."""
    out = defaultdict(list)
    try:
        inv = al.Inventory(root)
    except FileNotFoundError:
        return out
    for r in inv.items.values():
        for tok in r.get("code", "").split():
            stem = Path(tok).name.split(".")[0]
            if stem and len(stem) > 2 and r["id"] not in out[stem]:
                out[stem].append(r["id"])
    return out


def next_step(text: str) -> str:
    m = NEXT.search(text)
    return m.group(0).strip(" .:;(—-\n")[:24] if m else ""


def scan(repo: Path, root: Path, fl_texts: set) -> tuple[list, dict]:
    owners = file_items(root)
    texts = {}
    for p in sorted((repo / "src").rglob("*")):
        if p.suffix not in (".cpp", ".h", ".inc") or not p.is_file():
            continue
        rel = str(p.relative_to(repo))
        if re.search(r"(Check|Test|Tests|Shot)\w*\.(inc|cpp)$", p.name):
            continue  # self-test / snapshot code: not what the user reads
        text = p.read_text(encoding="utf-8", errors="replace")
        lits = [(text.count("\n", 0, m.start()) + 1, literal_text(m.group(1))) for m in LIT.finditer(text)]
        for line, s in lits:
            if len(s) < 8 or not ERROR.search(s) or NOT_ERROR.search(s):
                continue
            row = texts.setdefault(s, {"text": s, "files": [], "items": set(), "nearby": ""})
            if not next_step(s) and not row["nearby"]:
                # a dialog's title and body are two literals: the body's advice counts for the title (within 3 lines)
                for l2, s2 in lits:
                    if s2 != s and abs(l2 - line) <= 3 and next_step(s2):
                        row["nearby"] = "nearby: " + next_step(s2)
                        break
            row["files"].append(f"{rel}:{line}")
            for it in owners.get(p.name.split(".")[0], []):
                row["items"].add(it)
    rows = []
    for s, r in texts.items():
        ns = next_step(s) or r["nearby"]
        rows.append({"next_step": "yes" if ns else "no", "verb": ns, "fl_text": "yes" if s in fl_texts else "",
                     "occurrences": len(r["files"]), "items": ",".join(sorted(r["items"])) or "-",
                     "files": "; ".join(r["files"][:4]) + (f" (+{len(r['files']) - 4})" if len(r["files"]) > 4 else ""),
                     "text": s.replace("\n", " / ").replace("\t", " ")})
    rows.sort(key=lambda r: (r["next_step"], r["items"], r["text"]))
    counted = [r for r in rows if not r["fl_text"]]
    with_next = sum(1 for r in counted if r["next_step"] == "yes")
    share = with_next / len(counted) if counted else 1.0
    per_item = defaultdict(lambda: [0, 0])
    for r in counted:
        for it in r["items"].split(","):
            per_item[it][0] += 1
            per_item[it][1] += r["next_step"] == "yes"
    summ = {"texts": len(rows), "counted": len(counted), "fl_texts": len(rows) - len(counted), "with_next_step": with_next,
            "without_next_step": len(counted) - with_next, "share_with_next_step": round(share, 4),
            "score": al.score_from_thresholds(share, 0.98, 0.95, 0.85, 0.70, higher_is_better=True),
            "per_item": {k: {"errors": v[0], "with_next_step": v[1]} for k, v in sorted(per_item.items())}}
    return rows, summ


def main_run(repo: Path, root: Path, fl_file, card: bool, item: str | None, list_missing: bool, write=True) -> dict:
    fl = set()
    if fl_file and Path(fl_file).exists():
        fl = {l.strip() for l in Path(fl_file).read_text(encoding="utf-8").splitlines() if l.strip()}
    rows, s = scan(repo, root, fl)
    build, date = al.git_build(repo), al.today()
    s.update({"tool": TOOL, "build": build, "date": date, "machine": al.machine()})
    print(f"error texts: {s['counted']} (+{s['fl_texts']} FL texts), without a next step: {s['without_next_step']} "
          f"({100 - 100 * s['share_with_next_step']:.0f} %) -> score {s['score']}")
    if write:
        d = al.evidence_dir(ITEM, root)
        al.write_tsv(d / "errors.tsv", rows, ["next_step", "verb", "fl_text", "occurrences", "items", "files", "text"])
        al.write_json(d / "errors-summary.json", s)
        print(f"-> {d / 'errors.tsv'}")
    if list_missing:
        for r in rows:
            if r["next_step"] == "no" and not r["fl_text"] and (not item or item in r["items"].split(",")):
                print(f"  NO-NEXT-STEP {r['items']:24} {r['text'][:110]}")
    if card:
        if item:
            pi = s["per_item"].get(item, {"errors": 0, "with_next_step": 0})
            rec = al.evidence(f"{item} error texts with a next step", pi["with_next_step"], f"of {pi['errors']}", TOOL,
                              f"--item {item}", build=build, date=date)
            print("dim 4 (error recovery): " + al.evidence_line(rec))
        rec = al.evidence("error texts with a next step", round(100 * s["share_with_next_step"], 1), f"% of {s['counted']}",
                          TOOL, "", build=build, date=date)
        print("K-errors dim 2: " + al.evidence_line(rec) + f" (score {s['score']}, K §4.5)")
    return s


def rows_nearby(root: Path) -> bool:
    rows = {r["text"]: r for r in al.read_tsv(root / "evidence/K/K-errors/errors.tsv")}
    r = rows.get("Could not render", {})
    return r.get("next_step") == "yes" and r.get("verb", "").startswith("nearby")


def selftest() -> None:
    with al.SelfTest("audit-errors") as t:
        repo, root = t.tmp / "repo", t.tmp / "audit"
        (repo / "src/ui").mkdir(parents=True)
        root.mkdir()
        al.write_tsv(root / "INVENTORY.tsv", [{"id": "C-x", "domain": "C", "name": "X", "code": "ui/Xwin.cpp"}],
                     ["id", "domain", "name", "code"])
        (repo / "src/ui/Xwin.cpp").write_text("\n\n\n\n".join([
            'warn (tr ("The file could not be written."));',
            'warn (tr ("The file could not be written. Check that the folder exists and try again."));',
            'warn (tr ("This plugin could not be loaded. "\n          "Rescan it in the Plugin manager."));',
            'warn (tr ("Could not create the folder {0}"));',
            'auto ok = tr ("Nothing is missing: every sample was found.");',
            'auto e = tr ("The device failed: you can choose another one in Options › Audio.");',
            'auto fl = TR_NOOP ("Unsupported format");',
            'auto lbl = tr ("Volume");',
            'auto k = trKeys ("The take could not be kept. Press {0} to record it again.", { ui::keytext::action ("rec") });',
            'auto k2 = trKeys ("Could not find the sample {0}", { name });',
            'AlertWindow::show (tr ("Could not render"),\n                   tr ("Free some disk space, then render again."));']) + "\n")
        (repo / "src/XCheck.inc").write_text('check (tr ("This test failed badly"));\n')
        fl = t.tmp / "fl.txt"
        fl.write_text("Unsupported format\n")
        os.environ["AUDIT_BUILD"] = "selftest"
        s = main_run(repo, root, str(fl), True, "C-x", True)
        t.check(s["counted"] == 8 and s["fl_texts"] == 1, f"8 error texts (2 trKeys) + 1 FL ({s['counted']}, {s['fl_texts']})")
        t.check(s["with_next_step"] == 5, f"5 with a next step ({s['with_next_step']})")
        t.check(s["per_item"].get("C-x", {}).get("errors") == 8, "owned by C-x via the code column")
        t.check(s["score"] == 2, f"62 % -> 2 ({s['score']})")
        t.check(rows_nearby(root), "title + body: the body's next step counts (nearby)")
        rows = {r["text"]: r for r in al.read_tsv(root / "evidence/K/K-errors/errors.tsv")}
        t.check(rows["This plugin could not be loaded. Rescan it in the Plugin manager."]["next_step"] == "yes", "joined literal + rescan")
        t.check(not any("test failed" in k for k in rows), "check files skipped")
        t.check(rows.get("The take could not be kept. Press {0} to record it again.", {}).get("next_step") == "yes", "a trKeys text is read (B33)")
        t.check(rows.get("Could not find the sample {0}", {}).get("next_step") == "no", "a trKeys text without a next step is listed (B33)")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=str(al.REPO))
    ap.add_argument("--fl-texts", help="file of FL's own message texts (kept as FL's, listed apart)")
    ap.add_argument("--item", help="also print this item's share (its card's line)")
    ap.add_argument("--list-missing", action="store_true", help="print every text without a next step")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--no-write", action="store_true")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    main_run(Path(a.repo), Path(a.root), a.fl_texts, a.card_lines, a.item, a.list_missing, not a.no_write)


if __name__ == "__main__":
    main()
