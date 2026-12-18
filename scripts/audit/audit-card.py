#!/usr/bin/env python3
"""audit-card.py: the 0.1.35 audit's evaluation cards (round 190wi; spec audit035/CARD-TEMPLATE.md, protocols/COMMON.md).

  audit-card.py new <ID|name> [<ID> ...] [--all-domain X] [--force] [--root DIR]
      writes cards/<D>/<ID>.md pre-filled from INVENTORY.tsv (identity, tier / depth, references, REA notes), the
      ledger rows (dimension 1 checklist + counts, a suggested score), the sub-rows (gesture / function checklist),
      the inventory's tests and measured columns (dimensions 5 and 6 leads), the files already in
      evidence/<D>/<ID>/ and a re-measure stub for the domain. Never overwrites a card without --force.
  audit-card.py check [card.md ...] [--strict] [--root DIR]
      lints cards (default: every card under cards/): all 8 dimensions scored 0-10 or "unmeasured" (never blank),
      every numeric score backed by evidence with a build and a date (or, for judged dimensions, a rationale of at least
      two sentences), caps applied (STALE ≤ 5, "cap N" ≤ N, black-box / bank-only ≤ 8), the worst-dimension and impact
      line consistent, both verdict lines, a gaps table, a re-measure recipe. Exit 1 when any card has an error.
      --strict also fails on scores still marked "(auto)" by `new`.
  audit-card.py score [--prev OLD.json] [--out DIR] [--release 0.1.35] [--root DIR]
      reads every card → SCORECARD-<release>.json / .md (per item, per domain, impact ranking, verdict tables, trend
      against --prev) and GAPS-RANKED.md (user impact × reach (tier weight) / effort (S 1, M 2, L 4)).
  audit-card.py --selftest

Card dimension rows look like:  | 2 | Output quality | 9 | ESR -81.7 dB — `tool args` — 5f001d3fbc — 2026-12-06 | method / caps |
The score cell holds an integer 0-10, optionally followed by a tag "(provisional)" / "(auto)", or "unmeasured", or
"n/a" (only for a dimension the domain protocol declares not applicable).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

DATE_RE = re.compile(r"\b(20\d\d-\d\d-\d\d|\d\d-\d\d)\b")
BUILD_RE = re.compile(r"\b([0-9a-f]{7,40}|0\.1\.\d+(\.\d+)?|v0\.1\.\d+|19\d[a-z]{1,2}|rollup0\d\d|CI run \d+)\b")
SCORE_RE = re.compile(r"^\s*(?:\*\*)?(\d{1,2})(?:\*\*)?\s*(\(([^)]*)\))?\s*$")
VERDICT_RE = re.compile(r"\b(worse|similar|better)\b", re.I)
EFFORT = {"S": 1.0, "S-M": 1.5, "S–M": 1.5, "M": 2.0, "M-L": 3.0, "M–L": 3.0, "L": 4.0, "XS": 0.5}

REMEASURE = {
    "A": ["build/genrender \"{name}\" --notes builtin:chordline out.wav",
          "python3 scripts/audit/audit-dsphealth.py --item {id}",
          "python3 scripts/audit/audit-presetbank.py --item {id} --n 60",
          "build/nativebench --only \"{name}\" --rates 48000 --blocks 128 --tsv nb.tsv"],
    "B": ["python3 scripts/audit/audit-fxprobe.py --item {id}",
          "python3 scripts/audit/audit-fxbank.py --item {id} --n 40",
          "build/nativebench --only \"{name}\" --rates 48000 --blocks 128 --tsv nb.tsv"],
    "C": ["python3 scripts/audit/audit-gestures.py --item {id}",
          "LYNX --windowshots <project> evidence/C/{id}/shots",
          "python3 scripts/audit/audit-m-matrix.py --item {id}"],
    "D": ["python3 scripts/audit/audit-smart.py <tool> <set manifest> --item {id}"],
    "E": ["python3 scripts/audit/audit-timing.py ... --item {id}"],
    "G": ["scripts/audit/corpus-gate.sh", "python3 scripts/audit/audit-roundtrip.py --item {id}"],
    "K": ["python3 scripts/audit/audit-i18n-fit.py", "python3 scripts/audit/audit-consistency.py"],
    "L": ["python3 scripts/audit/audit-bugcatch.py", "python3 scripts/audit/audit-crashmap.py"],
    "M": ["python3 scripts/audit/audit-m-matrix.py --item {id}"],
}


# ------------------------------------------------------------------------------------------------------ ledger
def ledger_summary(rows: list[dict]) -> dict:
    counted = [r for r in rows if r.get("status") not in ("excluded",)]
    st = {k: sum(1 for r in counted if r.get("status") == k) for k in ("covered", "partial", "missing", "unknown")}
    n = len(counted)
    v3 = [r for r in counted if (r.get("value") or "0").isdigit() and int(r["value"]) >= 3]
    pct = lambda rs: 100.0 * (sum(1 for r in rs if r["status"] == "covered") + 0.5 * sum(1 for r in rs if r["status"] == "partial")) / len(rs) if rs else None
    return {"rows": n, "excluded": len(rows) - n, **st, "pct": pct(counted), "v3_rows": len(v3), "v3_pct": pct(v3)}


def suggest_dim1(s: dict) -> tuple[int | None, str]:
    """C.md / K.md's ledger rule: v≥3 = 100 % and all ≥ 95 % → 10 (needs extras, so 9 here) / v≥3 ≥ 97 → 8 /
    ≥ 92 → 6 / ≥ 85 → 4 / else 2."""
    if not s["rows"]:
        return None, "no ledger rows: dimension 1 needs the reference's feature / control list"
    v = s["v3_pct"] if s["v3_pct"] is not None else s["pct"]
    if v >= 100 and s["pct"] >= 95:
        sc = 9
    else:
        sc = al.score_from_thresholds(v, None, 97, 92, 85, higher_is_better=True)
    return sc, f"ledger rule (v≥3 {v:.0f} %, all {s['pct']:.0f} %): 10 needs extras beyond FL, 8 ≥ 97, 6 ≥ 92, 4 ≥ 85"


# ------------------------------------------------------------------------------------------------------ new
def card_text(inv: al.Inventory, row: dict, root: Path, build: str, date: str) -> str:
    iid, dom = row["id"], row["domain"]
    led = inv.ledger(iid)
    subs = inv.subrows(iid)
    ls = ledger_summary(led)
    s1, why1 = suggest_dim1(ls)
    ev_dir = root / "evidence" / dom / iid
    ev_files = sorted(p.relative_to(root).as_posix() for p in ev_dir.rglob("*") if p.is_file()) if ev_dir.exists() else []
    tier = row.get("tier", "")
    L = []
    L.append(f"# {iid} · {row['name']}")
    L.append(f"Domain {dom} {al.DOMAINS.get(dom, '')} · kind {row.get('kind', '')} · owner area `{row.get('code', '-')}` "
             f"· layouts {row.get('layouts', '-')}")
    L.append(f"Tier **{tier}** (usage {row.get('usage', '-')}) · depth **{row.get('depth', '')}** · card version 0.1.35, "
             f"build `{build}`, date {date}")
    L.append("")
    L.append("**What it is.** <one line>. **User value.** <one line: who uses it, how often (usage evidence)>.")
    L.append("")
    L.append("## References")
    L.append(f"- FL 2026: {row.get('fl_equivalent') or 'none'}")
    L.append(f"- DAW peers / best dedicated tool: {row.get('best_in_class') or '<name>'}")
    L.append("- Open state of the art: <project / paper, licence>")
    L.append(f"- REA / reference status: <full | partial | black-box | bank-only | not studied> — sources: {row.get('rea_notes', '-')}")
    L.append("")
    L.append("## Dimensions (0–10, rubric COMMON §2; \"unmeasured\" allowed, never blank)")
    L.append("| # | Dimension | Score | Evidence (value unit — tool args — build — date) | Method / caps applied |")
    L.append("|---|---|---:|---|---|")
    if ls["rows"]:
        e1 = (f"ledger: {ls['rows']} rows ({ls['covered']} covered, {ls['partial']} partial, {ls['missing']} missing, "
              f"{ls['unknown']} unknown; {ls['excluded']} excluded), {ls['pct']:.0f} % exact (+½ partial), v≥3 "
              + (f"{ls['v3_pct']:.0f} % of {ls['v3_rows']}" if ls['v3_pct'] is not None else "none")
              + f" — `audit-card.py new` from INVENTORY-LEDGER.tsv (190ta) — {build} — {date}")
    else:
        e1 = "no ledger rows"
    sc1 = f"{s1} (auto)" if s1 is not None else "unmeasured"
    L.append(f"| 1 | Function parity & completeness | {sc1} | {e1} | {why1}; add the controls / feature checklist (protocol §5) |")
    meas = row.get("measured", "-")
    L.append(f"| 2 | Output quality | unmeasured | inventory lead: {meas} | protocol {dom}.md dimension 2 |")
    L.append("| 3 | Professional details & visual feedback | unmeasured | checklist: <present / partial / missing> | |")
    L.append("| 4 | UX | unmeasured | shots <files>; heuristics <violations>; KLM <s vs ref> | judged: <≥ 2 sentences> |")
    perf = meas if re.search(r"CPU|instr|cycles|heap|ms\b", meas or "") else "-"
    L.append(f"| 5 | Performance | unmeasured | inventory lead: {perf} | M.md / nativebench |")
    L.append(f"| 6 | Reliability | unmeasured | inventory: {row.get('tests', '-')}; bugs fixed <n> (test added <n>); crashes <signatures> "
             f"| `audit-bugcatch.py`, `audit-crashmap.py`; tests without a reference number: cap 8 |")
    L.append("| 7 | Interop | unmeasured | | `audit-roundtrip.py` / protocol |")
    L.append("| 8 | Docs & i18n | unmeasured | Tools guide <row>; wiki <page>; i18n <lint / fit> | |")
    L.append("")
    L.append("Worst dimension: <#, score> · Impact = tier weight × (10 − worst) = <n>")
    L.append("")
    L.append("## Verdict")
    L.append("- Against FL 2026: <worse | similar | better> — <one line why>")
    L.append("- Against best-in-class (<name>): <worse | similar | better> — <one line why>")
    L.append("")
    L.append("## Gaps")
    L.append("| # | Gap | Size S/M/L | User impact 1–5 | Fix idea | FL-exact required? |")
    L.append("|---|---|---|---|---|---|")
    missing = [r for r in led if r.get("status") == "missing"]
    for k, r in enumerate(sorted(missing, key=lambda r: -int(r.get("value") or 0))[:12], 1):
        L.append(f"| {k} | ledger missing (v{r.get('value')}): {r.get('item', '').strip()[:120]} | <S/M/L> | "
                 f"{min(5, max(1, int(r.get('value') or 1)))} | <fix idea> | <yes/no> |")
    L.append("")
    L.append("## Re-measure recipe")
    L.append("```bash")
    for c in REMEASURE.get(dom, ["<the exact commands that reproduce every number above>"]):
        L.append(c.format(id=iid, name=row["name"]))
    L.append(f"python3 scripts/audit/audit-card.py check cards/{dom}/{iid}.md")
    L.append("```")
    L.append("")
    L.append("## Evidence files")
    L.append(", ".join(f"`{p}`" for p in ev_files) if ev_files else f"`evidence/{dom}/{iid}/` (none yet)")
    if led:
        L.append("")
        L.append(f"## Appendix: ledger rows ({len(led)})")
        L.append("| key | group | v | status | item | evidence |")
        L.append("|---|---|---|---|---|---|")
        for r in led:
            L.append("| " + " | ".join((r.get(k) or "").replace("|", "/").strip()[:160] for k in
                                       ("key", "group", "value", "status", "item", "evidence")) + " |")
    if subs:
        L.append("")
        L.append(f"## Appendix: sub-rows ({len(subs)}; function / gesture checklist)")
        L.append("| sub_id | type | text | keys | status | note |")
        L.append("|---|---|---|---|---|---|")
        for r in subs[:400]:
            L.append("| " + " | ".join((r.get(k) or "").replace("|", "/").strip()[:120] for k in ("sub_id", "type", "text", "keys"))
                     + " | | |")
        if len(subs) > 400:
            L.append(f"| … | | {len(subs) - 400} more in INVENTORY-SUBROWS.tsv (`audit-gestures.py` lists them all) | | | |")
    return "\n".join(L) + "\n"


def cmd_new(a) -> int:
    root = Path(a.root)
    inv = al.Inventory(root)
    targets = []
    for t in a.items:
        r = inv.find(t)
        if not r:
            print(f"new: no inventory item '{t}'", file=sys.stderr)
            return 2
        targets.append(r)
    if a.all_domain:
        targets += [r for r in inv.by_domain(a.all_domain) if not a.depth or r.get("depth") == a.depth]
    build, date = al.git_build(), al.today()
    made = 0
    for r in targets:
        out = root / "cards" / r["domain"] / f"{r['id']}.md"
        if out.exists() and not a.force:
            print(f"keep {out} (exists; --force overwrites)")
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(card_text(inv, r, root, build, date), encoding="utf-8")
        made += 1
        print(f"wrote {out}")
    print(f"new: {made} card(s)")
    return 0


# ------------------------------------------------------------------------------------------------------ parse
def split_row(line: str) -> list[str]:
    s = line.strip()
    if s.startswith("|"):
        s = s[1:]
    if s.endswith("|"):
        s = s[:-1]
    # split on | not inside backticks
    cells, cur, tick = [], "", False
    for ch in s:
        if ch == "`":
            tick = not tick
        if ch == "|" and not tick:
            cells.append(cur.strip())
            cur = ""
        else:
            cur += ch
    cells.append(cur.strip())
    return cells


def section(text: str, title: str) -> str | None:
    m = re.search(r"^##\s+" + re.escape(title) + r"[^\n]*\n(.*?)(?=^##\s|\Z)", text, re.M | re.S)
    return m.group(1) if m else None


def parse_card(path: Path) -> dict:
    text = path.read_text(encoding="utf-8", errors="replace")
    c = {"path": str(path), "errors": [], "warnings": [], "dims": {}}
    m = re.search(r"^#\s+(\S+)\s+·\s+(.+)$", text, re.M)
    if not m:
        c["errors"].append("no title line '# <ID> · <name>'")
        c["id"], c["name"] = path.stem, path.stem
    else:
        c["id"], c["name"] = m.group(1), m.group(2).strip()
    c["domain"] = al.domain_of(c["id"])
    mt = re.search(r"Tier\s+\**(top|common|rare)\**", text)
    c["tier"] = mt.group(1) if mt else None
    md = re.search(r"depth\s+\**(deep|standard|light)\**", text)
    c["depth"] = md.group(1) if md else None
    # the card header's build and date (round 190wl): an evidence cell without its own inherits them, with a warning
    head = text.split("\n## ", 1)[0]
    hb = re.search(r"build\s+`?([0-9a-f]{7,40}|0\.1\.\d+(?:\.\d+)?)`?", head)
    hd = re.search(r"date\s+(20\d\d-\d\d-\d\d)", head)
    c["card_build"] = hb.group(1) if hb else None
    c["card_date"] = hd.group(1) if hd else None
    # dimensions
    dsec = section(text, "Dimensions")
    if dsec is None:
        c["errors"].append("no '## Dimensions' section")
    else:
        for line in dsec.splitlines():
            if not line.strip().startswith("|"):
                continue
            cells = split_row(line)
            if len(cells) < 4 or not cells[0].strip().isdigit():
                continue
            k = int(cells[0])
            score_cell = cells[2].strip()
            d = {"name": cells[1], "raw": score_cell, "evidence": cells[3] if len(cells) > 3 else "",
                 "method": cells[4] if len(cells) > 4 else "", "score": None, "tag": None, "state": None}
            sm = SCORE_RE.match(score_cell)
            low = score_cell.lower()
            if sm:
                d["score"], d["tag"], d["state"] = int(sm.group(1)), (sm.group(3) or None), "scored"
            elif low.startswith("unmeasured"):
                d["state"] = "unmeasured"
            elif low in ("n/a", "na", "not applicable"):
                d["state"] = "n/a"
            elif not score_cell:
                d["state"] = "blank"
            else:
                d["state"] = "invalid"
            c["dims"][k] = d
    # verdicts
    vsec = section(text, "Verdict") or ""
    c["verdict_fl"] = c["verdict_best"] = None
    for line in vsec.splitlines():
        if "<worse" in line:
            continue  # the template's placeholder
        if "Against FL" in line:
            vm = VERDICT_RE.search(line.split(":", 1)[-1])
            c["verdict_fl"] = vm.group(1).lower() if vm else None
        elif "Against best" in line:
            vm = VERDICT_RE.search(line.split(":", 1)[-1])
            c["verdict_best"] = vm.group(1).lower() if vm else None
            bm = re.search(r"\(([^)]*)\)", line)
            c["best_name"] = bm.group(1) if bm else ""
    # gaps
    gsec = section(text, "Gaps")
    c["gaps"] = []
    c["has_gaps"] = gsec is not None
    if gsec:
        for line in gsec.splitlines():
            if not line.strip().startswith("|"):
                continue
            cells = split_row(line)
            if len(cells) < 5 or not cells[0].strip().isdigit():
                continue
            c["gaps"].append({"n": int(cells[0]), "gap": cells[1], "size": cells[2], "impact": cells[3],
                              "fix": cells[4], "fl_exact": cells[5] if len(cells) > 5 else ""})
    rsec = section(text, "Re-measure recipe") or ""
    code = re.search(r"```[a-z]*\n(.*?)```", rsec, re.S)
    c["recipe"] = code.group(1).strip() if code else ""
    wm = re.search(r"Worst dimension[^:]*:\s*\**(\d)\**\s*\((?:[^()]*?,\s*)?\**(\d{1,2})\**\)", text)
    c["worst_line"] = (int(wm.group(1)), int(wm.group(2))) if wm else None
    im = re.search(r"Impact\s*=.*?=\s*\**(\d+)", text)
    c["impact_line"] = int(im.group(1)) if im else None
    c["text"] = text
    return c


def sentences(s: str) -> int:
    return len([x for x in re.split(r"(?<=[.!?])\s+", s.strip()) if len(x.strip()) > 8])


def lint(c: dict, inv: al.Inventory | None, strict: bool) -> dict:
    E, W = c["errors"], c["warnings"]
    if inv is not None and c["id"] not in inv.items:
        W.append(f"ID {c['id']} is not in INVENTORY.tsv")
    if not c["tier"]:
        E.append("header: no 'Tier top|common|rare'")
    if not c["depth"]:
        W.append("header: no 'depth deep|standard|light'")
    if not re.search(r"build\s+`?[0-9a-f]{7,}|build\s+`?0\.1\.\d+", c["text"]):
        W.append("header: no card build (commit)")
    for k in range(1, 9):
        d = c["dims"].get(k)
        if d is None:
            E.append(f"dimension {k}: row missing")
            continue
        st = d["state"]
        if st == "blank":
            E.append(f"dimension {k}: score blank (use a number or 'unmeasured')")
            continue
        if st == "invalid":
            E.append(f"dimension {k}: score '{d['raw']}' is not 0-10 / unmeasured / n/a")
            continue
        if st != "scored":
            continue
        s, ev, meth = d["score"], d["evidence"], d["method"]
        both = ev + " " + meth
        if not 0 <= s <= 10:
            E.append(f"dimension {k}: score {s} out of 0-10")
        if d["tag"] and "auto" in d["tag"].lower():
            (E if strict else W).append(f"dimension {k}: score {s} is still the generator's suggestion (auto)")
        judged = "judged" in meth.lower()
        if judged:
            rationale = meth.split("judged", 1)[1].lstrip(": ")
            if sentences(rationale) < 2:
                E.append(f"dimension {k}: judged score needs a rationale of at least two sentences")
        else:
            if not ev.strip() or ev.strip() in ("-", "—"):
                E.append(f"dimension {k}: score {s} without evidence")
            else:
                if not DATE_RE.search(ev):
                    if c.get("card_date"):
                        W.append(f"dimension {k}: evidence has no date: the card header's {c['card_date']} applies")
                    else:
                        E.append(f"dimension {k}: evidence has no date")
                if not BUILD_RE.search(ev):
                    if c.get("card_build"):
                        W.append(f"dimension {k}: evidence has no build: the card header's {c['card_build']} applies")
                    else:
                        E.append(f"dimension {k}: evidence has no build / commit / version")
                if "`" not in ev and "—" not in ev and " - " not in ev:
                    W.append(f"dimension {k}: evidence names no method (tool + args)")
        # caps (COMMON §2)
        if re.search(r"\bSTALE\b", both) and s > 5:
            E.append(f"dimension {k}: marked STALE but scored {s} (> 5)")
        for cm in re.finditer(r"\bcap(?:ped)?(?: at)?\s+(\d{1,2})\b", both, re.I):
            lim = int(cm.group(1))
            if s > lim and not re.search(r"cap(?:ped)?(?: at)?\s+" + cm.group(1) + r"\s+(lifted|not applied|removed)", both, re.I):
                E.append(f"dimension {k}: score {s} above its stated cap {lim}")
        if re.search(r"black-box|bank-only|bank-limited", both, re.I) and s > 8 and not re.search(r"measured better", both, re.I):
            E.append(f"dimension {k}: black-box / bank-only reference but scored {s} (> 8) without a measured better property")
        if s == 0 and not re.search(r"broken|missing|fails|silent|crash|absent", both, re.I):
            W.append(f"dimension {k}: score 0 means broken / missing: say which")
    scored = {k: d["score"] for k, d in c["dims"].items() if d["state"] == "scored"}
    if scored:
        wk = min(scored, key=lambda k: (scored[k], k))
        c["worst"] = (wk, scored[wk])
        tw = al.TIER_WEIGHT.get(c["tier"] or "", 0)
        c["impact"] = tw * (10 - scored[wk])
        if c["worst_line"] is None:
            W.append("no 'Worst dimension: <#> (<score>)' line")
        elif c["worst_line"][1] != scored[wk]:
            E.append(f"worst-dimension line says {c['worst_line'][1]}, the table's worst is {scored[wk]} (dimension {wk})")
        if c["impact_line"] is not None and tw and c["impact_line"] != c["impact"]:
            E.append(f"impact line says {c['impact_line']}, tier weight {tw} x (10 - {scored[wk]}) = {c['impact']}")
    else:
        c["worst"], c["impact"] = None, None
    if c["verdict_fl"] is None:
        E.append("verdict: no 'Against FL 2026: worse|similar|better' line")
    if c["verdict_best"] is None:
        E.append("verdict: no 'Against best-in-class (<name>): worse|similar|better' line")
    if not c["has_gaps"]:
        E.append("no '## Gaps' section (an empty table is fine)")
    for g in c["gaps"]:
        if g["size"].strip().replace("–", "-") not in EFFORT and not g["size"].strip().startswith("<"):
            W.append(f"gap {g['n']}: size '{g['size']}' is not S/M/L")
        if not re.match(r"^\s*[1-5]\s*$", g["impact"]):
            W.append(f"gap {g['n']}: user impact '{g['impact']}' is not 1-5")
    if not c["recipe"] or "<the exact commands" in c["recipe"]:
        E.append("re-measure recipe: no commands")
    return c


def cards_under(root: Path) -> list[Path]:
    return sorted((root / "cards").rglob("*.md")) if (root / "cards").exists() else []


def cmd_check(a) -> int:
    root = Path(a.root)
    inv = None
    try:
        inv = al.Inventory(root)
    except FileNotFoundError:
        pass
    paths = [Path(p) for p in a.cards] or cards_under(root)
    if not paths:
        print("check: no cards")
        return 1
    bad = 0
    for p in paths:
        c = lint(parse_card(p), inv, a.strict)
        status = "FAIL" if c["errors"] else "ok"
        bad += bool(c["errors"])
        print(f"{status:4} {c['id']}  ({len(c['errors'])} errors, {len(c['warnings'])} warnings)  {p}")
        for e in c["errors"]:
            print(f"     error: {e}")
        if not a.quiet:
            for w in c["warnings"]:
                print(f"     warn:  {w}")
    print(f"check: {len(paths)} card(s), {bad} with errors")
    return 1 if bad else 0


# ------------------------------------------------------------------------------------------------------ score
def gap_rank(g: dict, tier: str | None) -> float | None:
    size = g["size"].strip().replace("–", "-")
    try:
        imp = int(g["impact"].strip())
    except ValueError:
        return None
    eff = EFFORT.get(size)
    if eff is None:
        return None
    return imp * al.TIER_WEIGHT.get(tier or "", 1) / eff


def cmd_score(a) -> int:
    root = Path(a.root)
    out = Path(a.out) if a.out else root
    try:
        inv = al.Inventory(root)
    except FileNotFoundError:
        inv = None
    cards = [lint(parse_card(p), inv, False) for p in cards_under(root)]
    items = []
    for c in cards:
        dims = {str(k): (d["score"] if d["state"] == "scored" else d["state"]) for k, d in sorted(c["dims"].items())}
        items.append({"id": c["id"], "name": c["name"], "domain": c["domain"], "tier": c["tier"], "depth": c["depth"],
                      "dims": dims, "worst": c["worst"], "impact": c["impact"], "verdict_fl": c["verdict_fl"],
                      "verdict_best": c["verdict_best"], "best": c.get("best_name", ""),
                      "unmeasured": sum(1 for v in dims.values() if v == "unmeasured"),
                      "lint_errors": len(c["errors"]), "gaps": len(c["gaps"])})
    prev = {}
    if a.prev and Path(a.prev).exists():
        prev = {r["id"]: r for r in json.loads(Path(a.prev).read_text()).get("items", [])}
    for it in items:
        p = prev.get(it["id"])
        if p:
            it["trend"] = {k: (v - p["dims"].get(k)) if isinstance(v, int) and isinstance(p["dims"].get(k), int) else None
                           for k, v in it["dims"].items()}
    doms = {}
    total_inv = {}
    if inv:
        for r in inv.items.values():
            total_inv[r["domain"]] = total_inv.get(r["domain"], 0) + 1
    for d in sorted(set(list(total_inv) + [i["domain"] for i in items])):
        its = [i for i in items if i["domain"] == d]
        means = {}
        for k in map(str, range(1, 9)):
            vals = [i["dims"].get(k) for i in its if isinstance(i["dims"].get(k), int)]
            means[k] = round(sum(vals) / len(vals), 2) if vals else None
        vf = {v: sum(1 for i in its if i["verdict_fl"] == v) for v in ("worse", "similar", "better")}
        vb = {v: sum(1 for i in its if i["verdict_best"] == v) for v in ("worse", "similar", "better")}
        doms[d] = {"name": al.DOMAINS.get(d, d), "items": total_inv.get(d, len(its)), "cards": len(its), "dim_means": means,
                   "verdict_fl": vf, "verdict_best": vb,
                   "unmeasured_cells": sum(i["unmeasured"] for i in its)}
    ranking = sorted([i for i in items if i["impact"] is not None], key=lambda i: (-i["impact"], i["id"]))
    gaps = []
    for c in cards:
        for g in c["gaps"]:
            r = gap_rank(g, c["tier"])
            gaps.append({"item": c["id"], "tier": c["tier"], **g, "rank": r})
    gaps.sort(key=lambda g: (-(g["rank"] or -1), g["item"], g["n"]))
    data = {"release": a.release, "build": al.git_build(), "date": al.today(), "cards": len(items),
            "inventory_items": sum(total_inv.values()) if total_inv else None, "domains": doms, "items": items,
            "ranking": [i["id"] for i in ranking], "prev": a.prev or None}
    al.write_json(out / f"SCORECARD-{a.release}.json", data)
    md = [f"# Scorecard {a.release}", "",
          f"Generated by `scripts/audit/audit-card.py score` — build {data['build']} — {data['date']}. "
          f"{len(items)} cards" + (f" of {data['inventory_items']} inventory items" if data['inventory_items'] else "") + ".", "",
          "## Per domain", "", "| Domain | Items | Cards | D1 | D2 | D3 | D4 | D5 | D6 | D7 | D8 | vs FL w/s/b | vs best w/s/b | unmeasured cells |",
          "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|---:|"]
    for d, v in doms.items():
        m = v["dim_means"]
        md.append(f"| {d} {v['name']} | {v['items']} | {v['cards']} | " + " | ".join("" if m[k] is None else f"{m[k]:.1f}" for k in map(str, range(1, 9)))
                  + f" | {v['verdict_fl']['worse']}/{v['verdict_fl']['similar']}/{v['verdict_fl']['better']} | "
                  f"{v['verdict_best']['worse']}/{v['verdict_best']['similar']}/{v['verdict_best']['better']} | {v['unmeasured_cells']} |")
    md += ["", "## Impact ranking (tier weight × (10 − worst dimension))", "",
           "| # | Item | Tier | Worst dim | Impact | vs FL | vs best | Trend |", "|---:|---|---|---|---:|---|---|---|"]
    for n, i in enumerate(ranking, 1):
        tr = ""
        if i.get("trend"):
            tr = " ".join(f"D{k}{v:+d}" for k, v in i["trend"].items() if v)
        md.append(f"| {n} | {i['id']} {i['name']} | {i['tier']} | {i['worst'][0]} ({i['worst'][1]}) | {i['impact']} | "
                  f"{i['verdict_fl'] or ''} | {i['verdict_best'] or ''} | {tr} |")
    md += ["", "## Per item", "", "| Item | D1 | D2 | D3 | D4 | D5 | D6 | D7 | D8 | lint errors |", "|---|---|---|---|---|---|---|---|---|---:|"]
    for i in sorted(items, key=lambda i: i["id"]):
        md.append(f"| {i['id']} | " + " | ".join(str(i["dims"].get(str(k), "")) for k in range(1, 9)) + f" | {i['lint_errors']} |")
    (out / f"SCORECARD-{a.release}.md").write_text("\n".join(md) + "\n", encoding="utf-8")
    gm = ["# Gaps ranked", "", f"`audit-card.py score` — {data['date']}: rank = user impact (1–5) × reach (tier weight "
          "top 3 / common 2 / rare 1) / effort (XS 0.5, S 1, M 2, L 4).", "",
          "| Rank | Item | Gap | Size | Impact | Fix idea | FL-exact? |", "|---:|---|---|---|---:|---|---|"]
    for g in gaps:
        gm.append(f"| {'' if g['rank'] is None else round(g['rank'], 2)} | {g['item']} | {g['gap']} | {g['size']} | {g['impact']} | {g['fix']} | {g['fl_exact']} |")
    (out / "GAPS-RANKED.md").write_text("\n".join(gm) + "\n", encoding="utf-8")
    print(f"score: {len(items)} cards, {len(gaps)} gaps -> {out}/SCORECARD-{a.release}.json/.md, GAPS-RANKED.md")
    return 0


# ------------------------------------------------------------------------------------------------------ selftest
def selftest() -> None:
    with al.SelfTest("audit-card") as t:
        root = t.tmp
        hdr = "\t".join(["id", "domain", "name", "kind", "layouts", "fl_equivalent", "best_in_class", "code", "tests", "rea_notes",
                         "measured", "ledger", "usage", "tier", "depth", "subrows", "flags"])
        (root / "INVENTORY.tsv").write_text(hdr + "\n" + "\t".join(
            ["A-3xOsc", "A", "3x Osc", "FL port", "FL,Live", "3x Osc", "Serum 2", "core/ThreeOsc", "unit 60", "74 docs",
             "CPU 276 instr/sample @48k/128, heap 177.7 KB", "4 rows", "v5", "top", "deep", "0", ""]) + "\n")
        (root / "INVENTORY-LEDGER.tsv").write_text("key\tgroup\tarea\tvalue\tstatus\titem\tevidence\tinventory_id\n"
                                                   "k1\tFL\tx\t5\tcovered\tnative row\tsrc/a.cpp:1\tA-3xOsc\n"
                                                   "k2\tFLM\tx\t3\tpartial\tFLM type 39\t\tA-3xOsc\n"
                                                   "k3\tFLM\tx\t2\tmissing\tcustom shape file\t\tA-3xOsc\n")
        (root / "INVENTORY-SUBROWS.tsv").write_text("parent\ttype\tsub_id\ttext\twhere\tkeys\n")
        os.environ["AUDIT_BUILD"] = "abc1234def"
        ns = argparse.Namespace(root=str(root), items=["3x Osc"], all_domain=None, depth=None, force=False)
        t.check(cmd_new(ns) == 0, "new by name")
        card = root / "cards" / "A" / "A-3xOsc.md"
        t.check(card.exists(), "card written")
        txt = card.read_text()
        t.check("50 % exact" in txt and "v≥3 75 % of 2" in txt, "ledger counts in dimension 1")
        t.check("Appendix: ledger rows (3)" in txt, "ledger appendix")
        # a fresh card fails the lint (verdicts / recipe placeholders are fine, the verdict lines are not filled)
        c = lint(parse_card(card), al.Inventory(root), False)
        t.check(any("verdict" in e for e in c["errors"]), "fresh card: verdict missing is an error")
        # fill it
        txt = txt.replace("| 2 | Output quality | unmeasured |", "| 2 | Output quality | 9 |")
        txt = txt.replace("inventory lead: CPU 276 instr/sample @48k/128, heap 177.7 KB | protocol A.md dimension 2 |",
                          "ESR -81.68 dB — `b2_rendertests.sh renderwav` — 5f001d3fbc — 2026-12-06 | one render test |")
        txt = txt.replace("| 1 | Function parity & completeness | 2 (auto) |", "| 1 | Function parity & completeness | 7 |")
        txt = txt.replace("| 4 | UX | unmeasured | shots <files>; heuristics <violations>; KLM <s vs ref> | judged: <≥ 2 sentences> |",
                          "| 4 | UX | 7 | shots a.png | judged: The editor matches FL's layout. Two labels are cut at 150 %. |")
        txt = txt.replace("Worst dimension: <#, score> · Impact = tier weight × (10 − worst) = <n>",
                          "Worst dimension: 4 (7) · Impact = 3 × (10 − 7) = 9")
        txt = txt.replace("- Against FL 2026: <worse | similar | better>", "- Against FL 2026: **similar**")
        txt = txt.replace("- Against best-in-class (<name>): <worse | similar | better>", "- Against best-in-class (Serum 2): **worse**")
        txt = txt.replace("| 1 | ledger missing (v2): custom shape file | <S/M/L> | 2 |", "| 1 | ledger missing (v2): custom shape file | S | 2 |")
        card.write_text(txt)
        c = lint(parse_card(card), al.Inventory(root), False)
        t.check(not c["errors"], f"filled card passes: {c['errors']}")
        t.check(c["worst"] == (1, 7) and c["impact"] == 9, f"worst / impact {c['worst']} {c['impact']}")
        # cap violations are caught
        bad = txt.replace("| 2 | Output quality | 9 |", "| 2 | Output quality | 9 |").replace("one render test |", "STALE, one render test |")
        (root / "cards" / "A" / "A-bad.md").write_text(bad.replace("# A-3xOsc", "# A-bad"))
        cb = lint(parse_card(root / "cards" / "A" / "A-bad.md"), al.Inventory(root), False)
        t.check(any("STALE" in e for e in cb["errors"]), "STALE cap enforced")
        blank = txt.replace("| 3 | Professional details & visual feedback | unmeasured |", "| 3 | Professional details & visual feedback |  |")
        (root / "cards" / "A" / "A-bad.md").write_text(blank.replace("# A-3xOsc", "# A-bad"))
        cb = lint(parse_card(root / "cards" / "A" / "A-bad.md"), al.Inventory(root), False)
        t.check(any("blank" in e for e in cb["errors"]), "blank score is an error")
        nodate = txt.replace("5f001d3fbc — 2026-12-06 | one render test", "5f001d3fbc | one render test")
        (root / "cards" / "A" / "A-bad.md").write_text(nodate.replace("# A-3xOsc", "# A-bad"))
        cb = lint(parse_card(root / "cards" / "A" / "A-bad.md"), al.Inventory(root), False)
        t.check(any("no date" in w for w in cb["warnings"]) and not any("no date" in e for e in cb["errors"]),
                "evidence without a date inherits the card header's date (warning)")
        hdr = re.sub(r"date 20\d\d-\d\d-\d\d", "date ?", nodate, count=1)
        (root / "cards" / "A" / "A-bad.md").write_text(hdr.replace("# A-3xOsc", "# A-bad"))
        cb = lint(parse_card(root / "cards" / "A" / "A-bad.md"), al.Inventory(root), False)
        t.check(any("no date" in e for e in cb["errors"]), "evidence without a date and no header date is an error")
        (root / "cards" / "A" / "A-bad.md").unlink()
        ns = argparse.Namespace(root=str(root), cards=[], strict=False, quiet=True)
        t.check(cmd_check(ns) == 0, "check passes on the filled card")
        ns = argparse.Namespace(root=str(root), prev=None, out=None, release="0.1.35")
        t.check(cmd_score(ns) == 0, "score runs")
        sc = json.loads((root / "SCORECARD-0.1.35.json").read_text())
        t.check(sc["items"][0]["impact"] == 9 and sc["domains"]["A"]["dim_means"]["2"] == 9.0, "scorecard numbers")
        t.check("custom shape file" in (root / "GAPS-RANKED.md").read_text(), "gaps ranked")
        # trend against a previous scorecard
        old = root / "old.json"
        sc["items"][0]["dims"]["2"] = 7
        old.write_text(json.dumps(sc))
        ns = argparse.Namespace(root=str(root), prev=str(old), out=None, release="0.1.35")
        cmd_score(ns)
        t.check("D2+2" in (root / "SCORECARD-0.1.35.md").read_text(), "trend vs previous")


def main() -> int:
    if "--selftest" in sys.argv:
        selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    al.add_common_args(ap)
    sub = ap.add_subparsers(dest="cmd")
    n = sub.add_parser("new", help="pre-filled card(s) from the inventory")
    n.add_argument("items", nargs="*", help="inventory IDs or names")
    n.add_argument("--all-domain", help="every item of a domain (e.g. A)")
    n.add_argument("--depth", choices=["deep", "standard", "light"], help="with --all-domain: only this depth")
    n.add_argument("--force", action="store_true", help="overwrite existing cards")
    n.add_argument("--root", default=argparse.SUPPRESS)  # (191d B46: keeps a --root given before the command)
    c = sub.add_parser("check", help="lint cards")
    c.add_argument("cards", nargs="*", help="card files (default: every card under <root>/cards)")
    c.add_argument("--strict", action="store_true", help="fail on '(auto)' scores too")
    c.add_argument("--quiet", action="store_true", help="errors only")
    c.add_argument("--root", default=argparse.SUPPRESS)  # (191d B46: keeps a --root given before the command)
    s = sub.add_parser("score", help="scorecard + ranked gaps from every card")
    s.add_argument("--prev", help="the previous release's SCORECARD-*.json (trend)")
    s.add_argument("--out", help="output folder (default the audit root)")
    s.add_argument("--release", default="0.1.35")
    s.add_argument("--root", default=argparse.SUPPRESS)  # (191d B46: keeps a --root given before the command)
    a = ap.parse_args()
    if a.cmd == "new":
        return cmd_new(a)
    if a.cmd == "check":
        return cmd_check(a)
    if a.cmd == "score":
        return cmd_score(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())
