#!/usr/bin/env python3
"""audit-relink.py (round 190wy, audit 0.1.35 W6, lane J): do moved samples get found again, and does LYNX report the rest?

From a .lynx project whose samples exist (e.g. `LYNX --perfgen` output: big200.lynx + big200/*.wav), every case writes a copy
of the project whose sample paths point into a folder that no longer exists (a project moved from another computer / disk),
and puts the samples (hard links, no copies) where the case says. LYNX then opens it headless (`--w6j-relink`, W6 build: File >
Open's load with its resolveProjectSamples, then the Missing files window's automatic search of the project folder and the
given search folders, searchFolderForMissing + relocateByName) and the result is compared with the ground truth:
  relinked at open, relinked by the search, still missing; the report must list every file that is really missing
  (reported_missing at open ⊇ truly missing at open; still_missing == the files that exist nowhere reachable).

Cases: same-folder, samples/, Samples/, Audio/, Audio/Recorded/, other-subfolder (project/<name>/), deep (project/a/b/c/),
sibling+search (../library/ given as a search folder), sibling-nosearch, renamed-half, deleted-half,
ambiguous (two files of the same name in ../library/decoy/ and ../library/<name>/, with search).

usage: audit-relink.py run --app LYNX --project P.lynx --samples DIR --work DIR --out results.json
       audit-relink.py --selftest
Runs through LX (default /mnt/e/lynx-work/190wy/J/s/lx.sh).
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys

LX = os.environ.get("LX", "/mnt/e/lynx-work/190wy/J/s/lx.sh")
CASES = ["same-folder", "samples", "Samples", "Audio", "Audio/Recorded", "other-subfolder", "deep", "sibling+search",
         "sibling-nosearch", "renamed-half", "deleted-half", "ambiguous"]


def place(case, proj_dir, files, name):
    """links the sample files for `case`; returns (search folders, {file name: 'reachable'|'nowhere'}, decoys)"""
    lib = proj_dir + "-library"
    search, truth = [], {}

    def link(src, dst_dir, as_name=None):
        os.makedirs(dst_dir, exist_ok=True)
        os.link(src, os.path.join(dst_dir, as_name or os.path.basename(src)))

    for i, f in enumerate(sorted(files)):
        b = os.path.basename(f)
        if case == "same-folder":
            link(f, proj_dir)
        elif case in ("samples", "Samples", "Audio", "Audio/Recorded"):
            link(f, os.path.join(proj_dir, case))
        elif case == "other-subfolder":
            link(f, os.path.join(proj_dir, name))
        elif case == "deep":
            link(f, os.path.join(proj_dir, "a", "b", "c"))
        elif case in ("sibling+search", "sibling-nosearch"):
            link(f, os.path.join(lib, name))
        elif case == "renamed-half":
            link(f, os.path.join(proj_dir, "samples"), ("renamed_" + b) if i % 2 == 0 else None)
            if i % 2 == 0:
                truth[b] = "nowhere"
                continue
        elif case == "deleted-half":
            if i % 2 == 0:
                truth[b] = "nowhere"
                continue
            link(f, os.path.join(proj_dir, "samples"))
        elif case == "ambiguous":
            link(f, os.path.join(lib, name))
            if i % 3 == 0:  # a different file with the same name in a folder that does not match the saved path
                link(files[(i + 1) % len(files)], os.path.join(lib, "decoy"), b)
        truth[b] = "reachable" if case != "sibling-nosearch" else "nowhere"
    if case in ("sibling+search", "ambiguous"):
        search.append(lib)
    return search, truth


def cmd_run(a):
    text = open(a.project, encoding="utf-8").read()
    src_dir = os.path.abspath(a.samples)
    name = os.path.basename(src_dir.rstrip("/"))
    files = sorted(os.path.join(src_dir, f) for f in os.listdir(src_dir) if f.lower().endswith((".wav", ".flac", ".aif", ".aiff")))
    res = []
    for case in CASES:
        cdir = os.path.join(a.work, case.replace("/", "_"))
        shutil.rmtree(cdir, ignore_errors=True)
        shutil.rmtree(cdir + "-library", ignore_errors=True)
        os.makedirs(cdir)
        gone = os.path.join(a.work, "gone-" + case.replace("/", "_"), name)
        moved = text.replace(src_dir + "/", gone + "/")
        proj = os.path.join(cdir, os.path.basename(a.project))
        open(proj, "w", encoding="utf-8").write(moved)
        search, truth = place(case, cdir, files, name)
        rep = os.path.join(cdir, "relink.json")
        args = ["--w6j-relink", proj, rep]
        for s in search:
            args += ["--search", s]
        p = subprocess.run([LX] + args, env=dict(os.environ, APP=a.app, PROF="relink", TMO="300"), capture_output=True, text=True)
        try:
            r = json.load(open(rep))
        except Exception:
            res.append(dict(case=case, error=f"no report rc={p.returncode}", stderr=p.stderr[-400:]))
            print(json.dumps(res[-1]), flush=True)
            continue
        base = os.path.basename
        refs = r.get("referenced", [])
        at_open = set(base(x) for x in r.get("referenced_found_after_open", []))
        reported = set(base(x) for x in r.get("reported_missing", []))
        found = dict((base(x.split(" -> ")[0]), x.split(" -> ")[1]) for x in r.get("found_pairs", []))
        still = set(base(x) for x in r.get("still_missing", []))
        nowhere = set(k for k, v in truth.items() if v == "nowhere")
        reachable = set(k for k, v in truth.items() if v == "reachable")
        missing_at_open = set(base(x) for x in refs) - at_open
        wrong_pick = [k for k, v in found.items() if os.sep + "decoy" + os.sep in v]
        row = dict(case=case, referenced=len(refs), relinked_at_open=len(at_open), relinked_by_search=len(found),
                   still_missing=len(still), truly_nowhere=len(nowhere),
                   relinked_total=len(at_open) + len(found), reachable=len(reachable),
                   relink_rate=round(100.0 * (len(at_open & reachable) + len(set(found) & reachable)) / max(1, len(reachable)), 1),
                   report_complete=missing_at_open <= reported, report_exact_final=(still == nowhere),
                   wrong_file_picked=len(wrong_pick), search_folders=len(r.get("search_folders", [])),
                   open_ms=round(r.get("open_ms", 0)), search_ms=round(r.get("search_ms", 0)))
        res.append(row)
        print(json.dumps(row), flush=True)
    json.dump(res, open(a.out, "w"), indent=1)
    return 0


def selftest():
    import tempfile
    w = tempfile.mkdtemp(prefix="relink-selftest-")
    srcd = os.path.join(w, "src")
    os.makedirs(srcd)
    fs = []
    for i in range(4):
        p = os.path.join(srcd, f"t{i}.wav")
        open(p, "wb").write(b"x")
        fs.append(p)
    ok = True
    for case in CASES:
        d = os.path.join(w, case.replace("/", "_"))
        os.makedirs(d)
        search, truth = place(case, d, fs, "src")
        ok = ok and len(truth) == 4
    shutil.rmtree(w)
    print("selftest ok" if ok else "selftest FAIL")
    return 0 if ok else 1


def main():
    if "--selftest" in sys.argv:
        return selftest()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    r = sp.add_parser("run")
    r.add_argument("--app", required=True)
    r.add_argument("--project", required=True)
    r.add_argument("--samples", required=True)
    r.add_argument("--work", required=True)
    r.add_argument("--out", required=True)
    return cmd_run(ap.parse_args())


if __name__ == "__main__":
    sys.exit(main())
