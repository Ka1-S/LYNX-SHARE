#!/usr/bin/env python3
"""audit-bugcatch.py: bugs fixed per audit item, whether the fix added a test, and which gate caught it (L.md §5).

Inputs (all read-only):
  * ``git log <since>..<ref>`` of the repository (fix commits, their files, the release each landed in);
  * the commits whose diff adds or removes ``TEST (`` blocks under tests/ or selftest / engine checks (``git log -G``);
  * CHANGELOG.md "Fixed" bullets per release (a bug that shipped in an earlier release: caught in the field);
  * GitHub issues (190we's ``gh-all.json``: number, title, labels, dates);
  * ``INVENTORY.tsv``: the ``code`` column as file owners (a file may belong to several items), item names for the
    commit-subject match.

What counts:
  * fix commit: the subject says fix / bug / crash / hang / freeze / regression / leak / "no longer" / wrong / broken, or
    it names a GitHub issue labelled ``bug``;
  * test added: the commit adds or removes a ``TEST (`` line, or adds a file under tests/, ``src/*Check*.inc`` or
    ``src/engine/*Test.cpp``; test touched: it changes such a file;
  * caught in the field: the commit names a GitHub issue (a fix of a reported issue), says "crash report" / "reported" / "Discord", or its
    issue is in a CHANGELOG Fixed bullet; otherwise caught before release (by a round / gate: the gate is guessed from
    the subject: sanitizer, monkey, fuzz, selftest, gold, perf / paint gate, corpus, CI, else "round review");
  * "a gate covers it today": test added or touched in the fix (the class can no longer come back silently).

Outputs: ``<root>/evidence/L/bugcatch.json`` (per commit, per item, per domain, overall catch rates; trend input) and,
with ``--card-lines``, one dimension-6 evidence line per item (or for ``--item``).

usage:
  audit-bugcatch.py [--since v0.1.25-alpha] [--ref origin/main] [--repo PATH] [--issues gh-all.json] [--root DIR]
                    [--out FILE] [--card-lines] [--item ID] [--selftest]
"""
from __future__ import annotations

import argparse
import collections
import json
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

FIX_RE = re.compile(r"(?i)\bfix(e[sd])?\b|\bbug|crash|\bhang|freez|regression|\bleak|no longer|\bwrong\b|\bbroken\b|segfault|deadlock")
NOT_FIX_RE = re.compile(r"(?i)^(merge|revert)\b|release texts|changelog only|^(docs?|site|tests?|texts|readme|wiki)\b[^:]*:")
FIELD_RE = re.compile(r"(?i)crash report|reported by|\breported\b|discord|from your reports|user report")
GATE_RES = [
    ("sanitizer", r"(?i)sanitiz|\basan\b|ubsan|tsan"), ("ui-monkey", r"(?i)monkey"), ("fuzz", r"(?i)fuzz"),
    ("selftest", r"(?i)self-?test"), ("gold", r"(?i)\bgold\b"), ("perf/paint gate", r"(?i)perf gate|paint gate|perf-gate|paint-gate|callgrind"),
    ("corpus", r"(?i)corpus"), ("CI", r"(?i)\bCI\b|workflow"), ("menu sweep", r"(?i)menu sweep|menu walk"),
]
TEST_PATH_RE = re.compile(r"^(tests/|src/[^/]*Check[^/]*\.inc$|src/engine/[^/]*Test\.cpp$|src/[^/]*Shot[^/]*\.inc$)")
ISSUE_RE = re.compile(r"#(\d{1,4})\b")


def git(repo, *args, timeout=300) -> str:
    return subprocess.run(["git", "-C", str(repo)] + list(args), capture_output=True, text=True, timeout=timeout,
                          errors="replace").stdout


# ------------------------------------------------------------------------------------------------- owners
def owner_map(inv: al.Inventory):
    """(exact path → items, path prefix → items, name regex per item) from the inventory's code column."""
    exact, prefix, names = collections.defaultdict(set), [], {}
    for iid, r in inv.items.items():
        toks = r.get("code", "").split()
        i = 0
        while i < len(toks):
            t = toks[i]
            if t == "enum":
                i += 2
                continue
            i += 1
            t = t.lstrip("!")
            if t in ("-", "") or "/" not in t:
                continue
            rel = t if t.startswith(("src/", "tests/", "scripts/", "tools/", "docs/", ".github/", "server/", "resources/")) else "src/" + t
            if rel.endswith("/*"):
                prefix.append((rel[:-1], iid))
            elif os.path.splitext(rel)[1]:
                exact[rel].add(iid)
            else:
                prefix.append((rel + ".", iid))  # a stem: src/core/FlpImport → src/core/FlpImport.cpp/.h/.inc
        nm = r.get("name", "")
        base = re.split(r"[(/,]", nm)[0].strip()
        if len(base) >= 5 and r["domain"] in "AB":
            names[iid] = re.compile(r"(?<![A-Za-z])" + re.escape(base) + r"(?![A-Za-z])", re.I)
    return exact, prefix, names


def items_for(files, subject, owners) -> tuple[set, str]:
    exact, prefix, names = owners
    hit = set()
    for f in files:
        if TEST_PATH_RE.match(f) or f.startswith(("tools/testplugin/", "CHANGELOG", "resources/i18n/")):
            continue  # tests, the changelog and translation tables say nothing about which item had the bug
        hit |= exact.get(f, set())
        for p, iid in prefix:
            if f.startswith(p):
                hit.add(iid)
    if hit:
        return hit, "files"
    byname = {iid for iid, rx in names.items() if rx.search(subject)}
    return byname, ("subject" if byname else "")


# ------------------------------------------------------------------------------------------------- changelog
def changelog_fixed(path: Path) -> dict:
    """version → list of Fixed bullets (text, issue numbers)."""
    out = collections.defaultdict(list)
    if not path.exists():
        return out
    ver, infix, cur = None, False, None
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(r"^## (\d+\.\d+\.\d+(?:\.\d+)?)", line)
        if m:
            ver, infix, cur = m.group(1), False, None
            continue
        if ver is None:
            continue
        if re.match(r"^\*\*[^*]*\bFixed\b[^*]*\*\*", line):
            infix = True
            for n in ISSUE_RE.findall(line):
                pass
            continue
        if re.match(r"^\*\*[^*]+\*\*\s*$", line) or line.startswith("### "):
            infix = "Fixed" in line
            continue
        if line.startswith("- "):
            is_fix = infix or line.startswith("- Fixed")
            cur = {"text": line[2:].strip(), "issues": []} if is_fix else None
            if cur is not None:
                out[ver].append(cur)
        elif cur is not None and line.startswith("  "):
            cur["text"] += " " + line.strip()
        if cur is not None:
            cur["issues"] = sorted({int(n) for n in ISSUE_RE.findall(cur["text"])})
    return out


# ------------------------------------------------------------------------------------------------- releases
def release_of_commits(repo, since: str, ref: str) -> dict:
    tags = [t for t in git(repo, "tag", "--sort=creatordate").split() if re.match(r"^v\d+\.\d+\.\d+", t)]
    if since in tags:
        tags = tags[tags.index(since):]
    rel = {}
    for a, b in zip(tags, tags[1:]):
        for h in git(repo, "rev-list", f"{a}..{b}").split():
            rel.setdefault(h, re.sub(r"^v|-(alpha|beta)$", "", b))
    return rel


def collect(repo: Path, since: str, ref: str, inv: al.Inventory, issues: list, changelog: Path) -> dict:
    owners = owner_map(inv)
    bug_issues = {x["number"]: x for x in issues if any(l.get("name") == "bug" for l in x.get("labels", []))}
    all_issues = {x["number"]: x for x in issues}
    cl = changelog_fixed(changelog)
    cl_issues = {n: v for v, bullets in cl.items() for b in bullets for n in b["issues"]}
    tested = set(git(repo, "log", f"{since}..{ref}", "--no-merges", "-G", r"^\s*TEST\s*\(", "--format=%H", "--",
                     "tests", "src/*Check*.inc", "src/engine").split())
    rel = release_of_commits(repo, since, ref)
    raw = git(repo, "log", f"{since}..{ref}", "--no-merges", "--format=%x1e%H%x1f%ct%x1f%s", "--name-status")
    commits = []
    for chunk in raw.split("\x1e"):
        if not chunk.strip():
            continue
        head, _, body = chunk.partition("\n")
        h, ct, subj = (head.split("\x1f") + ["", ""])[:3]
        files = []
        added_test = False
        touched_test = False
        for ln in body.splitlines():
            parts = ln.split("\t")
            if len(parts) < 2:
                continue
            st, path = parts[0], parts[-1]
            files.append(path)
            if TEST_PATH_RE.match(path):
                touched_test = True
                if st.startswith("A"):
                    added_test = True
        refs = [int(n) for n in ISSUE_RE.findall(subj)]
        is_fix = bool(FIX_RE.search(subj)) and not NOT_FIX_RE.search(subj)
        if any(n in bug_issues for n in refs):
            is_fix = True
        if not is_fix:
            continue
        field = (any(n in all_issues or n in cl_issues for n in refs) or bool(FIELD_RE.search(subj)))
        gate = next((g for g, rx in GATE_RES if re.search(rx, subj)), "round review")
        its, how = items_for(files, subj, owners)
        commits.append({
            "commit": h[:10], "time": int(ct or 0), "subject": subj[:200], "release": rel.get(h, "unreleased"),
            "issues": refs, "bug_issues": [n for n in refs if n in bug_issues],
            "test_added": h in tested or added_test, "test_touched": touched_test,
            "caught": "field" if field else "pre-release", "gate": "user report" if field else gate,
            "items": sorted(its), "attributed_by": how, "files": len(files),
        })
    return {"commits": commits, "changelog_fixed": {v: len(b) for v, b in cl.items()},
            "bug_issues_closed": sum(1 for x in bug_issues.values() if x.get("state") == "CLOSED"),
            "bug_issues_open": sum(1 for x in bug_issues.values() if x.get("state") == "OPEN"),
            "issues_known": len(all_issues)}


def summarise(data: dict, inv: al.Inventory) -> dict:
    def agg(cs):
        n = len(cs)
        ta = sum(1 for c in cs if c["test_added"])
        tt = sum(1 for c in cs if c["test_touched"] and not c["test_added"])
        fld = sum(1 for c in cs if c["caught"] == "field")
        return {"fixes": n, "test_added": ta, "test_touched_only": tt, "no_test": n - ta - tt, "field": fld,
                "pre_release": n - fld,
                "covered_today_pct": round(100.0 * (ta + tt) / n, 1) if n else None,
                "caught_pre_release_pct": round(100.0 * (n - fld) / n, 1) if n else None,
                "by_release": dict(collections.Counter(c["release"] for c in cs)),
                "by_gate": dict(collections.Counter(c["gate"] for c in cs))}
    cs = data["commits"]
    per_item = collections.defaultdict(list)
    for c in cs:
        for i in c["items"]:
            per_item[i].append(c)
    per_dom = collections.defaultdict(list)
    for c in cs:
        for d in sorted({al.domain_of(i) for i in c["items"]}) or ["unattributed"]:
            per_dom[d].append(c)
    items = {}
    for i, lst in per_item.items():
        a = agg(lst)
        a["commits"] = [c["commit"] for c in lst][:50]
        items[i] = a
    return {"overall": agg(cs), "domains": {d: agg(v) for d, v in sorted(per_dom.items())}, "items": items,
            "unattributed": sum(1 for c in cs if not c["items"])}


def card_line(iid: str, a: dict | None, build: str, date: str, since: str) -> str:
    if not a:
        return (f"{iid}\tbugs fixed 0 since {since} (no fix commit attributed to its files) {al.EM_DASH} "
                f"`audit-bugcatch.py --item {iid}` {al.EM_DASH} {build} {al.EM_DASH} {date}")
    return (f"{iid}\tbugs fixed {a['fixes']} since {since} (test added {a['test_added']}, test touched {a['test_touched_only']}, "
            f"none {a['no_test']}; field-reported {a['field']}, caught pre-release {a['pre_release']}) "
            f"{al.EM_DASH} `audit-bugcatch.py --item {iid}` {al.EM_DASH} {build} {al.EM_DASH} {date}")


def find_issues_file() -> Path | None:
    for p in (Path("/mnt/e/lynx-work/audit035_190we/gh-all.json"), al.AUDIT_ROOT / "evidence/L/gh-all.json"):
        if p.exists():
            return p
    return None


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    al.add_common_args(ap)
    ap.add_argument("--repo", default=str(al.REPO))
    ap.add_argument("--since", default="v0.1.25-alpha")
    ap.add_argument("--ref", default="origin/main")
    ap.add_argument("--issues", help="GitHub issues JSON (default: 190we gh-all.json)")
    ap.add_argument("--out", help="default <root>/evidence/L/bugcatch.json")
    ap.add_argument("--card-lines", action="store_true", help="print one dimension-6 evidence line per item (ID<TAB>line)")
    ap.add_argument("--item", help="only this item's line (with --card-lines)")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    root = Path(a.root)
    inv = al.Inventory(root)
    ip = Path(a.issues) if a.issues else find_issues_file()
    issues = json.loads(ip.read_text()) if ip and ip.exists() else []
    data = collect(Path(a.repo), a.since, a.ref, inv, issues, Path(a.repo) / "CHANGELOG.md")
    summ = summarise(data, inv)
    build = al.git_build(a.repo)
    out = {"tool": "audit-bugcatch.py", "args": f"--since {a.since} --ref {a.ref}", "build": build, "date": al.today(),
           "machine": al.machine(), "issues_file": str(ip) if ip else None, **{k: v for k, v in data.items() if k != "commits"},
           "summary": summ, "commits": data["commits"]}
    op = Path(a.out) if a.out else root / "evidence" / "L" / "bugcatch.json"
    al.write_json(op, out)
    o = summ["overall"]
    print(f"fix commits {o['fixes']} since {a.since}: test added {o['test_added']}, touched {o['test_touched_only']}, "
          f"none {o['no_test']}; covered today {o['covered_today_pct']} %; field {o['field']}, pre-release {o['pre_release']} "
          f"({o['caught_pre_release_pct']} % caught before release); unattributed {summ['unattributed']} → {op}")
    if a.card_lines:
        ids = [a.item] if a.item else sorted(inv.items)
        for iid in ids:
            print(card_line(iid, summ["items"].get(iid), build, al.today(), a.since))
    return 0


def selftest():
    with al.SelfTest("audit-bugcatch") as t:
        repo = t.tmp / "repo"
        repo.mkdir()
        g = lambda *x: subprocess.run(["git", "-C", str(repo)] + list(x), capture_output=True, text=True,
                                      env={**os.environ, "GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@t",
                                           "GIT_COMMITTER_NAME": "t", "GIT_COMMITTER_EMAIL": "t@t"})
        g("init", "-q", "-b", "main")
        (repo / "src/core").mkdir(parents=True)
        (repo / "tests").mkdir()

        def commit(msg, files):
            for f, txt in files.items():
                p = repo / f
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text(txt)
            g("add", "-A")
            g("commit", "-q", "-m", msg)

        commit("start", {"src/core/Foo.cpp": "a\n", "CHANGELOG.md": "# x\n"})
        g("tag", "v0.1.25-alpha")
        commit("#7: Foo no longer crashes on load", {"src/core/Foo.cpp": "b\n", "tests/FooTests.inc": "TEST (foo)\n"})
        commit("Bar: fix a wrong gain (sanitizer run)", {"src/core/Bar.cpp": "c\n"})
        commit("Add a feature", {"src/core/Foo.cpp": "d\n"})
        g("tag", "v0.1.26-alpha")
        commit("Foo: fix the fade (round 190zz)", {"src/core/Foo.h": "e\n"})
        (repo / "CHANGELOG.md").write_text("## 0.1.26 alpha\n\n**Fixed**\n- Foo no longer crashes (#7).\n")
        root = t.tmp / "audit"
        root.mkdir()
        al.write_tsv(root / "INVENTORY.tsv", [
            {"id": "A-Foo", "domain": "A", "name": "Foo synth", "code": "core/Foo enum foo"},
            {"id": "B-Bar", "domain": "B", "name": "Bar", "code": "src/core/Bar.cpp"}],
            ["id", "domain", "name", "code"])
        issues = [{"number": 7, "state": "CLOSED", "title": "Foo crash", "labels": [{"name": "bug"}]}]
        (t.tmp / "issues.json").write_text(json.dumps(issues))
        out = t.tmp / "bc.json"
        import contextlib
        import io
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = main(["--repo", str(repo), "--ref", "HEAD", "--root", str(root), "--issues", str(t.tmp / "issues.json"),
                       "--out", str(out), "--card-lines"])
        t.check(rc == 0, "runs")
        d = json.loads(out.read_text())
        o = d["summary"]["overall"]
        t.check(o["fixes"] == 3, f"3 fix commits (got {o['fixes']})")
        t.check(o["test_added"] == 1 and o["field"] == 1, f"1 test added, 1 field (got {o['test_added']}, {o['field']})")
        foo = d["summary"]["items"].get("A-Foo", {})
        t.check(foo.get("fixes") == 2, "A-Foo owns 2 fixes (stem match core/Foo → Foo.cpp and Foo.h)")
        bar = [c for c in d["commits"] if "Bar" in c["subject"]][0]
        t.check(bar["gate"] == "sanitizer" and bar["items"] == ["B-Bar"], "gate guessed from the subject, exact path owner")
        rels = {c["subject"][:3]: c["release"] for c in d["commits"]}
        t.check(rels.get("#7:") == "0.1.26" and rels.get("Foo") == "unreleased", f"releases {rels}")
        t.check("A-Foo\tbugs fixed 2" in buf.getvalue() and al.EM_DASH in buf.getvalue(), "card line printed")


if __name__ == "__main__":
    sys.exit(main())
