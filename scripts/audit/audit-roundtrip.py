#!/usr/bin/env python3
"""audit-roundtrip.py: structural round trips of projects through LYNX (G.md §5, dimension 7 of every card).

For each corpus file (a "fmt|path" list as corpus-list.sh writes, or paths on the command line):
  A  ``LYNX --projectjson <in> A.json``                               what the import gives
  B  ``LYNX --convert190rm <in> s.lynx``, ``--projectjson s.lynx B.json``   save → load (.lynx identity vs A)
  C  ``LYNX --convert190rm s.lynx out.<fmt>``, ``--projectjson out.<fmt> C.json``
                                                                        export to the same format → re-import (vs A),
                                                                        for the formats LYNX writes: flp als dawproject flm mid
  D  ``LYNX --convert190rm s.lynx s2.lynx`` + ``--projectjson``         save idempotence (vs B; also byte-identical .lynx)
Every pair is diffed per object class: each top-level key of the canonical project JSON is a class (channels,
patterns, playlist, mixer, arrangements, …), plus ``notes`` (every list named "notes", pooled) and ``song`` (the
top-level scalars). Lists of values (notes) compare as multisets of canonical elements (floats rounded to 6 significant
digits); lists of objects and objects compare leaf by leaf by position (their notes left to ``notes``). Per class: elements in A, in B, matched, ``match_pct`` = matched / max(len A, len B).

G.md thresholds (round trip, per class): all classes 100 % → 10; ≥ 99 % → 8; ≥ 95 % → 6; ≥ 80 % → 4; else 2.

Outputs: ``<out>/roundtrip.jsonl`` (one row per file × step, resumable), ``<out>/roundtrip-summary.json`` (per format ×
class), and ``--card-lines`` (per format, the worst classes). Scratch files go to ``--scratch`` and are deleted per file.

usage:
  audit-roundtrip.py [--list list.txt | FILE ...] [--app LYNX] [--out DIR] [--scratch DIR] [--steps A,B,C,D]
                     [--ignore key,key] [--timeout S] [--card-lines] [--selftest]
"""
from __future__ import annotations

import argparse
import collections
import hashlib
import json
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import auditlib as al  # noqa: E402

WRITABLE = {"flp": "flp", "als": "als", "dawproject": "dawproject", "flm": "flm", "mid": "mid", "midi": "mid", "lynx": "lynx"}
DEFAULT_APP = "/home/kauan/projetos/lynx-wt/rollup034/build-linux/LYNX_artefacts/Release/LYNX"
VOLATILE = {"savedBy"}


# ------------------------------------------------------------------------------------------------- diff
def canon(x):
    if isinstance(x, float):
        return float(f"{x:.6g}")
    if isinstance(x, dict):
        return {k: canon(v) for k, v in sorted(x.items())}
    if isinstance(x, list):
        return [canon(v) for v in x]
    return x


def h(x) -> str:
    return hashlib.sha1(json.dumps(canon(x), sort_keys=True).encode()).hexdigest()


def collect_notes(x, out):
    if isinstance(x, dict):
        for k, v in x.items():
            if k == "notes" and isinstance(v, list):
                out.extend(v)
            else:
                collect_notes(v, out)
    elif isinstance(x, list):
        for v in x:
            collect_notes(v, out)
    return out


def flatten(x, pre="", out=None):
    out = {} if out is None else out
    if isinstance(x, dict):
        for k, v in x.items():
            flatten(v, f"{pre}.{k}" if pre else k, out)
    elif isinstance(x, list) and x and all(isinstance(v, (dict, list)) for v in x):
        for i, v in enumerate(x):
            flatten(v, f"{pre}[{i}]", out)
    else:
        out[pre] = canon(x)
    return out


def classes(doc: dict, ignore=()) -> dict:
    cl = {}
    scal = {}
    for k, v in doc.items():
        if k in ignore or k in VOLATILE:
            continue
        if isinstance(v, (list, dict)):
            cl[k] = v
        else:
            scal[k] = v
    cl["song"] = scal
    cl["notes"] = collect_notes(doc, [])
    return cl


def diff_class(a, b) -> dict:
    if isinstance(a, list) or isinstance(b, list):
        a = a if isinstance(a, list) else []
        b = b if isinstance(b, list) else []
        if any(isinstance(x, dict) for x in a + b):
            # objects (channels, patterns, mixer tracks…): leaf by leaf by position, their notes left to the "notes" class
            fa = {k: v for k, v in flatten(a).items() if ".notes" not in k}
            fb = {k: v for k, v in flatten(b).items() if ".notes" not in k}
            keys = set(fa) | set(fb)
            matched = sum(1 for k in keys if k in fa and k in fb and fa[k] == fb[k])
            return {"a": len(a), "b": len(b), "leaves": len(keys), "matched_leaves": matched,
                    "matched": round(len(a) * matched / len(keys)) if keys else len(a),
                    "match_pct": round(100.0 * matched / len(keys), 2) if keys else 100.0,
                    "first_diffs": sorted(k for k in keys if fa.get(k, "<missing>") != fb.get(k, "<missing>"))[:8]}
        ca, cb = collections.Counter(h(x) for x in a), collections.Counter(h(x) for x in b)
        matched = sum((ca & cb).values())
        n = max(len(a), len(b))
        return {"a": len(a), "b": len(b), "matched": matched, "match_pct": round(100.0 * matched / n, 2) if n else 100.0}
    fa, fb = flatten(a or {}), flatten(b or {})
    keys = set(fa) | set(fb)
    matched = sum(1 for k in keys if k in fa and k in fb and fa[k] == fb[k])
    diffs = sorted(k for k in keys if fa.get(k, "<missing>") != fb.get(k, "<missing>"))[:8]
    return {"a": len(fa), "b": len(fb), "matched": matched, "match_pct": round(100.0 * matched / len(keys), 2) if keys else 100.0,
            "first_diffs": diffs}


def diff_docs(a: dict, b: dict, ignore=()) -> dict:
    ca, cb = classes(a, ignore), classes(b, ignore)
    return {k: diff_class(ca.get(k), cb.get(k)) for k in sorted(set(ca) | set(cb))}


def score(pcts) -> int:
    worst = min(pcts) if pcts else None
    if worst is None:
        return -1
    return 10 if worst >= 100.0 else 8 if worst >= 99 else 6 if worst >= 95 else 4 if worst >= 80 else 2


# ------------------------------------------------------------------------------------------------- running LYNX
class Lynx:
    def __init__(self, app: Path, scratch: Path, timeout: float):
        self.app, self.scratch, self.timeout = app, scratch, timeout
        self.bad_utf8 = []
        for d in ("home", "cfg", "prof"):
            (scratch / d).mkdir(parents=True, exist_ok=True)
        ldp = ":".join(d for d in ("/home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu", "/home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu") if os.path.isdir(d))
        self.env = {"HOME": str(scratch / "home"), "XDG_CONFIG_HOME": str(scratch / "cfg"), "LYNX_PROFILE_DIR": str(scratch / "prof"),
                    "LYNX_TEST_MODE": "1", "DISPLAY": "", "WAYLAND_DISPLAY": "",
                    "LYNX_FL_INSTALL": os.environ.get("LYNX_FL_INSTALL", "/mnt/c/Program Files/Image-Line/FL Studio 2026")}
        if ldp:
            self.env["LD_LIBRARY_PATH"] = ldp + (":" + os.environ["LD_LIBRARY_PATH"] if os.environ.get("LD_LIBRARY_PATH") else "")

    def call(self, *args) -> tuple[bool, str]:
        rc, out, err, wall, _ = al.run([self.app] + [str(a) for a in args], timeout=self.timeout, env=self.env)
        rep = Path(str(args[-1]) + ".txt")
        res = ""
        if rep.exists():
            for line in rep.read_text(errors="replace").replace("\r", "").splitlines():
                if line.startswith("result="):
                    res = line[7:]
        ok = rc == 0 and (res in ("", "OK") or res.startswith("OK")) and Path(args[-1]).exists()
        return ok, res or (f"rc={rc}" + (" timeout" if rc == 124 else ""))

    def projectjson(self, src: Path, dst: Path):
        if Path(src).suffix.lower() in (".mid", ".midi"):
            # (190ww) --projectjson sends non-.lynx files through the .flp import pipeline, which refuses .mid; File › Open
            # reads MIDI with MidiFileIo, as --convert190rm does: open → .lynx (no save loss: B shows that) → JSON
            mid = Path(str(dst) + ".mid.lynx")
            ok, why = self.convert(src, mid)
            if not ok:
                return None, "open: " + why
            src = mid
        ok, why = self.call("--projectjson", src, dst)
        if not ok:
            return None, why
        try:
            raw = dst.read_bytes()
            try:
                text = raw.decode("utf-8")
            except UnicodeDecodeError as e:
                # (190ww) LYNX wrote invalid UTF-8 (e.g. a lone surrogate from an .flp name as 0xED 0xA0..): counted, then
                # read with replacement characters so the rest of the round trip is still measured
                self.bad_utf8.append({"file": str(src), "json": str(dst), "offset": e.start, "bytes": raw[e.start:e.start + 6].hex()})
                text = raw.decode("utf-8", "replace")
            return json.loads(text), ""
        except (json.JSONDecodeError, OSError) as e:
            return None, f"bad JSON: {type(e).__name__}"

    def convert(self, src: Path, dst: Path):
        return self.call("--convert190rm", src, dst)


def roundtrip_one(lx: Lynx, fmt: str, path: Path, steps: set, ignore) -> list[dict]:
    w = lx.scratch / "rt"
    if w.exists():
        shutil.rmtree(w)
    w.mkdir()
    rows = []
    A, why = lx.projectjson(path, w / "A.json")
    if A is None:
        return [{"step": "A", "ok": False, "why": why}]
    rows.append({"step": "A", "ok": True, "classes": {k: (len(v) if isinstance(v, (list, dict)) else 1) for k, v in classes(A, ignore).items()}})
    s = w / "s.lynx"
    ok, why = lx.convert(path, s)
    if not ok:
        rows.append({"step": "B", "ok": False, "why": "save: " + why})
        return rows
    B = None
    if steps & {"B", "C", "D"}:
        B, why = lx.projectjson(s, w / "B.json")
        rows.append({"step": "B", "ok": B is not None, "why": why, **({"diff": diff_docs(A, B, ignore)} if B else {})})
    ext = WRITABLE.get(fmt)
    if "C" in steps and ext and ext != "lynx":
        o = w / f"out.{ext}"
        ok, why = lx.convert(s, o)
        if not ok and why.startswith("OK") and (w / f"out Project/out.{ext}").exists():
            # (190ww) a Live set is written as a Live project folder: <dir>/out Project/out.als (report beside out.als)
            o, ok = w / f"out Project/out.{ext}", True
        if ok:
            C, why = lx.projectjson(o, w / "C.json")
            rows.append({"step": "C", "ok": C is not None, "why": why, **({"diff": diff_docs(A, C, ignore)} if C else {})})
        else:
            rows.append({"step": "C", "ok": False, "why": "export: " + why})
    if "D" in steps and B is not None:
        s2 = w / "s2.lynx"
        ok, why = lx.convert(s, s2)
        if ok:
            D, why = lx.projectjson(s2, w / "D.json")
            same = s.read_bytes() == s2.read_bytes()
            rows.append({"step": "D", "ok": D is not None, "why": why, "bytes_identical": same,
                         **({"diff": diff_docs(B, D, ignore)} if D else {})})
        else:
            rows.append({"step": "D", "ok": False, "why": "re-save: " + why})
    shutil.rmtree(w, ignore_errors=True)
    return rows


def summarise(rows):
    per = collections.defaultdict(lambda: collections.defaultdict(lambda: {"files": 0, "pct_sum": 0.0, "min": 100.0, "a": 0, "matched": 0}))
    fails = collections.Counter()
    files = collections.Counter()
    for r in rows:
        files[(r["fmt"], r["step"])] += 1
        if not r.get("ok"):
            fails[(r["fmt"], r["step"])] += 1
            continue
        for cls, d in (r.get("diff") or {}).items():
            c = per[(r["fmt"], r["step"])][cls]
            c["files"] += 1
            c["pct_sum"] += d["match_pct"]
            c["min"] = min(c["min"], d["match_pct"])
            c["a"] += d["a"]
            c["matched"] += d["matched"]
    out = {}
    for (fmt, step), cl in sorted(per.items()):
        cls = {k: {"files": v["files"], "mean_match_pct": round(v["pct_sum"] / v["files"], 2), "min_match_pct": v["min"],
                   "pooled_match_pct": round(100.0 * v["matched"] / v["a"], 2) if v["a"] else 100.0} for k, v in sorted(cl.items())}
        out[f"{fmt}/{step}"] = {"files": files[(fmt, step)], "failed": fails[(fmt, step)], "classes": cls,
                                "score": score([c["mean_match_pct"] for c in cls.values()])}
    for (fmt, step), n in files.items():
        out.setdefault(f"{fmt}/{step}", {"files": n, "failed": fails[(fmt, step)], "classes": {}, "score": -1})
    return out


def card_lines(summ, build, date, args):
    out = []
    names = {"B": "save → load", "C": "export → re-import", "D": "re-save"}
    for key, s in summ.items():
        fmt, step = key.split("/")
        if step == "A" or not s["classes"]:
            continue
        worst = sorted(s["classes"].items(), key=lambda kv: kv[1]["mean_match_pct"])[:3]
        w = ", ".join(f"{k} {v['mean_match_pct']} %" for k, v in worst)
        out.append(f"G/{fmt}\t{names[step]}: {s['files'] - s['failed']}/{s['files']} files, worst classes {w}; score "
                   f"{s['score']} {al.EM_DASH} `audit-roundtrip.py {args}` {al.EM_DASH} {build} {al.EM_DASH} {date}")
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0], formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog=__doc__.split("\n\n", 1)[1])
    al.add_common_args(ap)
    ap.add_argument("files", nargs="*")
    ap.add_argument("--list", help='"fmt|path" lines (corpus-list.sh)')
    ap.add_argument("--app", default=os.environ.get("APP", DEFAULT_APP))
    ap.add_argument("--out", help="default <root>/evidence/G/roundtrip-<date>")
    ap.add_argument("--scratch", default="/home/kauan/lynx-scratch190wi/roundtrip")
    ap.add_argument("--steps", default="A,B,C,D")
    ap.add_argument("--ignore", default="", help="top-level keys to leave out of the diff")
    ap.add_argument("--timeout", type=float, default=240)
    ap.add_argument("--card-lines", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    todo = []
    if a.list:
        for line in Path(a.list).read_text().splitlines():
            if "|" in line:
                f, p = line.split("|", 1)
                todo.append((f, Path(p)))
    for f in a.files:
        todo.append((Path(f).suffix.lstrip(".").lower(), Path(f)))
    if not todo:
        ap.print_help()
        return 2
    out = Path(a.out) if a.out else Path(a.root) / "evidence" / "G" / f"roundtrip-{al.today()}"
    out.mkdir(parents=True, exist_ok=True)
    log = al.JsonlLog(out / "roundtrip.jsonl", key="key")
    lx = Lynx(Path(a.app), Path(a.scratch), a.timeout)
    steps = set(a.steps.split(","))
    ignore = tuple(x for x in a.ignore.split(",") if x)
    build = al.git_build(binary=a.app)
    for fmt, p in todo:
        if log.done(f"{p}|A"):
            continue
        al.quietwait()
        for r in roundtrip_one(lx, fmt, p, steps, ignore):
            log.add({"key": f"{p}|{r['step']}", "fmt": fmt, "path": str(p), "build": build, "date": al.today(), **r})
        if lx.bad_utf8:
            with open(out / "bad-utf8.jsonl", "a") as f:
                for b in lx.bad_utf8:
                    f.write(json.dumps(b) + "\n")
            lx.bad_utf8.clear()
    summ = summarise(log.rows)
    al.write_json(out / "roundtrip-summary.json", {"tool": "audit-roundtrip.py", "app": str(a.app), "build": build, "date": al.today(),
                                                   "machine": al.machine(), "steps": sorted(steps), "summary": summ})
    for k, s in summ.items():
        print(f"{k}\tfiles {s['files']}\tfailed {s['failed']}\tscore {s['score']}")
    if a.card_lines:
        for line in card_lines(summ, build, al.today(), f"--list {a.list}" if a.list else " ".join(a.files)[:80]):
            print(line)
    return 0


def selftest():
    with al.SelfTest("audit-roundtrip") as t:
        # a stub LYNX: --projectjson writes a canned project; anything that went through an .flp export loses a note
        stub = t.tmp / "LYNX"
        stub.write_text("""#!/usr/bin/env python3
import json, sys, pathlib
a = sys.argv[1:]
src, dst = pathlib.Path(a[1]), pathlib.Path(a[2])
if a[0] == '--convert190rm':
    tag = src.read_text() if src.exists() else ''
    dst.write_text(tag + ('|flp' if dst.suffix == '.flp' else ''))
    pathlib.Path(str(dst) + '.txt').write_text('result=OK\\n'); sys.exit(0)
if a[0] == '--projectjson':
    tag = src.read_text()
    notes = [[0, 96, 0, 60, 100], [96, 96, 0, 62, 100]] + ([] if '|flp' in tag else [[192, 96, 0, 64, 100]])
    doc = {'format': 'lynx-project', 'savedBy': '9.9', 'bpm': 120.0, 'patterns': [{'name': 'P1', 'notes': notes}],
           'mixer': [{'volume': 0.8, 'pan': 0.0}], 'playlist': [{'start': 0, 'pattern': 0}]}
    dst.write_text(json.dumps(doc)); pathlib.Path(str(dst) + '.txt').write_text('result=OK\\nclasses=notes=%d\\n' % len(notes)); sys.exit(0)
sys.exit(3)
""")
        stub.chmod(0o755)
        f = t.tmp / "song.flp"
        f.write_text("src")
        out = t.tmp / "out"
        import contextlib
        import io
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            rc = main([str(f), "--app", str(stub), "--out", str(out), "--scratch", str(t.tmp / "scr"), "--card-lines"])
        t.check(rc == 0, "runs")
        rows = [json.loads(l) for l in (out / "roundtrip.jsonl").read_text().splitlines()]
        by = {r["step"]: r for r in rows}
        t.check(set(by) == {"A", "B", "C", "D"}, f"four steps ({sorted(by)})")
        t.check(by["B"]["diff"]["notes"]["match_pct"] == 100.0, "save → load keeps every note")
        t.check(abs(by["C"]["diff"]["notes"]["match_pct"] - 66.67) < 0.01, "flp export → re-import lost 1 of 3 notes")
        t.check(by["C"]["diff"]["mixer"]["match_pct"] == 100.0 and "savedBy" not in by["C"]["diff"]["song"].get("first_diffs", []), "other classes equal, savedBy ignored")
        t.check(by["D"]["bytes_identical"] is True, "re-save byte-identical")
        s = json.loads((out / "roundtrip-summary.json").read_text())["summary"]
        t.check(s["flp/C"]["score"] == 2 and s["flp/B"]["score"] == 10, f"scores C {s['flp/C']['score']} B {s['flp/B']['score']}")
        t.check("G/flp\texport → re-import: 1/1 files, worst classes notes 66.67 %" in buf.getvalue(), "card line")
        # resume: a second run adds nothing
        with contextlib.redirect_stdout(io.StringIO()):
            main([str(f), "--app", str(stub), "--out", str(out), "--scratch", str(t.tmp / "scr")])
        t.check(len((out / "roundtrip.jsonl").read_text().splitlines()) == 4, "resumable")


if __name__ == "__main__":
    sys.exit(main())
