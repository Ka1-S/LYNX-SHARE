#!/usr/bin/env python3
"""textbox193c.py <screen.png> <x> <y> <w> <h> <scale> [left]: round 193c, issue #584 (tests/round/textbox193c.sh).

Where the text of a one-line box sits in its height, from a picture of the screen. The box is the editor's rectangle in
physical pixels; its inside (2 px in) is read: the fill is its most common colour, ink the pixels whose brightness differs
from it by more than 40 % of the largest difference. Per row, the ink pixels; the text's top is the first row with a tenth of the fullest row's ink (a caret is thinner), its
baseline the last row with at least a quarter of the fullest row's ink (descenders are thin), the caps' middle halfway.
Prints: top, baseline, the box's middle and "offset" = the caps' middle minus the box's middle, in logical pixels
(negative: the text sits high). `left`: physical px at the box's left not read (a magnifier icon). Exit 2 when the box
holds no ink."""
import subprocess
import sys


def load(path):
    data = subprocess.run(["convert", path, "-depth", "8", "ppm:-"], check=True, capture_output=True).stdout
    parts = data.split(b"\n", 3)
    w, h = (int(v) for v in parts[1].split())
    return w, h, parts[3]


def main():
    path = sys.argv[1]
    x, y, w, h = (int(round(float(v))) for v in sys.argv[2:6])
    scale = float(sys.argv[6])
    # (several pictures, comma-separated: a pixel is ink only when it is ink in every one; the caret blinks, the text not)
    shots = [load(one) for one in path.split(",")]
    W, H, d = shots[0]
    inset = 2
    left = int(sys.argv[7]) if len(sys.argv) > 7 else 0
    x0, y0, x1, y1 = max(0, x + inset + left), max(0, y + inset), min(W, x + w - inset), min(H, y + h - inset)
    lum = lambda i: 0.299 * d[i] + 0.587 * d[i + 1] + 0.114 * d[i + 2]
    counts = {}
    for yy in range(y0, y1):
        for xx in range(x0, x1):
            i = (yy * W + xx) * 3
            key = (d[i], d[i + 1], d[i + 2])
            counts[key] = counts.get(key, 0) + 1
    if not counts:
        print("no box")
        return 2
    fill = max(counts, key=counts.get)
    fl = 0.299 * fill[0] + 0.587 * fill[1] + 0.114 * fill[2]
    diffs = {}
    top_diff = 0.0
    for yy in range(y0, y1):
        for xx in range(x0, x1):
            i = (yy * W + xx) * 3
            v = min(abs(0.299 * e[i] + 0.587 * e[i + 1] + 0.114 * e[i + 2] - fl) for _, _, e in shots)
            diffs[(xx, yy)] = v
            top_diff = max(top_diff, v)
    if top_diff < 20:
        print("no ink")
        return 2
    rows = [sum(1 for xx in range(x0, x1) if diffs[(xx, yy)] > 0.4 * top_diff) for yy in range(y0, y1)]
    # the box's own outline or a focus ring at the inside's edges is not text: only rows whose ink is not a whole line
    span = x1 - x0
    rows = [0 if r > 0.8 * span else r for r in rows]
    if max(rows) == 0:
        print("no ink")
        return 2
    if len(sys.argv) > 8 and sys.argv[8] == "extent":
        # every ink pixel of the text, the caret left out (the last ink columns when they are a thin run after a gap):
        # its top and bottom rows; a descender cut by the box shows as a smaller height than the same text elsewhere
        cols = [xx for xx in range(x0, x1) if any(diffs[(xx, yy)] > 0.4 * top_diff for yy in range(y0, y1))]
        runs = []
        for xx in cols:
            if runs and xx == runs[-1][1] + 1:
                runs[-1][1] = xx
            else:
                runs.append([xx, xx])
        tall = lambda xx: sum(1 for yy in range(y0, y1) if diffs[(xx, yy)] > 0.4 * top_diff) >= 0.7 * (y1 - y0)
        # thin upright lines (the caret, a focus ring's sides) are not text
        runs = [r for r in runs if not (r[1] - r[0] + 1 <= 2 * scale + 1 and all(tall(xx) for xx in range(r[0], r[1] + 1)))]
        keep = {xx for a, b in runs for xx in range(a, b + 1)}
        ink_in = lambda yy: sum(1 for xx in keep if diffs[(xx, yy)] > 0.4 * top_diff)
        # (a whole row of ink is a focus ring's top or bottom, not text)
        inked = [yy for yy in range(y0, y1) if 0 < ink_in(yy) < 0.8 * span]
        if not inked:
            print("no ink")
            return 2
        t, b = inked[0] - y, inked[-1] - y
        print(f"box {w}x{h} px, ink rows {t} to {b} (px from the box's top), ink height {b - t + 1} px, {h - 1 - b} px below it")
        return 0
    full = max(rows)
    top = next(i for i, r in enumerate(rows) if r >= 0.1 * full)  # (a caret is a pixel or two a row: not the text's top)
    base = max(i for i, r in enumerate(rows) if r >= 0.25 * full)
    if len(sys.argv) > 8 and sys.argv[8] == "first":
        # the text starts with a capital: its first glyph alone gives the capitals' top and baseline (round 193c, run
        # 52381037230: a parenthesis rose above the capitals, lowercase letters and digits pulled the rows' reading)
        cols = [xx for xx in range(x0, x1) if any(diffs[(xx, yy)] > 0.4 * top_diff for yy in range(y0, y1))]
        if cols:
            first = [cols[0]]
            for xx in cols[1:]:
                if xx != first[-1] + 1:
                    break
                first.append(xx)
            inked = [yy - y0 for yy in range(y0, y1) if any(diffs[(xx, yy)] > 0.4 * top_diff for xx in first)]
            if inked:
                top, base = inked[0], inked[-1]
    caps = (top + base + 1) / 2.0 + inset  # from the box's top, physical px
    middle = h / 2.0
    offset = (caps - middle) / scale
    print(f"box {w}x{h} px, text top {top + inset} baseline {base + inset + 1} (px from the box's top), caps middle {caps:.1f}, "
          f"box middle {middle:.1f}, offset {offset:+.2f} logical px")
    return 0


if __name__ == "__main__":
    sys.exit(main())
