#!/usr/bin/env python3
"""The last step of a job with checks (round 192d): red when one of its steps did not run and had no reason of its own.

    STEPS='${{ toJSON(steps) }}' scripts/ci-all-ran.py <workflow file> <job id>        | --selftest

Tests 51925374291: the upload of the editor pictures timed out at GitHub, and the Mac's hosting checks after it never ran. Uploads
before a check now have continue-on-error, and this step names whatever still did not run (GitHub only greys it out).
A step's own reason is its `if:` when that asks for more than the machine: `runner.os == 'Linux'` on a Mac, `steps.x.outcome ==
'failure'`. "An earlier step failed" is none. Every `run:` step before this one needs an `id:` (without one GitHub does not tell its
outcome); uploads and caches are not checks. No YAML module: the Macs have none.
"""
import json, os, re, sys

ALWAYS = ("", "always()", "!cancelled()", "success()", "success() || failure()")


def steps_of(text, job):
    """[(name, id, if, is a run step)] of the job, up to the step that calls this file."""
    lines = text.split("\n")
    start = next((i for i, x in enumerate(lines) if x == "  %s:" % job), None)
    if start is None:
        raise ValueError("no job " + job)
    out, step, in_steps = [], None, False
    for x in lines[start + 1:]:
        if re.match(r"  [\w-]+:", x):
            break
        if x == "    steps:":
            in_steps = True
            continue
        if not in_steps or not x.strip() or x.lstrip().startswith("#"):
            continue
        m = re.match(r"(      - |        )([a-z-]+):\s*(.*)$", x)
        if x.startswith("      - "):
            step = {}
            out.append(step)
        if m:
            step[m.group(2)] = m.group(3).strip()
        elif step is not None and "ci-all-ran.py" in x:
            step["last"] = True
        if step is not None and "ci-all-ran.py" in x:
            step["last"] = True
    cut = next((i for i, s in enumerate(out) if s.get("last")), None)
    if cut is None:
        raise ValueError("job %s does not call ci-all-ran.py" % job)
    return [(s.get("name") or s.get("uses") or s.get("run", "")[:60], s.get("id", ""), s.get("if", ""), "run" in s) for s in out[:cut]]


def should_run(cond, runner, context={}):
    """True: this machine has to run it; False: it has a reason of its own not to. `steps.build.outcome == 'success'` is one only
    when the build did fail (which is red by itself)."""
    cond = re.sub(r"^\$\{\{\s*(.*?)\s*\}\}$", r"\1", cond.strip().strip('"'))
    if cond in ALWAYS:
        return True
    if "||" in cond or "(" in re.sub(r"\b(always|cancelled|success)\(\)", "", cond):
        return False
    for term in (t.strip() for t in cond.split("&&")):
        m = re.fullmatch(r"runner\.os (==|!=) '(\w+)'", term)
        if m and (m.group(2) == runner) == (m.group(1) == "=="):
            continue
        m = re.fullmatch(r"steps\.([\w-]+)\.outcome == 'success'", term)
        if m and context.get(m.group(1), {}).get("outcome") == "success":
            continue
        if term not in ALWAYS:
            return False
    return True


def skipped_after_red(text, job):
    """Checks that GitHub skips after any earlier red step while judge() demands them (round 196t, QUEUE-0.1.37 line 250: the
    ARA step had `if: runner.os == 'Linux'` only, so a red check before it skipped it and turned this step red as well, and its
    own result was lost). A run step after the build that names `runner.os` must also say `!cancelled()` or `always()`."""
    steps = steps_of(text, job)
    build = next((i for i, s in enumerate(steps) if s[1] == "build"), None)
    if build is None:
        return []
    out = []
    for name, id_, cond, is_run in steps[build + 1:]:
        if is_run and "runner.os" in cond and "!cancelled()" not in cond and "always()" not in cond \
                and any(should_run(cond, os_) for os_ in ("Linux", "macOS", "Windows")):
            out.append(name)
    return out


def judge(text, job, context, runner):
    bad, ran = [], 0
    for name, id_, cond, is_run in steps_of(text, job):
        if not is_run or not should_run(cond, runner, context):
            continue
        if not id_:
            bad.append("%s: has no id, nobody can tell whether it ran" % name)
        elif context.get(id_, {}).get("outcome", "skipped") == "skipped":
            bad.append("%s: did not run" % name)
        else:
            ran += 1
    return bad, ran


SAMPLE = """jobs:
  other:
    steps:
      - run: nothing
  app:
    env:
      A: b
    steps:
      - uses: actions/checkout@v5
      - name: Build
        id: build
        run: make
      - name: Upload
        continue-on-error: true
        uses: actions/upload-artifact@v4
      # - name: a comment
      - name: Linux check
        if: runner.os == 'Linux'
        id: lin
        run: |
          - name: not a step
      - name: Mac check
        if: always() && runner.os == 'macOS'
        id: mac
        run: x
      - name: Needs the build
        if: ${{ !cancelled() && steps.build.outcome == 'success' && runner.os == 'Linux' }}
        id: needs
        run: x
      - name: Only after a failure
        if: always() && steps.build.outcome == 'failure'
        id: after
        run: x
      - name: Checks all ran
        if: ${{ !cancelled() }}
        run: python3 scripts/ci-all-ran.py x app
      - name: later
        run: x
  next:
    steps:
      - run: x
"""


def selftest():
    ok, skipped = {"outcome": "success"}, {"outcome": "skipped"}
    def go(runner, text=SAMPLE, **c):
        return judge(text, "app", c, runner)
    checks = [
        go("Linux", build=ok, lin=ok, needs=ok, mac=skipped, after=skipped) == ([], 3),
        go("Linux", build=ok, lin=ok, needs=skipped)[0] == ["Needs the build: did not run"],
        go("macOS", build=ok, lin=skipped, mac=ok, after=skipped) == ([], 2),
        go("macOS", build=ok, lin=skipped, mac=skipped, after=skipped)[0] == ["Mac check: did not run"],
        go("Linux", build={"outcome": "failure"}, after=ok)[0] == ["Linux check: did not run"],
        "has no id" in go("Linux", SAMPLE.replace("        id: lin\n", ""), build=ok)[0][0],
        should_run("${{ !cancelled() }}", "Linux") and not should_run("failure() && runner.os == 'Linux'", "Linux"),
        not should_run("always() && (a || b)", "Linux"),
        skipped_after_red(SAMPLE, "app") == ["Linux check"],
        skipped_after_red(SAMPLE.replace("if: runner.os == 'Linux'", "if: ${{ !cancelled() && runner.os == 'Linux' }}"), "app") == [],
    ]
    # every workflow that calls this file has an id on each check
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".github", "workflows")
    used = 0
    for f in sorted(os.listdir(here)):
        text = open(os.path.join(here, f), encoding="utf-8").read()
        for job in re.findall(r"ci-all-ran\.py \.github/workflows/%s ([\w-]+)" % re.escape(f), text):
            used += 1
            no_id = [n for n, i, _, r in steps_of(text, job) if r and not i]
            checks.append(not no_id)
            if no_id:
                print("%s, job %s: no id: %s" % (f, job, ", ".join(no_id)))
            late = skipped_after_red(text, job)
            checks.append(not late)
            if late:
                print("%s, job %s: skipped after any red step (add !cancelled() && steps.build.outcome == 'success'): %s"
                      % (f, job, ", ".join(late)))
    print("ci-all-ran selftest: %s (%d jobs use it)" % ("OK" if all(checks) else "FAILED %s" % checks, used))
    return 0 if all(checks) else 1


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    text = open(sys.argv[1], encoding="utf-8").read()
    bad, ran = judge(text, sys.argv[2], json.loads(os.environ["STEPS"]), os.environ["RUNNER_OS"])
    for b in bad:
        print("::error::" + b)
    print("steps that ran: %d; without a reason not run: %d" % (ran, len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
