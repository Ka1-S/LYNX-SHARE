#!/usr/bin/env python3
"""fieldbug-gate.py: every fixed field bug of a release has a regression test (audit 0.1.35 L-releaseProcess fb8a56, round 191h).

Only 9 % of 0.1.25 … 0.1.34's fixes were caught by an automatic gate, and 49 % of the fixes added no test at all
(scripts/audit/audit-bugcatch.py). This turns the release checklist's rule "a regression test per fixed field bug" into a
check that a script runs and that fails:

  * a *field bug* is a GitHub issue labelled ``bug`` (the reporters' bugs), or a fix commit whose subject says it came
    from the field (crash report, Discord, "reported");
  * its *fix commits* are the commits of the range (``<since>..<ref>``, no merges) whose subject names the issue (``#123``)
    and reads as a fix (fix / bug / crash / hang / regression / leak / "no longer" / wrong / broken …), or that name a
    ``bug`` issue at all;
  * it is *covered* when one commit of the range that names the issue adds or changes a test: a file under ``tests/``,
    a self-test check (``src/*.inc``: the check, shot and test code Main.cpp includes), an engine test (``src/engine/*Test*.cpp``),
    a CI workflow step (``.github/workflows/``) or a gate's data (``tests/gold/``, ``tests/perf/``, ``tests/corpus/``);
    a commit without an issue number is covered by its own files only;
  * or it is listed in ``tests/fieldbug-exceptions.tsv`` (``#<issue>`` or a commit prefix, a TAB, the reason: a text-only
    fix, a fix that only a person can see on a given machine …). The reason is printed in the report.

usage:
  fieldbug-gate.py [--since <tag>] [--ref HEAD] [--repo .] [--issues gh.json] [--exceptions FILE] [--report FILE]
                   [--report-only] [--selftest]

  --since        the previous release's tag (default: the newest v* tag that is an ancestor of --ref)
  --issues       GitHub issues as `gh issue list --state all --limit 2000 --json number,title,labels,state` writes them
                 (default: that command is run; without gh and without the file only subject-marked field fixes count)
  --report-only  print the table, exit 0 even with uncovered fixes (for a first run on a range of old history)

Exit: 0 when every field-bug fix is covered or excepted, 1 when one is not, 2 on a usage / git error.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile

FIX_RE = re.compile(r"(?i)\bfix(e[sd])?\b|\bbug|crash|\bhang|freez|regression|\bleak|no longer|\bwrong\b|\bbroken\b|segfault|deadlock")
NOT_FIX_RE = re.compile(r"(?i)^(merge|revert)\b|release texts|changelog only")
FIELD_RE = re.compile(r"(?i)crash report|reported by|\breported\b|discord|from your reports|user report")
ISSUE_RE = re.compile(r"(?<![\w/])#(\d{1,5})\b")
TEST_RE = re.compile(r"^(tests/|src/[^/]+\.inc$|src/engine/[^/]*Test[^/]*\.cpp$|\.github/workflows/)")


def git(repo: str, *args: str) -> str:
    r = subprocess.run(["git", "-C", repo] + list(args), capture_output=True, text=True, errors="replace")
    if r.returncode != 0:
        raise RuntimeError("git " + " ".join(args) + ": " + r.stderr.strip())
    return r.stdout


def previous_tag(repo: str, ref: str) -> str:
    out = git(repo, "describe", "--tags", "--abbrev=0", "--match", "v[0-9]*", ref + "^")
    return out.strip()


def load_issues(path: str | None) -> list:
    if path:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    try:
        r = subprocess.run(["gh", "issue", "list", "--state", "all", "--limit", "2000", "--json", "number,title,labels,state"],
                           capture_output=True, text=True, timeout=120)
        return json.loads(r.stdout) if r.returncode == 0 and r.stdout.strip() else []
    except (OSError, subprocess.TimeoutExpired, ValueError):
        return []


def load_exceptions(path: str | None) -> dict:
    out = {}
    if path and os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.rstrip("\r\n")
                if not line.strip() or line.startswith("#!") or line.startswith("# "):
                    continue
                key, _, why = line.partition("\t")
                out[key.strip()] = why.strip() or "(no reason given)"
    return out


def commits_of(repo: str, since: str, ref: str) -> list:
    raw = git(repo, "log", f"{since}..{ref}", "--no-merges", "--format=%x1e%H%x1f%s", "--name-only")
    out = []
    for chunk in raw.split("\x1e"):
        if not chunk.strip():
            continue
        head, _, body = chunk.partition("\n")
        h, _, subj = head.partition("\x1f")
        files = [ln.strip() for ln in body.splitlines() if ln.strip()]
        out.append({"commit": h, "subject": subj, "issues": sorted({int(n) for n in ISSUE_RE.findall(subj)}),
                    "tests": any(TEST_RE.match(f) for f in files)})
    return out


def mentioned_in_tests(repo: str, since: str, ref: str, issue: int) -> bool:
    """A test file of the range whose changed lines name the issue ("#478" in a check's text): the fix and its test may
    have landed in commits with other subjects."""
    out = git(repo, "log", f"{since}..{ref}", "--no-merges", "--format=%H", "-G", rf"#{issue}([^0-9]|$)", "--",
              "tests", ":(glob)src/*.inc", ":(glob)src/engine/*Test*.cpp")
    return bool(out.strip())


def evaluate(commits: list, issues: list, exceptions: dict, mentioned=lambda n: False) -> list:
    bug = {x["number"]: x for x in issues if any(l.get("name") == "bug" for l in x.get("labels", []))}
    tested_issue = set()
    for c in commits:
        if c["tests"]:
            tested_issue.update(c["issues"])
    rows = []
    for c in commits:
        subj = c["subject"]
        names_bug = [n for n in c["issues"] if n in bug]
        fixish = bool(FIX_RE.search(subj)) and not NOT_FIX_RE.search(subj)
        field_words = bool(FIELD_RE.search(subj))
        if not (names_bug or (fixish and field_words)):
            continue
        keys = [f"#{n}" for n in (names_bug or c["issues"])]
        excepted = next((exceptions[k] for k in keys if k in exceptions), None)
        if excepted is None:
            excepted = next((why for k, why in exceptions.items() if not k.startswith("#") and len(k) >= 7 and c["commit"].startswith(k)), None)
        covered = c["tests"] or any(n in tested_issue or mentioned(n) for n in (names_bug or c["issues"]))
        rows.append({"commit": c["commit"][:10], "subject": subj[:150], "issues": keys,
                     "status": "test" if covered else ("excepted" if excepted else "NO TEST"), "why": excepted or ""})
    return rows


def report(rows: list, since: str, ref: str) -> str:
    lines = [f"field-bug fixes {since}..{ref}: {len(rows)}; with a test {sum(r['status'] == 'test' for r in rows)}, "
             f"excepted {sum(r['status'] == 'excepted' for r in rows)}, without {sum(r['status'] == 'NO TEST' for r in rows)}"]
    for r in rows:
        lines.append(f"{r['status']:8s} {r['commit']} {' '.join(r['issues']) or '-'}  {r['subject']}" + (f"  [{r['why']}]" if r["why"] else ""))
    return "\n".join(lines) + "\n"


def selftest() -> int:
    with tempfile.TemporaryDirectory() as d:
        def run(*a):
            subprocess.run(["git", "-C", d] + list(a), check=True, capture_output=True)
        run("init", "-q")
        run("config", "user.email", "t@t"), run("config", "user.name", "t")

        def commit(path, subj, text=None):
            p = os.path.join(d, path)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "a") as f:
                f.write((text or subj) + "\n")
            run("add", "-A"), run("commit", "-q", "-m", subj)
        commit("README", "start")
        run("tag", "v0.0.1")
        commit("src/a.cpp", "Fix the crash on load (#1)")                       # bug issue, test in another commit: covered
        commit("tests/ATests.inc", "Tests for #1")
        commit("src/b.cpp", "Fix the wrong colour (#2)")                        # bug issue, no test: NO TEST
        commit("src/c.cpp", "Fix the hang reported on Discord")                 # field words, no issue, no test: NO TEST
        commit("src/d.cpp", "Fix the menu (#3)")                                # issue not labelled bug: not counted
        commit("src/e.cpp", "Fix the text (#4)")                                # bug issue, excepted
        commit("src/f.cpp", "Fix the export (#5)\n")
        commit("src/Round191hCheck.inc", "Self-test check for the export (#5)")  # a selftest check covers #5
        commit("src/g.cpp", "Fix the sandbox (#6)")                             # bug issue; its test names it in the text only
        commit("src/Bugs6Check.inc", "Self-test: the sandbox block", "check (ok, \"#6: the block\");")
        issues = [{"number": n, "labels": [{"name": "bug"}] if n != 3 else [], "state": "CLOSED"} for n in (1, 2, 3, 4, 5, 6)]
        rows = evaluate(commits_of(d, "v0.0.1", "HEAD"), issues, {"#4": "text only"},
                        lambda n: mentioned_in_tests(d, "v0.0.1", "HEAD", n))
        got = {(tuple(r["issues"]), r["status"]) for r in rows}
        want = {(("#1",), "test"), (("#2",), "NO TEST"), ((), "NO TEST"), (("#4",), "excepted"), (("#5",), "test"), (("#6",), "test")}
        if got != want or previous_tag(d, "HEAD") != "v0.0.1":
            print("fieldbug-gate selftest FAILED:", sorted(got), "want", sorted(want))
            return 1
    print("fieldbug-gate selftest PASS (6 cases)")
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("--since")
    ap.add_argument("--ref", default="HEAD")
    ap.add_argument("--repo", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    ap.add_argument("--issues")
    ap.add_argument("--exceptions")
    ap.add_argument("--report")
    ap.add_argument("--report-only", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    repo = os.path.abspath(a.repo)
    try:
        since = a.since or previous_tag(repo, a.ref)
        commits = commits_of(repo, since, a.ref)
    except RuntimeError as e:
        print("fieldbug-gate:", e, file=sys.stderr)
        return 2
    exceptions = load_exceptions(a.exceptions or os.path.join(repo, "tests", "fieldbug-exceptions.tsv"))
    seen = {}
    def mentioned(n):
        if n not in seen:
            seen[n] = mentioned_in_tests(repo, since, a.ref, n)
        return seen[n]
    rows = evaluate(commits, load_issues(a.issues), exceptions, mentioned)
    text = report(rows, since, a.ref)
    sys.stdout.write(text)
    if a.report:
        with open(a.report, "w", encoding="utf-8") as f:
            f.write(text)
    missing = sum(r["status"] == "NO TEST" for r in rows)
    return 0 if (missing == 0 or a.report_only) else 1


if __name__ == "__main__":
    sys.exit(main())
