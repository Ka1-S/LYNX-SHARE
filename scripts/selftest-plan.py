#!/usr/bin/env python3
"""Write tests/selftest-plan.txt from a full self-test's timing file (round 191h, audit L-selftest 17b2a0).

usage: LYNX_SELFTEST_TIMES=times.tsv LYNX --selftest <report> <demo>      (a whole run, the CI way)
       python3 scripts/selftest-plan.py times.tsv [--groups 2] [--out tests/selftest-plan.txt]

The self-test's --selftest-group k/N runs every block in every group and deals the checks (LYNX_SELFTEST_CHECK) out by
their count modulo N, except the names in the plan file, which are dealt out in the file's order: the first to group 0,
the next to group 1, ...
This script picks how many of the heaviest names go in the plan so that the slowest group is as short as it can be,
simulating that rule on the timing file (the time between two timed items runs in every group). Without a plan the
groups still split everything; the plan only evens them out.
"""
import argparse
import sys


def load(path):
    rows = []
    with open(path, encoding="utf-8") as f:
        for line in f:
            p = line.rstrip("\r\n").split("\t")
            if len(p) < 4 or p[0] == "index":
                continue
            rows.append({"index": int(p[0]), "ms": float(p[2]), "gap": float(p[3]),
                         "name": p[4] if len(p) > 4 else "", "skipped": len(p) > 5 and p[5] == "skipped"})
    return rows


def simulate(rows, heavy, groups):
    shared = sum(r["gap"] + (0.0 if r["name"] else r["ms"]) for r in rows)  # (the blocks run in every group)
    per = [0.0] * groups
    count = 0
    for r in rows:
        if not r["name"]:
            continue
        g = heavy.index(r["name"]) % groups if r["name"] in heavy else count % groups
        count += 1
        per[g] += r["ms"]
    return [shared + p for p in per]


def plan(rows, groups):
    named = {}
    for r in rows:
        if r["name"]:
            named[r["name"]] = named.get(r["name"], 0.0) + r["ms"]
    order = sorted(named, key=lambda n: -named[n])
    best, best_n = None, 0
    for n in range(0, min(len(order), 60) + 1):
        worst = max(simulate(rows, order[:n], groups))
        if best is None or worst < best - 1.0:
            best, best_n = worst, n
    return order[:best_n], named


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("times")
    ap.add_argument("--groups", type=int, default=2)
    ap.add_argument("--out")
    a = ap.parse_args(argv)
    rows = load(a.times)
    if not rows or any(r["skipped"] for r in rows):
        print("selftest-plan: the timing file must come from a whole run (no --selftest-group)", file=sys.stderr)
        return 2
    heavy, named = plan(rows, a.groups)
    total = sum(r["ms"] + r["gap"] for r in rows)
    before = simulate(rows, [], a.groups)
    after = simulate(rows, heavy, a.groups)
    text = ["# The self-test's heaviest checks, heaviest first: --selftest-group deals these out between the groups in turn",
            "# (src/SelfTestPlan191h.inc). Written by scripts/selftest-plan.py from a whole run's LYNX_SELFTEST_TIMES file;",
            f"# that run: {total / 1000:.0f} s; {a.groups} groups without this plan: "
            + " / ".join(f"{t / 1000:.0f}" for t in before) + " s, with it: " + " / ".join(f"{t / 1000:.0f}" for t in after) + " s."]
    text += [f"{n}  # {named[n] / 1000:.1f} s" for n in heavy]
    out = "\n".join(text) + "\n"
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(out)
    sys.stdout.write(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
