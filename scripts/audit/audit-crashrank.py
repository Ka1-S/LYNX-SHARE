#!/usr/bin/env python3
"""audit-crashrank.py: the crash map of the field (round 190wy, audit 0.1.35 W6, L.md §4): crash / hang signatures ranked by
machines and versions, rates per OS per 1k downloads, the release-day class, and how fast users leave a version (does the
update notice reach them).

    audit-crashrank.py [--reports DIR] [--releases releases.json] [--symbols DIR] [--out OUT.json] [--md OUT.md]
    audit-crashrank.py --selftest

Inputs: the crash service's full reports (one JSON per report, as `audit-crashmap.py --fetch` stores them; the admin key is
only used there, never here), the GitHub releases list (`gh api repos/Ka1-S/LYNX-SHARE/releases` saved to a file: tag,
publish time, asset download counts), optional symbols (`DIR/<commit>/LYNX`: an ELF with symbols, e.g. the release's
`LYNX-linux-x86_64.debug`) for function names of the top frames.
Rules: reports with `test: true` are dropped (test-mode runs); so are forks / renamed copies of LYNX.exe and builds no
release tag names (round 191d: --commits, default the repository's v* tags). A machine = audit-crashmap's machine hash (OS, CPU, cores,
memory, OS version without the kernel). A signature = audit-crashmap's signature (first non-system frame after the crash
handler; a Windows exception line as is). Version = the report's app.version, the hotfix number kept (0.1.31.1).
Rates: crash machines (kinds crash + hang) per 1k downloads of that OS's packages of that release (lower bound: most users
never opt in to reports; downloads include in-app updates).
Update reach: per release R (publish time T), the machines that sent a report from the previous release P after T + 24 h
(still running P a day later), and of the machines that reported from P at all, the share that later reports from R or
newer (moved up). Personal data: none is read or written (no user text, no paths; machine hashes only).
"""
from __future__ import annotations

import argparse
import collections
import datetime as dt
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("crashmap", HERE / "audit-crashmap.py")
cm = importlib.util.module_from_spec(_spec)
sys.modules["crashmap"] = cm
_spec.loader.exec_module(cm)

WORK = os.environ.get("LYNX_WORK", "$LYNX_WORK")  # the machine's work folder
DEFAULT_REPORTS = f"{WORK}/190wy/crash/full"
DEFAULT_RELEASES = f"{WORK}/190wy/crash/releases.json"
CRASHY = ("crash", "hang")
REPO = HERE.parent.parent


# --- round 191d (NOTES-SWEEP C19 / QUALITY-SCORECARD S8): forks and renamed copies are not LYNX SHARE's field crashes.
# A report counts only when (1) no frame names another program (a renamed LYNX.exe, e.g. "NowWaves-Painel.exe", is a fork:
# 37 reports in the 190wy set claimed 0.1.31.1) and (2) its commit is the commit of a release tag (release builds may say
# "-dirty"; that suffix is ignored). Without a commit list (no tags, no --commits) only rule (1) applies.
def release_commits(path=None, repo=REPO):
    """{commit (10 hex)} of the release tags: from a file (lines "<tag> <commit>", '#' comments) or from the repo's tags."""
    out = set()
    if path:
        for line in Path(path).read_text().splitlines():
            parts = line.split("#")[0].split()
            if parts:
                out.add(parts[-1][:10].lower())
        return out
    try:
        txt = subprocess.run(["git", "-C", str(repo), "for-each-ref", "refs/tags/v*", "--format=%(refname:short) %(*objectname) %(objectname)"],
                             capture_output=True, text=True, timeout=30).stdout
    except (OSError, subprocess.SubprocessError):
        return out
    for line in txt.splitlines():
        parts = line.split()
        if len(parts) >= 2:
            out.add(parts[1][:10].lower())  # the peeled commit of an annotated tag, else the tag's own object (a lightweight tag)
    return out


def foreign_reason(report, commits=None):
    """'' for a LYNX SHARE release report, else why it is left out ("renamed exe X" / "not a release build C")."""
    for (_, mod, _) in cm.frames(cm.stack_text(report)):
        if mod.lower().endswith(".exe") and mod.lower() not in ("lynx.exe", "lynx share.exe"):
            return f"renamed exe {mod}"
    if commits:
        c = ((report.get("app") or {}).get("commit") or "").replace("-dirty", "").lower()[:10]
        if c and c not in commits:
            return f"not a release build {c}"
    return ""


def ts(s):
    if not s:
        return None
    try:
        return dt.datetime.fromisoformat(s.replace("Z", "+00:00")).astimezone(dt.timezone.utc)
    except ValueError:
        return None


def vkey(v):
    return tuple(int(x) if x.isdigit() else 0 for x in re.split(r"[.\-]", v or "0"))


def base_version(v):
    return ".".join((v or "?").split(".")[:3])


def asset_os(name):
    n = name.lower()
    if "symbol" in n or n.endswith((".txt", ".sig", ".asc", ".zsync", ".json", ".debug")):
        return "meta"
    if "windows" in n or n.endswith((".exe", ".msix", ".msixbundle", ".appx")):
        return "Windows"
    if "mac" in n or n.endswith((".dmg", ".pkg")):
        return "macOS"
    if "linux" in n or "appimage" in n or n.endswith((".deb", ".rpm", ".flatpak")):
        return "Linux"
    return "meta"


def load_releases(path):
    rel = {}
    if not path or not os.path.exists(path):
        return rel
    for r in json.load(open(path)):
        if r.get("draft"):
            continue
        m = re.match(r"v?(\d+\.\d+\.\d+(?:\.\d+)?)", r.get("tag_name", ""))
        if not m:
            continue
        per = collections.Counter()
        for a in r.get("assets", []):
            per[asset_os(a["name"])] += a.get("download_count", 0)
        rel[m.group(1)] = {"tag": r["tag_name"], "published": r.get("published_at"), "downloads": dict(per)}
    return rel


def mac_arch(report):
    """The macOS slice a report's frames come from: arm64 (Apple silicon, or a build named so) or x86_64."""
    app = report.get("app") or {}
    cpu = (report.get("system") or {}).get("cpu") or ""
    build = app.get("build") or ""
    if "x86_64" in build:
        return "x86_64"
    return "arm64" if "arm64" in build or cpu.startswith("Apple") else "x86_64"


class Sym:
    """Function names for app frames. Layout: DIR/<commit>/LYNX (Linux ELF with symbols, e.g. the release's
    LYNX-linux-x86_64.debug), DIR/<commit>/win/LYNX.exe + LYNX.pdb (the release exe and the CI artifact LYNX-symbols:
    the exe names the PDB relatively, so the symbolizer runs inside that folder) and (round 190zt, audit L-crashMac d7ce45)
    DIR/<commit>/macos/LYNX.dSYM (the macOS line tables, from 0.1.35: frames get file and line; a report's module offset is
    from the Mach-O header, so the address is 0x100000000 + offset in the report's slice). One symbolizer call per binary."""

    def __init__(self, d):
        self.d = Path(d) if d else None
        self.tool = os.environ.get("LLVM_SYMBOLIZER") or shutil.which("llvm-symbolizer") or next(
            (p for p in ("/home/kauan/opt/llvm18-190kz/usr/bin/llvm-symbolizer-18", "/home/kauan/opt/llvm-dl/root/usr/bin/llvm-symbolizer-22")
             if os.path.exists(p)), None)
        self.env = dict(os.environ)
        if self.tool and "llvm18-190kz" in self.tool:
            self.env["LD_LIBRARY_PATH"] = "/home/kauan/opt/llvm18-190kz/usr/lib/x86_64-linux-gnu"
        self.cache = {}
        self.want = collections.defaultdict(set)

    def target(self, commit, windows, mac=None):
        if not self.d or not self.tool or not commit:
            return None
        if mac:
            b = self.d / commit / "macos/LYNX.dSYM/Contents/Resources/DWARF/LYNX"
        else:
            b = self.d / commit / ("win/LYNX.exe" if windows else "LYNX")
        return b if b.exists() else None

    def add(self, commit, windows, offsets, mac=None):
        b = self.target(commit, windows, mac)
        if b:
            self.want[(b, mac)].update(offsets)

    def resolve(self):
        import struct
        for (b, mac), offs in self.want.items():
            offs = sorted(offs)
            base = 0
            if mac:
                p = subprocess.run([self.tool, "--obj=" + str(b), "--default-arch=" + mac, "--functions=short", "--inlining=false",
                                    "--demangle"] + [hex(0x100000000 + int(o, 16)) for o in offs], capture_output=True, text=True,
                                   timeout=1800, errors="replace", env=self.env)
                blocks = [x.split("\n") for x in p.stdout.strip().split("\n\n")]
                for o, blk in zip(offs, blocks):
                    fn = blk[0] if blk else "?"
                    loc = blk[1] if len(blk) > 1 else ""
                    loc = re.sub(r"^.*?/(src|third_party|juce-patched|_deps)/", r"\1/", loc)
                    self.cache[(str(b), mac, o)] = fn[:90] + (f" ({loc})" if loc and not loc.startswith("??") else "")
                continue
            if b.suffix.lower() == ".exe":
                head = b.read_bytes()[:4096]
                pe = struct.unpack_from("<I", head, 0x3C)[0]
                magic = struct.unpack_from("<H", head, pe + 24)[0]
                base = struct.unpack_from("<Q", head, pe + 48)[0] if magic == 0x20B else struct.unpack_from("<I", head, pe + 52)[0]
            if b.suffix.lower() != ".exe":
                # the release .debug files carry .symtab only (no DWARF, .text NOBITS): nearest preceding symbol via nm
                import bisect
                nm = subprocess.run(["nm", "-n", "-C", "--defined-only", str(b)], capture_output=True, text=True, timeout=600, errors="replace")
                addrs, names = [], []
                for ln in nm.stdout.splitlines():
                    parts = ln.split(" ", 2)
                    if len(parts) == 3 and parts[1] in "tTwWiI":
                        addrs.append(int(parts[0], 16))
                        names.append(parts[2])
                for o in offs:
                    a = int(o, 16)
                    i = bisect.bisect_right(addrs, a) - 1
                    self.cache[(str(b), o)] = (names[i][:90] + f"+0x{a - addrs[i]:x}") if i >= 0 and a - addrs[i] < 1 << 20 else "?"
                continue
            p = subprocess.run([self.tool, "--obj=" + b.name, "--functions=short", "--inlining=false", "--demangle"]
                               + [hex(base + int(o, 16)) for o in offs], capture_output=True, text=True, timeout=1800,
                               errors="replace", cwd=str(b.parent), env=self.env)
            blocks = [x.split("\n") for x in p.stdout.strip().split("\n\n")]
            for o, blk in zip(offs, blocks):
                fn = blk[0] if blk else "?"
                loc = blk[1] if len(blk) > 1 else ""
                loc = re.sub(r"^.*?/(src|third_party|juce-patched|_deps)/", r"\1/", loc)
                self.cache[(str(b), o)] = fn[:90] + (f" ({loc})" if loc and not loc.startswith("??") else "")
        self.want.clear()

    def names(self, commit, windows, offsets, mac=None):
        b = self.target(commit, windows, mac)
        if not b:
            return []
        return [self.cache.get((str(b), mac, o) if mac else (str(b), o), "?") for o in offsets]


def analyse(reports_dir, releases, symdir=None, commits=None):
    reps = []
    ignored = collections.Counter()
    for f in sorted(Path(reports_dir).glob("*.json")):
        try:
            r = json.loads(f.read_text())
        except Exception:  # noqa: BLE001
            continue
        if r.get("test"):
            continue
        why = foreign_reason(r, commits)
        if why:
            ignored["renamed exe" if why.startswith("renamed") else "not a release build"] += 1  # (round 191d, C19 S8)
            continue
        app = r.get("app") or {}
        sig, _ = cm.signature(r)
        fr = cm.frames(cm.stack_text(r))
        app_offs = [o for (_, mod, o) in cm.app_frames(fr, r.get("kind")) if cm.is_app(mod)][:4]
        reps.append({"id": r.get("id"), "version": app.get("version") or "?", "commit": (app.get("commit") or "").replace("-dirty", ""),
                     "os": cm.osname(r), "kind": r.get("kind"), "machine": cm.machine_hash(r), "sig": sig,
                     "created": ts(r.get("created")) or ts(r.get("received")), "received": ts(r.get("received")),
                     "app_offs": app_offs, "windows": cm.osname(r) == "Windows", "macos": cm.osname(r) == "macOS",
                     "mac_arch": mac_arch(r) if cm.osname(r) == "macOS" else None, "steps_last": ((r.get("steps") or [""])[-1] if isinstance(r.get("steps"), list) else "")})
    sym = Sym(symdir)
    # per version x OS
    vt = collections.defaultdict(lambda: {"reports": collections.Counter(), "machines": set(), "crash_machines": set(), "hang_machines": set()})
    for x in reps:
        c = vt[(x["version"], x["os"])]
        c["reports"][x["kind"]] += 1
        c["machines"].add(x["machine"])
        if x["kind"] == "crash":
            c["crash_machines"].add(x["machine"])
        if x["kind"] == "hang":
            c["hang_machines"].add(x["machine"])
    rates = []
    for (v, o), c in sorted(vt.items(), key=lambda kv: (vkey(kv[0][0]), kv[0][1])):
        dl = (releases.get(v) or {}).get("downloads", {}).get(o)
        cmach = len(c["crash_machines"] | c["hang_machines"])
        rates.append({"version": v, "os": o, "reports": dict(c["reports"]), "machines": len(c["machines"]),
                      "crash_machines": len(c["crash_machines"]), "hang_machines": len(c["hang_machines"]),
                      "crash_or_hang_machines": cmach, "downloads": dl,
                      "per_1k_downloads": round(1000.0 * cmach / dl, 1) if dl else None,
                      "crash_per_1k": round(1000.0 * len(c["crash_machines"]) / dl, 1) if dl else None,
                      "hang_per_1k": round(1000.0 * len(c["hang_machines"]) / dl, 1) if dl else None})
    # signatures ranked by machines (crash + hang only)
    sg = collections.defaultdict(lambda: {"reports": 0, "machines": set(), "versions": collections.Counter(), "os": collections.Counter(),
                                          "kinds": collections.Counter(), "first": None, "last": None, "sample": None})
    for x in reps:
        if x["kind"] not in CRASHY:
            continue
        g = sg[x["sig"]]
        g["reports"] += 1
        g["machines"].add(x["machine"])
        g["versions"][x["version"]] += 1
        g["os"][x["os"]] += 1
        g["kinds"][x["kind"]] += 1
        t = x["created"]
        if t:
            g["first"] = min(g["first"], t) if g["first"] else t
            g["last"] = max(g["last"], t) if g["last"] else t
        if g["sample"] is None or (x["app_offs"] and not g["sample"]["app_offs"]):
            g["sample"] = x
    attr = {}
    cmj = cm.al.AUDIT_ROOT / "evidence/L/crashmap.json"
    if cmj.exists():
        for r in json.loads(cmj.read_text()).get("reports", []):
            attr[r["signature"]] = (r.get("items") or [], r.get("attributed_by"), r.get("why"))
    for g in sg.values():
        sm = g["sample"] or {}
        if sm:
            sym.add(sm.get("commit"), sm.get("windows"), sm.get("app_offs", []), sm.get("mac_arch"))
    sym.resolve()
    sigs = []
    for s, g in sorted(sg.items(), key=lambda kv: (-len(kv[1]["machines"]), -kv[1]["reports"])):
        sm = g["sample"] or {}
        names = sym.names(sm.get("commit"), sm.get("windows"), sm.get("app_offs", []), sm.get("mac_arch")) if sm else []
        it, by, why = attr.get(s, ([], None, None))
        sigs.append({"signature": s, "machines": len(g["machines"]), "reports": g["reports"], "kinds": dict(g["kinds"]),
                     "versions": dict(sorted(g["versions"].items(), key=lambda kv: vkey(kv[0]))), "os": dict(g["os"]),
                     "first": g["first"].isoformat() if g["first"] else None, "last": g["last"].isoformat() if g["last"] else None,
                     "items": it, "attributed_by": by, "why": why, "symbols": names, "sample_id": sm.get("id"),
                     "sample_commit": sm.get("commit")})
    # update reach
    seen = collections.defaultdict(list)  # machine -> [(version, created)]
    for x in reps:
        if x["created"]:
            seen[x["machine"]].append((x["version"], x["created"]))
    order = sorted({base_version(v) for v in releases}, key=vkey)
    reach = []
    oldest = min((vkey(base_version(x["version"])) for x in reps), default=(0,))
    order = [v for v in order if vkey(v) >= oldest][:] or order  # from the oldest version that sent reports
    if order and oldest > (0,):
        prev = [v for v in sorted({base_version(v) for v in releases}, key=vkey) if vkey(v) < oldest]
        order = prev[-1:] + order if False else order
    for i in range(1, len(order)):
        P, R = order[i - 1], order[i]
        T = ts((releases.get(R) or {}).get("published"))
        if not T:
            continue
        p_machines = {m for m, L in seen.items() if any(base_version(v) == P for v, _ in L)}
        p_after = {m for m, L in seen.items() if any(base_version(v) == P and t > T + dt.timedelta(hours=24) for v, t in L)}
        moved = {m for m in p_machines if any(vkey(base_version(v)) >= vkey(R) for v, _ in seen[m])}
        stuck = p_after - moved
        # machines that ran P before R's release and were seen again (any report kind) > 24 h after it: on R+ or still on P?
        before = {m for m, L in seen.items() if any(base_version(v) == P and t < T for v, t in L)}
        active = {m for m in before if any(t > T + dt.timedelta(hours=24) for _, t in seen[m])}
        act_up = {m for m in active if any(vkey(base_version(v)) >= vkey(R) and t > T for v, t in seen[m])}
        reach.append({"from": P, "to": R, "published": T.isoformat(), "machines_on_from": len(p_machines),
                      "reported_from_after_24h": len(p_after), "moved_up_later": len(moved),
                      "moved_share": round(100.0 * len(moved) / len(p_machines), 1) if p_machines else None,
                      "still_on_from_after_24h_never_moved": len(stuck),
                      "active_after": len(active), "active_after_on_new": len(act_up),
                      "active_after_on_new_share": round(100.0 * len(act_up) / len(active), 1) if active else None,
                      "last_report_from_after_release": max((t for m in p_after for v, t in seen[m] if base_version(v) == P), default=None)})
    for r in reach:
        if r["last_report_from_after_release"]:
            r["last_report_from_after_release"] = r["last_report_from_after_release"].isoformat()
    # release-day class: crash/hang signatures first seen in a version (not in any older version), within 7 days of its release
    first_ver = {}
    for s in sigs:
        vs = sorted(s["versions"], key=vkey)
        first_ver[s["signature"]] = vs[0] if vs else None
    newclass = collections.defaultdict(list)
    for s in sigs:
        v = first_ver[s["signature"]]
        if v:
            newclass[base_version(v)].append({"signature": s["signature"], "machines": s["machines"], "reports": s["reports"]})
    return {"reports_used": len(reps), "dropped_test": None, "ignored": dict(ignored), "rates": rates, "signatures": sigs, "reach": reach,
            "new_signatures_per_version": {k: sorted(v, key=lambda e: -e["machines"])[:10] for k, v in newclass.items()},
            "releases": releases}


def md(res, top=30):
    L = ["# Crash map (audit 0.1.35 W6, round 190wy): field crash / hang rates, top signatures, update reach", "",
         f"Reports used (test-mode reports dropped): {res['reports_used']}. Left out as not LYNX SHARE releases (forks, renamed "
         f"copies, own builds): {', '.join(f'{k} {v}' for k, v in (res.get('ignored') or {}).items()) or 'none'}.", "",
         "## Rates per version and OS (machines that sent a crash or hang report per 1k downloads of that OS's packages; a lower bound)",
         "| Version | OS | reports (crash / hang / unclean / manual) | machines | crash machines | hang machines | downloads | per 1k (crash+hang) |",
         "|---|---|---|---:|---:|---:|---:|---:|"]
    for r in res["rates"]:
        rp = r["reports"]
        L.append(f"| {r['version']} | {r['os']} | {rp.get('crash', 0)} / {rp.get('hang', 0)} / {rp.get('unclean', 0)} / {rp.get('manual', 0)} | "
                 f"{r['machines']} | {r['crash_machines']} | {r['hang_machines']} | {r['downloads'] or '-'} | {r['per_1k_downloads'] if r['per_1k_downloads'] is not None else '-'} |")
    L += ["", f"## Top {top} crash / hang signatures by machines", "| # | Signature | machines | reports | kinds | versions | OS | item(s) | top frames (symbols where available) |",
          "|---:|---|---:|---:|---|---|---|---|---|"]
    for i, s in enumerate(res["signatures"][:top], 1):
        L.append(f"| {i} | `{s['signature'][:70]}` | {s['machines']} | {s['reports']} | {', '.join(f'{k} {v}' for k, v in s['kinds'].items())} | "
                 f"{', '.join(f'{k}:{v}' for k, v in s['versions'].items())} | {', '.join(f'{k} {v}' for k, v in s['os'].items())} | "
                 f"{', '.join(s['items']) or '-'} ({s['attributed_by'] or '-'}) | {' ← '.join(s['symbols'][:3]) or '-'} |")
    L += ["", "## Update reach (machines seen on the older version; who moved up; who still ran it a day after the release)",
          "| from → to | published | machines on 'from' | moved up later | share | reported 'from' > 24 h after | never moved | last 'from' report | ran 'from' before + seen > 24 h after | of those on 'to'+ |",
          "|---|---|---:|---:|---:|---:|---:|---|---:|---:|"]
    for r in res["reach"]:
        L.append(f"| {r['from']} → {r['to']} | {r['published'][:16]} | {r['machines_on_from']} | {r['moved_up_later']} | {r['moved_share']} % | "
                 f"{r['reported_from_after_24h']} | {r['still_on_from_after_24h_never_moved']} | {(r['last_report_from_after_release'] or '-')[:16]} | "
                 f"{r['active_after']} | {r['active_after_on_new']} ({r['active_after_on_new_share']} %) |")
    return "\n".join(L) + "\n"


def selftest():
    d = Path(tempfile.mkdtemp(prefix="crashrank-st-"))
    rep = d / "r"
    rep.mkdir()
    sysm = {"os": "Linux", "osVersion": "Fedora", "cpu": "X", "cores": 8, "memoryMb": 16000}
    def w(i, v, kind, created, text):
        (rep / f"{i}.json").write_text(json.dumps({"id": str(i), "kind": kind, "test": False, "created": created, "received": created,
                                                    "app": {"version": v, "commit": "abc"}, "system": sysm, kind: {"text": text}, "steps": []}))
    w(1, "0.1.1", "crash", "2026-01-01T00:00:00+00:00", "/x/LYNX(+0x10) [0x1]\n")
    w(2, "0.1.2", "crash", "2026-01-05T00:00:00+00:00", "/x/LYNX(+0x10) [0x1]\n")
    rel = {"0.1.1": {"published": "2025-12-30T00:00:00Z", "downloads": {"Linux": 100}},
           "0.1.2": {"published": "2026-01-03T00:00:00Z", "downloads": {"Linux": 200}}}
    # (round 191d, C19 S8) a fork (renamed exe) and a build that no release tag names are left out
    (rep / "3.json").write_text(json.dumps({"id": "3", "kind": "crash", "test": False, "created": "2026-01-05T00:00:00+00:00",
                                            "app": {"version": "0.1.2", "commit": "0a6d774dbb-dirty"}, "system": sysm,
                                            "crash": {"text": "exception 0xc0000005 at NowWaves-Painel.exe+0x1b960c\n0: NowWaves-Painel.exe+0x1b960c\n"}, "steps": []}))
    (rep / "4.json").write_text(json.dumps({"id": "4", "kind": "crash", "test": False, "created": "2026-01-05T00:00:00+00:00",
                                            "app": {"version": "0.1.2", "commit": "fff0000000"}, "system": sysm,
                                            "crash": {"text": "/x/LYNX(+0x10) [0x1]\n"}, "steps": []}))
    res = analyse(rep, rel, commits={"abc"})
    ok = res["reports_used"] == 2 and res["signatures"][0]["machines"] == 1 and res["signatures"][0]["reports"] == 2
    ok = ok and res["reach"] and res["reach"][0]["moved_up_later"] == 1 and res["rates"][0]["per_1k_downloads"] == 10.0
    ok = ok and res["ignored"] == {"renamed exe": 1, "not a release build": 1}
    ok = ok and foreign_reason({"app": {"commit": "abc-dirty"}, "kind": "crash", "crash": {"text": "0: LYNX.exe+0x1\n"}}, {"abc"}) == ""
    shutil.rmtree(d)
    print("selftest", "PASS" if ok else "FAIL")
    return 0 if ok else 1


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    ap.add_argument("--reports", default=DEFAULT_REPORTS)
    ap.add_argument("--releases", default=DEFAULT_RELEASES)
    ap.add_argument("--symbols")
    ap.add_argument("--commits", help="release commits, lines '<tag> <commit>' (default: this repository's v* tags)")
    ap.add_argument("--out", default=str(cm.al.AUDIT_ROOT / "evidence/L/crashrank.json"))
    ap.add_argument("--md", default=str(cm.al.AUDIT_ROOT / "evidence/L/CRASHMAP-W6.md"))
    ap.add_argument("--top", type=int, default=30)
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not Path(a.reports).is_dir():
        ap.error(f"no {a.reports}: set LYNX_WORK to the work folder, or give --reports")
    res = analyse(a.reports, load_releases(a.releases), a.symbols, release_commits(a.commits))
    Path(a.out).write_text(json.dumps(res, indent=1, default=str))
    Path(a.md).write_text(md(res, a.top))
    print(f"reports {res['reports_used']}, signatures {len(res['signatures'])} → {a.out}, {a.md}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
