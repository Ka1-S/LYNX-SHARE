#!/usr/bin/env python3
"""freesec193c.py (tests/round/freesec193c.sh, round 193c, Q11).

freesec193c.py <screen.png> <x> <y> <w> <h>: the Sections lane is at x, y, w, h; prints the right edge (screen x) of the
second block on its middle row (runs that are not the lane's own colour, at least 7 px wide), or -1.
freesec193c.py verdict <dir> <from> <to> <who>: reads saved.lynx, saved-alt.lynx and saved-plain.lynx in <dir>:
  made     a section exactly over the time selection [from, to)
  free     after the Alt+drag of its end: the end later than before and off the bar lines
  snapped  after the plain drag: the end later and on a bar line
exit 0 green, 1 red, 2 could not tell."""
import json
import os
import subprocess
import sys

BAR = 4 * 960


def edge(path, x, y, w, h):
    data = subprocess.run(["convert", path, "-depth", "8", "ppm:-"], check=True, capture_output=True).stdout.split(b"\n", 3)
    W = int(data[1].split()[0])
    px = data[3]
    row = y + h // 2
    cols = [tuple(px[(row * W + xx) * 3:(row * W + xx) * 3 + 3]) for xx in range(x, x + w)]
    bg = max(set(cols), key=cols.count)
    runs = []
    for i, c in enumerate(cols):
        if max(abs(a - b) for a, b in zip(c, bg)) > 24:
            if runs and i == runs[-1][1] + 1:
                runs[-1][1] = i
            else:
                runs.append([i, i])
    runs = [r for r in runs if r[1] - r[0] >= 6]
    return x + runs[1][1] if len(runs) >= 2 else -1


def sections(d, name):
    try:
        song = json.load(open(os.path.join(d, name)))
    except Exception:
        return None
    return (song.get("arrangements") or [{}])[0].get("sections") or song.get("sections") or []


def verdict(d, a, b, who):
    made = sections(d, "saved.lynx")
    if made is None:
        print(f"{who}: the saved copy could not be read")
        return 2
    print(f"{who}: sections {made}; the selection {a} to {b}")
    ok = any(s[0] == a and s[0] + s[1] == b for s in made)
    print(f"{who}: made {'ok' if ok else 'RED'} (a section exactly over the selection, which starts {a - 2 * BAR - 960} ticks after bar 3 beat 2)")
    if not ok:
        return 1
    alt, plain = sections(d, "saved-alt.lynx"), sections(d, "saved-plain.lynx")
    if alt is None or plain is None:
        print(f"{who}: free / snapped could not tell (no saved copy after the drags)")
        return 2
    end = lambda lst: next((s[0] + s[1] for s in lst if s[0] == a), None)
    e1, e2 = end(alt), end(plain)
    free = e1 is not None and e1 > b and e1 % BAR != 0
    snapped = e2 is not None and e2 > b and e2 % BAR == 0
    print(f"{who}: free {'ok' if free else 'RED'} (Alt+drag of its end: {e1}, off the bar lines)")
    print(f"{who}: snapped {'ok' if snapped else 'RED'} (a plain drag of its end: {e2}, on a bar line)")
    return 0 if free and snapped else 1


if __name__ == "__main__":
    if sys.argv[1] == "verdict":
        sys.exit(verdict(sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5]))
    print(edge(sys.argv[1], *(int(v) for v in sys.argv[2:6])))
