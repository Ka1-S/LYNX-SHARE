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


def read(path):
    rows = {}
    header = []
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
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
    fails, looks, lines = [], [], []
    measured = 0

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
        if b0["width"] > 0 and h0["width"] == 0:
            fails.append(f"FAIL {name}: opens nothing now (the baseline opened {b0['width']} x {b0['height']})")
            continue
        verdicts = []
        if not a.no_instructions and all(r[name]["second_instr"] > 0 for r in heads + bases):
            measured += 1
        for key, rel, absolute, kind in (("second_instr", 0.03, 1_000_000, "FAIL"), ("paint_instr", 0.03, 500_000, "FAIL"),
                                         ("first_instr", 0.10, 1_000_000, "LOOK")):
            if a.no_instructions:
                break
            if all(grew(h[name][key], b[name][key], rel, absolute) for h, b in pairs if name in h and name in b):
                worst = min(h[name][key] / b[name][key] - 1 for h, b in pairs if name in h and name in b and b[name][key] > 0)
                msg = f"{kind} {name}: {key} +{worst * 100:.1f} % ({b0[key]:,} -> {h0[key]:,})"
                (fails if kind == "FAIL" else looks).append(msg)
                verdicts.append(kind)
        sizes = [tuple(f"{r[name]['width']} x {r[name]['height']}" for r in pair) for pair in ((b, h) for h, b in pairs)]
        changed = [(old, new) for old, new in sizes if old != new]
        if changed:
            old, new = changed[0]
            reason = known_sizes.get((name, old, new))
            if reason:
                looks.append(f"LOOK {name}: size {old} -> {new}, expected: {reason}")
            elif len(changed) < len(sizes):
                looks.append(f"LOOK {name}: size {old} -> {new} in one of {len(sizes)} runs")
            else:
                fails.append(f"FAIL {name}: size {old} -> {new} (expected? a line with the reason in {a.sizes.name})")
        hb, hh = stable_hash(bases, name), stable_hash(heads, name)
        if hb and hh and hb != hh and hb != "none":
            looks.append(f"LOOK {name}: pixels changed ({hb} -> {hh})")
        lines.append(f"| {name} | {h0['width']} x {h0['height']} | {b0['second_instr']:,} | {h0['second_instr']:,} | "
                     f"{b0['paint_instr']:,} | {h0['paint_instr']:,} | {b0['second_ms']:.1f} | {h0['second_ms']:.1f} | "
                     f"{'same' if hb and hh and hb == hh else ('animated' if not (hb and hh) else 'changed')} |")
    title = f"## Window gate {a.label}".rstrip()
    md = [title, "", f"windows: baseline {len(bases[0])}, head {len(heads[0])}; FAIL {len(fails)}, LOOK {len(looks)}; "
          f"instructions compared in {measured} of {len(lines)}", ""]
    md += [f"- {x}" for x in fails + looks] + [""]
    md += ["| Window | Size | 2nd open instr (base) | (head) | paint instr (base) | (head) | 2nd ms (base) | (head) | pixels |",
           "|---|---|---:|---:|---:|---:|---:|---:|---|"] + lines
    open(a.out, "w", encoding="utf-8").write("\n".join(md) + "\n")
    print("\n".join(md[:4 + len(fails) + len(looks)]))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
