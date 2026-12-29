#!/usr/bin/env python3
"""growmoves192c.py <0.1.35.1's "move:" lines> < this build's: is a window moved more often here than there, when it is opened again at an edge of the screen?
Both edges count together, one kind of move at a time: a race moves a window now and then in every build, so one opening more or less says nothing. Red: more than
twice as often as in 0.1.35.1 and more than two times more; and a jump to another place ("to x y") or another size that 0.1.35.1 never showed, at once."""
import re, sys
from collections import Counter


def moves(lines):
    return Counter(re.sub(r"^move: \w+ edge, ", "", line.strip()) for line in lines if line.startswith("move:"))


old, now, red = moves(open(sys.argv[1])), moves(sys.stdin), False
for kind in sorted((old | now).keys() - {"none"}):
    ours, theirs = now[kind], old[kind]
    bad = ours > theirs + 2 and ours > 2 * theirs or not theirs and ours and (kind.startswith("to ") or kind == "another size")
    print(f"{'FAIL' if bad else 'ok  '} {kind}: {ours} of {now.total()} here, {theirs} of {old.total()} in 0.1.35.1")
    red = red or bad
if now.total() != old.total():
    print(f"FAIL {now.total()} openings here, {old.total()} in 0.1.35.1: not the same steps"); red = True
sys.exit(1 if red else 0)
