#!/usr/bin/env python3
"""Round 192b: the start of a real-time export and the Export window's opening, this build beside 0.1.35.1, from the files the run wrote.

  python3 exportstartcompare192b.py <folder>

first-sound.txt: "<old|repair> <song>: ... first sound after 12.3, 9.8 ahead, ... ms" (LYNX --exporttwicetest); "ahead": the units were made before, as with the window
open. user.txt: the rows of exportstart192b.py. Right (else exit 1), by the medians: the first sound with the units made ahead not later than 0.1.35.1's by more than one
audio block (512 samples at 48 kHz, 10.7 ms: when in a block the start falls is chance), the same for what a user waits after Return plus 30 ms for the measuring, the
window not later open than 0.1.35.1's plus 5 % or 30 ms, and LYNX never longer without an answer while the window is open than 0.1.35.1 plus 100 ms."""
import json, re, sys
from collections import defaultdict
from pathlib import Path
from statistics import median

folder, bad = Path(sys.argv[1]), []
first = defaultdict(list)
for line in (folder / "first-sound.txt").read_text().splitlines():
    m = re.match(r"(old|repair) (\w+): (.*)first sound after (.*?) ms", line)
    if m:
        for v in m[4].split(", "):
            number, *ahead = v.split()
            first[m[1], m[2], bool(ahead)].append(float(number))
user = defaultdict(lambda: defaultdict(list))
for line in (folder / "user.txt").read_text(errors="replace").splitlines():
    m = re.match(r"(released|repair)-(\w+)-\d+ (\{.*\})", line)
    if m:
        for k, v in json.loads(m[3]).items():
            if isinstance(v, float):
                user[m[2], k][m[1]].append(v)


def judge(what, old, new, limit, unit):
    if not old or not new:
        bad.append(what)
        print(f"MISSING {what}: {len(old)} of 0.1.35.1, {len(new)} of this")
        return
    a, b = median(old), median(new)
    wrong = b > limit(a)
    bad.extend([what] if wrong else [])
    print(f"{'WORSE' if wrong else 'ok   '} {what}: 0.1.35.1 {a:.3f} ({min(old):.3f} to {max(old):.3f}, {len(old)}), this {b:.3f} ({min(new):.3f} to {max(new):.3f}, {len(new)}) {unit}, limit {limit(a):.3f}")


for song in sorted({k[1] for k in first}):
    judge(f"{song}, first sound", first["old", song, False], first["repair", song, True], lambda a: a + 10.7, "ms")
    now = first["repair", song, False]
    if now:
        print(f"      {song}, first sound without the units made ahead: {median(now):.1f} ({min(now):.1f} to {max(now):.1f}) ms")
for (song, k), v in sorted(user.items()):
    limit = {"it plays after s": lambda a: a + 0.041, "the window opens after s": lambda a: max(a * 1.05, a + 0.03),
             "longest without an answer, the window open, s": lambda a: a + 0.1}.get(k)
    if limit:
        judge(f"{song}, {k}", v["released"], v["repair"], limit, "s")
print("worse than 0.1.35.1: " + "; ".join(bad) if bad else "nothing worse than 0.1.35.1")
sys.exit(1 if bad else 0)
