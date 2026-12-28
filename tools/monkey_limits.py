#!/usr/bin/env python3
"""Limits for the UI monkey's stalls (round 196t, QUEUE-0.1.37 line 81): red when a run has more of them than the limits say.

    python tools/monkey_limits.py <limits.json> <folder with *-result.json>      (the monkey-windows artifact's files)
    python tools/monkey_limits.py --selftest

The Windows monkey job was red on every run (any stall made its line "+reports"), so main 03aabe0b1f's 46 stalls of 2.1-2.25 s
in the three API runs (52057291546; 4-10 on the four main runs before it) went unseen. A stall is a hang file of LYNX's hang
watch: the message thread answered nothing for about 2 s and then went on. Each result.json counts as "api" or, with the "os-"
prefix of the workflow's copies, as "os" (real input through SendInput). Per kind the limits file gives
  stalls_per_run, stalls_total   the hang files of one run / of all runs of that kind
  gaps_first_per_run             gaps over 2 s within the first `first` actions (result.json's gaps_after; runs before it had
                                 none, so a missing list is no finding)
and every run must end by its timer ("timeout") with no crash or sanitizer report. "runs" names the result files that must
be there (<name>-result.json): a run that wrote none (it died, LYNX never answered) is red, not left out (192d on 2424f0430d).
"""
import glob, json, os, sys


def kind_of(path):
    return "os" if os.path.basename(path).startswith("os-") else "api"


def judge(limits, results):
    """[(line, bad)] for each run and each kind's total; results = [(path, result dict)]."""
    lines, totals = [], {}
    first = int(limits.get("first", 1000))
    for path, r in results:
        kind = kind_of(path)
        lim = limits.get(kind, {})
        stalls = len(r.get("ui_stalls") or [])
        reports = len(r.get("sanitizer_reports") or [])
        gaps = r.get("gaps_after")
        gaps_first = None if gaps is None else sum(1 for g in gaps if g < first)
        totals[kind] = totals.get(kind, 0) + stalls
        why = []
        if r.get("status") != "timeout":
            why.append("ended: %s %s" % (r.get("status"), r.get("detail") or ""))
        if reports:
            why.append("%d crash/sanitizer reports" % reports)
        if stalls > lim.get("stalls_per_run", 10 ** 9):
            why.append("%d stalls > %d" % (stalls, lim["stalls_per_run"]))
        if gaps_first is not None and gaps_first > lim.get("gaps_first_per_run", 10 ** 9):
            why.append("%d gaps within the first %d actions > %d" % (gaps_first, first, lim["gaps_first_per_run"]))
        lines.append(("%s (%s): %s actions, %d stalls, gaps in the first %d: %s%s" % (
            os.path.basename(path), kind, r.get("actions", "?"), stalls, first, "-" if gaps_first is None else gaps_first,
            "  RED: " + "; ".join(why) if why else ""), bool(why)))
    have = {os.path.basename(p)[:-len("-result.json")] for p, _ in results}
    for name in limits.get("runs", []):
        if name not in have:
            lines.append(("%s: no result.json  RED" % name, True))
    for kind in sorted(totals):
        lim = limits.get(kind, {}).get("stalls_total", 10 ** 9)
        lines.append(("%s runs: %d stalls in all (limit %s)%s" % (kind, totals[kind], lim if lim < 10 ** 9 else "none",
                                                                 "  RED" if totals[kind] > lim else ""), totals[kind] > lim))
    return lines


def selftest():
    limits = {"first": 1000, "api": {"stalls_per_run": 8, "stalls_total": 15}, "os": {"stalls_per_run": 2, "stalls_total": 2, "gaps_first_per_run": 2}}
    six = {"first": 1000, "runs": ["pattern", "clipLaunch", "simple", "os-pattern", "os-clipLaunch", "os-simple"]}
    def run(stalls, status="timeout", gaps=None, reports=0):
        r = {"status": status, "actions": 1200, "ui_stalls": ["hang %d.txt" % i for i in range(stalls)], "sanitizer_reports": ["c"] * reports}
        if gaps is not None:
            r["gaps_after"] = gaps
        return r
    def red(*results):
        return any(bad for _, bad in judge(limits, list(results)))
    # main 03aabe0b1f (52057291546): 16 + 20 + 10 stalls; the four main runs before it: at most 3 + 6 + 1
    checks = [
        red(("clipLaunch-result.json", run(16)), ("pattern-result.json", run(20)), ("simple-result.json", run(10))),
        not red(("clipLaunch-result.json", run(3)), ("pattern-result.json", run(6)), ("simple-result.json", run(1)),
                ("os-pattern-result.json", run(0, gaps=[]))),
        red(("pattern-result.json", run(5)), ("simple-result.json", run(5)), ("clipLaunch-result.json", run(6))),  # 16 > 15
        red(("os-simple-result.json", run(0, gaps=[10, 20, 999]))) and not red(("os-simple-result.json", run(0, gaps=[10, 1000, 2000]))),
        red(("simple-result.json", run(0, status="hang"))) and red(("simple-result.json", run(0, reports=1))),
        not red(("simple-result.json", run(0))),  # (no gaps_after: a run before it)
        # (a run that wrote no result.json: red, the other five within the limits do not hide it)
        any(b for _, b in judge(six, [(n + "-result.json", run(0)) for n in six["runs"][:5]])),
        not any(b for _, b in judge(six, [(n + "-result.json", run(0)) for n in six["runs"]])),
    ]
    print("monkey_limits selftest: %s" % ("OK" if all(checks) else "FAILED %s" % checks))
    return 0 if all(checks) else 1


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    limits = json.load(open(sys.argv[1], encoding="utf-8"))
    paths = sorted(glob.glob(os.path.join(sys.argv[2], "*-result.json")))
    if not paths:
        print("monkey limits: no result.json in %s: RED" % sys.argv[2])
        return 1
    lines = judge(limits, [(p, json.load(open(p, encoding="utf-8"))) for p in paths])
    for line, _ in lines:
        print(line)
    bad = any(b for _, b in lines)
    print("monkey limits: %s" % ("RED (over the limits in %s)" % sys.argv[1] if bad else "within the limits"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
