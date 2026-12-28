#!/usr/bin/env python3
"""Compare the per-window regression gate's reports (round 190xq; scripts/window-gate.sh, LYNX --windowgate190xq).

  window_gate.py <out.md> --head h1.tsv [h2.tsv] --base b1.tsv [b2.tsv] [--label 100%]

Each .tsv is one run of `LYNX --windowgate190xq`: one row per window (size, first / second open in ms and message-thread
instructions, the first frame's paint instructions, a hash of its pixels). Two runs per build: a cell fails only when it
fails in both pairs (as the paint and perf gates do).

Rules (a FAIL blocks the release; a LOOK is for the release round's eyes, with the shots side by side):
  FAIL  a window the baseline opened is missing, or opens nothing now (no window, no panel)
  FAIL  second open: instructions +3 % and +1 M (the second open is the steady one; the first includes caches)
  FAIL  paint of the first frame: instructions +3 % and +0.5 M
  FAIL  size changed, unless tests/window-sizes-expected.tsv has that very change with a reason (round 192c: every instrument
        window opened at the size of the one before it, and the job was green)
        One rule accepts a size without a line: the old window was larger than the free screen, the new one fits, has its page's
        proportion (no empty strip beside the page) and is as large as the screen allows. The free screen and the page's size come
        from the build itself ("# page" lines); a build without them has no such rule. The page has to be the one the baseline
        reports, or a page that lost a row of controls would pass; a baseline without such lines is named in the LOOK
  FAIL  an effect's window has another size than alone in a fresh slot ("# own" lines, round 192c). Against a baseline without such
        lines, which opened every effect at the size of the one before it in the slot, a change to its own size is a LOOK. Its cost and
        its pixels are compared at the baseline's size, at which the head opens it too ("# atbase" lines, measured in the
        baseline's order: nothing is warmer than there); without a measurement at that very size: FAIL
  FAIL  a window with a "# page" line has a strip empty beside its page, or is smaller than page and screen allow
  LOOK  first open: instructions +10 % (caches, first decode)
  LOOK  an expected change of size, with its reason; a size that differs in one of the two runs only; pixels changed (only windows whose hash is the same in both runs of each build: animated ones are
        not compared); a new window
Wall times are listed, never judged (they depend on the machine's load; instructions are exact on Linux).
The second line says in how many windows instructions were compared: 0 on a machine without an instruction counter (round
192d: such a run judges missing and empty windows only). --no-instructions leaves them out where the two builds are not
built alike (a package with link-time optimisation against a build without).
"""
import argparse
import pathlib
import sys


def read(path, marked=""):
    """{window: its row}; with `marked`, the rows of the lines that begin with it ("# atbase") instead"""
    rows = {}
    header = []
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
        if marked and not line.startswith("window\t"):
            line = line[len(marked) + 1:] if line.startswith(marked + "\t") else ""
        if not line or line.startswith("#"):
            continue
        cells = line.split("\t")
        if cells[0] == "window":
            header = cells
            continue
        if not header:
            continue
        r = dict(zip(header, cells))
        for k in ("width", "height", "first_instr", "second_instr", "paint_instr"):
            try:
                r[k] = int(r.get(k, "-1"))
            except ValueError:
                r[k] = -1
        for k in ("first_ms", "second_ms"):
            try:
                r[k] = float(r.get(k, "0"))
            except ValueError:
                r[k] = 0.0
        rows[r["window"]] = r
    return rows


def expected_sizes(path):
    """{(window, old size, new size): reason}; a line without a reason is an error"""
    known = {}
    if not path.is_file():
        return known
    for number, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.rstrip("\n")
        if not line.strip() or line.startswith("#"):
            continue
        cells = [c.strip() for c in line.split("\t")]
        if len(cells) != 4 or not all(cells):
            sys.exit(f"{path}:{number}: window, old size, new size and reason, with tabs between them: {line!r}")
        known[tuple(cells[:3])] = cells[3]
    return known


def counted_to(path):
    """where the count of a window's opening ends: the "# counted to" line; "" = a build whose count went on through the checksum"""
    for line in open(path, encoding="utf-8", errors="replace"):
        if line.startswith("# counted to\t"):
            return line.rstrip("\n").split("\t")[1]
        if not line.startswith("#"):
            break
    return ""


def pages(path):
    """{window: (page width, height, what is beside the page in x and y, free screen width, height)}: the "# page" lines of a report"""
    known = {}
    for line in open(path, encoding="utf-8", errors="replace"):
        cells = line.rstrip("\n").split("\t")
        if cells[0] == "# page" and len(cells) == 8:
            known[cells[1]] = tuple(int(c) for c in cells[2:])
    return known


def closed_by_itself(path):
    """{window: (width, height)}: what was open at its first frame and gone 250 ms later, while LYNX was not the foreground program"""
    known = {}
    for line in open(path, encoding="utf-8", errors="replace"):
        cells = line.rstrip("\n").split("\t")
        if cells[0] == "# closed by itself" and len(cells) == 5 and cells[4] == "not in front":
            known[cells[1]] = (int(cells[2]), int(cells[3]))
    return known


def own_sizes(path):
    """{window: (width, height)}: the "# own" lines, an effect's window alone in a fresh slot"""
    known = {}
    for line in open(path, encoding="utf-8", errors="replace"):
        cells = line.rstrip("\n").split("\t")
        if cells[0] == "# own" and len(cells) == 4:
            known[cells[1]] = (int(cells[2]), int(cells[3]))
    return known


def fitted(size, page):
    """how a window of `size` lies around its page on that screen: (what is wrong with it or "", the largest size the screen allows)"""
    width, height, beside_x, beside_y, room_x, room_y = page
    if width <= 0 or height <= 0 or room_x <= 0 or room_y <= 0:
        return "no page or no screen in its line", (0, 0)
    factor = min(1.0, (room_x - beside_x) / width, (room_y - beside_y) / height)
    best = (round(width * factor) + beside_x, round(height * factor) + beside_y)
    scale = min((size[0] - beside_x) / width, (size[1] - beside_y) / height)
    strip = (size[0] - beside_x - width * scale, size[1] - beside_y - height * scale)
    if size[0] > room_x or size[1] > room_y:
        return "larger than the free screen", best
    if max(strip) > 3:
        return f"a strip of {strip[0]:.0f} x {strip[1]:.0f} empty beside the page", best
    if size[0] < best[0] - 3 or size[1] < best[1] - 3:
        return f"smaller than it has to be ({best[0]} x {best[1]} fits)", best
    return "", best


def grew(new, old, rel, absolute):
    return new >= 0 and old > 0 and new > old * (1 + rel) and new - old > absolute


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("out")
    p.add_argument("--head", nargs="+", required=True)
    p.add_argument("--base", nargs="+", required=True)
    p.add_argument("--label", default="")
    p.add_argument("--no-instructions", action="store_true")
    p.add_argument("--sizes", type=pathlib.Path, default=pathlib.Path(__file__).resolve().parent.parent / "tests" / "window-sizes-expected.tsv")
    a = p.parse_args()
    known_sizes = expected_sizes(a.sizes)
    heads = [read(f) for f in a.head]
    bases = [read(f) for f in a.base]
    pairs = list(zip(heads, bases)) or [(heads[0], bases[0])]
    names = sorted(set().union(*[set(b) for b in bases]) | set().union(*[set(h) for h in heads]))
    known_pages, pages_before = pages(a.head[0]), pages(a.base[0])
    own_now, own_before = own_sizes(a.head[0]), own_sizes(a.base[0])
    at_base = [read(f, "# atbase") for f in a.head]
    gone = [closed_by_itself(f) for f in a.head]
    fails, looks, lines, screens = [], [], [], []
    measured = measured_at_base = 0
    ends = {counted_to(f) for f in a.head + a.base}
    counts = lambda runs: any(r["second_instr"] > 0 for run in runs for r in run.values())
    if len(ends) > 1 and not a.no_instructions and counts(heads) and counts(bases): # (without a counter there is nothing to compare anyway)
        fails.append("FAIL the two builds count a window's opening to different ends (one of them through the checksum over its pixels): no cost compared. "
                     "Measure a baseline with today's gate, or say --no-instructions")
        a.no_instructions = True

    def stable_hash(runs, name):
        hs = {r[name]["hash"] for r in runs if name in r}
        return hs.pop() if len(hs) == 1 else None

    for name in names:
        in_base = all(name in b for b in bases)
        in_head = all(name in h for h in heads)
        if in_base and not in_head:
            fails.append(f"FAIL {name}: missing (the baseline opened it)")
            continue
        if in_head and not in_base:
            looks.append(f"LOOK {name}: new window")
            continue
        if not (in_base and in_head):
            continue
        b0, h0 = bases[0][name], heads[0][name]
        # (it did open, at the baseline's size, and JUCE closed it because another program was in front; in another run it stayed)
        stayed = next((h[name] for h in heads if h[name]["width"] > 0), None)
        if b0["width"] > 0 and h0["width"] == 0 and stayed and gone[0].get(name) == (b0["width"], b0["height"]) == (stayed["width"], stayed["height"]):
            looks.append(f"LOOK {name}: opened at {b0['width']} x {b0['height']} and closed by itself in one run, LYNX was not in front; the other run is right")
            continue
        if b0["width"] > 0 and h0["width"] == 0:
            fails.append(f"FAIL {name}: opens nothing now (the baseline opened {b0['width']} x {b0['height']})")
            continue
        verdicts = []
        own, size_now, size_before = own_now.get(name), (h0["width"], h0["height"]), (b0["width"], b0["height"])
        if own_now and name.startswith("effect ") and own != size_now:
            told = f"{own[0]} x {own[1]}" if own else "no size"
            fails.append(f"FAIL {name}: {size_now[0]} x {size_now[1]} after another effect in its slot, alone in a fresh one {told}")
        to_own = own is not None and own == size_now and size_before != size_now and not own_before
        # what its cost and its pixels are compared by: the head's window as such a baseline opened it, at the size of the one before
        costs, at = heads, f" at {size_before[0]} x {size_before[1]}" if to_own else ""
        if own is not None and not own_before:
            costs = at_base
            if not all(name in r and (r[name]["width"], r[name]["height"]) == (b[name]["width"], b[name]["height"]) for r, b in zip(at_base, bases)):
                # (without instructions, Windows, there is no cost to compare: only its pixels are not)
                (looks if a.no_instructions else fails).append(f"{'LOOK' if a.no_instructions else 'FAIL'} {name}: its {'pixels are' if a.no_instructions else 'cost is'} not compared, "
                                                               f"the head did not open it at the baseline's {size_before[0]} x {size_before[1]}")
                costs = []
        c0 = costs[0][name] if costs else h0
        if costs and not a.no_instructions and all(r[name]["second_instr"] > 0 for r in costs + bases):
            measured += 1
            measured_at_base += costs is at_base
        for key, rel, absolute, kind in (("second_instr", 0.03, 1_000_000, "FAIL"), ("paint_instr", 0.03, 500_000, "FAIL"),
                                         ("first_instr", 0.10, 1_000_000, "LOOK")):
            if a.no_instructions or not costs:
                break
            cost_pairs = list(zip(costs, bases))
            if all(grew(h[name][key], b[name][key], rel, absolute) for h, b in cost_pairs):
                worst = min(h[name][key] / b[name][key] - 1 for h, b in cost_pairs)
                msg = f"{kind} {name}: {key} +{worst * 100:.1f} %{at} ({b0[key]:,} -> {c0[key]:,})"
                (fails if kind == "FAIL" else looks).append(msg)
                verdicts.append(kind)
        sizes = [tuple(f"{r[name]['width']} x {r[name]['height']}" for r in pair) for pair in ((b, h) for h, b in pairs)]
        changed = [(old, new) for old, new in sizes if old != new]
        if changed:
            old, new = changed[0]
            reason = known_sizes.get((name, old, new))
            page = known_pages.get(name)
            was, now = (tuple(int(n) for n in size.split(" x ")) for size in (old, new))
            wrong, best = fitted(now, page) if page else ("", (0, 0))
            whole = page is not None and (page[0] + page[2], page[1] + page[3])
            too_large = page is not None and (was[0] > page[4] or was[1] > page[5])
            before = pages_before.get(name)
            same_page = page is not None and (before[:4] == page[:4] if before else not pages_before)
            by_rule = page is not None and not wrong and too_large and same_page
            unseen = "" if before else "; the page itself is not compared, the baseline reports none"
            if reason:
                looks.append(f"LOOK {name}: size {old} -> {new}, expected: {reason}")
            elif to_own:
                looks.append(f"LOOK {name}: size {old} -> {new}, its own (alone in a fresh slot {own[0]} x {own[1]}); size changed, cost compared{at}" if costs else
                             f"LOOK {name}: size {old} -> {new}, its own; size changed, cost not compared")
            elif by_rule and best != whole:
                looks.append(f"LOOK {name}: size {old} -> {new}, by the rule: the old one was larger than the free screen ({page[4]} x {page[5]}), "
                             f"the new one is the largest that fits with the proportion of its page ({page[0]} x {page[1]}){unseen}")
            elif by_rule and best == whole and max(abs(now[0] - whole[0]), abs(now[1] - whole[1])) <= 1 and was[0] >= now[0] and was[1] >= now[1]:
                looks.append(f"LOOK {name}: size {old} -> {new}, by the rule: the old one was larger than the free screen ({page[4]} x {page[5]}), "
                             f"the new one shows its page ({page[0]} x {page[1]}) whole at its full size: only the empty space beside it is gone{unseen}")
            elif len(changed) < len(sizes):
                looks.append(f"LOOK {name}: size {old} -> {new} in one of {len(sizes)} runs")
            elif page and not same_page:
                was_page = f"{before[0]} x {before[1]}" if before else "none"
                fails.append(f"FAIL {name}: size {old} -> {new}, and its page is not the one before ({was_page} -> {page[0]} x {page[1]}) (expected? a line with the reason in {a.sizes.name})")
            else:
                fails.append(f"FAIL {name}: size {old} -> {new} (expected? a line with the reason in {a.sizes.name})")
        if name in known_pages:
            page = known_pages[name]
            wrong = fitted((h0["width"], h0["height"]), page)[0]
            screens.append(f"| {name} | {page[0]} x {page[1]} | {page[4]} x {page[5]} | {b0['width']} x {b0['height']} | {h0['width']} x {h0['height']} | {wrong or 'fits'} |")
            if wrong:
                fails.append(f"FAIL {name}: {h0['width']} x {h0['height']}, {wrong}; page {page[0]} x {page[1]}, free screen {page[4]} x {page[5]}")
        hb, hh = stable_hash(bases, name), stable_hash(costs, name)
        if hb and hh and hb != hh and hb != "none":
            looks.append(f"LOOK {name}: pixels changed{at} ({hb} -> {hh})")
        lines.append(f"| {name} | {h0['width']} x {h0['height']} | {b0['second_instr']:,} | {c0['second_instr']:,} | "
                     f"{b0['paint_instr']:,} | {c0['paint_instr']:,} | {b0['second_ms']:.1f} | {c0['second_ms']:.1f} | "
                     f"{f'size changed, cost{at}: ' if to_own and costs else ''}{'not compared' if not costs else 'same' if hb and hh and hb == hh else ('animated' if not (hb and hh) else 'changed')} |")
    title = f"## Window gate {a.label}".rstrip()
    md = [title, "", f"windows: baseline {len(bases[0])}, head {len(heads[0])}; FAIL {len(fails)}, LOOK {len(looks)}; "
          f"instructions compared in {measured} of {len(lines)}"
          + (f" ({measured_at_base} effects at the baseline's size)" if measured_at_base else "")
          + (f"; effects at their own size {sum(own_now[n] == (heads[0][n]['width'], heads[0][n]['height']) for n in own_now if n in heads[0])} of {len(own_now)}" if own_now else ""), ""]
    md += [f"- {x}" for x in fails + looks] + [""]
    md += ["| Window | Size | 2nd open instr (base) | (head) | paint instr (base) | (head) | 2nd ms (base) | (head) | pixels |",
           "|---|---|---:|---:|---:|---:|---:|---:|---|"] + lines
    around = ["", f"windows with a page of a fixed proportion: {len(screens)}", "",
              "| Window | Its page | Free screen | Size (baseline) | Size (head) | |", "|---|---|---|---|---|---|"] + screens if screens else []
    open(a.out, "w", encoding="utf-8").write("\n".join(md + around) + "\n")
    print("\n".join(md[:4 + len(fails) + len(looks)] + around))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
