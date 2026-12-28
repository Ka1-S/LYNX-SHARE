#!/usr/bin/env python3
"""convheads193c.py <screen.png> <x> <y> <w> <h>: round 193c, Q36 (tests/round/convheads193c.sh).

The Convert window's list is at x, y, w, h (logical = physical px at 100 %); its head is the 22 px strip above it, its first
row the 24 px under its top. In each strip the ink (pixels whose brightness differs from the strip's most common colour by
more than 40) is cut into groups where 15 empty columns or more lie between: the head's groups are "File", "Source" and
"New file", the row's the file's name, its description and its state. Green when the second and third groups start within
1 px of each other in the head and in the row; prints the offsets (head minus row, px)."""
import subprocess
import sys


def load(path):
    data = subprocess.run(["convert", path, "-depth", "8", "ppm:-"], check=True, capture_output=True).stdout
    parts = data.split(b"\n", 3)
    w, h = (int(v) for v in parts[1].split())
    return w, h, parts[3]


def groups(img, x0, x1, y0, y1):
    W, H, d = img
    lum = lambda xx, yy: 0.299 * d[(yy * W + xx) * 3] + 0.587 * d[(yy * W + xx) * 3 + 1] + 0.114 * d[(yy * W + xx) * 3 + 2]
    counts = {}
    for yy in range(y0, y1):
        for xx in range(x0, x1):
            v = round(lum(xx, yy))
            counts[v] = counts.get(v, 0) + 1
    fill = max(counts, key=counts.get)
    ink = [xx for xx in range(x0, x1) if any(abs(lum(xx, yy) - fill) > 40 for yy in range(y0, y1))]
    found = []
    for xx in ink:
        if found and xx - found[-1][1] < 15:
            found[-1][1] = xx
        else:
            found.append([xx, xx])
    return found


def main():
    img = load(sys.argv[1])
    x, y, w, h = (int(round(float(v))) for v in sys.argv[2:6])
    # (2 px in from the edges: the frame round the head and the list is not text)
    head = groups(img, x + 2, x + w - 2, y - 20, y - 2)
    row = groups(img, x + 2, x + w - 2, y + 2, y + 22)
    print(f"head groups (left, right): {head}")
    print(f"first row groups (left, right): {row}")
    if len(head) < 3 or len(row) < 3:
        print("could not tell: fewer than 3 groups of text")
        return 2
    source, new = head[1][0] - row[1][0], head[2][0] - row[2][0]
    print(f"\"Source\" stands {source:+d} px from its column's text, \"New file\" {new:+d} px")
    if abs(source) <= 1 and abs(new) <= 1:
        print("green")
        return 0
    print("RED: the headings are not over their columns")
    return 1


if __name__ == "__main__":
    sys.exit(main())
