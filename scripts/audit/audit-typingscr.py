#!/usr/bin/env python3
"""audit-typingscr.py (round 190wy, audit 0.1.35 W6 lane F): FL Studio's typing-keyboard layouts vs LYNX's built-in copy.

FL 2026 ships its "Typing to piano" layouts as .scr text files (System/Config/Typing to piano/**/*.scr): one line per
key in US scan-code order 0x02..0x35 (number row, Backspace, Tab, Q row, Enter, Ctrl/Caps, A row, `, Shift, \\, Z row),
each line a MIDI number, a note name (C5 = 60, sharps with #), a chord "G5,A#5,D6", LOCK (no note, no shortcut) or FREE
(no note, the key stays a shortcut). LYNX writes FL's files as data in src/core/KeyMap.cpp (typingLayouts[], one token per
key of "1234567890-=QWERTYUIOP[]ASDFGHJKL;'`\\ZXCVBNM,./": notes, "a,b,c" chords, "-" LOCK, "~" FREE).

This script reads both independently (its own .scr parser, not LYNX's) and reports, per FL file, whether LYNX has a
layout of that name and how many of the 47 printable keys differ (notes / LOCK / FREE). Read-only on FL's install.

usage: audit-typingscr.py compare --fl "<FL>/System/Config/Typing to piano" --keymap src/core/KeyMap.cpp [--json out.json]
       audit-typingscr.py --selftest
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys

KEYS = "1234567890-=QWERTYUIOP[]ASDFGHJKL;'`\\ZXCVBNM,./"
# scan codes 0x02..0x35 (52 lines) -> the printable key of LYNX's order, None = a FREE-in-every-file key
LINES = list("1234567890-=") + [None, None] + list("QWERTYUIOP[]") + [None, None] + list("ASDFGHJKL;'") + ["`", None, "\\"] + list("ZXCVBNM,./")
NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def note_of(tok: str):
    tok = tok.strip()
    if re.fullmatch(r"-?\d+", tok):
        return int(tok)
    m = re.fullmatch(r"([A-Ga-g])(#|b)?(-?\d)", tok)
    if not m:
        return None
    n = NAMES[m.group(1).upper()] + (1 if m.group(2) == "#" else -1 if m.group(2) == "b" else 0)
    return n + 12 * int(m.group(3))  # C5 = 60


def parse_scr(text: str):
    """-> {key: ('notes', [..]) | ('lock',) | ('free',)} for the 47 printable keys (missing lines = FREE, as FL)."""
    out = {k: ("free",) for k in KEYS}
    lines = text.replace("\r", "").split("\n")
    for i, raw in enumerate(lines[: len(LINES)]):
        key = LINES[i]
        if key is None:
            continue
        t = raw.strip()
        if not t or t.upper() == "FREE":
            out[key] = ("free",)
        elif t.upper() == "LOCK":
            out[key] = ("lock",)
        else:
            notes = [note_of(x) for x in t.split(",")]
            if any(n is None for n in notes):
                out[key] = ("bad", t)
            else:
                out[key] = ("notes", notes)
    return out


def parse_keymap(cpp: str):
    """LYNX's typingLayouts[] table -> {name: {key: (...)}}."""
    start = cpp.find("const TypingLayout typingLayouts[]")
    end = cpp.find("};", start)
    table = {}
    for name, keys in re.findall(r'\{\s*"([^"]+)",\s*"([^"]*)"\s*\}', cpp[start:end]):
        toks = keys.split()
        d = {}
        for i, k in enumerate(KEYS):
            t = toks[i] if i < len(toks) else "~"
            d[k] = ("lock",) if t == "-" else ("free",) if t == "~" else ("notes", [int(x) for x in t.split(",")])
        table[name] = (d, len(toks))
    return table


def compare(fl_dir: str, keymap: str):
    lynx = parse_keymap(open(keymap, encoding="utf-8").read())
    rows = []
    for root, _dirs, files in os.walk(fl_dir):
        for f in sorted(files):
            if not f.lower().endswith(".scr"):
                continue
            name = f[:-4]
            fl = parse_scr(open(os.path.join(root, f), encoding="latin-1").read())
            entry = {"file": os.path.relpath(os.path.join(root, f), fl_dir), "name": name}
            if name not in lynx:
                entry.update(status="no LYNX layout of this name", diff=None)
            else:
                ly, ntok = lynx[name]
                diffs = [{"key": k, "fl": fl[k], "lynx": ly[k]} for k in KEYS if fl[k] != ly[k]]
                entry.update(status="identical" if not diffs else "differs", diff=len(diffs), tokens=ntok, first=diffs[:6])
            rows.append(entry)
    extra = sorted(set(lynx) - {r["name"] for r in rows})
    keys_total = sum(len(KEYS) for r in rows if r["diff"] is not None)
    keys_same = sum(len(KEYS) - r["diff"] for r in rows if r["diff"] is not None)
    return {"fl_files": len(rows), "identical": sum(1 for r in rows if r["status"] == "identical"),
            "missing_in_lynx": [r["name"] for r in rows if r["diff"] is None],
            "keys_compared": keys_total, "keys_identical": keys_same,
            "lynx_layouts_not_in_fl_files": extra, "rows": rows}


def selftest():
    assert note_of("C5") == 60 and note_of("A#5") == 70 and note_of("61") == 61 and note_of("Bb4") == 58
    text = "\n".join(["LOCK", "61"] + ["FREE"] * 50)
    p = parse_scr(text)
    assert p["1"] == ("lock",) and p["2"] == ("notes", [61]) and p["Q"] == ("free",)
    cpp = 'const TypingLayout typingLayouts[] = {\n { "X", "- 61 ' + " ".join(["~"] * 45) + '" },\n};'
    t = parse_keymap(cpp)
    assert t["X"][0]["1"] == ("lock",) and t["X"][0]["2"] == ("notes", [61])
    assert len(LINES) == 52 and sum(1 for x in LINES if x) == 47
    print("selftest ok")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["compare"])
    ap.add_argument("--fl")
    ap.add_argument("--keymap")
    ap.add_argument("--json")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        selftest()
        return 0
    if a.cmd != "compare" or not a.fl or not a.keymap:
        ap.print_help()
        return 2
    r = compare(a.fl, a.keymap)
    print(f"FL files {r['fl_files']}, identical {r['identical']}, missing in LYNX {len(r['missing_in_lynx'])}, "
          f"keys {r['keys_identical']}/{r['keys_compared']} identical")
    for row in r["rows"]:
        if row["status"] != "identical":
            print(" ", row["name"], "->", row["status"], row.get("diff"), row.get("first", "")[:2] if row.get("first") else "")
    if a.json:
        json.dump(r, open(a.json, "w"), indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
