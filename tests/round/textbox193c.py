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
    W, H, d = load(path)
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
            v = abs(lum((yy * W + xx) * 3) - fl)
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
    full = max(rows)
    top = next(i for i, r in enumerate(rows) if r >= 0.1 * full)  # (a caret is a pixel or two a row: not the text's top)
    base = max(i for i, r in enumerate(rows) if r >= 0.25 * full)
    caps = (top + base + 1) / 2.0 + inset  # from the box's top, physical px
    middle = h / 2.0
    offset = (caps - middle) / scale
    print(f"box {w}x{h} px, text top {top + inset} baseline {base + inset + 1} (px from the box's top), caps middle {caps:.1f}, "
          f"box middle {middle:.1f}, offset {offset:+.2f} logical px")
    return 0


if __name__ == "__main__":
    sys.exit(main())
