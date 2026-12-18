#!/usr/bin/env python3
"""Round 190zy-C: the editor-paint gate's comparison (scripts/editor-paint-gate.sh runs the app and calls this).

`LYNX --editorshots <dir>` with LYNX_EDITORSHOT_PAINTS=N writes <dir>/paint.tsv: one row per plugin editor (slug, width,
height, instructions_median, paints, cpu_us_median): the editor painted N times off screen, the median of the message
thread's retired instructions (Linux, where the CPU's counter can be read; -1 elsewhere) and of its CPU time per paint.

    editor_paint_gate.py compare <baseline.tsv> <paint.tsv> [<paint.tsv> ...]   exit 1 on a regression (report on stdout)
    editor_paint_gate.py retry <baseline.tsv> <paint.tsv> [...]                    the slugs compare would fail on (one line)
    editor_paint_gate.py update <baseline.tsv> <paint.tsv> [<paint.tsv> ...]     write the baseline from the runs

Several runs of the same build: each editor's lowest figure counts (noise on a shared machine only ever adds work).

Two measures, the first one both sides have:
  - instructions (a local Linux machine): the same pixels retire nearly the same instructions on every run. An editor fails
    when it retires more than its baseline by more than INSTR_TOL (default 1 %: a local run-to-run spread of at most 0.34 %) and by more than INSTR_FLOOR (20,000).
  - CPU time (GitHub's runners: their VMs expose no instruction counter). A runner's speed differs from run to run and from
    one CPU model to the next, so every editor's time is divided by the run's machine factor: the median, over the editors
    of at least MIN_US in the baseline, of now / baseline. An editor fails when its time over the factor is above its
    baseline by more than TIME_TOL (default 25 %) and by more than TIME_FLOOR_US (60 us). A change that makes every editor
    dearer alike moves the factor, not the editors: the main views' paint cells of the performance gate and the local
    instruction gate catch that kind.
Always: an editor whose size changed fails until the baseline is written again (--update, after a reviewed change), as
does an editor of the baseline the run no longer makes; a new editor is listed and passes.
"""
import os
import statistics
import sys


def env_float(name, default):
    try:
        return float(os.environ.get(name, default))
    except ValueError:
        return default


INSTR_TOL = env_float("INSTR_TOL", 1.0) / 100.0
INSTR_FLOOR = env_float("INSTR_FLOOR", 20000.0)
TIME_TOL = env_float("TIME_TOL", 25.0) / 100.0
TIME_FLOOR_US = env_float("TIME_FLOOR_US", 60.0)
MIN_US = env_float("MIN_US", 150.0)


def read_tsv(path):
    """slug -> dict(width, height, instr, us); comment lines (#) and the header are skipped"""
    rows = {}
    with open(path, encoding="utf-8") as f:
        header = None
        for line in f:
            line = line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            cells = line.split("\t")
            if header is None:
                header = cells
                continue
            row = dict(zip(header, cells))

            def num(key):
                try:
                    return float(row.get(key, "-1"))
                except ValueError:
                    return -1.0

            rows[row["slug"]] = {
                "width": int(num("width")),
                "height": int(num("height")),
                "instr": num("instructions_median") if "instructions_median" in row else num("instructions"),
                "us": num("cpu_us_median") if "cpu_us_median" in row else num("cpu_us"),
            }
    return rows


def merge_runs(paths):
    """each editor's lowest instructions and time over the runs (a value <= 0 = not measured)"""
    merged = {}
    for p in paths:
        for slug, r in read_tsv(p).items():
            m = merged.setdefault(slug, dict(r))
            for k in ("instr", "us"):
                if r[k] > 0 and (m[k] <= 0 or r[k] < m[k]):
                    m[k] = r[k]
            m["width"], m["height"] = r["width"], r["height"]
    return merged


def compare(base, now):
    """(failures, lines, machine factor or None, mode counts)"""
    fails, lines = [], []
    ratios = [now[s]["us"] / b["us"] for s, b in base.items()
              if s in now and b["us"] >= MIN_US and now[s]["us"] > 0 and not (b["instr"] > 0 and now[s]["instr"] > 0)]
    factor = statistics.median(ratios) if ratios else None
    counts = {"instr": 0, "time": 0, "none": 0}
    for slug in sorted(set(base) | set(now)):
        b, n = base.get(slug), now.get(slug)
        if n is None:
            fails.append(slug)
            lines.append(f"FAIL  {slug}: in the baseline, not made by this run")
            continue
        if b is None:
            lines.append(f"new   {slug}: {n['width']}x{n['height']}, {n['instr']:.0f} instructions, {n['us']:.1f} us (not in the baseline)")
            continue
        if (b["width"], b["height"]) != (n["width"], n["height"]):
            fails.append(slug)
            lines.append(f"FAIL  {slug}: size {b['width']}x{b['height']} -> {n['width']}x{n['height']} (write the baseline again with --update)")
            continue
        if b["instr"] > 0 and n["instr"] > 0:
            counts["instr"] += 1
            change = n["instr"] / b["instr"] - 1.0
            bad = change > INSTR_TOL and n["instr"] - b["instr"] > INSTR_FLOOR
            tag = "FAIL " if bad else ("better" if change < -INSTR_TOL else "ok   ")
            lines.append(f"{tag} {slug}: {b['instr']:.0f} -> {n['instr']:.0f} instructions ({100.0 * change:+.2f} %)")
            if bad:
                fails.append(slug)
        elif b["us"] > 0 and n["us"] > 0 and factor:
            counts["time"] += 1
            expected = b["us"] * factor
            change = n["us"] / expected - 1.0
            bad = b["us"] >= MIN_US and change > TIME_TOL and n["us"] - expected > TIME_FLOOR_US
            tag = "FAIL " if bad else ("better" if change < -TIME_TOL else "ok   ")
            small = "" if b["us"] >= MIN_US else " (under the time floor: reported only)"
            lines.append(f"{tag} {slug}: {b['us']:.1f} us x {factor:.3f} = {expected:.1f} -> {n['us']:.1f} us ({100.0 * change:+.1f} %){small}")
            if bad:
                fails.append(slug)
        else:
            counts["none"] += 1
            lines.append(f"ok    {slug}: no common measure (instructions {b['instr']:.0f} / {n['instr']:.0f}, us {b['us']:.1f} / {n['us']:.1f})")
    return fails, lines, factor, counts


def main(argv):
    if len(argv) < 4 or argv[1] not in ("compare", "retry", "update"):
        sys.stderr.write(__doc__)
        return 2
    mode, baseline, runs = argv[1], argv[2], argv[3:]
    now = merge_runs(runs)
    if mode == "update":
        header = os.environ.get("BASELINE_NOTE", "")
        with open(baseline, "w", encoding="utf-8") as f:
            f.write("# editor-paint gate baseline (scripts/editor-paint-gate.sh): per editor its size, the median instructions and CPU\n")
            f.write("# microseconds of one off-screen paint (-1: not counted on that machine); the lowest of the runs\n")
            if header:
                f.write("# " + header + "\n")
            f.write("slug\twidth\theight\tinstructions\tcpu_us\n")
            for slug in sorted(now):
                r = now[slug]
                f.write(f"{slug}\t{r['width']}\t{r['height']}\t{r['instr']:.0f}\t{r['us']:.1f}\n")
        print(f"editor-paint gate: baseline {baseline} written, {len(now)} editors")
        return 0
    base = read_tsv(baseline)
    fails, lines, factor, counts = compare(base, now)
    if mode == "retry":
        perf = [s for s in fails if s in now and s in base and (base[s]["width"], base[s]["height"]) == (now[s]["width"], now[s]["height"])]
        print(",".join(perf))
        return 0
    print(f"editor-paint gate: {len(now)} editors measured, {len(base)} in the baseline; compared by instructions {counts['instr']}, "
          f"by CPU time {counts['time']}" + (f" (machine factor {factor:.3f})" if factor else "") + f", no common measure {counts['none']}")
    for line in lines:
        if not line.startswith("ok"):
            print("  " + line)
    if fails:
        print(f"editor-paint gate: FAILED, {len(fails)} editor(s): " + ", ".join(fails))
        return 1
    print("editor-paint gate: passed")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
