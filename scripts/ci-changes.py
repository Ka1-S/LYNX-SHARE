#!/usr/bin/env python3
"""Does this push need the code jobs? (tests.yml and windows-selftest.yml; round 192d)

  scripts/ci-changes.py <workflow file, e.g. tests.yml>      prints and writes code=true|false to $GITHUB_OUTPUT
  scripts/ci-changes.py --selftest

code=false only when the newest commit in this push's history that this workflow passed on differs from the pushed one in
nothing but website/, docs/, store/ and Markdown files (or in nothing at all: a new branch on a commit that is green).
"Passed on": a finished, successful run of the same workflow, started by a push or by hand (a scheduled run has fewer
jobs), on this branch or on main; for main only main's own (it has jobs the other branches skip), and for wip/int* and
wip/rollup* the same. Until this round the push before was compared: when a documentation push cancelled the run of a code
push, that code was never tested. Anything unknown (no answer from GitHub, no such run in the last 200 commits, a pull
request) means code=true.
"""
import json, os, re, subprocess, sys, urllib.request

DOCS = re.compile(r"^(website|docs|store)/|\.md$")


def decide(event, branch, history, runs, changed):
    """history: commits, newest first; runs: the API's; changed(a): files that differ between commit a and the pushed one."""
    if event != "push":
        return True, "event %s: run" % event
    own_only = branch == "main" or branch.startswith(("wip/int", "wip/rollup"))
    branches = {branch} if own_only else {branch, "main"}
    green = {r["head_sha"]: r for r in runs if r.get("status") == "completed" and r.get("conclusion") == "success"
             and r.get("event") in ("push", "workflow_dispatch") and r.get("head_branch") in branches}
    for sha in history:
        if sha in green:
            files = changed(sha)
            code = [f for f in files if not DOCS.search(f)]
            text = "since %s (green on %s, run %s): %d files changed, %d of them code" % (
                sha[:10], green[sha]["head_branch"], green[sha].get("id"), len(files), len(code))
            return bool(code), text
    return True, "no green run in the last %d commits: run" % len(history)


def api(path):
    q = urllib.request.Request(os.environ.get("GITHUB_API_URL", "https://api.github.com") + path,
                               headers={"Authorization": "Bearer " + os.environ["GH_TOKEN"], "Accept": "application/vnd.github+json"})
    with urllib.request.urlopen(q, timeout=60) as f:
        return json.load(f)


def git(*a):
    return subprocess.run(["git", *a], check=True, capture_output=True, text=True).stdout


def selftest():
    run = lambda sha, **k: dict({"head_sha": sha, "head_branch": "wip/a", "status": "completed", "conclusion": "success", "event": "push"}, **k)
    files = {"c1": ["src/a.cpp", "docs/x.md"], "c2": ["docs/x.md", "README.md", "website/a.html"], "c3": []}
    d = lambda branch, runs, event="push": decide(event, branch, ["c3", "c2", "c1"], runs, lambda s: files[s])[0]
    cases = [
        ("documentation only since a green run", d("wip/a", [run("c2")]), False),
        ("code since the last green run", d("wip/a", [run("c1")]), True),
        ("the code push's run was cancelled by the documentation push", d("wip/a", [run("c2", conclusion="cancelled"), run("c1")]), True),
        ("a red run does not count", d("wip/a", [run("c2", conclusion="failure")]), True),
        ("a run in progress does not count", d("wip/a", [run("c2", status="in_progress", conclusion=None)]), True),
        ("the same commit, green on main", d("wip/a", [run("c3", head_branch="main")]), False),
        ("another work branch's run does not count", d("wip/a", [run("c3", head_branch="wip/b")]), True),
        ("main needs its own run", d("main", [run("c3")]), True),
        ("main after its own green run", d("main", [run("c2", head_branch="main")]), False),
        ("an integration branch needs its own run", d("wip/int1", [run("c3", head_branch="main")]), True),
        ("a scheduled run does not count", d("main", [run("c3", head_branch="main", event="schedule")]), True),
        ("a pull request always runs", d("wip/a", [run("c3")], "pull_request"), True),
        ("no runs at all", d("wip/a", []), True)]
    bad = [name for name, got, want in cases if got is not want]
    print("ci-changes selftest: %d cases, %s" % (len(cases), "OK" if not bad else "FAILED: " + "; ".join(bad)))
    return 1 if bad else 0


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    workflow, event, branch = sys.argv[1], os.environ["GITHUB_EVENT_NAME"], os.environ.get("GITHUB_REF_NAME", "")
    code, why = True, ""
    try:
        if event == "push":
            history = git("rev-list", "--max-count=200", "HEAD").split()
            base = "/repos/%s/actions/workflows/%s/runs?status=success&per_page=100&branch=" % (os.environ["GITHUB_REPOSITORY"], workflow)
            runs = [r for b in sorted({branch, "main"}) for r in api(base + urllib.request.quote(b, safe=""))["workflow_runs"]]
            code, why = decide(event, branch, history, runs, lambda sha: git("diff", "--name-only", "--no-renames", sha, "HEAD").splitlines())
        else:
            code, why = decide(event, branch, [], [], None)
    except Exception as e:  # an answer we do not have must not skip a test
        code, why = True, "could not be found out (%s): run" % e
    print(why)
    print("code=%s" % str(code).lower())
    with open(os.environ.get("GITHUB_OUTPUT", os.devnull), "a") as f:
        f.write("code=%s\n" % str(code).lower())
    with open(os.environ.get("GITHUB_STEP_SUMMARY", os.devnull), "a") as f:
        f.write("%s: %s\n" % ("Code jobs run" if code else "Code jobs skipped", why))
    return 0


if __name__ == "__main__":
    sys.exit(main())
