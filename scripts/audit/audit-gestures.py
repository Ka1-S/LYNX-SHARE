#!/usr/bin/env python3
"""audit-gestures.py: the gesture / function checklist of a window or editor (protocol C §6, round 190wi).

One row per thing the user can do in the item: every key-map action, menu entry, editing tool, LYNX extra and Tools
guide row of ``INVENTORY-SUBROWS.tsv`` plus every ledger row of ``INVENTORY-LEDGER.tsv`` attributed to the item. The
static columns are pre-filled from the source tree; the round fills the last columns by hand.

Pre-filled columns (all are LEADS, COMMON §3: a present / missing claim needs a human read of the cited line):
  exists          yes (found in code: actions, menus, tools) / ledger status (covered, partial, missing, unknown, excluded)
  test            test / check files whose string literals name the action id or the menu text (tests/*, src/*Check*.inc,
                  src/*Shot*.inc, src/engine/*Test.cpp); "-" when none
  key             the default key(s) of the action (key map) or the inline "\\t<key>" caption of a menu entry
  key_source      keymap (action id / shortcutText() / keyText() next to the entry) / inline (a literal "\\t<key>", goes
                  stale after a remap: 190wd C6) / none
  undo            named:<undonames::Action or "text"> when the code within ~40 lines of the entry passes an undo name,
                  auto (History describeChange names it) when it edits the song without a name, "-" when no edit was seen
  hint            yes when the entry has a description (key map) or a hint / tooltip / help text call near it; "-" otherwise
  fl_exact        the ledger status when the row comes from the ledger; "extra" for LYNX extras
  where           the source file:line (or ledger evidence)
Round columns (empty): result_ok (yes/no/partial), feedback (C §5.1 checklist notes), notes.

Outputs: ``evidence/C/<ID>/gestures.tsv`` and ``gestures-summary.json``; ``--card-lines`` prints the summary lines a card
cites (dimension 1 leads, 2 test coverage, 3 key captions, 4 discoverability, 8 hint texts).

Usage:
  audit-gestures.py C-playlist                      one item (repo = this checkout, audit folder = $AUDIT035_ROOT)
  audit-gestures.py --domain C [--top]              every C item (top-tier only with --top)
  audit-gestures.py C-pianoRoll --card-lines
  audit-gestures.py --selftest
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

TOOL = "audit-gestures.py"
FIELDS = ["n", "source", "sub_id", "text", "exists", "test", "key", "key_source", "undo", "hint", "fl_exact", "where",
          "result_ok", "feedback", "notes"]
STRING_RE = re.compile(r'"((?:[^"\\\n]|\\.){2,200})"')
KEYMAP_HELPERS = re.compile(r"shortcutText\s*\(|keyText\s*\(|captionFor\s*\(|keyCaption|KeyMap::|keymap::")
UNDO_NAMED = re.compile(r"undonames::Action::(\w+)|NamedEdit\s*[({]\s*[^,;]*?\"([^\"]+)\"|editSong\s*\([^;]*?\"([^\"]{3,60})\"")
UNDO_EDIT = re.compile(r"editSong\s*\(|NamedEdit|pushUndo|beginEdit|commitEdit")
HINT_RE = re.compile(r"setTooltip\s*\(|setHelpText\s*\(|hint\w*\s*\(|setHint|HintBar|hintText")


class SourceIndex:
    """String literals of the test / check files, and the lines of the source files (loaded on demand)."""

    def __init__(self, repo: Path):
        self.repo = repo
        self._tests = None
        self._files = {}

    def tests(self) -> dict:
        if self._tests is None:
            self._tests = defaultdict(set)
            pats = [("tests", "*"), ("src", "*Check*.inc"), ("src", "*Shot*.inc"), ("src/engine", "*Test.cpp")]
            for d, g in pats:
                for p in sorted((self.repo / d).glob(g)):
                    if not p.is_file() or p.suffix not in (".inc", ".cpp", ".h", ".txt"):
                        continue
                    try:
                        text = p.read_text(encoding="utf-8", errors="replace")
                    except OSError:
                        continue
                    for m in STRING_RE.finditer(text):
                        self._tests[m.group(1)].add(p.name)
        return self._tests

    def lines(self, rel: str) -> list[str]:
        if rel not in self._files:
            p = self.repo / rel
            try:
                self._files[rel] = p.read_text(encoding="utf-8", errors="replace").splitlines()
            except OSError:
                self._files[rel] = []
        return self._files[rel]

    def find_literal(self, rel: str, text: str) -> int:
        """1-based line of the first literal equal to ``text`` (or starting with it followed by a tab escape)."""
        esc = text.replace("\\", "\\\\").replace('"', '\\"')
        needles = ['"' + esc + '"', '"' + esc + "\\t"]
        for i, line in enumerate(self.lines(rel)):
            if any(n in line for n in needles):
                return i + 1
        return 0


def parse_keymap(repo: Path) -> dict:
    """action id → (description, key text) from src/core/KeyMap.cpp's default table."""
    out = {}
    p = repo / "src/core/KeyMap.cpp"
    if not p.exists():
        return out
    for m in re.finditer(r'\{\s*"([a-zA-Z0-9_.]+)",\s*TR_NOOP\s*\("((?:[^"\\]|\\.)*)"\)\s*,\s*Context::\w+\s*,\s*\{([^}]*)\}',
                         p.read_text(encoding="utf-8", errors="replace")):
        keys = ", ".join(re.findall(r"chord\s*\(([^)]*)\)", m.group(3)))
        out[m.group(1)] = (m.group(2), keys)
    return out


def tests_naming(idx: SourceIndex, *needles: str) -> str:
    t = idx.tests()
    hits = set()
    for n in needles:
        if n and len(n) >= 3:
            hits |= t.get(n, set())
    return ", ".join(sorted(hits)[:4]) + (f" (+{len(hits) - 4})" if len(hits) > 4 else "") if hits else "-"


def window_scan(lines: list[str], line_no: int, span: int = 40) -> str:
    if not line_no:
        return ""
    return "\n".join(lines[max(0, line_no - 3):line_no + span])


def build_rows(item_id: str, inv: al.Inventory, idx: SourceIndex, keymap: dict) -> list[dict]:
    rows = []
    for s in inv.subrows(item_id):
        typ, sid, text, where, keys = s["type"], s["sub_id"], s["text"], s.get("where", ""), s.get("keys", "")
        r = {"source": typ, "sub_id": sid, "text": text, "exists": "yes", "key": keys, "key_source": "none", "undo": "-",
             "hint": "-", "fl_exact": "", "where": where, "result_ok": "", "feedback": "", "notes": ""}
        if typ == "action":
            desc, kk = keymap.get(sid, (text, keys))
            r["key"] = keys or kk
            r["key_source"] = "keymap" if r["key"] else "none (assignable)"
            r["hint"] = "yes" if desc else "-"
            r["test"] = tests_naming(idx, sid, text)
            r["where"] = "src/core/KeyMap.cpp"
        elif typ == "menu":
            rel = where if where.startswith("src/") else f"src/ui/{sid}"
            ln = idx.find_literal(rel, text)
            lines = idx.lines(rel)
            r["where"] = f"{rel}:{ln}" if ln else rel
            if ln:
                line = lines[ln - 1]
                m = re.search(r'\\t([^"\\]+)"', line)
                if m:
                    r["key"], r["key_source"] = m.group(1), "inline"
                elif KEYMAP_HELPERS.search(line) or KEYMAP_HELPERS.search("\n".join(lines[max(0, ln - 2):ln + 1])):
                    r["key_source"] = "keymap"
                body = window_scan(lines, ln)
                nm = UNDO_NAMED.search(body)
                if nm:
                    r["undo"] = "named:" + next(g for g in nm.groups() if g)
                elif UNDO_EDIT.search(body):
                    r["undo"] = "auto"
                if HINT_RE.search(window_scan(lines, ln, 8)):
                    r["hint"] = "yes"
            else:
                r["exists"] = "yes (text not found as a literal: built at run time?)"
            r["test"] = tests_naming(idx, text)
        elif typ == "lynx-extra":
            r["fl_exact"] = "extra"
            r["test"] = tests_naming(idx, sid, text)
        else:  # edit-tool, toolsguide, settings-page, controller-profile
            r["test"] = tests_naming(idx, sid, text)
        rows.append(r)
    for l in inv.ledger(item_id):
        st = l.get("status", "")
        ev = l.get("evidence", "")
        ids = re.findall(r"\(([a-zA-Z0-9_]+\.[a-zA-Z0-9_.]+)\)|'([a-zA-Z0-9_]+\.[a-zA-Z0-9_.]+)'", ev)
        aid = next((a or b for a, b in ids), "")
        key = keymap.get(aid, ("", ""))[1] if aid else ""
        rows.append({"source": f"ledger v{l.get('value', '')}", "sub_id": l.get("key", ""), "text": l.get("item", ""),
                     "exists": st, "test": tests_naming(idx, aid) if aid else "-", "key": key,
                     "key_source": "keymap" if key else "none", "undo": "-", "hint": "-", "fl_exact": st,
                     "where": ev[:160], "result_ok": "", "feedback": "", "notes": ""})
    for i, r in enumerate(rows, 1):
        r["n"] = i
    return rows


def summarise(item_id: str, rows: list[dict]) -> dict:
    code = [r for r in rows if not r["source"].startswith("ledger")]
    led = [r for r in rows if r["source"].startswith("ledger")]
    menus = [r for r in code if r["source"] == "menu"]
    with_key = [r for r in code if r["key_source"] in ("keymap", "inline")]
    led_st = Counter(r["exists"] for r in led)
    v3 = [r for r in led if r["source"][8:].isdigit() and int(r["source"][8:]) >= 3]
    v3c = Counter(r["exists"] for r in v3)

    def pct(a, b):
        return round(100.0 * a / b, 1) if b else None

    def ledger_score(c):
        n = c["covered"] + c["partial"] + c["missing"] + c["unknown"]
        return pct(c["covered"] + 0.5 * c["partial"], n)

    return {
        "item": item_id, "rows": len(rows), "code_rows": len(code), "by_source": dict(Counter(r["source"] for r in code)),
        "with_test": len([r for r in code if r["test"] != "-"]), "with_test_pct": pct(len([r for r in code if r["test"] != "-"]), len(code)),
        "keyed": len(with_key), "inline_captions": len([r for r in code if r["key_source"] == "inline"]),
        "keymap_captions": len([r for r in code if r["key_source"] == "keymap"]),
        "menu_undo_named": len([r for r in menus if r["undo"].startswith("named")]),
        "menu_undo_auto": len([r for r in menus if r["undo"] == "auto"]),
        "menu_text_not_found": len([r for r in menus if r["exists"] != "yes"]),
        "hint_yes": len([r for r in code if r["hint"] == "yes"]),
        "ledger_rows": len(led), "ledger_status": dict(led_st), "ledger_score_pct": ledger_score(led_st),
        "ledger_v3_rows": len(v3), "ledger_v3_score_pct": ledger_score(v3c),
        "filled_result_ok": len([r for r in rows if r["result_ok"]]),
    }


def card_lines(s: dict, build: str, date: str) -> list[str]:
    args = s["item"]
    ev = lambda m, v, u: al.evidence_line(al.evidence(m, v, u, TOOL, args, build=build, date=date))  # noqa: E731
    out = [
        f"dim 1 (lead): {ev('ledger score', s['ledger_score_pct'], '% of ' + str(s['ledger_rows']) + ' rows')}; "
        f"v>=3 {s['ledger_v3_score_pct']} % of {s['ledger_v3_rows']}",
        f"dim 2 (lead): {ev('gesture rows with a test / check naming them', s['with_test_pct'], '% of ' + str(s['code_rows']))}",
        f"dim 3 (lead): {ev('inline key captions (stale after remap)', s['inline_captions'], 'rows')}; key-map captions {s['keymap_captions']}",
        f"dim 4 (lead): {ev('rows reachable by a key', s['keyed'], 'of ' + str(s['code_rows']))}",
        f"dim 8 (lead): {ev('rows with a description / hint', s['hint_yes'], 'of ' + str(s['code_rows']))}",
        f"J undo (lead): menu entries with a named undo {s['menu_undo_named']}, auto-named {s['menu_undo_auto']}",
    ]
    return out


def run_item(item_id, inv, idx, keymap, root: Path, print_lines: bool) -> dict:
    rows = build_rows(item_id, inv, idx, keymap)
    d = al.evidence_dir(item_id, root)
    al.write_tsv(d / "gestures.tsv", rows, FIELDS)
    s = summarise(item_id, rows)
    s["build"], s["date"], s["tool"] = al.git_build(idx.repo), al.today(), TOOL
    al.write_json(d / "gestures-summary.json", s)
    print(f"{item_id}: {s['rows']} rows ({s['code_rows']} code, {s['ledger_rows']} ledger) -> {d / 'gestures.tsv'}")
    if print_lines:
        for l in card_lines(s, s["build"], s["date"]):
            print("  " + l)
    return s


def selftest() -> None:
    with al.SelfTest("audit-gestures") as t:
        repo, root = t.tmp / "repo", t.tmp / "audit"
        (repo / "src/core").mkdir(parents=True)
        (repo / "src/ui").mkdir(parents=True)
        (repo / "tests").mkdir()
        root.mkdir()
        (repo / "src/core/KeyMap.cpp").write_text(
            '        { "pl.zoomIn", TR_NOOP ("Zoom in"), Context::playlist, { chord (pageUp) } },\n'
            '        { "pl.cut", TR_NOOP ("Cut"), Context::playlist, { chord (\'x\', ctrl) } },\n')
        (repo / "src/ui/Pl.cpp").write_text(
            'm.addItem (1, tr ("Delete clip") + "\\tDel");\n'
            'm.addItem (2, tr ("Split") + shortcutText ("pl.split"));\n'
            'm.addItem (3, tr ("Rename"));\n'
            'engine.editSong ([] (Song& s) {}, "Rename clip");\n')
        (repo / "tests/PlTests.inc").write_text('TEST (x) { check (find ("pl.zoomIn")); press ("Delete clip"); }\n')
        al.write_tsv(root / "INVENTORY.tsv", [{"id": "C-pl", "domain": "C", "name": "Pl"}], ["id", "domain", "name"])
        sub = [{"parent": "C-pl", "type": "action", "sub_id": "pl.zoomIn", "text": "Zoom in", "where": "playlist", "keys": "pageUp"},
               {"parent": "C-pl", "type": "action", "sub_id": "pl.cut", "text": "Cut", "where": "playlist", "keys": ""},
               {"parent": "C-pl", "type": "menu", "sub_id": "Pl.cpp", "text": "Delete clip", "where": "src/ui/Pl.cpp", "keys": ""},
               {"parent": "C-pl", "type": "menu", "sub_id": "Pl.cpp", "text": "Split", "where": "src/ui/Pl.cpp", "keys": ""},
               {"parent": "C-pl", "type": "menu", "sub_id": "Pl.cpp", "text": "Rename", "where": "src/ui/Pl.cpp", "keys": ""},
               {"parent": "C-pl", "type": "lynx-extra", "sub_id": "x1", "text": "Extra", "where": "", "keys": ""}]
        al.write_tsv(root / "INVENTORY-SUBROWS.tsv", sub, ["parent", "type", "sub_id", "text", "where", "keys"])
        led = [{"key": "k1", "group": "FL", "area": "FL Playlist", "value": "4", "status": "covered", "item": "Cut",
                "evidence": "src/core/KeyMap.cpp (pl.cut)", "inventory_id": "C-pl"},
               {"key": "k2", "group": "FL", "area": "FL Playlist", "value": "2", "status": "partial", "item": "Y", "evidence": "", "inventory_id": "C-pl"},
               {"key": "k3", "group": "FL", "area": "FL Playlist", "value": "3", "status": "missing", "item": "Z", "evidence": "", "inventory_id": "C-pl"}]
        al.write_tsv(root / "INVENTORY-LEDGER.tsv", led, ["key", "group", "area", "value", "status", "item", "evidence", "inventory_id"])
        os.environ["AUDIT_BUILD"] = "selftest"
        inv = al.Inventory(root)
        s = run_item("C-pl", inv, SourceIndex(repo), parse_keymap(repo), root, True)
        rows = {(r["source"], r["text"]): r for r in al.read_tsv(root / "evidence/C/C-pl/gestures.tsv")}
        t.check(len(rows) == 9, f"9 rows ({len(rows)})")
        t.check(rows[("menu", "Delete clip")]["key_source"] == "inline" and rows[("menu", "Delete clip")]["key"] == "Del", "inline caption")
        t.check(rows[("menu", "Split")]["key_source"] == "keymap", "key-map caption via shortcutText")
        t.check(rows[("menu", "Rename")]["undo"].startswith("named:Rename clip"), f"named undo ({rows[('menu', 'Rename')]['undo']})")
        t.check(rows[("action", "Zoom in")]["test"] == "PlTests.inc", "test naming the action id")
        t.check(rows[("action", "Cut")]["key"] == "'x', ctrl", "default key from the key map")
        t.check(rows[("ledger v4", "Cut")]["key_source"] == "keymap", "ledger row keyed via its action id")
        t.check(s["ledger_score_pct"] == 50.0 and s["ledger_v3_score_pct"] == 50.0, f"ledger score {s['ledger_score_pct']} / v3 {s['ledger_v3_score_pct']}")
        t.check(s["inline_captions"] == 1 and s["with_test"] == 2, f"summary counts {s['inline_captions']} {s['with_test']}")
        t.check((root / "evidence/C/C-pl/gestures-summary.json").exists(), "summary json written")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("items", nargs="*", help="inventory IDs (e.g. C-playlist)")
    ap.add_argument("--domain", help="every item of a domain (C, K…)")
    ap.add_argument("--top", action="store_true", help="with --domain: top-tier items only")
    ap.add_argument("--repo", default=str(al.REPO), help="LYNX checkout to scan (default: this one)")
    ap.add_argument("--card-lines", action="store_true", help="print the card evidence lines")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    root = Path(a.root)
    inv = al.Inventory(root)
    items = list(a.items)
    if a.domain:
        items += [r["id"] for r in inv.by_domain(a.domain) if not a.top or r["tier"] == "top"]
    if not items:
        ap.error("give item IDs or --domain")
    repo = Path(a.repo)
    idx, keymap = SourceIndex(repo), parse_keymap(repo)
    for it in items:
        if it not in inv.items:
            print(f"{it}: not in the inventory", file=sys.stderr)
            continue
        run_item(it, inv, idx, keymap, root, a.card_lines)


if __name__ == "__main__":
    main()
