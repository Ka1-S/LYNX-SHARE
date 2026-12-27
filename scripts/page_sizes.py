#!/usr/bin/env python3
"""How large each effect's and instrument's page is drawn, in two builds (round 192c).

  page_sizes.py <head.tsv> <base.tsv> [--label TEXT] [--out FILE.tsv]

Both files are reports of `LYNX --windowgate190xq` made on the same screen at the same scale. The head's names each page's own size
and the room on the screen ("# page" lines). A page is drawn at the smaller of the two scales its window gives it. Sorted by how much
the page shrinks; exit 1 when one is drawn more than half a per cent smaller although the base's window fitted on the screen.
"""
import argparse
import sys


def read(path):
    windows, pages = {}, {}
    for line in open(path, encoding="utf-8", errors="replace"):
        cells = line.rstrip("\n").split("\t")
        if cells[0] == "# page" and len(cells) == 8:
            pages[cells[1]] = [int(c) for c in cells[2:]]
        elif not line.startswith("#") and len(cells) > 3 and cells[1].isdigit():
            windows[cells[0]] = (int(cells[1]), int(cells[2]))
    return windows, pages


def main():
    p = argparse.ArgumentParser()
    p.add_argument("head")
    p.add_argument("base")
    p.add_argument("--label", default="")
    p.add_argument("--out")
    a = p.parse_args()
    (new, pages), (old, _) = read(a.head), read(a.base)
    rows, smaller, unfit = [], 0, 0
    for name, (w, h, beside, above, room_w, room_h) in pages.items():
        if name not in new or name not in old or w <= 0 or h <= 0:
            continue
        was, now = (min((s[0] - beside) / w, (s[1] - above) / h) for s in (old[name], new[name]))
        if was <= 0 or now <= 0:
            continue
        fitted = old[name][0] <= room_w and old[name][1] <= room_h
        unfit += not fitted
        verdict = "too large for the screen before" if not fitted else ""
        if fitted and now < was * 0.995:
            verdict, smaller = "FAIL drawn smaller", smaller + 1
        if new[name][0] > room_w or new[name][1] > room_h:
            verdict = (verdict + "; now larger than the screen").lstrip("; ")
        size = lambda s, f: "%dx%d" % s + "\t%dx%d" % (round(w * f), round(h * f))
        rows.append((now / was, "%s\t%s\t%s\t%+.1f %%\t%s" % (name, size(old[name], was), size(new[name], now), 100 * (now / was - 1), verdict), old[name] != new[name]))
    rows.sort(key=lambda r: r[0])
    head = "window\twindow before\tpage before\twindow now\tpage now\tpage\tnote"
    print("== %s: %d pages, %d windows of another size, %d pages drawn smaller where the window had fitted, %d windows did not fit before"
          % (a.label, len(rows), sum(r[2] for r in rows), smaller, unfit))
    text = "\n".join([head] + [r[1] for r in rows if r[2]])
    print(text)
    if a.out:
        open(a.out, "w", encoding="utf-8").write("# %s\n%s\n" % (a.label, text))
    if len(rows) < 100:
        print("FAIL only %d pages compared" % len(rows))
        return 1
    return 1 if smaller else 0


if __name__ == "__main__":
    sys.exit(main())
