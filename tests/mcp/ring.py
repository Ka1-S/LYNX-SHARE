#!/usr/bin/env python3
"""Round 196m: where Settings' search outlined its match (the accent ring around the found row), in a screen picture.

  python3 -I tests/mcp/ring.py <shot.png> <x> <y> <w> <h>  ->  "<x> <y>" (a point inside the row, at its left: the
  switch, in screen coordinates), or exit 1 (no ring). The rectangle (the Settings window) is required: without it,
  exit 2 ("nothing is proven"; round 197d).

Reads the picture through ImageMagick (`convert ... ppm:-`). The ring is the accent colour (#e5383b): two long horizontal
runs (top and bottom edge) over the same columns, 14 to 80 px apart; the widest such ring (the Find box's outline is
narrower).
"""
import subprocess
import sys

ACCENT = (0xE5, 0x38, 0x3B)


def main():
    # round 197d: the window's rectangle is required. Without it (the runners have no xwininfo: the callers passed an
    # empty rectangle) the whole screen was searched and the widest outline anywhere won, so a click proved nothing.
    if len(sys.argv) < 6 or not all(v.lstrip("-").isdigit() for v in sys.argv[2:6]) or int(sys.argv[4]) <= 0 or int(sys.argv[5]) <= 0:
        print("ring.py: no window rectangle (x y w h): nothing is proven", file=sys.stderr)
        return 2
    ox, oy, cw, chh = (int(v) for v in sys.argv[2:6])
    crop = ["-crop", f"{cw}x{chh}+{ox}+{oy}", "+repage"]
    data = subprocess.run(["convert", sys.argv[1], *crop, "ppm:-"], capture_output=True, check=True).stdout
    parts, pos = [], 0
    while len(parts) < 4:  # P6 <w> <h> <max>
        while data[pos:pos + 1].isspace():
            pos += 1
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        parts.append(data[pos:end])
        pos = end
    pos += 1
    w, h = int(parts[1]), int(parts[2])
    px = data[pos:]

    def accent(x, y):  # the outline is the accent drawn partly transparent and smoothed: red, not exactly #e5383b
        i = (y * w + x) * 3
        r, g, b = px[i], px[i + 1], px[i + 2]
        return r >= 150 and g <= 75 and b <= 80 and r - g >= 100

    runs = []  # (y, x0, x1) of runs at least 120 px long
    for y in range(h):
        x = 0
        while x < w:
            if accent(x, y):
                s = x
                while x < w and accent(x, y):
                    x += 1
                if x - s >= 120:
                    runs.append((y, s, x))
            else:
                x += 1
    best = None
    for i, (y0, a0, b0) in enumerate(runs):
        for y1, a1, b1 in runs[i + 1:]:
            if 14 <= y1 - y0 <= 80 and abs(a1 - a0) <= 6 and abs(b1 - b0) <= 6:
                # the sides: accent at the left edge between the two runs
                side = sum(1 for y in range(y0 + 2, y1 - 1) if any(accent(x, y) for x in range(max(0, a0 - 2), a0 + 4)))
                # (the widest ring: the Find box at the bottom has a red outline too, narrower than a settings row)
                if side >= (y1 - y0 - 3) * 0.6 and (best is None or b0 - a0 > best[3] - best[2]):
                    best = (y0, y1, a0, b0)
    if best is None:
        print("no ring", file=sys.stderr)
        return 1
    y0, y1, a0, _ = best
    print(ox + a0 + 14, oy + (y0 + y1) // 2)
    return 0


if __name__ == "__main__":
    sys.exit(main())
