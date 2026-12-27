#!/usr/bin/env python3
"""The sweep's silent controls (tweaksweep193d.sh) against the known ones in silent-knobs.txt: a new one is red, and so is one that
isn't silent any more (its line goes from the list).

silent-knobs.py <silent.tsv> <known.txt> [--write]   Lines: plugin, class, what stays silent. Class "parameter": LYNX has a
parameter for it, the control doesn't report it. Class "value": no parameter behind it (the control's name stands for it).
Class "reported, not automated": an effect's hidden parameter that is reported, though automation doesn't move it.
Presets, undo, A / B and pages are left out. --write makes the known list from this run.
"""
import re
import sys


HEAD = """# LYNX's own plugins: the controls that change something and don't report it as the last tweaked parameter (round 193d).
# Measured WITHOUT menus: the sweep closes every popup menu, so a choice that can only be made in one is not in here, neither as
# silent nor as good. --tweaksrecord193d picks entries in a few menus of several kinds. Pages shown with FL installed: not measured.
# VFX Sequencer's "?" (a random sequence) is left out.
"""


def silent(path):
    found = set()
    for line in open(path, encoding="utf-8", errors="replace"):
        cells = line.rstrip("\n").split("\t")
        if len(cells) < 6 or cells[2] == "page or view":
            continue
        plugin, name, what = cells[0], cells[4].strip(), cells[5]
        if what.startswith("parameter: "):
            found.add((plugin, "parameter", what[11:]))
        elif what.startswith("not moved by automation: "):
            found.add((plugin, "reported, not automated", what[25:]))
        elif what.startswith("no parameter") and name:
            found.add((plugin, "value", re.sub(r"\d+([.,]\d+)?", "#", name)))  # (names that show the value moved)
    return found


def main():
    now = silent(sys.argv[1])
    if "--write" in sys.argv:
        with open(sys.argv[2], "w", encoding="utf-8", newline="\n") as out:
            out.write(HEAD)
            out.writelines("\t".join(item) + "\n" for item in sorted(now))
        print(f"{len(now)} silent controls written")
        return 0
    known = {tuple(line.rstrip("\n").split("\t")) for line in open(sys.argv[2], encoding="utf-8") if not line.startswith("#")}
    for item in sorted(now - known):
        print("NEW silent:", " | ".join(item))
    gone = known - now
    for item in sorted(gone):
        print("no longer silent, take it from the list:", " | ".join(item))
    print(f"{len(now)} silent, {len(known)} known, {len(now - known)} new, {len(gone)} no longer silent")
    return 1 if now != known else 0


sys.exit(main())
