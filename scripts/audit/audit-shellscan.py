#!/usr/bin/env python3
"""audit-shellscan.py (round 190ww, audit 0.1.35 W5, protocol H.md §5): plugin-folder scan robustness and shell coverage.

Runs ``LYNX --scantest <folders> <report.txt>`` (the real scan path: one child process per file, timeouts, licence boxes
left alone and the child killed at its timeout) and compares what it found with the products a plugin shell serves
(Waves: one ``<product>.bundle`` folder per product under ``Plug-Ins V17``; the WaveShell lists them as sub-plugins).

  audit-shellscan.py run --app <LYNX[.exe]> --folders "<dir>;<dir>" --out DIR [--timeout 3600]
        [--windows --gui-lock-pid PID --round 190ww --reason TEXT]     (Windows: through coord-scripts/lynxgui-launch.ps1)
  audit-shellscan.py bundles <Plug-Ins dir>                   product names, one per line
  audit-shellscan.py compare <report.txt> --bundles <Plug-Ins dir> [--json out.json]
  audit-shellscan.py --selftest

Evidence: DIR/scantest.txt (LYNX's report: found=N, one line per type, blacklisted files), DIR/run.json (wall time, rc,
timed out), compare JSON (products with ≥ 1 sub-plugin found, products missing, names that match no product).
Cards: H-scan dimensions 2 (found / failed / time), 6 (no hang on licence boxes), H-vst3 (shell sub-plugins).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time

PS = "/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"
LAUNCH = r"E:\lynx-work\coord-scripts\lynxgui-launch.ps1"


def to_win(p: str) -> str:
    m = re.match(r"^/mnt/([a-z])/(.*)$", p)
    return f"{m.group(1).upper()}:\\" + m.group(2).replace("/", "\\") if m else p


def norm(s: str) -> str:
    return re.sub(r"[^a-z0-9]", "", s.lower())


def parse_report(text: str) -> dict:
    found = None
    types, black = [], []
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("found="):
            try:
                found = int(line.split("=", 1)[1])
            except ValueError:
                pass
        elif line.startswith(("instrument: ", "effect: ")):
            kind, name = line.split(": ", 1)
            types.append((kind, name))
        elif line.startswith("blacklisted: "):
            black.append(line.split(": ", 1)[1])
    return dict(found=found, types=types, blacklisted=black)


def bundles(folder: str) -> list[str]:
    return sorted(n[:-7] for n in os.listdir(folder) if n.lower().endswith(".bundle"))


def compare(report_text: str, products: list[str]) -> dict:
    rep = parse_report(report_text)
    names = sorted({n for _, n in rep["types"]})
    keys = sorted(((norm(p), p) for p in products), key=lambda kp: -len(kp[0]))  # longest product name first
    owner = {}
    for n in names:
        nn = norm(n)
        for k, p in keys:
            if k and nn.startswith(k):
                owner[n] = p
                break
    covered = sorted(set(owner.values()))
    missing = sorted(set(products) - set(covered))
    stray = sorted(n for n in names if n not in owner)
    return dict(found=rep["found"], types=len(rep["types"]), distinct_names=len(names), blacklisted=rep["blacklisted"],
                products=len(products), products_covered=len(covered), products_missing=missing,
                names_matching_no_product=len(stray), stray_examples=stray[:20])


def cmd_run(a) -> int:
    os.makedirs(a.out, exist_ok=True)
    report = os.path.join(a.out, "scantest.txt")
    t0 = time.time()
    timed_out = False
    rc = None
    if a.windows:
        prof = os.path.join(a.out, "prof")
        os.makedirs(prof, exist_ok=True)
        pidfile = os.path.join(a.out, "scantest.pid")
        cmd = [PS, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", LAUNCH, "-Round", a.round, "-Exe", to_win(a.app),
               "-Prof", to_win(prof), "-PidFile", to_win(pidfile), "-GuiLockPid", str(a.gui_lock_pid),
               "-ArgLine", f'--scantest "{a.folders}" "{to_win(report)}"']
        if a.reason:
            cmd += ["-Reason", a.reason]
        r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120, stdin=subprocess.DEVNULL)
        txt = r.stdout.decode(errors="replace")
        m = re.search(r"pid=(\d+)", txt)
        if not m:
            print("REFUSED by lynxgui-launch:", txt.strip()[-300:])
            return 2
        pid = m.group(1)
        while True:
            q = subprocess.run([PS, "-NoProfile", "-Command",
                                f"if (Get-Process -Id {pid} -ErrorAction SilentlyContinue) {{ 'alive' }} else {{ 'gone' }}"],
                               stdout=subprocess.PIPE, stdin=subprocess.DEVNULL, timeout=60)
            if b"gone" in q.stdout:
                rc = 0 if os.path.exists(report) else 1
                break
            if time.time() - t0 > a.timeout:
                subprocess.run([PS, "-NoProfile", "-Command", f"Stop-Process -Id {pid} -Force -ErrorAction SilentlyContinue"],
                               stdin=subprocess.DEVNULL, timeout=60)
                timed_out = True
                break
            time.sleep(5)
    else:
        try:
            r = subprocess.run([a.app, "--scantest", a.folders, report], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                               timeout=a.timeout, stdin=subprocess.DEVNULL)
            rc = r.returncode
        except subprocess.TimeoutExpired:
            timed_out = True
    wall = time.time() - t0
    rep = parse_report(open(report, errors="replace").read()) if os.path.exists(report) else {}
    out = dict(folders=a.folders, rc=rc, timed_out=timed_out, wall_s=round(wall, 1), found=rep.get("found"),
               types=len(rep.get("types", [])), blacklisted=rep.get("blacklisted", []))
    json.dump(out, open(os.path.join(a.out, "run.json"), "w"), indent=1)
    print(json.dumps(out)[:600])
    return 0 if not timed_out and rc == 0 else 1


def selftest() -> int:
    text = "found=5\n  effect: API-2500 Mono\n  effect: API-2500 Stereo\n  effect: C1 comp Mono\n  effect: C1 comp-sc Stereo\n" \
           "  instrument: Other Synth\n  blacklisted: C:\\x\\bad.vst3\n"
    r = compare(text, ["API-2500", "C1", "C4", "API-550"])
    assert r["found"] == 5 and r["types"] == 5, r
    assert r["products_covered"] == 2 and r["products_missing"] == ["API-550", "C4"], r
    assert r["names_matching_no_product"] == 1 and r["blacklisted"] == ["C:\\x\\bad.vst3"], r
    # longest product name wins: "C1 comp" must not be eaten by "C1" when both exist
    r2 = compare("found=1\n  effect: C1 comp Mono\n", ["C1", "C1 comp"])
    assert r2["products_covered"] == 1 and r2["products_missing"] == ["C1"], r2
    assert to_win("/mnt/c/Program Files/x") == "C:\\Program Files\\x"
    print("selftest PASS")
    return 0


def main(argv) -> int:
    if argv[:1] == ["--selftest"]:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("run")
    r.add_argument("--app", required=True)
    r.add_argument("--folders", required=True, help="the scan path as LYNX takes it (';'-separated; Windows paths on Windows)")
    r.add_argument("--out", required=True)
    r.add_argument("--timeout", type=float, default=3600)
    r.add_argument("--windows", action="store_true")
    r.add_argument("--gui-lock-pid", type=int, default=0)
    r.add_argument("--round", default="190ww")
    r.add_argument("--reason", default="")
    b = sub.add_parser("bundles")
    b.add_argument("folder")
    c = sub.add_parser("compare")
    c.add_argument("report")
    c.add_argument("--bundles", required=True)
    c.add_argument("--json")
    a = ap.parse_args(argv)
    if a.cmd == "run":
        return cmd_run(a)
    if a.cmd == "bundles":
        print("\n".join(bundles(a.folder)))
        return 0
    res = compare(open(a.report, errors="replace").read(), bundles(a.bundles))
    if a.json:
        json.dump(res, open(a.json, "w"), indent=1)
    print(json.dumps({k: v for k, v in res.items() if k != "stray_examples"})[:1500])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
