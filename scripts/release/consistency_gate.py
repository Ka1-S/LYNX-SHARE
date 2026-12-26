#!/usr/bin/env python3
"""The design consistency gate of a release (round 192d): scripts/audit/audit-consistency.py only counts and always exits 0;
this compares its counts with the previous release's, both counted by THIS checkout's script and exception list, so that a
changed rule does not look like a change in the program.

    python3 scripts/release/consistency_gate.py --previous <checkout of the previous release> [--repo <this checkout>]

A count above the previous release's fails; so does a metric that has no count now. Last line: "consistency gate: passed".
"""
import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parents[2]


def counts(repo, root):
    root.mkdir()
    subprocess.run([sys.executable, str(HERE / "scripts/audit/audit-consistency.py"), "--repo", str(repo), "--root", str(root),
                    "--exceptions", str(HERE / "scripts/audit/consistency-exceptions.tsv")], check=True, stdout=subprocess.DEVNULL)
    found = list(root.rglob("consistency-latest.json"))
    if len(found) != 1:
        sys.exit("consistency gate: audit-consistency.py wrote no report for " + str(repo))
    data = json.loads(found[0].read_text(encoding="utf-8"))
    if not data["files_scanned"]:
        sys.exit("consistency gate: no sources in " + str(repo))
    return {m["id"]: m for m in data["metrics"]}


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--previous", required=True)
    p.add_argument("--repo", default=str(HERE))
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as d:
        new, old = counts(Path(a.repo), Path(d) / "new"), counts(Path(a.previous), Path(d) / "old")
    worse = 0
    for key, m in new.items():
        n, o = m["value"], old[key]["value"]
        if o is None and n is None:
            word = "by eye"
        elif n is None or (o is not None and n > o):
            word, worse = "WORSE", worse + 1
        else:
            word = "ok"
        print(f"{word:7}{key:4} {str(o):>6} -> {str(n):>6}  {m['title'][:90]}")
    print("consistency gate: " + ("passed" if worse == 0 else f"FAILED, {worse} counts above the previous release's"))
    return 1 if worse else 0


if __name__ == "__main__":
    sys.exit(main())
