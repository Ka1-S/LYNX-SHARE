#!/usr/bin/env python3
"""litpin193c.py <off.png> <on.png> <off-again.png> | where <off.png>: round 193c, issue #588 (tests/round/litpin193c.sh).

Finds the two pins by their own colour's stripe (an upright run of exactly that orange, a few pixels wide), then
    bar    3 accent px side by side within the 6 px left of the first pin's stripe when on, not when off
    bold   the first pin's name: ink pixels (against the pin's fill) when on at least 20 % more than when off
Prints the measures and, last, "green" or "RED ..." (exit 0 / 1); exit 2 when the pins are not found."""
import subprocess
import sys

OWN = (240, 160, 48)
ACCENT = (229, 56, 59)


def load(path):
    data = subprocess.run(["convert", path, "-depth", "8", "ppm:-"], check=True, capture_output=True).stdout
    parts = data.split(b"\n", 3)
    w, h = (int(x) for x in parts[1].split())
    return w, h, parts[3]


def px(img, x, y):
    w, h, d = img
    i = (y * w + x) * 3
    return d[i], d[i + 1], d[i + 2]


def near(c, ref, tol):
    return all(abs(a - b) <= tol for a, b in zip(c, ref))


def stripes(img):
    """Upright runs of the pins' own colour: [(x, top, bottom)], one per stripe (its left column)."""
    w, h, _ = img
    columns = {}
    for x in range(w):
        run = best = top = 0
        for y in range(h):
            if near(px(img, x, y), OWN, 6):
                run += 1
                if run > best:
                    best, top = run, y - run + 1
            else:
                run = 0
        if 12 <= best <= 60:
            columns[x] = (top, top + best - 1)
    found = []
    for x in sorted(columns):
        if found and x - found[-1][3] <= 1:
            found[-1][3] = x
            continue
        found.append([x, columns[x][0], columns[x][1], x])
    return [(f[0], f[1], f[2]) for f in found]


def bar(img, stripe):
    x, top, bottom = stripe
    ys = range(top + 3, bottom - 2)
    # a row has the bar when 3 accent pixels side by side lie within the 6 px left of the stripe (the stripe's own
    # edge is smoothed: the pixel next to it is a blend, so the bar may start one px further left; a 1 px outline,
    # as 0.1.35.1 draws round a lit pin, is no bar)
    def row(y):
        run = best = 0
        for dx in range(1, 7):
            run = run + 1 if x - dx >= 0 and near(px(img, x - dx, y), ACCENT, 24) else 0
            best = max(best, run)
        return best >= 3
    return sum(1 for y in ys if row(y)) / max(1, len(ys))


def text_pixels(img, stripe, until):
    """The name's ink: pixels whose brightness differs from the pin's own fill (its most common colour) by more than half
    the largest difference there. Counted against the fill, so the lit and unlit fills and text alphas weigh little; a
    bold face adds about a pixel to every stroke."""
    x, top, bottom = stripe
    area = [px(img, xx, y) for y in range(top + 2, bottom - 1) for xx in range(x + 6, until)]
    if not area:
        return 0
    counts = {}
    for c in area:
        counts[c] = counts.get(c, 0) + 1
    fill = max(counts, key=counts.get)
    lum = lambda c: 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]
    diffs = [abs(lum(c) - lum(fill)) for c in area]
    top_diff = max(diffs)
    return sum(1 for d in diffs if top_diff > 0 and d > top_diff / 2)


def main():
    if sys.argv[1] == "where": # the point to click on the first pin (a little right of its stripe), or nothing
        found = stripes(load(sys.argv[2]))
        if len(found) >= 2:
            x, top, bottom = found[0]
            print(x + 20, (top + bottom) // 2)
        return 0
    off, on, again = (load(p) for p in sys.argv[1:4])
    s_off, s_on = stripes(off), stripes(on)
    print("stripes off:", s_off, " on:", s_on)
    if len(s_off) < 2 or len(s_on) < 2:
        print("could not tell: the two pins' colour stripes are not both there")
        return 2
    # the first pin's stripe (on: the cue may move it right by the bar's 3 px)
    first_off, first_on = s_off[0], s_on[0]
    until_off = s_off[1][0] - 8
    until_on = s_on[1][0] - 8
    bar_on, bar_off = bar(on, first_on), bar(off, first_off)
    t_on, t_off = text_pixels(on, first_on, until_on), text_pixels(off, first_off, until_off)
    lit_changed = sum(1 for y in range(first_on[1], first_on[2]) for x in range(first_on[0], until_on)
                      if px(on, x, y) != px(again, x, y)) > 50
    print(f"bar: {bar_on:.2f} of the stripe's rows have 3 accent px side by side at its left when on, {bar_off:.2f} when off")
    print(f"bold: {t_on} ink pixels when on, {t_off} when off ({t_on / max(1, t_off):.2f}x)")
    print(f"the click changed the pin: {lit_changed}")
    if not lit_changed:
        print("could not tell: the click did not light the pin")
        return 2
    faults = []
    if not (bar_on >= 0.8 and bar_off <= 0.1):
        faults.append("no accent bar")
    if not (t_off > 0 and t_on >= t_off * 1.20):
        faults.append("the name is not bold")
    print("green" if not faults else "RED: " + ", ".join(faults))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
