#!/usr/bin/env python3
"""audit-hosting.py (round 190ww, audit 0.1.35 W5, protocol H.md §5): the plugin hosting matrix.

Runs ``LYNX --hostlifecycle <plugin> <out.json> --cases …`` once per plugin, one process each, with a timeout, and folds the
per-plugin JSON (plus what a dead or hung process left: ``<out.json>.progress`` names the case it was in) into the
format × aspect matrix of H.md §4, with crash / hang / timeout lists and ready card lines.

  audit-hosting.py run --app <LYNX> --list plugins.txt --out DIR [--cases …] [--timeout 180] [--tag linux]
  audit-hosting.py run --app <LYNX.exe> --windows --list plugins-win.txt --out DIR …   (from WSL: through
        coord-scripts/lynxgui-launch.ps1 under the GUI lock; the caller holds the lock, see --gui-lock-pid)
  audit-hosting.py discover <dir> [<dir> …]          plugin files / bundles under the folders (vst3 / clap / so / dll / lv2)
  audit-hosting.py summary DIR [DIR …] [--json out.json] [--card-lines]
  audit-hosting.py --selftest

Resumable: a plugin whose result row exists in DIR/results.jsonl is skipped. Evidence: DIR/results.jsonl (one row per
plugin: status ok / fail / crash / hang / timeout, last case, the tool's JSON), DIR/summary.json, DIR/matrix.tsv.
Cards: dimension 2 (aspect cells), 5 (realtime factor, load ms), 6 (crash / hang rows), 7 (state cells) of H cards.
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time

CASES_ALL = "scan,load,process,state,params,latency,midi,notes,programs,programs_race,buses,reload,editor,sandbox,isolation"
ASPECTS = ["scan", "load", "process", "state", "params", "latency", "midi", "notes", "programs", "programs_race", "buses",
           "reload", "editor", "sandbox", "isolation"]
PS = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"
LAUNCH = r"E:\lynx-work\coord-scripts\lynxgui-launch.ps1"


def fmt_of(path: str) -> str:
    p = path.lower().rstrip("/\\")
    for ext, f in ((".vst3", "VST3"), (".clap", "CLAP"), (".lv2", "LV2"), (".jsfx", "JSFX"), (".component", "AU")):
        if p.endswith(ext) or ext + "/" in p.replace("\\", "/"):
            return f
    if p.endswith(".dll") or p.endswith(".so"):
        return "VST2"
    return "?"


def discover(dirs):
    out = []
    for d in dirs:
        for root, subdirs, files in os.walk(d):
            for s in list(subdirs):
                if s.lower().endswith((".vst3", ".lv2", ".component")):
                    out.append(os.path.join(root, s))
                    subdirs.remove(s)
            for f in files:
                if f.lower().endswith((".vst3", ".clap", ".dll", ".so")):
                    out.append(os.path.join(root, f))
    return sorted(dict.fromkeys(out))


def safe_name(k: int, path: str) -> str:
    return f"{k:03d}-" + re.sub(r"[^A-Za-z0-9._-]", "_", os.path.basename(path.rstrip("/\\")))[:60]


def load_rows(out_dir):
    rows = {}
    p = os.path.join(out_dir, "results.jsonl")
    if os.path.exists(p):
        for ln in open(p):
            try:
                r = json.loads(ln)
                rows[r["plugin"]] = r
            except Exception:
                pass
    return rows


def last_case(progress_path):
    try:
        lines = [x.strip() for x in open(progress_path, errors="replace") if x.strip()]
        return lines[-1] if lines else "start"
    except OSError:
        return "?"


def to_win(path: str) -> str:
    m = re.match(r"^/mnt/([a-z])/(.*)$", path)
    return f"{m.group(1).upper()}:\\" + m.group(2).replace("/", "\\") if m else path


def run_one_linux(app, plugin, out_json, cases, timeout, env):
    t0 = time.time()
    try:
        r = subprocess.run(["nice", "-n", "10", app, "--hostlifecycle", plugin, out_json, "--cases", cases],
                           env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout)
        return r.returncode, time.time() - t0, r.stdout.decode(errors="replace")[-2000:], False
    except subprocess.TimeoutExpired as e:
        return None, time.time() - t0, (e.stdout or b"").decode(errors="replace")[-2000:], True


def run_one_windows(app, plugin, out_json, cases, timeout, prof, gui_lock_pid, round_name, reason):
    """LYNX.exe through lynxgui-launch.ps1 (test mode, own profile, GUI lock + owner idle), waited for by PID."""
    t0 = time.time()
    pidfile = out_json + ".pid"
    args = f'--hostlifecycle "{to_win(plugin)}" "{to_win(out_json)}" --cases {cases}'
    cmd = [PS, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", LAUNCH, "-Round", round_name, "-Exe", to_win(app),
           "-Prof", to_win(prof), "-PidFile", to_win(pidfile), "-GuiLockPid", str(gui_lock_pid), "-ArgLine", args]
    if reason:
        cmd += ["-Reason", reason]
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120, stdin=subprocess.DEVNULL)
    txt = r.stdout.decode(errors="replace")
    m = re.search(r"pid=(\d+)", txt)
    if not m:
        return "refused", time.time() - t0, txt[-500:], False
    pid = m.group(1)
    while time.time() - t0 < timeout:
        q = subprocess.run([PS, "-NoProfile", "-Command", f"if (Get-Process -Id {pid} -ErrorAction SilentlyContinue) {{ 'alive' }} else {{ 'gone' }}"],
                           stdout=subprocess.PIPE, stdin=subprocess.DEVNULL, timeout=60)
        if b"gone" in q.stdout:
            rc = 0 if os.path.exists(out_json) else 1
            return rc, time.time() - t0, txt[-500:], False
        time.sleep(2)
    subprocess.run([PS, "-NoProfile", "-Command", f"Stop-Process -Id {pid} -Force -ErrorAction SilentlyContinue"],
                   stdin=subprocess.DEVNULL, timeout=60)
    return None, time.time() - t0, txt[-500:], True


def cmd_run(a):
    plugins = [x.strip() for x in open(a.list) if x.strip() and not x.startswith("#")]
    os.makedirs(a.out, exist_ok=True)
    done = load_rows(a.out)
    res = open(os.path.join(a.out, "results.jsonl"), "a")
    env = dict(os.environ)
    env.setdefault("LYNX_TEST_MODE", "1")
    started = time.time()
    for k, plugin in enumerate(plugins, 1):
        if plugin in done:
            continue
        if a.max_seconds and time.time() - started > a.max_seconds:
            print(f"max-seconds {a.max_seconds} reached: stopping (resumable)", flush=True)
            break
        if a.quietwait and os.path.exists(a.quietwait):
            subprocess.run([a.quietwait])
        name = safe_name(k, plugin)
        out_json = os.path.join(a.out, "json", name + ".json")
        os.makedirs(os.path.dirname(out_json), exist_ok=True)
        for f in (out_json, out_json + ".progress"):
            if os.path.exists(f):
                os.remove(f)
        prof = os.path.join(a.profiles or a.out, "prof", name)
        os.makedirs(prof, exist_ok=True)
        if a.plugin_folders:  # LYNX's own extra plugin folders (Settings): the sandbox child finds LV2 bundles only there
            os.makedirs(os.path.join(prof, "LYNX"), exist_ok=True)
            with open(os.path.join(prof, "LYNX", "plugin-folders.txt"), "w") as pf:
                pf.write("\n".join(x for x in a.plugin_folders.split(os.pathsep) if x) + "\n")
        if a.windows:
            rc, secs, tail, timed_out = run_one_windows(a.app, plugin, out_json, a.cases, a.timeout, prof, a.gui_lock_pid,
                                                        a.round, a.reason)
            if rc == "refused":
                print(f"[{k}/{len(plugins)}] REFUSED by lynxgui-launch: {tail.strip()[:200]} — stopping", flush=True)
                break
        else:
            e = dict(env)
            e.update(HOME=prof + "-home", XDG_CONFIG_HOME=prof + "-cfg", LYNX_PROFILE_DIR=prof)
            os.makedirs(e["HOME"], exist_ok=True)
            os.makedirs(e["XDG_CONFIG_HOME"], exist_ok=True)
            rc, secs, tail, timed_out = run_one_linux(a.app, plugin, out_json, a.cases, a.timeout, e)
        row = dict(plugin=plugin, format_guess=fmt_of(plugin), secs=round(secs, 1), rc=rc, tag=a.tag)
        tool = None
        if os.path.exists(out_json):
            try:
                tool = json.load(open(out_json))
            except Exception as ex:  # a half-written file
                row["json_error"] = str(ex)
        lc = last_case(out_json + ".progress")
        if timed_out:
            row["status"] = "timeout"
            row["last_case"] = lc
        elif tool is None:
            row["status"] = "crash" if lc != "done" else "noreport"
            row["last_case"] = lc
            row["tail"] = tail[-600:]
        else:
            row["status"] = "ok" if tool.get("fail", 1) == 0 else "fail"
            row["tool"] = tool
        res.write(json.dumps(row) + "\n")
        res.flush()
        print(f"[{k}/{len(plugins)}] {row['status']:8s} {secs:6.1f}s {os.path.basename(plugin.rstrip('/'))}"
              + (f" (in {row.get('last_case')})" if row.get("last_case") else ""), flush=True)
    res.close()
    return 0


def summarize(dirs):
    rows = []
    for d in dirs:
        rows += list(load_rows(d).values())
    per = {}
    problems = []
    for r in rows:
        t = r.get("tool") or {}
        f = t.get("format") if t.get("format") not in (None, "?") else r.get("format_guess", "?")
        p = per.setdefault(f, {"plugins": 0, "status": {}, "cells": {k: {"pass": 0, "fail": 0, "skipped": 0} for k in ASPECTS}})
        p["plugins"] += 1
        p["status"][r["status"]] = p["status"].get(r["status"], 0) + 1
        cases = t.get("cases") or {}
        for k in ASPECTS:
            c = cases.get(k)
            if c:
                st = c.get("status", "?")
                if st in p["cells"][k]:
                    p["cells"][k][st] += 1
        if r["status"] in ("crash", "timeout", "noreport"):
            p["cells"].setdefault(r.get("last_case", "?"), {"pass": 0, "fail": 0, "skipped": 0})
            if r.get("last_case") in p["cells"]:
                p["cells"][r["last_case"]]["fail"] += 1
            problems.append(dict(plugin=r["plugin"], format=f, status=r["status"], case=r.get("last_case"), tag=r.get("tag")))
        elif r["status"] == "fail":
            bad = [k for k, v in cases.items() if v.get("status") == "fail"]
            problems.append(dict(plugin=r["plugin"], name=t.get("name"), format=f, status="fail", case=",".join(bad), tag=r.get("tag"),
                                 detail={k: cases[k] for k in bad}))
    return rows, per, problems


def cmd_summary(a):
    rows, per, problems = summarize(a.dirs)
    lines = ["format\tplugins\tstatus\t" + "\t".join(ASPECTS)]
    for f, p in sorted(per.items()):
        cells = []
        for k in ASPECTS:
            c = p["cells"][k]
            ran = c["pass"] + c["fail"]
            cells.append(f"{c['pass']}/{ran}" if ran else "-")
        lines.append(f"{f}\t{p['plugins']}\t{json.dumps(p['status'])}\t" + "\t".join(cells))
    print("\n".join(lines))
    print(f"\nproblems ({len(problems)}):")
    for pr in problems:
        print(f"  {pr['status']:8s} {pr['format']:5s} {pr.get('case') or '':22s} {pr['plugin']}")
    out = dict(rows=len(rows), per_format=per, problems=problems, date=time.strftime("%Y-%m-%d"))
    if a.json:
        json.dump(out, open(a.json, "w"), indent=1)
    if a.matrix:
        open(a.matrix, "w").write("\n".join(lines) + "\n")
    if a.card_lines:
        for f, p in sorted(per.items()):
            tot = sum(c["pass"] + c["fail"] for c in p["cells"].values())
            ok = sum(c["pass"] for c in p["cells"].values())
            print(f"H/{f}: {p['plugins']} plugins, {ok}/{tot} case runs pass ({100.0 * ok / tot if tot else 0:.1f} %), "
                  f"process status {json.dumps(p['status'])} — `audit-hosting.py summary {' '.join(a.dirs)}` — {time.strftime('%Y-%m-%d')}")
    return 0


def selftest():
    with tempfile.TemporaryDirectory() as td:
        fake = os.path.join(td, "fake-lynx.sh")
        open(fake, "w").write("""#!/usr/bin/env bash
plug="$2"; out="$3"; echo start > "$out.progress"
case "$plug" in
  *crash*) echo load >> "$out.progress"; kill -SEGV $$ ;;
  *hang*) echo state >> "$out.progress"; sleep 30 ;;
  *) echo done >> "$out.progress"; echo '{"plugin":"x","name":"Good","format":"CLAP","cases":{"scan":{"status":"pass","ms":1},"state":{"status":"pass","ms":2},"editor":{"status":"fail","ms":3}},"pass":2,"fail":1}' > "$out" ;;
esac
""")
        os.chmod(fake, 0o755)
        lst = os.path.join(td, "list.txt")
        open(lst, "w").write(f"{td}/good.clap\n{td}/crash.clap\n{td}/hang.vst3\n")
        out = os.path.join(td, "out")
        ns = argparse.Namespace(app=fake, list=lst, out=out, cases="scan", timeout=3, tag="selftest", windows=False,
                                quietwait=None, profiles=None, gui_lock_pid=0, round="190ww", reason="", max_seconds=0,
                                plugin_folders="")
        cmd_run(ns)
        rows, per, problems = summarize([out])
        st = sorted(r["status"] for r in rows)
        assert st == ["crash", "fail", "timeout"], st
        crash = [p for p in problems if p["status"] == "crash"][0]
        assert crash["case"] == "load", crash
        assert per["CLAP"]["cells"]["state"]["pass"] == 1
        cmd_run(ns)  # resumable: nothing new
        assert len(load_rows(out)) == 3
    print("selftest PASS")
    return 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd")
    r = sub.add_parser("run")
    r.add_argument("--app", required=True)
    r.add_argument("--list", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--cases", default=CASES_ALL)
    r.add_argument("--timeout", type=int, default=180)
    r.add_argument("--tag", default="")
    r.add_argument("--windows", action="store_true")
    r.add_argument("--gui-lock-pid", type=int, default=0)
    r.add_argument("--round", default="190ww")
    r.add_argument("--reason", default="")
    r.add_argument("--plugin-folders", default="", help="extra plugin folders written to each profile's plugin-folders.txt (os.pathsep-separated)")
    r.add_argument("--profiles", default=None, help="folder for per-plugin profiles (Windows: under E:\\lynx-work\\<round>)")
    r.add_argument("--quietwait", default="/mnt/e/lynx-work/coord-scripts/quietwait.sh")
    r.add_argument("--max-seconds", type=int, default=0, help="stop starting new plugins after this long (GUI-lock holds)")
    d = sub.add_parser("discover")
    d.add_argument("dirs", nargs="+")
    s = sub.add_parser("summary")
    s.add_argument("dirs", nargs="+")
    s.add_argument("--json")
    s.add_argument("--matrix")
    s.add_argument("--card-lines", action="store_true")
    a = ap.parse_args(argv)
    if a.cmd == "run":
        return cmd_run(a)
    if a.cmd == "discover":
        print("\n".join(discover(a.dirs)))
        return 0
    if a.cmd == "summary":
        return cmd_summary(a)
    ap.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
