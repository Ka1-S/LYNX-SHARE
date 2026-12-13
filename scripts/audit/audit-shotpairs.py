#!/usr/bin/env python3
"""audit-shotpairs.py: reference | LYNX side-by-side sheets of a card's shots (protocol C §6 / §4.1, round 190wi).

Input: a shots folder (default ``evidence/<D>/<ID>/shots/``) with COMMON §3 names ``<ID>-<view>[@150]-<ref>.png`` and
``<ID>-<view>[@150]-lynx.png``, where <ref> is fl, live, flm or bandlab. Every view gets one pair image (reference left,
LYNX right, a label strip above, both scaled to the same height), and every window gets one sheet per scale (100 / 150)
stacking its pairs. Halves without a partner are listed (a gap of the shot set, not a crash). ``index.md`` lists the
pairs, sizes and the files, ready to cite in dimension 3 / 4 ("shots <files>") and in the HANDOFF's "SHOTS READY".

Usage:
  audit-shotpairs.py C-playlist [C-mixer …]              (shots under evidence/C/<ID>/shots/)
  audit-shotpairs.py --dir some/shots --out some/sheets  (any folder)
  audit-shotpairs.py --selftest
Needs Pillow (present on the audit machine). Output PNGs are kept ≤ 2 MB (COMMON §3) by scaling sheets to ≤ 2400 px wide.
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

TOOL = "audit-shotpairs.py"
NAME = re.compile(r"^(?P<base>.+?)(?P<scale>@\d{2,3})?-(?P<side>fl|live|flm|bandlab|lynx)\.png$", re.I)
MAX_W = 2400


def find_pairs(d: Path) -> tuple[dict, list]:
    groups = defaultdict(dict)
    for p in sorted(d.glob("*.png")):
        m = NAME.match(p.name)
        if not m:
            continue
        groups[(m.group("base"), m.group("scale") or "@100")][m.group("side").lower()] = p
    pairs, orphans = {}, []
    for k, sides in groups.items():
        refs = [s for s in sides if s != "lynx"]
        if "lynx" in sides and refs:
            for r in refs:
                pairs[(k[0], k[1], r)] = (sides[r], sides["lynx"])
        else:
            orphans += [str(p) for p in sides.values()]
    return pairs, orphans


def pair_image(ref: Path, lynx: Path, label: str):
    from PIL import Image, ImageDraw
    a, b = Image.open(ref).convert("RGB"), Image.open(lynx).convert("RGB")
    h = max(a.height, b.height)
    a = a.resize((max(1, a.width * h // a.height), h)) if a.height != h else a
    b = b.resize((max(1, b.width * h // b.height), h)) if b.height != h else b
    strip = 22
    img = Image.new("RGB", (a.width + b.width + 8, h + strip), (21, 22, 26))
    img.paste(a, (0, strip))
    img.paste(b, (a.width + 8, strip))
    dr = ImageDraw.Draw(img)
    dr.text((4, 4), f"{label}: reference ({ref.name})", fill=(236, 238, 242))
    dr.text((a.width + 12, 4), f"LYNX ({lynx.name})", fill=(229, 56, 59))
    return img


def fit(img):
    if img.width > MAX_W:
        img = img.resize((MAX_W, max(1, img.height * MAX_W // img.width)))
    return img


def run_dir(shots: Path, out: Path, title: str) -> dict:
    from PIL import Image
    out.mkdir(parents=True, exist_ok=True)
    pairs, orphans = find_pairs(shots)
    by_scale = defaultdict(list)
    lines = [f"# Shot pairs: {title}", "", f"source `{shots}` — {TOOL} — {al.today()}", "",
             "| view | scale | reference | pair | size |", "|---|---|---|---|---|"]
    for (base, scale, ref), (rp, lp) in sorted(pairs.items()):
        img = fit(pair_image(rp, lp, f"{base} {scale}"))
        q = out / f"{base}{'' if scale == '@100' else scale}-{ref}-pair.png"
        img.save(q, optimize=True)
        by_scale[scale].append(img)
        lines.append(f"| {base} | {scale} | {ref} | `{q.name}` | {img.width}×{img.height} |")
    sheets = []
    for scale, imgs in sorted(by_scale.items()):
        w = max(i.width for i in imgs)
        sheet = Image.new("RGB", (w, sum(i.height + 6 for i in imgs)), (14, 15, 18))
        y = 0
        for i in imgs:
            sheet.paste(i, (0, y))
            y += i.height + 6
        sheet = fit(sheet)
        q = out / f"{title}-sheet{scale}.png"
        sheet.save(q, optimize=True)
        sheets.append(q.name)
    if orphans:
        lines += ["", "Halves without a partner (shot set gaps):"] + [f"- `{o}`" for o in orphans]
    lines += ["", "Sheets: " + ", ".join(f"`{s}`" for s in sheets)]
    (out / "index.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{title}: {len(pairs)} pairs, {len(orphans)} unpaired, sheets {sheets} -> {out / 'index.md'}")
    return {"pairs": len(pairs), "orphans": orphans, "sheets": sheets}


def selftest() -> None:
    with al.SelfTest("audit-shotpairs") as t:
        try:
            from PIL import Image
        except ImportError:
            t.check(False, "Pillow is needed")
            return
        d = t.tmp / "shots"
        d.mkdir()
        for name, size, col in (("C-x-main-fl.png", (120, 80), (200, 40, 40)), ("C-x-main-lynx.png", (100, 60), (40, 40, 200)),
                                ("C-x-main@150-fl.png", (180, 120), (200, 40, 40)), ("C-x-main@150-lynx.png", (150, 90), (40, 40, 200)),
                                ("C-x-menu-live.png", (50, 50), (0, 200, 0)), ("C-x-menu-lynx.png", (50, 50), (0, 0, 0)),
                                ("C-x-only-fl.png", (40, 40), (9, 9, 9))):
            Image.new("RGB", size, col).save(d / name)
        r = run_dir(d, t.tmp / "out", "C-x")
        t.check(r["pairs"] == 3, f"3 pairs ({r['pairs']})")
        t.check(len(r["orphans"]) == 1 and r["orphans"][0].endswith("C-x-only-fl.png"), "the unpaired half listed")
        t.check(set(r["sheets"]) == {"C-x-sheet@100.png", "C-x-sheet@150.png"}, f"one sheet per scale {r['sheets']}")
        im = Image.open(t.tmp / "out/C-x-main-fl-pair.png")
        t.check(im.height == 80 + 22 and im.getpixel((5, 40)) == (200, 40, 40), "reference left at the common height")
        t.check((t.tmp / "out/index.md").read_text().count("| C-x-") == 3, "index rows")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("items", nargs="*")
    ap.add_argument("--dir", help="a shots folder (instead of item IDs)")
    ap.add_argument("--out", help="output folder (default: <shots>/../pairs)")
    al.add_common_args(ap)
    a = ap.parse_args()
    if a.selftest:
        selftest()
    jobs = []
    if a.dir:
        jobs.append((Path(a.dir), Path(a.out) if a.out else Path(a.dir).parent / "pairs", Path(a.dir).parent.name))
    for it in a.items:
        d = al.evidence_dir(it, Path(a.root), create=False) / "shots"
        jobs.append((d, d.parent / "pairs", it))
    if not jobs:
        ap.error("give item IDs or --dir")
    for shots, out, title in jobs:
        if not shots.is_dir():
            print(f"{title}: no shots folder {shots}")
            continue
        run_dir(shots, out, title)


if __name__ == "__main__":
    main()
