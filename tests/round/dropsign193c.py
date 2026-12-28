#!/usr/bin/env python3
"""dropsign193c.py <held.png> <grid x> <header x0> <header x1> <top> <bottom> <row height>: round 193c, issue #593.

Which drop signs a picture taken while a track header is held shows, in the accent colour (229, 56, 59):
    line    a row of the picture whose pixels over the first 400 px of the grid are at least 90 % the accent
    frame   a column inside the headers with an upright run of the accent at least 80 % of a row high
Prints "line N frame M" (how many rows / columns)."""
import subprocess
import sys

ACCENT = (229, 56, 59)


def main():
    path = sys.argv[1]
    gx, hx0, hx1, top, bottom, rh = (int(v) for v in sys.argv[2:8])
    data = subprocess.run(["convert", path, "-depth", "8", "ppm:-"], check=True, capture_output=True).stdout
    parts = data.split(b"\n", 3)
    w, h = (int(v) for v in parts[1].split())
    d = parts[3]
    acc = lambda x, y: 0 <= x < w and 0 <= y < h and all(abs(d[(y * w + x) * 3 + k] - ACCENT[k]) <= 30 for k in range(3))
    lines = sum(1 for y in range(top, bottom) if sum(1 for x in range(gx, gx + 400) if acc(x, y)) >= 360)
    frames = 0
    for x in range(hx0, hx1):
        run = best = 0
        for y in range(top, bottom):
            run = run + 1 if acc(x, y) else 0
            best = max(best, run)
        if best >= rh * 8 // 10:
            frames += 1
    print(f"line {lines} frame {frames}")


if __name__ == "__main__":
    main()
