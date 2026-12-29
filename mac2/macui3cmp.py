#!/usr/bin/env python3
# macui3cmp.py <out>: #322's Mac rows from macui3.sh's pictures (0.1.35.1 against this build, per width and layout), so the
# rows can be judged again from a run's own stored files. Exit 1 when a row fails.
#
# Where a strip shows (0.1.35.1 cuts the idle hint), the rows are:
#  - hint: this build's OCR has the whole idle hint ("Point at anything for help" ... "play/stop");
#  - toolbar: right of the hint column (x 150..w, y 53..128) this build differs from 0.1.35.1 in 0 px. (The hint column
#    itself is left out of this row: the hint leaves it for the strip, and so does Simple's Search button. 192d, run
#    52442838199: an earlier box from x 40 took in that empty place and printed FAIL on a layout that was right.)
#  - hint column: in x 3..150, y 53..128 a pixel that differs from 0.1.35.1 must be this build's plain toolbar band (its
#    row's colour at x 6): the column may only lose things (the hint, Simple's search icon), never gain or move them;
#  - Search: the strip's last item ends at its right end (within 30 px of the window's right edge, apart from the
#    hint's text by at least 40 px), and the OCR reads "Search" after the hint's "play/stop".
# Where 0.1.35.1 shows the hint whole (no strip), the window's top (y 25..200) differs in 0 px.
import json
import re
import sys
from pathlib import Path

from PIL import Image, ImageChops

out = Path(sys.argv[1])
failed = []


def row(name, ok, text):
    print(f"RESULT {name}: {text} -> {'ok' if ok else 'FAIL'}")
    if not ok:
        failed.append(name)


def picture(p):
    return Image.open(p).convert("RGB")


def differ(a, b, box):
    d = ImageChops.difference(a.crop(box), b.crop(box)).convert("L").point(lambda v: 255 if v > 40 else 0)
    return sum(1 for v in d.getdata() if v), d.getbbox()


dist = lambda p, q: sum(abs(i - j) for i, j in zip(p, q))
norm = lambda t: re.sub(r"[^a-z]", "", t.lower())
whole = lambda t: "pointatanythingforhelp" in norm(t) and "playstop" in norm(t)  # (the idle hint, its first words and its last)


def strip_items(b, w):
    # the strip's runs of content (y 154..184, between the banner and the panels), gaps of up to 14 px joined
    cols = []
    for x in range(w - 3):
        cols.append(any(dist(b.getpixel((x, y)), b.getpixel((2, y))) > 60 for y in range(154, 184)))
    items, start, end, gap = [], None, None, 0
    for x, hit in enumerate(cols + [False] * 20):
        if hit:
            start = x if start is None else start
            end, gap = x, 0
        elif start is not None:
            gap += 1
            if gap > 14:
                items.append((start, end))
                start, gap = None, 0
    return items


def column_only_loses(a, b):
    changed, gained = 0, []
    for y in range(53, 128):
        band = b.getpixel((6, y))
        for x in range(3, 150):
            pa, pb = a.getpixel((x, y)), b.getpixel((x, y))
            if dist(pa, pb) > 40:
                changed += 1
                if dist(pb, band) > 40:
                    gained.append((x, y))
    return changed, gained


# the passing hint (a plug-in scan, a resize by the real mouse at 1440, later): no strip
for pic in ("1-scan", "2-resized", "3-later"):
    pa, pb = out / f"0.1.35.1-passing/{pic}.png", out / f"this-build-passing/{pic}.png"
    if not (pa.exists() and pb.exists()):
        row(f"passing {pic}", False, "picture missing")
        continue
    n, _ = differ(picture(pa), picture(pb), (0, 145, 1440, 200))
    row(f"passing {pic}", n <= 200, f"under the banner {n} px differ from 0.1.35.1 ({'no strip' if n <= 200 else 'STRIP'})")

for w in (820, 1024, 1100, 1280, 1440):
    for style in ("pattern", "simple"):
        name = f"{style} {w}"
        try:
            ja = json.load(open(out / f"0.1.35.1-{w}" / f"{style}.json"))
            jb = json.load(open(out / f"this-build-{w}" / f"{style}.json"))
            a = picture(out / f"0.1.35.1-{w}" / f"{style}-full.png")
            b = picture(out / f"this-build-{w}" / f"{style}-full.png")
        except Exception as e:
            row(name, False, f"not read ({e})")
            continue
        st, _ = differ(a, b, (0, 145, w, 200))  # (192d) under the banner: a strip there in this build only
        print(f"STRIP {name}: {'yes' if st > 200 else 'no'} ({st} px differ under the banner)")
        wa, wb = whole(ja["ocr"]), whole(jb["ocr"])
        if wa:
            m, where = differ(a, b, (0, 25, w, 200))
            row(name, wb and m == 0, f"0.1.35.1's hint whole; this build's whole: {wb}; the top differs in {m} px {where or ''}")
            continue
        row(f"{name} hint", wb and st > 200, f"0.1.35.1's hint cut; this build's whole in a strip: {wb and st > 200}")
        n, where = differ(a, b, (150, 53, w, 128))
        row(f"{name} toolbar", n == 0, f"right of the hint column {n} px differ {where or ''}")
        changed, gained = column_only_loses(a, b)
        row(f"{name} hint column", not gained, f"{changed} px changed, {len(gained)} of them new content {gained[:4]}")
        items = strip_items(b, w)
        last = items[-1] if items else None
        apart = len(items) >= 2 and last[0] - items[-2][1] >= 40
        reads = re.search(r"playstop.{0,12}search", norm(jb["ocr"])) is not None
        row(f"{name} Search", last is not None and last[1] >= w - 30 and apart and reads,
            f"the strip's items {items}; the last ends {w - 1 - last[1] if last else '-'} px from the right edge; "
            f"apart from the hint: {apart}; OCR reads Search after play/stop: {reads}")

print()
print("macui3cmp=" + ("OK" if not failed else "FAIL " + ", ".join(failed)))
sys.exit(1 if failed else 0)
