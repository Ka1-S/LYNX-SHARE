#!/usr/bin/env python3
"""Round 192b: the start of a real-time export and the Export window's opening, this build beside 0.1.35.1, from the files the run wrote.

  python3 exportstartcompare192b.py <folder>

first-sound.txt: "<old|repair> <song>: ... first sound after 12.3, 9.8 ahead, ... ms" (LYNX --exporttwicetest); "ahead": the units were made before, as with the window
open; "playing": the same with the song playing. user.txt: the rows of exportstart192b.py. Right (else exit 1): every export is the same file; the medians of the first
sound (the window open for a while, the same while the song plays, Return at once), of what a user waits after Return, of the window's opening, of the longest wait for an
answer while it is open and of the whole export of big200 are inside 0.1.35.1's own spread; the peak memory is at most 10 % over 0.1.35.1's, also
when the Export window is only opened and closed again, and LYNX's processor time then inside 0.1.35.1's spread."""
import json, re, sys
from collections import defaultdict
from pathlib import Path
from statistics import median

folder, bad = Path(sys.argv[1]), []
first = defaultdict(list)  # (version, song, "" | "ahead" | "playing")
for line in (folder / "first-sound.txt").read_text().splitlines():
    m = re.match(r"(old|repair) (\w+): (.*)first sound after (.*?) ms", line)
    if m and m[1] == "repair" and not m[3].startswith("ok   "):
        bad.append(f"NOT THE SAME FILE: {m[2]}: {m[3][:160]}")
        print(f"FAIL {bad[-1]}")
    if m and ", rendered ahead:" not in m[3]:  # (that one is forced: 0.1.35.1 was not measured so)
        for v in m[4].split(", "):
            number, *how = v.split()
            first[m[1], m[2], how[0] if how else ""].append(float(number))
user = defaultdict(lambda: defaultdict(list))
for line in (folder / "user.txt").read_text(errors="replace").splitlines():
    m = re.match(r"(released|repair)-(\w+)-\d+ (\{.*\})", line)  # (a round)
    if m:
        row = json.loads(m[3])
        if m[1] == "repair" and ("problem" in row or row.get("ends right") is False):
            bad.append(f"{m[2]}, round {row['round']}: {row.get('problem', 'LYNX did not end right with the window open')}")
        for k, v in row.items():
            if isinstance(v, float):
                user[m[2], k][m[1]].append(v)


def judge(what, old, new, unit, limit=max):
    """right: this one's median is inside 0.1.35.1's own spread (no later than its latest)"""
    if not old or not new:
        bad.append(what)
        print(f"MISSING {what}: {len(old)} of 0.1.35.1, {len(new)} of this")
        return
    a, b, most = median(old), median(new), limit(old)
    bad.extend([what] if b > most else [])
    print(f"{'WORSE' if b > most else 'ok   '} {what}: 0.1.35.1 {a:.3f} ({min(old):.3f} to {max(old):.3f}, {len(old)}), this {b:.3f} ({min(new):.3f} to {max(new):.3f}, {len(new)}) {unit}, limit {most:.3f}")


for song in sorted({k[1] for k in first}):
    for how, what in (("ahead", "the Export window open for a while"), ("playing", "the same while the song plays"), ("", "Return at once")):  # (0.1.35.1 does the same for all)
        judge(f"{song}, first sound, {what}", first["old", song, ""], first["repair", song, how], "ms")
for (song, k), v in sorted(user.items()):
    if k in ("it plays after s", "Return at once: it plays after s", "the window opens after s", "longest without an answer, the window open, s", "longest without an answer, the start, s"):
        judge(f"{song}, {k}", v["released"], v["repair"], "s")
    if k.startswith("window only") and k.endswith("processor, s"):  # (the Export window opened and closed, its switch untouched)
        judge(f"{song}, {k}", v["released"], v["repair"], "s")
    if k == "peak memory, MB" or k.startswith("window only") and k.endswith("MB"):  # (the coordinator's limit: 10 %)
        judge(f"{song}, {k}", v["released"], v["repair"], "MB", lambda old: median(old) * 1.1)
whole = defaultdict(list)  # (exportfreeze192b.py --realtime: Return until the export's box is gone, big200)
for line in (folder / "whole.txt").read_text(errors="replace").splitlines() if (folder / "whole.txt").exists() else []:
    m = re.match(r"whole-(released|repair)-\d+ (\{.*\})", line)
    if m and (row := json.loads(m[2])).get("file") and (row.get("real time") or {}).get("on"):
        whole[m[1]].append(float(row["seconds"]))
judge("big200, the whole export", whole["released"], whole["repair"], "s")
print("worse than 0.1.35.1: " + "; ".join(bad) if bad else "nothing worse than 0.1.35.1")
sys.exit(1 if bad else 0)
