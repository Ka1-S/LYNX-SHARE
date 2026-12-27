#!/usr/bin/env python3
"""deadclips193d.py <base folder> <head folder>: the menus of deadclips193d.sh, control by control. Red: a menu that changed on a
control that isn't listed, a listed one that still offers a clip, or none that did before (then the check saw nothing)."""
import pathlib
import re
import sys

LISTED = re.compile(r"Facet EQ - \d (Attack|Release|SC Low)\b")
GONE = {"Edit events in the pattern", "Edit events in new window", "Edit events in piano roll", "Create automation clip",
        "Automate in lane", "Edit automation clip...", "Link to internal controller", "Modulate with"}


def menus(folder):
    found = {}
    for path in sorted(folder.glob("*.menus.tsv")):
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            plugin, page, at, name, entries = (line.split("\t") + [""] * 5)[:5]
            found[(plugin, page, at, name)] = [e for e in entries.split(" | ") if e]
    return found


def main():
    old, new = menus(pathlib.Path(sys.argv[1])), menus(pathlib.Path(sys.argv[2]))
    both = old.keys() & new.keys()
    bad = dead_before = dead_now = 0
    for key in sorted(both):
        a, b = old[key], new[key]
        if LISTED.search(key[3]):
            dead_before += "Create automation clip" in a
            dead_now += "Create automation clip" in b
            print("listed:", " / ".join(key), "| gone:", ", ".join(e for e in a if e not in b), "| kept:", len(b))
            wrong = [e for e in a if e not in b and e not in GONE] + [e for e in b if e not in a]
            if wrong or not any(e.startswith("Link to controller") for e in b):
                bad += 1
                print("  NOT AS PLANNED:", wrong)
        elif a != b:
            bad += 1
            print("CHANGED:", " / ".join(key), "\n  before:", " | ".join(a), "\n  now:   ", " | ".join(b))
    offered = sum("Create automation clip" in m for m in new.values())
    one_side = len(old.keys() ^ new.keys())
    print(f"{len({k[0] for k in both})} plug-ins, {len(both)} controls in both, {sum(bool(old[k]) for k in both)} with a menu, "
          f"{offered} offer a clip now; {one_side} seen on one side only")
    print(f"listed controls that offered a dead clip: {dead_before} before, {dead_now} now; {bad} wrong")
    return 0 if bad == 0 and dead_before > 0 and dead_now == 0 and one_side * 50 < len(both) else 1


sys.exit(main())
