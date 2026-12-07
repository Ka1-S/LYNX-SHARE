#!/usr/bin/env python3
"""corpus-summary.py: summary, baseline and gate of a corpus pass (corpus-pass.sh output; G.md §5, L-corpusGate).

  corpus-summary.py summary  <results.tsv> [--card-lines]      per format: files, OK, refused, failures, save-back,
                                                                open time, peak RSS; card lines (G load / save-back rate)
  corpus-summary.py baseline <results.tsv> <baseline.tsv>       write a baseline (paths and statuses only, no files)
  corpus-summary.py gate     <baseline.tsv> <results.tsv> [--json out.json]
                                                                exit 1 on: a file that loaded before and fails now, a new
                                                                save-back failure, a new failing file, a silent drop
                                                                (a class count fell while the import report listed nothing
                                                                more: needs CLASSES=1 in both runs)
Statuses: OK; SAVEBACK (opened, the saved .lynx did not read back identical); REFUSED (refused by design with a message:
GarageBand 6–11, "no notes", …); FAIL (any other error, no report, timeout, crash).
"""
from __future__ import annotations

import argparse
import collections
import json
import os
import statistics
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

REFUSED_MARKERS = ("GarageBand 6", "the file has no notes", "is not a project", "an older format", "not supported by design",
                   "password", "encrypted")
BASE_FIELDS = ["fmt", "status", "n_unsupported", "n_notrepro", "n_dropped", "classes", "path"]


def status(res: str) -> str:
    if res == "OK":
        return "OK"
    if "could not be read back" in res:
        return "SAVEBACK"
    if res.startswith("ERROR") and any(m in res for m in REFUSED_MARKERS):
        return "REFUSED"
    return "FAIL"


def num(x):
    try:
        return float(x)
    except (TypeError, ValueError):
        return None


def listed(r) -> int:
    return sum(int(num(r.get(k)) or 0) for k in ("n_unsupported", "n_notrepro", "n_dropped"))


def classes(r) -> dict:
    out = {}
    for part in (r.get("classes") or "").replace(";", ",").split(","):
        if "=" in part:
            k, v = part.split("=", 1)
            try:
                out[k.strip()] = int(v)
            except ValueError:
                pass
    return out


def summarise(rows):
    by = collections.defaultdict(list)
    for r in rows:
        by[r["fmt"]].append(r)
    out = {}
    for fmt, rs in sorted(by.items()):
        st = collections.Counter(status(r["result"]) for r in rs)
        walls = [num(r["wall_s"]) for r in rs if num(r.get("wall_s")) is not None]
        rss = [num(r["rss_mb"]) for r in rs if num(r.get("rss_mb")) is not None]
        opened = st["OK"] + st["SAVEBACK"]
        considered = len(rs) - st["REFUSED"]
        out[fmt] = {"files": len(rs), "ok": st["OK"], "saveback_fail": st["SAVEBACK"], "refused": st["REFUSED"], "fail": st["FAIL"],
                    "load_rate_pct": round(100.0 * opened / considered, 1) if considered else None,
                    "saveback_rate_pct": round(100.0 * st["OK"] / opened, 1) if opened else None,
                    "open_s_median": round(statistics.median(walls), 2) if walls else None,
                    "open_s_max": round(max(walls), 2) if walls else None, "rss_mb_max": max(rss) if rss else None,
                    "missing_samples_files": sum(1 for r in rs if (num(r.get("missing")) or 0) > 0 and status(r["result"]) == "OK")}
    return out


def gate(base, now):
    b = {r["path"]: r for r in base}
    n = {r["path"]: r for r in now}
    fails, warns, infos = [], [], []
    for p, r in n.items():
        s = status(r["result"])
        if p not in b:
            if s in ("FAIL", "SAVEBACK"):
                fails.append(("new file fails", s, r["result"][:80], p))
            else:
                infos.append(("new file", s, "", p))
            continue
        bs = b[p]["status"]
        if bs == "OK" and s != "OK":
            fails.append(("regression", f"{bs}→{s}", r["result"][:80], p))
        elif s == "SAVEBACK" and bs != "SAVEBACK":
            fails.append(("new save-back failure", f"{bs}→{s}", r["result"][:80], p))
        elif bs != "OK" and s == "OK":
            infos.append(("improved (refresh the baseline)", f"{bs}→OK", "", p))
        elif s == "FAIL" and bs != "FAIL":
            fails.append(("new failure", f"{bs}→{s}", r["result"][:80], p))
        if s == "OK" and bs == "OK":
            bc, nc = classes(b[p]), classes(r)
            fell = {k: (bc[k], nc.get(k, 0)) for k in bc if nc.get(k, 0) < bc[k]}
            more_listed = listed(r) > listed(b[p])
            if fell and not more_listed:
                fails.append(("silent drop", ", ".join(f"{k} {x}→{y}" for k, (x, y) in fell.items()), "", p))
            elif fell or more_listed:
                warns.append(("listed losses grew", f"{listed(b[p])}→{listed(r)}", ", ".join(fell), p))
    for p in b:
        if p not in n:
            warns.append(("not run", b[p]["status"], "", p))
    return fails, warns, infos


def card_lines(summ, tool_args, build, date):
    lines = []
    for fmt, s in summ.items():
        lines.append(f"G/{fmt}\tload rate {s['load_rate_pct']} % ({s['ok'] + s['saveback_fail']} of {s['files'] - s['refused']} opened, "
                     f"{s['refused']} refused by design); save-back {s['saveback_rate_pct']} %; open median {s['open_s_median']} s, "
                     f"peak RSS {s['rss_mb_max']} MB {al.EM_DASH} `{tool_args}` {al.EM_DASH} {build} {al.EM_DASH} {date}")
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("cmd", nargs="?", choices=["summary", "baseline", "gate"])
    ap.add_argument("a", nargs="?")
    ap.add_argument("b", nargs="?")
    ap.add_argument("--json")
    ap.add_argument("--card-lines", action="store_true")
    ap.add_argument("--build", help="the build measured (default: the binary's .commit file / the repository)")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.cmd or not a.a:
        ap.print_help()
        return 2
    if a.cmd == "summary":
        rows = al.read_tsv(a.a)
        summ = summarise(rows)
        print("fmt\tfiles\tok\tsaveback\trefused\tfail\tload%\tsaveback%\topen_s_med\topen_s_max\trss_mb_max\tmissing_samples_files")
        for fmt, s in summ.items():
            print("\t".join(str(x) for x in (fmt, s["files"], s["ok"], s["saveback_fail"], s["refused"], s["fail"], s["load_rate_pct"],
                                             s["saveback_rate_pct"], s["open_s_median"], s["open_s_max"], s["rss_mb_max"], s["missing_samples_files"])))
        bad = [r for r in rows if status(r["result"]) != "OK"]
        if bad:
            print("\nnot OK:")
            for r in bad:
                print(f"  {r['fmt']}\t{status(r['result'])}\trc={r['rc']}\t{r['result'][:90]}\t{Path(r['path']).name[:60]}")
        if a.json:
            al.write_json(a.json, {"tool": "corpus-summary.py", "results": a.a, "date": al.today(), "formats": summ})
        if a.card_lines:
            for l in card_lines(summ, f"corpus-gate.sh {Path(a.a).name}", a.build or al.git_build(), al.today()):
                print(l)
        return 0
    if a.cmd == "baseline":
        rows = al.read_tsv(a.a)
        out = [{"fmt": r["fmt"], "status": status(r["result"]), "n_unsupported": r.get("n_unsupported", ""),
                "n_notrepro": r.get("n_notrepro", ""), "n_dropped": r.get("n_dropped", ""), "classes": r.get("classes", ""),
                "path": r["path"]} for r in rows]
        al.write_tsv(a.b, out, BASE_FIELDS)
        print(f"baseline: {len(out)} files, " + ", ".join(f"{k} {v}" for k, v in collections.Counter(r['status'] for r in out).items()) + f" → {a.b}")
        return 0
    base, now = al.read_tsv(a.a), al.read_tsv(a.b)
    fails, warns, infos = gate(base, now)
    for tag, rows in (("FAIL", fails), ("WARN", warns), ("INFO", infos)):
        for x in rows:
            print(f"{tag}\t{x[0]}\t{x[1]}\t{x[2]}\t{x[3]}")
    print(f"corpus gate: {'FAIL' if fails else 'PASS'} ({len(now)} files; {len(fails)} failures, {len(warns)} warnings, {len(infos)} notes)")
    if a.json:
        al.write_json(a.json, {"tool": "corpus-summary.py gate", "baseline": a.a, "results": a.b, "date": al.today(),
                               "pass": not fails, "fails": fails, "warns": warns, "infos": infos, "formats": summarise(now)})
    return 1 if fails else 0


def selftest():
    with al.SelfTest("corpus-summary") as t:
        hdr = ["fmt", "rc", "result", "wall_s", "rss_mb", "openMs", "missing", "n_unsupported", "n_notrepro", "n_dropped", "classes", "path"]
        def row(fmt, res, path, cls="", nr=""):
            return {"fmt": fmt, "rc": "0", "result": res, "wall_s": "1.0", "rss_mb": "100", "openMs": "", "missing": "0",
                    "n_unsupported": "", "n_notrepro": nr, "n_dropped": "", "classes": cls, "path": path}
        r1 = [row("flp", "OK", "/a.flp", "notes=10,clips=2"), row("als", "OK", "/b.als"), row("band", "ERROR a project from GarageBand 6–11", "/c.band"),
              row("mid", "OK", "/d.mid", "notes=5")]
        al.write_tsv(t.tmp / "r1.tsv", r1, hdr)
        import contextlib
        import io
        with contextlib.redirect_stdout(io.StringIO()):
            t.check(main(["baseline", str(t.tmp / "r1.tsv"), str(t.tmp / "base.tsv")]) == 0, "baseline written")
            t.check(main(["gate", str(t.tmp / "base.tsv"), str(t.tmp / "r1.tsv")]) == 0, "same results pass")
        r2 = [row("flp", "OK", "/a.flp", "notes=9,clips=2"), row("als", "ERROR the saved file could not be read back", "/b.als"),
              r1[2], row("mid", "OK", "/d.mid", "notes=4", nr="1")]
        al.write_tsv(t.tmp / "r2.tsv", r2, hdr)
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = main(["gate", str(t.tmp / "base.tsv"), str(t.tmp / "r2.tsv"), "--json", str(t.tmp / "g.json")])
        out = buf.getvalue()
        t.check(rc == 1, "gate fails")
        t.check("silent drop\tnotes 10→9" in out, "silent drop found (notes fell, nothing listed)")
        t.check("regression\tOK→SAVEBACK" in out, "save-back regression found")
        t.check("WARN\tlisted losses grew" in out, "a listed loss is only a warning")
        s = summarise(al.read_tsv(t.tmp / "r1.tsv"))
        t.check(s["band"]["refused"] == 1 and s["flp"]["load_rate_pct"] == 100.0, "summary statuses")


if __name__ == "__main__":
    sys.exit(main())
