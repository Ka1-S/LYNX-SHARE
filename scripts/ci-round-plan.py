#!/usr/bin/env python3
"""round-linux.yml's request, read strictly: scripts/ci-round-plan.py <request.json> | --selftest

  {"checks": ["selftest", "sweeps", "tests/round/my-check.sh"], "suite": "" | "all" | "<test name filter>",
   "base": "" | "<commit>", "targets": "sleepcheck perfbench", "minutes": 90}
Writes builds, checks, suite, targets and minutes to $GITHUB_OUTPUT. A wrong word stops the run: nothing is left out in silence.
"""
import json, os, re, sys

BUILT_IN = ("selftest", "sweeps", "monkey", "sleepcheck", "windows-100", "windows-150")


def plan(q, exists=os.path.isfile):
    unknown = set(q) - {"checks", "suite", "base", "targets", "minutes"}
    if unknown:
        raise ValueError("unknown: " + ", ".join(sorted(unknown)))
    checks, names = [], set()
    for c in q.get("checks", []):
        if c not in BUILT_IN and not (re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_./-]*\.sh", c) and ".." not in c and exists(c)):
            raise ValueError("%r is neither one of %s nor a .sh file of the tree" % (c, ", ".join(BUILT_IN)))
        name = c if c in BUILT_IN else re.sub(r"[^A-Za-z0-9_-]", "-", os.path.basename(c)[:-3])
        if name in names:
            raise ValueError("%s is asked twice" % name)
        names.add(name)
        checks.append({"name": name, "run": c})
    suite, base, minutes = q.get("suite", ""), q.get("base", ""), int(q.get("minutes", 90))
    if not re.fullmatch(r"[A-Za-z0-9_,.*-]*", suite):
        raise ValueError("suite: a test name filter, not %r" % suite)
    if base and not re.fullmatch(r"[0-9a-f]{40}", base):
        raise ValueError("base: a full commit id, not %r" % base)
    if not 5 <= minutes <= 330:
        raise ValueError("minutes: 5 to 330")
    targets = ["LYNX"] + [t for t in q.get("targets", "").split() if t != "LYNX"]
    if "sleepcheck" in names and "sleepcheck" not in targets:
        targets.append("sleepcheck")
    if any(not re.fullmatch(r"[A-Za-z0-9_]+", t) for t in targets):
        raise ValueError("targets: CMake target names")
    builds = [{"name": "head", "ref": ""}] + ([{"name": "base", "ref": base}] if base else [])
    if not checks and suite and not base and len(targets) == 1:
        builds = []  # (the suite alone builds its own core)
    return {"builds": builds, "checks": checks, "suite": suite, "targets": " ".join(targets), "minutes": minutes}


def selftest():
    yes = lambda p: True
    p = plan({"checks": ["selftest", "tests/a/b.sh"], "suite": "all", "base": "a" * 40}, yes)
    ok = [c["name"] for c in p["checks"]] == ["selftest", "b"] and len(p["builds"]) == 2 and p["targets"] == "LYNX"
    ok = ok and plan({"suite": "Opus"})["builds"] == [] and len(plan({})["builds"]) == 1
    ok = ok and plan({"checks": ["sleepcheck"]})["targets"] == "LYNX sleepcheck"
    for bad in ({"checks": ["slefcheck"]}, {"checks": ["../x.sh"]}, {"checks": ["a;b.sh"]}, {"suite": "$(x)"}, {"base": "HEAD"}, {"targets": "a -b"},
                {"minutes": 999}, {"chekcs": []}, {"checks": ["selftest", "selftest"]}):
        try:
            plan(bad, yes)
            ok = False
            print("accepted:", bad)
        except ValueError:
            pass
    print("ci-round-plan selftest: " + ("OK" if ok else "FAILED"))
    return 0 if ok else 1


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    try:
        out = plan(json.load(open(sys.argv[1], encoding="utf-8")))
    except (OSError, ValueError) as e:
        print("::error::round request: %s" % e)
        return 1
    lines = "".join("%s=%s\n" % (k, v if isinstance(v, (str, int)) else json.dumps(v)) for k, v in out.items())
    print(lines, end="")
    with open(os.environ.get("GITHUB_OUTPUT", os.devnull), "a") as f:
        f.write(lines)
    return 0


if __name__ == "__main__":
    sys.exit(main())
