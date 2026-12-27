#!/usr/bin/env python3
"""Window and dialog paint counts under callgrind (round 191h-C, audit L-perfGates 3ab354).

The paint gates measure the main views (scripts/perf-gate.sh, --paintbench) and the plugin editors
(scripts/editor-paint-gate.sh, CPU time on runners without an instruction counter); the dialogs and tool windows had no
paint measure at all. This runs `LYNX --windowshots` (the main windows, the Browser, the Plugin picker, the action search,
the setup wizard, the Settings pages, the Tracker, the two other layouts) and `LYNX --editorshots --only <editor>`, a process per
editor, under callgrind, collecting only inside juce::Component::createComponentSnapshot (each picture's whole paint, through
lynx::shot::snapshot) with a dump after each picture's PNG write, so every window gets its own exact instruction count: deterministic
for one binary on one machine (glibc's allocator moves a count by a few hundred instructions at most), so a stored
baseline per CI runner build holds each window to INSTR_TOL (1 %) and INSTR_FLOOR (50,000 instructions).

  window_paint_callgrind.py measure <LYNX> <out dir>                -> <out dir>/counts.tsv
  window_paint_callgrind.py compare <LYNX> <out dir> [baseline]     -> report.txt; exit 1 on a regression (a window over
                                                                       its row, a gated window missing); no baseline:
                                                                       measure, write baseline-new.tsv, exit 0
  window_paint_callgrind.py update  <LYNX> <out dir> [baseline]     -> measure and write the baseline
  window_paint_callgrind.py check   <out dir> [baseline]            -> compare a measured <out dir>/counts.tsv (no run)

Gated (GATED, the most used dialogs, tool windows and editors): every other window is measured and reported, never failed.
A window whose picture size changed fails until the baseline is written again (update, in the commit that changes it).
Needs a display (xvfb-run) and valgrind (VG, default `valgrind`). env: BASELINE, EDITORS (comma list of --editorshots
slugs), INSTR_TOL, INSTR_FLOOR, LYNX_PROFILE_DIR (default: a profile in the out dir).
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DEFAULT_BASELINE = os.path.join(ROOT, "tests", "perf", "window-paint-callgrind-ci-ubuntu.tsv")
# the ten most used windows besides the main views: the Browser, the Plugin picker, the action search, the setup wizard,
# Settings › Audio and General, the Tracker; and the most used editors (an EQ, a limiter, an instrument, a drum machine)
GATED = ["browser", "plugin-picker", "action-search", "setup-wizard", "settings-audio", "settings-general", "tracker",
         "fx-parametric-eq", "fx-fruity-limiter", "inst-3x-osc", "inst-fpc"]
EDITORS = os.environ.get("EDITORS", "parametric-eq,fruity-limiter,3x-osc,fpc,reverb")
FUNC = "juce::Component::createComponentSnapshot*"
# (a dump after the PNG write that follows each picture (saveSnapshot): callgrind ignores --dump-before / --dump-after on the
# function it toggles collection on, so the dump hangs on the next call, which collects nothing itself)
DUMP = "juce::PNGImageFormat::writeImageToStream*"


def callgrind(app, out, name, args):
    """One app run under callgrind; returns the instruction counts of its dumps, in order."""
    vg = os.environ.get("VG", "valgrind")
    prefix = os.path.join(out, name + ".cg")
    for f in os.listdir(out):
        if f.startswith(name + ".cg"):
            os.remove(os.path.join(out, f))
    env = dict(os.environ)
    env.setdefault("LYNX_TEST_MODE", "1")
    env["LYNX_PROFILE_DIR"] = os.environ.get("LYNX_PROFILE_DIR") or os.path.join(out, "profile-" + name)
    env.setdefault("XDG_CONFIG_HOME", os.path.join(out, "xdg-" + name))
    cmd = [vg, "--tool=callgrind", "--collect-atstart=no", "--toggle-collect=" + FUNC, "--dump-after=" + DUMP,
           "--callgrind-out-file=" + prefix, app] + args
    with open(os.path.join(out, name + ".log"), "w") as log:
        rc = subprocess.call(cmd, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=5400)
    dumps = []
    for f in os.listdir(out):
        if not f.startswith(name + ".cg"):
            continue
        part, total, trigger = None, None, ""
        for line in open(os.path.join(out, f), errors="replace"):
            if line.startswith("part:"):
                part = int(line.split()[1])
            elif line.startswith("desc: Trigger:"):
                trigger = line
            elif line.startswith(("summary:", "totals:")):
                total = int(line.split()[1])
                break
        if part is not None and total is not None and "dump-after" in trigger:
            dumps.append((part, total))
    return rc, [t for _, t in sorted(dumps)]


def rows_of(index, kind_col, id_col, w_col, h_col):
    """The pictures an index.tsv lists, in order: (id, width x height); an empty window has no picture."""
    rows = []
    for i, line in enumerate(open(index, errors="replace")):
        cells = line.rstrip("\n").split("\t")
        if i == 0 or len(cells) <= max(id_col, w_col, h_col):
            continue
        if cells[w_col] in ("", "0") or cells[h_col] in ("", "0"):
            continue
        rows.append((cells[id_col], cells[w_col] + "x" + cells[h_col]))
    return rows


def measure_editor(app, out, editor):
    """One editor's pictures, painted in a fresh process: ([(id, size, count)], a line for notes.txt)."""
    # (index.tsv: kind, slug (= <kind>-<name slug>), name, file, width, height, note)
    shots = os.path.join(out, "editors", editor)
    rc, counts = callgrind(app, out, "editor-" + editor, ["--editorshots", shots, "--only", editor])
    index = os.path.join(shots, "index.tsv")
    rows = []
    if os.path.exists(index):
        with open(index, errors="replace") as f:
            header = f.readline().rstrip("\n").split("\t")
        col = {n: k for k, n in enumerate(header)}
        if {"slug", "width", "height"} <= set(col):
            rows = rows_of(index, col.get("kind", 0), col["slug"], col["width"], col["height"])
    note = "editorshots %s: exit %d, %d pictures, %d dumps" % (editor, rc, len(rows), len(counts))
    if len(rows) != len(counts):
        return [], note + ": pictures and dumps differ: not counted"
    return [(i, s, c) for (i, s), c in zip(rows, counts)], note


def measure(app, out):
    os.makedirs(out, exist_ok=True)
    results, notes = [], []
    # 1. the windows and dialogs (index.tsv: window, file, width, height)
    shots = os.path.join(out, "windows")
    rc, counts = callgrind(app, out, "windows", ["--windowshots", "-", shots])
    rows = rows_of(os.path.join(shots, "index.tsv"), 0, 0, 2, 3) if os.path.exists(os.path.join(shots, "index.tsv")) else []
    notes.append("windowshots: exit %d, %d pictures, %d dumps" % (rc, len(rows), len(counts)))
    if len(rows) == len(counts):
        results += [(i, s, c) for (i, s), c in zip(rows, counts)]
    else:
        notes.append("windowshots: pictures and dumps differ: no window counted")
    # 2. the editors, each in a process of its own (round 192b: painted one after the other in one process, a change in one
    #    page moved the next one's count: the 3x Osc page of #544 made FPC 1 % dearer)
    for editor in [e.strip() for e in EDITORS.split(",") if e.strip()]:
        found, note = measure_editor(app, out, editor)
        results += found
        notes.append(note)
    with open(os.path.join(out, "counts.tsv"), "w") as f:
        f.write("window\tsize\tinstructions\n")
        for i, s, c in results:
            f.write("%s\t%s\t%d\n" % (i, s, c))
    with open(os.path.join(out, "notes.txt"), "w") as f:
        f.write("\n".join(notes) + "\n")
    print("\n".join(notes))
    return {i: (s, c) for i, s, c in results}


def read_tsv(path):
    out = {}
    for line in open(path, errors="replace"):
        if line.startswith("#") or line.startswith("window\t"):
            continue
        cells = line.rstrip("\n").split("\t")
        if len(cells) >= 3:
            out[cells[0]] = (cells[1], int(cells[2]))
    return out


def write_baseline(path, counts, note):
    with open(path, "w") as f:
        f.write("# window paint counts under callgrind (scripts/window_paint_callgrind.py): instructions of one\n")
        f.write("# createComponentSnapshot per window / editor, from --windowshots and --editorshots --only %s\n" % EDITORS)
        f.write("# %s\n" % note)
        f.write("window\tsize\tinstructions\n")
        for k in sorted(counts):
            f.write("%s\t%s\t%d\n" % (k, counts[k][0], counts[k][1]))


def compare(now, base, out):
    tol = float(os.environ.get("INSTR_TOL", "1.0")) / 100.0
    floor = float(os.environ.get("INSTR_FLOOR", "50000"))
    lines, failed = [], []
    for k in sorted(set(now) | set(base)):
        gated = k in GATED
        tag = "gated" if gated else "report"
        if k not in now:
            lines.append("%-28s %-10s %14s %14s  %s" % (k, base[k][0], base[k][1], "-", "MISSING" if gated else "not measured"))
            if gated:
                failed.append(k)
            continue
        if k not in base:
            lines.append("%-28s %-10s %14s %14d  new (%s)" % (k, now[k][0], "-", now[k][1], tag))
            continue
        (bs, b), (ns, n) = base[k], now[k]
        if bs != ns:
            lines.append("%-28s %-10s %14d %14d  SIZE CHANGED (was %s)" % (k, ns, b, n, bs) if gated else "%-28s %-10s %14d %14d  size changed (was %s)" % (k, ns, b, n, bs))
            if gated:
                failed.append(k)
            continue
        delta = (n - b) / b if b > 0 else 0.0
        worse = n > b * (1 + tol) and n - b > floor
        verdict = ("FAIL" if gated else "worse (report only)") if worse else ("better" if n < b * (1 - tol) and b - n > floor else "ok")
        if worse and gated:
            failed.append(k)
        lines.append("%-28s %-10s %14d %14d  %+.2f%%  %s (%s)" % (k, ns, b, n, 100 * delta, verdict, tag))
    head = "window paint (callgrind): %s; limit +%.1f %% and +%d instructions on the gated windows" % (
        "FAILED: " + ", ".join(failed) if failed else "passed", 100 * tol, floor)
    text = head + "\n" + "%-28s %-10s %14s %14s\n" % ("window", "size", "baseline", "now") + "\n".join(lines) + "\n"
    open(os.path.join(out, "report.txt"), "w").write(text)
    print(text)
    return 1 if failed else 0


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "check":
        out = os.path.abspath(sys.argv[2])
        baseline = sys.argv[3] if len(sys.argv) > 3 else os.environ.get("BASELINE", DEFAULT_BASELINE)
        return compare(read_tsv(os.path.join(out, "counts.tsv")), read_tsv(baseline), out)
    if len(sys.argv) < 4 or sys.argv[1] not in ("measure", "compare", "update"):
        sys.exit(__doc__)
    mode, app, out = sys.argv[1], sys.argv[2], os.path.abspath(sys.argv[3])
    baseline = sys.argv[4] if len(sys.argv) > 4 else os.environ.get("BASELINE", DEFAULT_BASELINE)
    now = measure(app, out)
    if mode == "measure":
        return 0
    gated_missing = [k for k in GATED if k not in now]
    commit = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short=10", "HEAD"], capture_output=True, text=True).stdout.strip()
    if mode == "update":
        if gated_missing:
            print("window paint (callgrind): not written, gated windows not measured: " + ", ".join(gated_missing))
            return 2
        write_baseline(baseline, now, "written by `update` at %s" % (commit or "?"))
        print("wrote " + baseline)
        return 0
    if not os.path.exists(baseline):
        write_baseline(os.path.join(out, "baseline-new.tsv"), now, "candidate from %s (commit it as the baseline after a look)" % (commit or "?"))
        print("window paint (callgrind): no baseline %s; candidate in %s" % (baseline, os.path.join(out, "baseline-new.tsv")))
        return 0
    return compare(now, read_tsv(baseline), out)


if __name__ == "__main__":
    sys.exit(main())
