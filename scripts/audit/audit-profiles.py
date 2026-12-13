#!/usr/bin/env python3
"""audit-profiles.py (round 190wy, audit 0.1.35 W6, lane J): do settings written by older LYNX versions survive a newer one?

For each stored profile (a LYNX settings folder with ui-options.txt, written by an older build), the top-level settings
files are copied into a fresh profile, the given LYNX starts normally on it and quits normally (`--opentime - <report> 3`:
splash, engine, window, a normal quit that writes the settings back), and ui-options.txt before / after is compared key by
key against the expected migration:
  - a LYNX extra (core/LynxExtras.h, the items with "ui-options.txt:<key>") follows core/ExtrasDefaults.h: one the user set
    keeps its value, one the user never set takes the running build's default. "Set" = listed in extrasUserSet (files from
    0.1.32 on) or, in a file without that list, a value that differs from the default it had until 0.1.31 (onBefore0132).
  - every other key keeps its value (a value the app clamps, e.g. autosaveMinutes, is reported as "changed").
  - a key that disappears is reported as "lost" (a retired key or a lost setting: judged by hand from the list).
The other top-level .txt settings files: present before and gone after = "file lost".

usage: audit-profiles.py run --app LYNX --profiles <ui-options.txt>... --work DIR --out results.json [--repo REPO]
       audit-profiles.py --selftest
Runs through LX (default /mnt/e/lynx-work/190wy/J/s/lx.sh).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys

LX = os.environ.get("LX", "/mnt/e/lynx-work/190wy/J/s/lx.sh")
REPO = "/home/kauan/projetos/lynx-wt/auditw6_190wy"


def parse_kv(text):
    out = {}
    for line in text.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip()
    return out


def extras_table(repo):
    """ui key -> (id, default on now, default on before 0.1.32) from the sources"""
    items = open(os.path.join(repo, "src/core/LynxExtras.h")).read()
    defaults = open(os.path.join(repo, "src/core/ExtrasDefaults.h")).read()

    def arr(name):
        m = re.search(r"%s\[\]\s*=\s*\{(.*?)\};" % name, defaults, re.S)
        body = re.sub(r"//[^\n]*", "", m.group(1)) if m else ""
        return set(re.findall(r'"([^"]+)"', body))

    on_now = arr("onSince0132") | arr("onSince0133") | arr("onSince0134") | arr("onBefore0132")
    on_old = arr("onBefore0132")
    table = {}
    for chunk in re.split(r'\n\s*\{\s*(?=")', items)[1:]:  # one item per chunk: { "id", section, title, note, "file:key" },
        m = re.match(r'"([a-zA-Z0-9_.]+)"', chunk)
        k = re.search(r'"ui-options\.txt:([A-Za-z0-9_.]+)"', chunk.split("},")[0])
        if m and k:
            table[k.group(1)] = (m.group(1), m.group(1) in on_now, m.group(1) in on_old)
    return table


def as_bool(v):
    return v not in ("0", "", "false", "False")


def compare(before, after, table):
    user_set = set(x.strip() for x in before.get("extrasUserSet", "").split(",") if x.strip())
    has_list = "extrasUserSet" in before
    rows = dict(kept=0, extras_followed_default=[], extras_kept_user=[], extras_wrong=[], changed=[], lost=[], added=0)
    for k, v in before.items():
        if k == "extrasUserSet":
            continue
        if k not in after:
            rows["lost"].append(k)
            continue
        if k in table and after[k] in ("0", "1") and v in ("0", "1"):
            xid, now_on, old_on = table[k]
            set_by_user = (xid in user_set) if has_list else (as_bool(v) != old_on)
            want = as_bool(v) if set_by_user else now_on
            if as_bool(after[k]) != want:
                rows["extras_wrong"].append(f"{k}: before {v}, after {after[k]}, expected {int(want)} ({'user-set' if set_by_user else 'default'})")
            elif as_bool(after[k]) != as_bool(v):
                rows["extras_followed_default"].append(f"{k} {v}->{after[k]}")
            else:
                rows["kept"] += 1
                if set_by_user:
                    rows["extras_kept_user"].append(k)
            continue
        if after[k] != v:
            rows["changed"].append(f"{k}: {v[:40]} -> {after[k][:40]}")
        else:
            rows["kept"] += 1
    rows["added"] = len([k for k in after if k not in before])
    return rows


def cmd_run(a):
    table = extras_table(a.repo)
    res = []
    for src in a.profiles:
        folder = os.path.dirname(src)
        name = re.sub(r"[^A-Za-z0-9]+", "-", folder.replace("/mnt/e/lynx-work/", "").replace("/home/kauan/", ""))[-60:].strip("-")
        prof = "pf-" + name
        base = f"/home/kauan/lynx-scratch190wy/J/prof/{prof}"
        shutil.rmtree(base, ignore_errors=True)
        dst = os.path.join(base, "prof", "LYNX")
        os.makedirs(dst)
        copied = []
        for f in sorted(os.listdir(folder)):
            p = os.path.join(folder, f)
            if os.path.isfile(p) and f.endswith(".txt") and os.path.getsize(p) < 2_000_000 and not f.startswith("session-running"):
                shutil.copy(p, os.path.join(dst, f))
                copied.append(f)
        before_files = {f: open(os.path.join(dst, f), "rb").read() for f in copied}
        before = parse_kv(open(src, errors="replace").read())
        env = dict(os.environ, APP=a.app, PROF=prof, TMO="120")
        p = subprocess.run([LX, "--opentime", "-", os.path.join(base, "report.txt"), "3"], env=env, capture_output=True, text=True)
        after_path = os.path.join(dst, "ui-options.txt")
        after = parse_kv(open(after_path, errors="replace").read()) if os.path.exists(after_path) else {}
        rows = compare(before, after, table)
        lost_files = [f for f in copied if not os.path.exists(os.path.join(dst, f))]
        rewritten = [f for f in copied if os.path.exists(os.path.join(dst, f)) and open(os.path.join(dst, f), "rb").read() != before_files[f]]
        r = dict(profile=src, mtime=os.path.getmtime(src), rc=p.returncode, keys_before=len(before), keys_after=len(after),
                 files=len(copied), files_lost=lost_files, files_rewritten=rewritten, **rows)
        res.append(r)
        print(json.dumps(dict(profile=name, rc=p.returncode, keys_before=len(before), kept=rows["kept"], lost=len(rows["lost"]),
                              changed=len(rows["changed"]), extras_default=len(rows["extras_followed_default"]),
                              extras_wrong=len(rows["extras_wrong"]), files_lost=len(lost_files))), flush=True)
    json.dump(res, open(a.out, "w"), indent=1)
    return 0


def selftest():
    t = {"midiDrop": ("playlist.midiDrop", True, False)}
    r = compare({"midiDrop": "0", "a": "1", "gone": "x"}, {"midiDrop": "1", "a": "1"}, t)
    ok = r["extras_followed_default"] and r["lost"] == ["gone"] and r["kept"] == 1
    r2 = compare({"extrasUserSet": "playlist.midiDrop", "midiDrop": "0"}, {"midiDrop": "1"}, t)
    ok = ok and len(r2["extras_wrong"]) == 1 and len(extras_table(REPO)) > 50
    print("selftest ok" if ok else "selftest FAIL")
    return 0 if ok else 1


def main():
    if "--selftest" in sys.argv:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    r = sp.add_parser("run")
    r.add_argument("--app", required=True)
    r.add_argument("--profiles", nargs="+", required=True)
    r.add_argument("--work", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--repo", default=REPO)
    return cmd_run(ap.parse_args())


if __name__ == "__main__":
    sys.exit(main())
