#!/usr/bin/env python3
"""One list of every step of the release checklist for one commit (round 192d): passed, failed, not run or local only.

    release_summary.py --results <folder> --repo <owner/name> --run <this run's id> --sha <commit> --out <summary.md>
    release_summary.py --check-table         every workflow, job and step the table names exists and can be red
    release_summary.py --checklist <file>    the lines of a release checklist (Markdown boxes) that have no row in the table
    release_summary.py --selftest

The table is release-steps.tsv beside this file. A row starts as "not run" and becomes "passed" only through a record of
gate_step.py that says so, or through a job or step GitHub concluded with "success". Cancelled, skipped, still running, an
unknown word, no run on this commit: all "not run", with the word. A job GitHub ended at its time limit is "failed".
The Actions API says "success" for a step with continue-on-error whatever it did, so --check-table refuses such steps.
Exit code: 0 when every step that GitHub can run has passed, 1 when one failed or did not run. For the runs of other
workflows on the commit it reads the newest one (never a pull request's) in which the step came to an end, and names the
older ones that were red.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ORDER = ("failed", "not run", "passed", "local only")
STATES = {"success": "passed", "failure": "failed", "timed_out": "failed", "startup_failure": "failed"}


def table(path=HERE / "release-steps.tsv"):
    rows = []
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line or line.startswith("#") or line.startswith("id\t"):
            continue
        cells = line.split("\t")
        if len(cells) != 5 or not cells[0] or not cells[1]:
            sys.exit(f"{path.name}:{number}: five columns expected")
        rows.append(dict(zip(("id", "where", "step", "checklist", "note"), cells)))
    if len({r["id"] for r in rows}) != len(rows):
        sys.exit(path.name + ": an id twice")
    return rows


def where(row):
    """(only this run, workflow file, job, step, step that is red instead of it, caller job)"""
    text = row["where"]
    only = text.startswith("call:")
    cells = (text[5:] if only else text).split("|")
    step, _, other = (cells[2] if len(cells) > 2 else "").partition("&!")
    return only, cells[0], cells[1], step, other, cells[3] if len(cells) > 3 else ""


def github(path, key):
    out = []
    for page in range(1, 20):
        sep = "&" if "?" in path else "?"
        text = subprocess.run(["gh", "api", f"{path}{sep}per_page=100&page={page}"], check=True, capture_output=True, text=True).stdout
        items = json.loads(text)[key]
        out += items
        if len(items) < 100:
            break
    return out


def judge(thing, limit="time limit"):
    """state and reason of a job or step of the API"""
    word = thing.get("conclusion") or thing.get("status") or "?"
    state = STATES.get(word, "not run")
    return state, "" if state == "passed" else limit if word == "timed_out" else word.replace("_", " ")


def from_jobs(jobs, name, step, other):
    job = next((j for j in jobs if j["name"] == name), None)
    if job is None:
        return None
    if not step:
        state, why = judge(job)
        return state, why, job
    steps = {}
    for s in job.get("steps") or []:
        steps.setdefault(s["name"], s)
    if other and other in steps and judge(steps[other])[0] == "failed":
        return "failed", other, job
    if step not in steps:
        state, why = judge(job)
        return ("failed" if state == "failed" else "not run"), "the job ended before this step" if state == "failed" else "no such step (job: %s)" % (why or "passed"), job
    state, why = judge(steps[step])
    if state == "not run" and judge(job)[0] == "failed":
        why += ", an earlier step failed" if why == "skipped" else ""
    return state, why, job


def collect(rows, records, api, repo, run, sha):
    own, runs, jobs_of = None, None, {}

    def jobs(run_id):
        if run_id not in jobs_of:
            jobs_of[run_id] = api(f"repos/{repo}/actions/runs/{run_id}/jobs?filter=latest", "jobs")
        return jobs_of[run_id]

    out = []
    for row in rows:
        r = dict(row, state="not run", why="", link="")
        out.append(r)
        if row["where"] == "local":
            r["state"], r["why"] = "local only", row["note"]
            continue
        if row["where"] == "here":
            rec = records.get(row["id"])
            if rec is None:
                r["why"] = "no record"
            elif rec.get("state") == "passed":
                r["state"], r["why"] = "passed", rec.get("note", "")
            elif rec.get("state") == "failed":
                r["state"], r["why"] = "failed", rec.get("why", "") + (" | " + rec["note"] if rec.get("note") else "")
            else:
                r["why"] = rec.get("why") if rec.get("state") == "skipped" else "started, never ended"
            continue
        only, workflow, job, step, other, caller = where(row)
        if caller and ":" not in caller:
            if own is None:
                own = jobs(run) if run else []
            found = from_jobs(own, f"{caller} / {job}", step, other)
            if found is None and any(j["name"] == caller for j in own):  # (a called workflow that was skipped is one job)
                found = from_jobs(own, caller, "", "")
            if found:
                r["state"], r["why"], r["link"] = found[0], found[1], found[2].get("html_url", "")
                continue
            if only:
                r["why"] = "not called in this run"
                continue
        if runs is None:
            runs = api(f"repos/{repo}/actions/runs?head_sha={sha}", "workflow_runs")
            runs = sorted((x for x in runs if x["event"] != "pull_request" and str(x["id"]) != str(run)), key=lambda x: x["created_at"], reverse=True)
        places = [(workflow, job)]
        if ":" in caller:
            outer, _, inside = caller.partition(":")
            places.append((outer, f"{inside} / {job}"))
        for file, name in places:
            these = [x for x in runs if x["path"].split("@")[0].endswith("/" + file)]
            if not these:
                continue
            tries = []
            for x in these:
                if job == "*":
                    if x["event"] != "schedule":  # (a scheduled run has fewer jobs)
                        tries.append((*judge(x), x, x))
                else:
                    found = from_jobs(jobs(x["id"]), name, step, other)
                    if found:
                        tries.append((*found, x))
                if tries and tries[-1][0] != "not run":
                    break
            if not tries:
                r["why"], r["link"] = "not in any run on this commit", these[0].get("html_url", "")
                continue
            # (the newest run in which it came to an end; when it never did, the newest run says why)
            state, why, thing, used = tries[-1] if tries[-1][0] != "not run" else tries[0]
            r["state"], r["why"], r["link"] = state, why, thing.get("html_url", "")
            if used.get("run_attempt", 1) > 1:
                r["why"] += ("; " if r["why"] else "") + "attempt %d" % used["run_attempt"]
            red = [x for x in these if x["created_at"] < used["created_at"] and judge(x)[0] == "failed"]
            if red:
                r["why"] += ("; " if r["why"] else "") + "older red run on this commit: " + ", ".join(str(x["id"]) for x in red)
            break
        else:
            r["why"] = f"no run of {workflow} on this commit"
    return out


def write(done, sha, extra=()):
    count = {s: sum(r["state"] == s for r in done) for s in ORDER}
    complete = count["failed"] == 0 and count["not run"] == 0
    head = "every step GitHub can run has passed" if complete else "NOT COMPLETE"
    md = [f"## Release checks of {sha[:10]}: {head}", "",
          f"{count['passed']} passed, {count['failed']} failed, {count['not run']} not run, {count['local only']} local only (of {len(done)})", ""]
    for state in ORDER:
        rows = [r for r in done if r["state"] == state]
        if not rows:
            continue
        md += [f"### {state.capitalize()} ({len(rows)})", "", "| Step | Id | Where | Detail |", "|---|---|---|---|"]
        for r in rows:
            place = "release PC" if r["where"] == "local" else "this run" if r["where"] == "here" else where(r)[1]
            detail = re.sub(r"\s+", " ", r["why"]).replace("|", "/").replace("`", "'")[:300]
            note = "" if state == "local only" or not r["note"] else (" " if detail else "") + "(" + r["note"] + ")"
            md.append(f"| {r['step']} | {r['id']} | {'[' + place + '](' + r['link'] + ')' if r['link'] else place} | {detail}{note} |")
        md.append("")
    md += [*extra, ""]
    return "\n".join(md), complete


def read_records(folder):
    records, extra = {}, []
    for f in sorted(Path(folder).rglob("*.json")) if folder else []:
        try:
            rec = json.loads(f.read_text(encoding="utf-8"))
        except ValueError:
            continue
        if not isinstance(rec, dict) or "state" not in rec or "id" not in rec:
            continue
        old = records.get(rec["id"])
        if old and "failed" in (old["state"], rec["state"]):  # (two records of one step: the red one counts)
            rec = old if old["state"] == "failed" else rec
        records[rec["id"]] = rec
    for f in sorted(Path(folder).rglob("machine.txt")) if folder else []:
        extra.append(f.read_text(encoding="utf-8").strip())
    return records, extra


def check_table(rows, workflows):
    import yaml  # (python3-yaml)
    bad = []

    def load(name):
        f = workflows / name
        return yaml.safe_load(f.read_text(encoding="utf-8")) if f.exists() else None

    def names(job_id, job):
        """a job's names, with its matrix"""
        name = job.get("name", job_id)
        matrix = (job.get("strategy") or {}).get("matrix")
        return re.compile(re.sub(r"\\\$\\\{\\\{.*?\\\}\\\}", ".+", re.escape(name).replace(r"\ ", " "))) if matrix or "${{" in name else re.compile(re.escape(name))

    called = load("release-checks.yml") or {"jobs": {}}
    text = (workflows / "release-checks.yml").read_text(encoding="utf-8") if (workflows / "release-checks.yml").exists() else ""
    text += "".join(p.read_text(encoding="utf-8") for p in [workflows / "windows-selftest.yml", HERE / "checks-linux.sh"] if p.exists())
    for r in rows:
        if r["where"] == "local":
            if not r["note"]:
                bad.append(r["id"] + ": local without a reason")
            continue
        if r["where"] == "here":
            stem = re.sub(r"-(100|150|0|1|2|48000|44100|instruments)$", "-", r["id"])
            if r["id"] not in text and stem not in text:
                bad.append(r["id"] + ": no step of the Release checks records it")
            continue
        _, workflow, job, step, other, caller = where(r)
        y = load(workflow)
        if y is None:
            bad.append(f"{r['id']}: no {workflow}")
            continue
        if caller and ":" not in caller:
            callers = [j for i, j in called["jobs"].items() if names(i, j).fullmatch(caller)]
            if not callers or workflow not in callers[0].get("uses", ""):
                bad.append(f"{r['id']}: no job {caller!r} in release-checks.yml calls {workflow}")
        if job == "*":
            continue
        found = [j for i, j in y["jobs"].items() if j.get("name", i) == job] or [j for i, j in y["jobs"].items() if names(i, j).fullmatch(job)]
        if not found:
            bad.append(f"{r['id']}: no job {job!r} in {workflow}")
            continue
        if found[0].get("continue-on-error"):
            bad.append(f"{r['id']}: the job goes on after an error")
        steps = {s.get("name"): s for s in found[0].get("steps", [])}
        for s in filter(None, (step, other)):
            if s not in steps:
                bad.append(f"{r['id']}: no step {s!r} in {workflow}, {job}")
        if step in steps and steps[step].get("continue-on-error") and not other:
            bad.append(f"{r['id']}: {step!r} goes on after an error: GitHub calls it a success whatever it did")
    for b in bad:
        print(b)
    print(f"release-steps.tsv: {len(rows)} rows, {len(bad)} problems")
    return 1 if bad else 0


def checklist(rows, path):
    lines = [x for x in Path(path).read_text(encoding="utf-8").splitlines() if re.match(r"\s*- \[.\]", x)]
    missing = [x for x in lines if not any(r["checklist"] in x for r in rows)]
    for x in missing:
        print("no row: " + x.strip()[:160])
    lost = [r["id"] for r in rows if not any(r["checklist"] in x for x in lines)]
    if lost:
        print("words not in the checklist: " + ", ".join(lost))
    print(f"{len(lines)} lines, {len(missing)} without a row")
    return 1 if missing or lost else 0


def selftest():
    def row(i, w):
        return {"id": i, "where": w, "step": i, "checklist": "", "note": "why" if w == "local" else ""}

    rows = [row("a", "here"), row("b", "here"), row("c", "here"), row("d", "here"), row("e", "local"),
            row("f", "x.yml|Job|Good"), row("g", "x.yml|Job|Skipped"), row("h", "x.yml|Job|Bad"), row("i", "x.yml|Job|Gold&!Gold result"),
            row("j", "y.yml|Job|Good"), row("k", "x.yml|*|"), row("l", "z.yml|Inner|Good|Caller"), row("m", "call:z.yml|Inner|Good|Other"),
            row("n", "x.yml|Slow|"), row("o", "x.yml|Cancelled|"), row("p", "w.yml|Job|Good"), row("q", "z.yml|Inner||Skipped caller"),
            row("r", "x.yml|Job|Never reached"), row("s", "x.yml|Odd|")]
    steps = [("Good", "success"), ("Skipped", "skipped"), ("Bad", "failure"), ("Gold", "success"), ("Gold result", "failure")]
    job = {"name": "Job", "conclusion": "failure", "steps": [{"name": n, "conclusion": c} for n, c in steps]}
    rows += [row("t", "v.yml|*|"), row("u", "v.yml|Job|Good"), row("v", "u.yml|Job|Good")]
    data = {
        "runs/1/": [{"name": "Caller / Inner", "conclusion": "success", "steps": [{"name": "Good", "conclusion": "success"}]},
                    {"name": "Skipped caller", "conclusion": "skipped", "steps": []}],
        "runs/2/": [job, {"name": "Slow", "conclusion": "timed_out"}, {"name": "Cancelled", "conclusion": "cancelled"}, {"name": "Odd", "conclusion": "a_new_word"}],
        "runs/4/": [{"name": "Job", "status": "in_progress", "conclusion": None, "steps": [{"name": "Good", "status": "in_progress", "conclusion": None}]}],
        "runs/3/": [], "runs/6/": [{"name": "Small", "conclusion": "success"}], "runs/7/": [dict(job, conclusion="success")],
        "runs/8/": [{"name": "Job", "conclusion": "cancelled", "steps": [{"name": "Good", "conclusion": "cancelled"}]}], "runs/9/": [job],
        "head_sha": [{"id": 2, "path": ".github/workflows/x.yml", "event": "push", "created_at": "2", "conclusion": "failure", "run_attempt": 2},
                     {"id": 3, "path": ".github/workflows/x.yml", "event": "push", "created_at": "1", "conclusion": "failure"},
                     {"id": 5, "path": ".github/workflows/y.yml", "event": "pull_request", "created_at": "1", "conclusion": "success"},
                     {"id": 4, "path": ".github/workflows/w.yml", "event": "push", "created_at": "1", "status": "in_progress", "conclusion": None},
                     {"id": 6, "path": ".github/workflows/v.yml", "event": "schedule", "created_at": "9", "conclusion": "success"},
                     {"id": 7, "path": ".github/workflows/v.yml", "event": "push", "created_at": "8", "conclusion": "failure"},
                     {"id": 8, "path": ".github/workflows/u.yml", "event": "push", "created_at": "9", "conclusion": "cancelled"},
                     {"id": 9, "path": ".github/workflows/u.yml", "event": "push", "created_at": "8", "conclusion": "success"}]}

    def api(path, key):
        return next(v for k, v in data.items() if k in path)

    records = {"a": {"state": "passed", "note": "fine"}, "b": {"state": "failed", "why": "time limit of 5 s reached"}, "c": {"state": "started"}}
    got = {r["id"]: r for r in collect(rows, records, api, "o/r", "1", "f" * 40)}
    want = dict(a="passed", b="failed", c="not run", d="not run", e="local only", f="passed", g="not run", h="failed", i="failed", j="not run",
                k="failed", l="passed", m="not run", n="failed", o="not run", p="not run", q="not run", r="failed", s="not run", t="failed", u="passed", v="passed")
    bad = [f"{i}: {got[i]['state']}, not {s} ({got[i]['why']})" for i, s in want.items() if got[i]["state"] != s]
    if "older red run" not in got["f"]["why"] or "attempt 2" not in got["f"]["why"]:
        bad.append("f: the older red run and the attempt are not named")
    text, complete = write(list(got.values()), "f" * 40)
    if complete or "NOT COMPLETE" not in text:
        bad.append("a list with red rows is complete")
    good = [r for r in got.values() if r["state"] in ("passed", "local only")]
    if not write(good, "f" * 40)[1]:
        bad.append("a green list is not complete")
    if any(f"| {r['id']} |" not in text for r in rows):
        bad.append("a row is missing from the text")
    with tempfile.TemporaryDirectory() as d:
        for n, s in (("1", "failed"), ("2", "passed")):
            Path(d, n).mkdir()
            Path(d, n, "x.json").write_text(json.dumps({"id": "x", "state": s}))
        if read_records(d)[0]["x"]["state"] != "failed":
            bad.append("two records: the red one is lost")
    for b in bad:
        print(b)
    print("release_summary selftest: " + ("FAILED" if bad else "OK"))
    return 1 if bad else 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--results")
    p.add_argument("--repo")
    p.add_argument("--run", default="")
    p.add_argument("--sha")
    p.add_argument("--out", default="release-checks.md")
    p.add_argument("--check-table", action="store_true")
    p.add_argument("--checklist")
    p.add_argument("--selftest", action="store_true")
    a = p.parse_args()
    if a.selftest:
        return selftest()
    rows = table()
    if a.check_table:
        return check_table(rows, HERE.parents[1] / ".github/workflows")
    if a.checklist:
        return checklist(rows, a.checklist)
    if not (a.repo and a.sha):
        p.error("--repo and --sha, or one of the checks")
    records, extra = read_records(a.results)
    text, complete = write(collect(rows, records, github, a.repo, a.run, a.sha), a.sha, extra)
    Path(a.out).write_text(text, encoding="utf-8")
    print(text)
    return 0 if complete else 1


if __name__ == "__main__":
    sys.exit(main())
