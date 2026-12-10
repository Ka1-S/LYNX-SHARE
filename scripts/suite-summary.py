#!/usr/bin/env python3
"""The unit suite's numbers per run, kept as a trend, and its failing tests per run, kept as a flake record (round 190xq;
audit L-unitSuite: "no suite trend per release", "flakes are not tracked per test: 22 of 30 CI re-runs went green").

  suite-summary.py <run-tests output .txt> --label <rollup / version / CI run> [--trend tracker/suite-trend.tsv]
                   [--flakes tracker/suite-flakes.tsv] [--json out.json]

Reads the output of scripts/run-tests.sh (or one lynx_tests run): the "N checks, M failures" line, the "K tests in S s
wall" line, and each "  FAILED file:line: ..." line under the test whose name came before it. Appends one row to the
trend (label, date, tests, checks, failures, wall s) and one row per failing test to the flake record (label, date,
test, first failure line). A test that failed in a run and passed in the next run with the same label is what the
audit calls a flake: `suite-summary.py --report tracker/suite-flakes.tsv` lists the tests by how many runs they failed in.
"""
import argparse
import collections
import datetime
import json
import os
import re
import sys


def parse(path):
    checks = failures = tests = wall = None
    failing = collections.OrderedDict()
    current = None
    after_wall = False
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
        m = re.match(r"^(\d+) checks, (\d+) failures$", line)
        if m:  # (the run's own line follows its "tests in" line; other test programs of the log print theirs later)
            if checks is None or (wall is not None and not after_wall) or (wall is None and int(m.group(1)) > checks):
                checks, failures = int(m.group(1)), int(m.group(2))
                after_wall = wall is not None
            continue
        m = re.match(r"^\s+(\d+) tests in (\d+) s wall", line)
        if m:
            tests, wall = int(m.group(1)), int(m.group(2))
            continue
        if line.startswith("  FAILED "):
            failing.setdefault(current or "?", line.strip()[len("FAILED "):][:200])
        elif line and not line.startswith(" ") and re.match(r"^[A-Za-z0-9_]+$", line):
            current = line
    return {"checks": checks, "failures": failures, "tests": tests, "wall_s": wall, "failing": failing}


def append(path, header, rows):
    new = not os.path.exists(path)
    with open(path, "a", encoding="utf-8") as f:
        if new:
            f.write("\t".join(header) + "\n")
        for r in rows:
            f.write("\t".join(str(x).replace("\t", " ") for x in r) + "\n")


def report(path):
    runs, fails = set(), collections.Counter()
    for line in open(path, encoding="utf-8"):
        cells = line.rstrip("\n").split("\t")
        if cells[0] == "label" or len(cells) < 3:
            continue
        runs.add((cells[0], cells[1]))
        fails[cells[2]] += 1
    print(f"{len(runs)} runs with failures; tests by the number of runs they failed in:")
    for test, n in fails.most_common():
        print(f"  {n:4d}  {test}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("log", nargs="?")
    p.add_argument("--label", default="")
    p.add_argument("--trend")
    p.add_argument("--flakes")
    p.add_argument("--json")
    p.add_argument("--report", help="list the tests of a flake record by failed runs")
    a = p.parse_args()
    if a.report:
        report(a.report)
        return 0
    if not a.log:
        p.error("a run-tests output is needed")
    r = parse(a.log)
    when = datetime.datetime.now().strftime("%Y-%m-%d %H:%M")
    if a.trend:
        append(a.trend, ["label", "date", "tests", "checks", "failures", "wall_s"],
               [[a.label, when, r["tests"], r["checks"], r["failures"], r["wall_s"]]])
    if a.flakes and r["failing"]:
        append(a.flakes, ["label", "date", "test", "first_failure"], [[a.label, when, t, f] for t, f in r["failing"].items()])
    if a.json:
        json.dump({**r, "label": a.label, "date": when}, open(a.json, "w"), indent=1)
    print(f"suite: {r['tests']} tests, {r['checks']} checks, {r['failures']} failures, {r['wall_s']} s wall"
          + (f"; failing: {', '.join(r['failing'])}" if r["failing"] else ""))
    return 0 if r["checks"] is not None else 2


if __name__ == "__main__":
    sys.exit(main())
