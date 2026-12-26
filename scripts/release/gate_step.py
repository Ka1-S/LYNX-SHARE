#!/usr/bin/env python3
"""One step of the Release checks (round 192d; .github/workflows/release-checks.yml), with a record that cannot say "passed"
by accident.

    gate_step.py <id> --limit <seconds> --pass <regex> [--forbid <regex>] [--read <file>] [--note <regex>] [--out <dir>] -- <command...>

Before the command starts, <out>/<id>.json says "started"; that is what stays when the machine goes away or the run is
cancelled, and scripts/release/release_summary.py counts it as "not run". The step is "passed" only when all of this holds:
  - the command ended by itself within the limit (a command the limit ends is "failed: time limit"),
  - its exit code is 0,
  - its output, or the file --read names, has a line that matches --pass: the program's own word that it got to its end,
  - no line matches --forbid (sanitizer reports, for programs that go on after one).
In 0.1.35 a run that was stopped by hand was logged as OK and steps that never ran looked like steps that did.

Exit code 77 with a last line "skipped, because ..." is neither: the record says "skipped" and why (the summary counts it as not
run), and this program ends with 77 too.

The output goes to the console and to <out>/<id>.log. --note keeps the last matching line for the summary (default: the
--pass line). <out>: --out, else $GATE_OUT, else gate-results. Exit code: 0 passed, 1 failed, 77 skipped.
    gate_step.py --selftest
"""
import argparse
import json
import os
import re
import signal
import subprocess
import sys
import tempfile
import threading
import time


def stop(proc):
    """Ends the command and what it started: its own process group (Linux, macOS) or its process tree (Windows)."""
    if os.name == "nt":
        subprocess.run(["taskkill", "/T", "/F", "/PID", str(proc.pid)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return
    for sig, wait in ((signal.SIGTERM, 10), (signal.SIGKILL, 10)):
        try:
            os.killpg(proc.pid, sig)
        except ProcessLookupError:
            return
        try:
            proc.wait(wait)
        except subprocess.TimeoutExpired:
            continue


def last_match(pattern, text):
    found = None
    for line in text.splitlines():
        if re.search(pattern, line):
            found = line.strip()
    return found


def run(step, command, limit, ok, forbid=None, read=None, note=None, out="gate-results", echo=True):
    os.makedirs(out, exist_ok=True)
    path, log_path = os.path.join(out, step + ".json"), os.path.join(out, step + ".log")
    record = {"id": step, "state": "started", "command": " ".join(command)[:400], "limit_s": limit,
              "started": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())}

    def save():
        with open(path, "w", encoding="utf-8") as f:
            json.dump(record, f, indent=1)

    save()
    if read and os.path.exists(read):
        os.remove(read)  # (an older report must not answer for this run)
    t0, timed_out, rc = time.time(), False, None
    with open(log_path, "wb") as log:
        try:
            proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=os.name != "nt")
        except OSError as e:
            log.write(("gate_step: %s\n" % e).encode())
            proc = None
        if proc is not None:
            def pump():
                for line in proc.stdout:
                    log.write(line)
                    log.flush()
                    if echo:
                        sys.stdout.buffer.write(line)
                        sys.stdout.flush()

            reader = threading.Thread(target=pump, daemon=True)
            reader.start()
            try:
                rc = proc.wait(limit)
            except subprocess.TimeoutExpired:
                timed_out = True
                stop(proc)
            reader.join(20)  # (a helper that outlives the command can hold the pipe open)
    with open(log_path, encoding="utf-8", errors="replace") as f:
        text = f.read()
    if read:
        try:
            with open(read, encoding="utf-8", errors="replace") as f:
                text += "\n" + f.read()
        except OSError:
            text += "\ngate_step: no file " + read + "\n"
    passed_line = last_match(ok, text)
    bad = last_match(forbid, text) if forbid else None
    lines = [x.strip() for x in text.splitlines() if x.strip()]
    skipped = not timed_out and rc == 77 and bool(lines) and lines[-1].startswith("skipped, because ")
    if skipped:
        why = lines[-1]
    elif timed_out:
        why = "time limit of %d s reached" % limit
    elif rc is None:
        why = "the command could not be started"
    elif rc != 0:
        why = "exit code %d" % rc
    elif bad:
        why = "report: " + bad
    elif passed_line is None:
        why = "ended without its pass line (" + ok + ")"
    else:
        why = ""
    said = last_match(note, text) if note else passed_line
    record.update(state="skipped" if skipped else "failed" if why else "passed", why=why[:300], note=(said or "")[:300], exit=rc, seconds=round(time.time() - t0))
    save()
    print("gate_step %s: %s%s (%d s)" % (step, record["state"].upper(), ": " + why if why else "", record["seconds"]), flush=True)
    return record


def selftest():
    py = sys.executable
    with tempfile.TemporaryDirectory() as d:
        def go(name, code, **k):
            args = dict(limit=20, ok="^all good$", out=d, echo=False)
            args.update(k)
            return run(name, [py, "-c", code], **args)

        report = os.path.join(d, "report.txt")
        with open(report, "w") as f:
            f.write("all good\n")  # (left over from an earlier run)
        checks = [
            ("passes", go("a", "print('all good')")["state"] == "passed"),
            ("exit code", go("b", "print('all good'); raise SystemExit(3)")["why"] == "exit code 3"),
            ("no pass line", "without its pass line" in go("c", "print('something')")["why"]),
            ("time limit", go("d", "import time; print('all good', flush=True); time.sleep(60)", limit=2)["why"].startswith("time limit")),
            ("stopped from outside", go("e", "import os, signal; print('all good', flush=True); os.kill(os.getpid(), signal.SIGTERM)")["state"] == "failed"),
            ("skipped", go("s", "print('skipped, because no x'); raise SystemExit(77)")["state"] == "skipped"),
            ("77 without a reason", go("t", "print('all good'); raise SystemExit(77)")["state"] == "failed"),
            ("forbidden line", go("f", "print('x.cpp:1: runtime error: y'); print('all good')", forbid="runtime error")["state"] == "failed"),
            ("old report", go("g", "pass", read=report)["state"] == "failed"),
            ("missing program", run("h", [os.path.join(d, "nothing")], 5, "x", out=d, echo=False)["state"] == "failed"),
        ]
        slow = subprocess.Popen([py, os.path.abspath(__file__), "i", "--limit", "60", "--pass", "x", "--out", d, "--", py, "-c",
                                 "import time; time.sleep(5)"], stdout=subprocess.DEVNULL)
        for _ in range(100):
            time.sleep(0.1)
            if os.path.exists(os.path.join(d, "i.json")):
                break
        time.sleep(0.2)
        with open(os.path.join(d, "i.json")) as f:
            checks.append(("cancelled run stays 'started'", json.load(f)["state"] == "started"))
        slow.kill()
        slow.wait()
    for name, good in checks:
        print(("ok    " if good else "FAIL  ") + name)
    good = all(g for _, g in checks)
    print("gate_step selftest: " + ("OK" if good else "FAILED"))
    return 0 if good else 1


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    if "--" not in sys.argv:
        sys.exit(__doc__)
    cut = sys.argv.index("--")
    p = argparse.ArgumentParser()
    p.add_argument("id")
    p.add_argument("--limit", type=int, required=True)
    p.add_argument("--pass", dest="ok", required=True)
    p.add_argument("--forbid")
    p.add_argument("--read")
    p.add_argument("--note")
    p.add_argument("--out", default=os.environ.get("GATE_OUT") or "gate-results")
    a = p.parse_args(sys.argv[1:cut])
    if not re.fullmatch(r"[a-z0-9-]+", a.id):
        sys.exit("gate_step: an id has the characters a-z, 0-9 and -")
    record = run(a.id, sys.argv[cut + 1:], a.limit, a.ok, a.forbid, a.read, a.note, a.out)
    return {"passed": 0, "skipped": 77}.get(record["state"], 1)


if __name__ == "__main__":
    sys.exit(main())
