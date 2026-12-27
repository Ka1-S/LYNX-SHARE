#!/usr/bin/env python3
"""release-health.py: the release-health summary of one LYNX SHARE version (round 190zt, audit 0.1.35 L-observability ad1438,
L-crashWindows 094006, L-crashMac 1f3935, J-crashReports 847505). RELEASE-CHECKLIST runs it a week after each release and
before the next one; it writes tracker/CRASH-<version>.md.

    release-health.py <version> [--reports DIR] [--releases releases.json] [--symbols DIR] [--sessions stats.json]
                      [--prev VERSION] [--top 10] [--out CRASH-<version>.md] [--json out.json]
    release-health.py --selftest

What it reads (nothing personal: no user text, no paths, machine hashes only, as audit-crashrank.py):
  --reports   the crash service's full reports, one JSON per report (`scripts/audit/audit-crashmap.py --fetch` stores them;
              the admin key is read there, never here)
              (default as in audit-crashrank.py, below $LYNX_WORK = the machine's work folder)
  --releases  the GitHub releases list saved to a file (`gh api repos/Ka1-S/LYNX-SHARE/releases --paginate > releases.json`):
              publish times and download counts per OS
  --symbols   scripts/crash-symbols-fetch.sh's folder (function names, and file:line where the release kept line tables)
  --sessions  the opt-in session counter's table (`ssh lynx-vps curl -s '127.0.0.1:8083/v1/session/stats?days=366'`):
              the denominator of the crash-free session rate (sessions that ended clean / crash / hang / unclean)

What it writes, for <version> and the version before it (--prev, default the previous release in the list):
  1. sessions (opt-in counter): sessions, crash-free share (no crash and no hang), unclean share, per OS;
  2. crash machines per 1k downloads per OS (crash + hang reports, a lower bound: most users never send reports);
  3. the top crash / hang signatures of the version, grouped by their top three own frames (J-crashReports 847505: the
     same bug reached through another caller is one group), NEW when no older version had it, with symbols;
  4. signatures of the previous version that this one no longer reports (fix candidates, read against its sessions);
  5. sample size per OS: an OS with fewer than 20 reporting machines is marked "too few to rank" (L-crashMac 1f3935).
"""
from __future__ import annotations

import argparse
import collections
import importlib.util
import json
import shutil
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("crashrank", HERE / "audit" / "audit-crashrank.py")
cr = importlib.util.module_from_spec(_spec)
sys.modules["crashrank"] = cr
_spec.loader.exec_module(cr)
cm = cr.cm

OS_NAMES = {"windows": "Windows", "linux": "Linux", "macos": "macOS"}
MIN_MACHINES = 20


def base(v):
    return cr.base_version(v)


def sessions_table(path):
    """{(version, OS): Counter(ended -> n)} from the session service's stats JSON (columns + rows)."""
    out = collections.defaultdict(collections.Counter)
    if not path:
        return out
    data = json.loads(Path(path).read_text())
    cols = data.get("columns") or ["day", "version", "os", "arch", "ended", "minutes", "n"]
    for row in data.get("rows", []):
        r = dict(zip(cols, row))
        out[(base(r["version"]), OS_NAMES.get(r["os"], r["os"]))][r["ended"]] += int(r["n"])
    return out


def session_summary(table, version):
    rows = []
    total = collections.Counter()
    for (v, o), c in sorted(table.items()):
        if v != version:
            continue
        rows.append((o, c))
        total.update(c)
    if rows:
        rows.append(("all", total))
    out = []
    for o, c in rows:
        n = sum(c.values())
        bad = c["crash"] + c["hang"]
        out.append({"os": o, "sessions": n, "clean": c["clean"], "crash": c["crash"], "hang": c["hang"], "unclean": c["unclean"],
                    "crash_free": round(100.0 * (n - bad) / n, 2) if n else None,
                    "unclean_share": round(100.0 * c["unclean"] / n, 2) if n else None})
    return out


def frames3_key(report):
    """The top three own (LYNX) frames after the crash handler, else the signature: one group per bug, whatever led there."""
    fr = cm.frames(cm.stack_text(report))
    own = [f"{m}+0x{o}" for (_, m, o) in cm.app_frames(fr, report.get("kind")) if cm.is_app(m)][:3]
    return " | ".join(own) if own else cm.signature(report)[0]


IGNORED = collections.Counter()  # (round 191d, C19 S8) reports left out by load_reports: forks / renamed exes / own builds


def load_reports(reports_dir, commits=None):
    out = []
    for f in sorted(Path(reports_dir).glob("*.json")):
        try:
            r = json.loads(f.read_text())
        except Exception:  # noqa: BLE001
            continue
        if r.get("test"):
            continue
        why = cr.foreign_reason(r, commits)  # (round 191d, NOTES-SWEEP C19 S8: forks and renamed copies are not ours)
        if why:
            IGNORED["renamed exe" if why.startswith("renamed") else "not a release build"] += 1
            continue
        out.append(r)
    return out


def analyse(version, reports, releases, symdir=None, sessions=None, prev=None, top=10):
    order = sorted({base(v) for v in releases} | {base((r.get("app") or {}).get("version") or "") for r in reports}, key=cr.vkey)
    if prev is None:
        older = [v for v in order if cr.vkey(v) < cr.vkey(version)]
        prev = older[-1] if older else None
    sym = cr.Sym(symdir)
    groups = collections.defaultdict(lambda: {"reports": 0, "machines": set(), "kinds": collections.Counter(), "os": collections.Counter(),
                                              "versions": collections.Counter(), "signature": None, "sample": None})
    per_os = collections.defaultdict(lambda: {"machines": set(), "crash_machines": set(), "reports": collections.Counter()})
    for r in reports:
        v = base((r.get("app") or {}).get("version") or "")
        osn = cm.osname(r)
        mach = cm.machine_hash(r)
        if v in (version, prev):
            p = per_os[(v, osn)]
            p["machines"].add(mach)
            p["reports"][r.get("kind")] += 1
            if r.get("kind") in cr.CRASHY:
                p["crash_machines"].add(mach)
        if r.get("kind") not in cr.CRASHY:
            continue
        g = groups[frames3_key(r)]
        g["reports"] += 1
        g["machines"].add(mach)
        g["kinds"][r["kind"]] += 1
        g["os"][osn] += 1
        g["versions"][v] += 1
        g["signature"] = g["signature"] or cm.signature(r)[0]
        if g["sample"] is None:
            app = r.get("app") or {}
            fr = cm.frames(cm.stack_text(r))
            g["sample"] = {"commit": (app.get("commit") or "").replace("-dirty", ""), "windows": osn == "Windows",
                           "mac": cr.mac_arch(r) if osn == "macOS" else None,
                           "offs": [o for (_, m, o) in cm.app_frames(fr, r.get("kind")) if cm.is_app(m)][:3]}
    for g in groups.values():
        s = g["sample"]
        sym.add(s["commit"], s["windows"], s["offs"], s["mac"])
    sym.resolve()

    def first_version(g):
        vs = sorted(g["versions"], key=cr.vkey)
        return vs[0] if vs else None

    def row(key, g):
        s = g["sample"]
        return {"group": key, "signature": g["signature"], "machines": len(g["machines"]), "reports": g["reports"],
                "kinds": dict(g["kinds"]), "os": dict(g["os"]), "versions": dict(sorted(g["versions"].items(), key=lambda kv: cr.vkey(kv[0]))),
                "new": first_version(g) == version, "symbols": sym.names(s["commit"], s["windows"], s["offs"], s["mac"])}

    mine = [(k, g) for k, g in groups.items() if g["versions"].get(version)]
    mine.sort(key=lambda kg: (-len({m for m in kg[1]["machines"]}), -kg[1]["versions"][version]))
    gone = [(k, g) for k, g in groups.items() if prev and g["versions"].get(prev) and not g["versions"].get(version)]
    gone.sort(key=lambda kg: -kg[1]["versions"][prev])
    rates = []
    for v in (prev, version):
        if not v:
            continue
        dls = (releases.get(v) or {}).get("downloads", {})
        for osn in ("Windows", "macOS", "Linux"):
            p = per_os.get((v, osn))
            cmach = len(p["crash_machines"]) if p else 0
            dl = dls.get(osn)
            rates.append({"version": v, "os": osn, "machines": len(p["machines"]) if p else 0, "crash_machines": cmach,
                          "downloads": dl, "per_1k": round(1000.0 * cmach / dl, 1) if dl else None,
                          "reports": dict(p["reports"]) if p else {},
                          "too_few": (len(p["machines"]) if p else 0) < MIN_MACHINES})
    table = sessions_table(sessions) if sessions else {}
    return {"version": version, "prev": prev, "rates": rates,
            "sessions": {v: session_summary(table, v) for v in (prev, version) if v},
            "top": [row(k, g) for k, g in mine[:top]], "gone": [row(k, g) for k, g in gone[:top]],
            "groups_total": len(mine), "ignored": dict(IGNORED)}


def md(res):
    v, p = res["version"], res["prev"]
    L = [f"# Release health: LYNX SHARE {v}", "",
         f"Made by scripts/release-health.py (round 190zt). Previous version: {p or '-'}. Crash and hang reports are opt-in "
         "(a lower bound); sessions come from the opt-in session counter (off by default). Left out as not LYNX SHARE "
         f"releases (forks, renamed copies, own builds): {', '.join(f'{k} {n}' for k, n in (res.get('ignored') or {}).items()) or 'none'}.", "",
         "## Sessions (opt-in counter)"]
    for ver in (v, p):
        rows = res["sessions"].get(ver) if ver else None
        if ver is None:
            continue
        if not rows:
            L.append(f"- {ver}: no session counts (counter not live, or no --sessions file)")
            continue
        L += ["", f"**{ver}**", "", "| OS | sessions | crash-free | crash | hang | unclean (share) |", "|---|---:|---:|---:|---:|---:|"]
        for r in rows:
            L.append(f"| {r['os']} | {r['sessions']} | {r['crash_free']} % | {r['crash']} | {r['hang']} | {r['unclean']} ({r['unclean_share']} %) |")
    L += ["", "## Crash machines per 1k downloads", "", "| version | OS | machines reporting | crash / hang machines | downloads | per 1k | sample |",
          "|---|---|---:|---:|---:|---:|---|"]
    for r in res["rates"]:
        L.append(f"| {r['version']} | {r['os']} | {r['machines']} | {r['crash_machines']} | {r['downloads'] or '-'} | "
                 f"{r['per_1k'] if r['per_1k'] is not None else '-'} | {'too few to rank' if r['too_few'] else 'ok'} |")
    L += ["", f"## Top crash / hang groups of {v} (grouped by the top three own frames; {res['groups_total']} groups)", "",
          "| # | group (top 3 own frames) | machines | reports | kinds | OS | versions | new | symbols |", "|---:|---|---:|---:|---|---|---|---|---|"]
    for i, r in enumerate(res["top"], 1):
        L.append(f"| {i} | `{r['group'][:80]}` | {r['machines']} | {r['reports']} | {', '.join(f'{k} {n}' for k, n in r['kinds'].items())} | "
                 f"{', '.join(f'{k} {n}' for k, n in r['os'].items())} | {', '.join(f'{k}:{n}' for k, n in r['versions'].items())} | "
                 f"{'NEW' if r['new'] else ''} | {' ← '.join(r['symbols']) or '-'} |")
    if p:
        L += ["", f"## Groups {p} reported that {v} does not (fix candidates: check against {v}'s sessions before calling them fixed)", "",
              "| group | machines | reports | symbols |", "|---|---:|---:|---|"]
        for r in res["gone"]:
            L.append(f"| `{r['group'][:80]}` | {r['machines']} | {r['reports']} | {' ← '.join(r['symbols']) or '-'} |")
    return "\n".join(L) + "\n"


def selftest():
    d = Path(tempfile.mkdtemp(prefix="release-health-st-"))
    try:
        rep = d / "r"
        rep.mkdir()
        sysm = lambda o, cpu: {"os": o, "osVersion": "x", "cpu": cpu, "cores": 8, "memoryMb": 16000}  # noqa: E731
        k = 0

        def w(v, kind, osn, cpu, text):
            nonlocal k
            k += 1
            (rep / f"{k}.json").write_text(json.dumps({"id": str(k), "kind": kind, "test": False, "created": "2026-01-05T00:00:00+00:00",
                                                       "app": {"version": v, "commit": "abc"}, "system": sysm(osn, cpu), kind: {"text": text}}))
        # one bug reached from two callers: one group (top three own frames the same)
        w("0.1.2", "crash", "Linux 6", "A", "0: LYNX+0x10\n1: LYNX+0x20\n2: LYNX+0x30\n3: LYNX+0x40\n")
        w("0.1.2", "crash", "Linux 6", "B", "0: LYNX+0x10\n1: LYNX+0x20\n2: LYNX+0x30\n3: LYNX+0x99\n")
        w("0.1.2", "hang", "Mac OSX 15", "Apple M2", "LYNX UI thread not responding\n0: libsystem_c.dylib+0x1\n1: LYNX+0x50\n")
        w("0.1.1", "crash", "Windows 11", "C", "0: LYNX.exe+0x77\n")
        w("0.1.2", "crash", "Linux 6", "A", "0: LYNX+0x10\n1: LYNX+0x20\n2: LYNX+0x30\n")
        # (round 191d, C19 S8) a fork: a renamed exe sending its own crashes as 0.1.2 is left out
        w("0.1.2", "crash", "Windows 11", "D", "exception 0xc0000005 at NowWaves-Painel.exe+0x1b960c\n0: NowWaves-Painel.exe+0x1b960c\n")
        (d / "s.json").write_text(json.dumps({"ok": True, "columns": ["day", "version", "os", "arch", "ended", "minutes", "n"], "rows": [
            ["2026-01-05", "0.1.2", "linux", "x86_64", "clean", "5-30", 96], ["2026-01-05", "0.1.2", "linux", "x86_64", "crash", "0-5", 3],
            ["2026-01-05", "0.1.2", "linux", "x86_64", "hang", "0-5", 1], ["2026-01-06", "0.1.2", "macos", "arm64", "unclean", "120+", 4]]}))
        rel = {"0.1.1": {"published": "2025-12-30T00:00:00Z", "downloads": {"Windows": 100}},
               "0.1.2": {"published": "2026-01-03T00:00:00Z", "downloads": {"Linux": 1000, "macOS": 10}}}
        IGNORED.clear()
        res = analyse("0.1.2", load_reports(rep, {"abc"}), rel, None, d / "s.json")
        ok_ignored = res["ignored"] == {"renamed exe": 1}
        ok = res["prev"] == "0.1.1" and ok_ignored
        top = res["top"]
        ok = ok and len(top) == 2 and top[0]["group"] == "LYNX+0x10 | LYNX+0x20 | LYNX+0x30" and top[0]["machines"] == 2 and top[0]["reports"] == 3
        ok = ok and top[0]["new"] and any(r["group"].startswith("LYNX+0x50") for r in top)
        lin = next(r for r in res["rates"] if r["version"] == "0.1.2" and r["os"] == "Linux")
        ok = ok and lin["crash_machines"] == 2 and lin["per_1k"] == 2.0 and lin["too_few"]
        allrow = next(r for r in res["sessions"]["0.1.2"] if r["os"] == "all")
        ok = ok and allrow["sessions"] == 104 and allrow["crash_free"] == round(100.0 * 100 / 104, 2) and allrow["unclean"] == 4
        ok = ok and len(res["gone"]) == 1 and res["gone"][0]["group"] == "LYNX.exe+0x77" and res["gone"][0]["reports"] == 1
        text = md(res)
        ok = ok and "crash-free" in text and "too few to rank" in text and "NEW" in text and "renamed exe 1" in text
        print("selftest", "PASS" if ok else "FAIL")
        if not ok:
            print(json.dumps(res, indent=1, default=str)[:3000])
        return 0 if ok else 1
    finally:
        shutil.rmtree(d)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("version", nargs="?")
    ap.add_argument("--reports", default=cr.DEFAULT_REPORTS)
    ap.add_argument("--releases", default=cr.DEFAULT_RELEASES)
    ap.add_argument("--symbols")
    ap.add_argument("--sessions")
    ap.add_argument("--commits", help="release commits, lines '<tag> <commit>' (default: this repository's v* tags)")
    ap.add_argument("--prev")
    ap.add_argument("--top", type=int, default=10)
    ap.add_argument("--out")
    ap.add_argument("--json")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.version:
        ap.error("the version is needed (e.g. 0.1.35)")
    if not Path(a.reports).is_dir():
        ap.error(f"no {a.reports}: set LYNX_WORK to the work folder, or give --reports")
    if not Path(a.releases).is_file():
        ap.error(f"no {a.releases}: set LYNX_WORK to the work folder, or give --releases")
    if not a.out and not Path(cr.WORK, "tracker").is_dir():
        ap.error(f"no {cr.WORK}/tracker: set LYNX_WORK to the work folder, or give --out")
    version = base(a.version.lstrip("v"))
    res = analyse(version, load_reports(a.reports, cr.release_commits(a.commits)), cr.load_releases(a.releases), a.symbols, a.sessions, a.prev, a.top)
    out = Path(a.out or f"{cr.WORK}/tracker/CRASH-{version}.md")
    out.write_text(md(res))
    if a.json:
        Path(a.json).write_text(json.dumps(res, indent=1, default=str))
    print(f"{version}: {res['groups_total']} crash / hang groups, previous {res['prev']} -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
