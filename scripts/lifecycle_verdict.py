#!/usr/bin/env python3
"""Verdict of one --hostlifecycle report (engine/HostingTests.cpp): passes when "scan" passed and no case failed, except
the cases named with --report, which are printed but do not fail it (round 191h-C, L-hostingGate e2fc87: an Audio Unit's
params read-back asks the plugin, which may snap values to its own grid).

    scripts/lifecycle_verdict.py <report.json> [--report case,case]
"""
import json
import sys


def main(argv):
    if len(argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    report_only = set()
    if "--report" in argv:
        report_only = {c for c in argv[argv.index("--report") + 1].split(",") if c}
    try:
        r = json.load(open(argv[1]))
    except (OSError, ValueError) as e:
        print("lifecycle: no report (%s)" % e)
        return 1
    cases = r.get("cases", {})
    failed = [k for k, v in cases.items() if v.get("status") == "fail"]
    gated = [k for k in failed if k not in report_only]
    for k in failed:
        print("lifecycle: %s failed%s: %s" % (k, " (reported, not gated)" if k in report_only else "",
                                             json.dumps({a: b for a, b in cases[k].items() if a != "status"})))
    if cases.get("scan", {}).get("status") != "pass":
        print("lifecycle: the scan did not pass")
        return 1
    print("lifecycle: %s (%d cases, %d failed, %d of them gated)" % ("FAILED" if gated else "passed", len(cases), len(failed), len(gated)))
    return 1 if gated else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
