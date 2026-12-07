#!/usr/bin/env python3
"""audit-w1facts.py: gather every existing number about an A / B item into one facts file (round 190wl, Wave 1).

The card writer reads facts, not twenty folders. Per item: the inventory row, its ledger rows, FL's render-test score
(190we b2 jsonl + per-engine table), nativebench rows (a TSV: 190pz's or a fresh run), bug-fix commits (bugcatch),
crash attribution (crashmap), the site catalogue / Tools guide entry (wiki controls), the LYNX editor shot and its
text-fit cuts (--editorshots), third-party pairs (190wf PARITY-3P), and the W1 evidence already in evidence/<D>/<ID>/
(dsphealth.json, probe.json, calib-*.json, presetbank.json, fxbank.json, livesweep.json).

  audit-w1facts.py <ID> [<ID> …] [--nb TSV] [--editorshots DIR] [--print]    → evidence/<D>/<ID>/facts.json
  audit-w1facts.py --tier top --domains A,B [--print]                          every top item
  audit-w1facts.py --selftest

Leads, not proof: a present / missing claim on a card still needs the cited line read (COMMON §3).
"""
from __future__ import annotations

import argparse
import csv
import glob
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import auditlib as al  # noqa: E402

TOOL = "audit-w1facts.py"
W = "/mnt/e/lynx-work"
B2_JSONL = f"{W}/audit035_190we/blocks/data/b2-rendertests-r033.jsonl"
B2_SCORES = f"{W}/audit035_190we/blocks/data/b2-fl-native-scores.json"
NB_DEFAULT = f"{W}/nativeperf_190pz/perf/nb-new1.tsv"
SHOTS_DEFAULT = f"{W}/190wi/samples/editorshots"
P3 = f"{W}/audit035_190wf/PARITY-3P.tsv"
CATALOG = os.path.join(al.REPO, "website", "_src", "catalog.json")

# FL render-test file name per engine where it is not the engine's name
RT_ALIAS = {"3x Osc": "3OSC", "Fruity Parametric EQ 2": "Fruity Parametric EQ 2", "Parametric EQ 2": "Fruity Parametric EQ 2",
            "Fruity Reeverb 2": "Fruity Reeverb 2", "Reeverb 2": "Fruity Reeverb 2", "Sytrus": "Sytrus",
            "Fruity DrumSynth Live": "Drumsynth Live", "BooBass": "Boobass", "BeepMap": "Beepmap", "DirectWave": "Directwave",
            "Fruity WaveShaper": "Fruity Waveshaper", "Patcher": "Patcher (effect)", "Fruity Delay 2": "Fruity Delay 2"}


def norm(s: str) -> str:
    return re.sub(r"[^a-z0-9]", "", (s or "").lower())


def names_of(row: dict) -> list:
    out = [row["name"]]
    fe = row.get("fl_equivalent", "")
    if fe and fe != "-":
        out.append(fe)
        out.append(re.sub(r"^Fruity ", "", fe))
    m = re.search(r"-> LYNX ([^/(]+)", row.get("kind", ""))
    if m:
        out.append(m.group(1).strip())
    return [x for x in dict.fromkeys(out) if x]


def load_b2():
    rt = {}
    if os.path.exists(B2_JSONL):
        for line in open(B2_JSONL):
            try:
                r = json.loads(line)
                rt[norm(r.get("test", ""))] = r
            except Exception:
                pass
    sc = json.load(open(B2_SCORES)) if os.path.exists(B2_SCORES) else {}
    return rt, sc


def load_nb(path):
    rows = []
    if path and os.path.exists(path):
        with open(path) as fh:
            rows = list(csv.DictReader(fh, delimiter="\t"))
    return rows


def nb_rows(nb, names):
    want = {norm(n) for n in names} | {norm("LYNX " + n + " (default)") for n in names} | {norm(n + " (default)") for n in names}
    out = {}
    for r in nb:
        if norm(r.get("name", "")) in want:
            out[f"{r['rate']}/{r['block']}/{r['mode']}"] = {k: r[k] for k in ("instr_per_sample", "worst_over_median",
                                                                           "p99_over_median", "allocs", "heap_first_kb",
                                                                           "heap_next_kb", "note") if k in r}
            out["_name"] = r["name"]
    return out


def catalog_entry(cat, names):
    for c in (c for n in names for c in cat if norm(c.get("name", "")) == norm(n)):
        if True:
            w = c.get("wiki") or {}
            return {"id": c.get("id"), "name": c.get("name"), "desc": c.get("desc"), "img": c.get("img"),
                    "wiki_controls": len(w.get("controls") or []), "wiki_intro": bool(w.get("intro")),
                    "wiki_keys": sorted(w.keys())}
    return None


def shot_entry(dirp, names):
    idx = os.path.join(dirp, "index.tsv")
    if not os.path.exists(idx):
        return None
    rows = list(csv.DictReader(open(idx), delimiter="\t"))
    hit = next((r for n in names for r in rows if norm(r.get("name", "")) == norm(n)), None)  # names in priority order
    if not hit:
        return None
    cuts = []
    tf = os.path.join(dirp, "textfit.txt")
    if os.path.exists(tf):
        cuts = [line.strip() for line in open(tf) if line.startswith(hit["slug"] + " ")]
    return dict(hit, cuts=cuts, path=os.path.join(dirp, hit["file"]))


def p3_rows(names, iid):
    if not os.path.exists(P3):
        return []
    # only the item's own name and the LYNX engine it imports as (not "Limiter" for "Fruity Limiter")
    want = [norm(n) for n in names if not (n.startswith("Fruity") is False and ("Fruity " + n) in names)]
    out = []
    for r in csv.DictReader(open(P3), delimiter="\t"):
        lc = norm(r.get("lynx_counterpart", ""))
        if lc and any(w and (w == lc or w in lc.split("lynx")) for w in want):
            out.append({k: r[k] for k in ("id", "plugin", "lynx_counterpart", "rea_status", "reference_today", "score",
                                         "metric", "verb_tail", "banks", "round", "gaps")})
        elif lc and any(w and w in lc for w in want if len(w) > 4):
            out.append({k: r[k] for k in ("id", "plugin", "lynx_counterpart", "rea_status", "reference_today", "score",
                                         "metric", "verb_tail", "banks", "round", "gaps")})
    return out


def bug_entry(bc, iid):
    s = (bc.get("summary") or {}).get("items", {}).get(iid)
    commits = [{"commit": c["commit"], "release": c.get("release"), "caught": c.get("caught"), "test_added": c.get("test_added"),
                "subject": c["subject"][:140], "by": c.get("attributed_by")}
               for c in bc.get("commits", []) if iid in (c.get("items") or [])]
    return {"summary": s, "commits": commits[:40], "n": len(commits)}


def w1_evidence(iid):
    d = al.evidence_dir(iid, create=False)
    out = {}
    for fn in ("dsphealth.json", "probe.json", "presetbank.json", "fxbank.json", "livesweep.json", "calib-notes.json",
               "calib-probe.json"):
        p = os.path.join(str(d), fn)
        if os.path.exists(p):
            try:
                out[fn] = json.load(open(p))
            except Exception as e:
                out[fn] = {"error": str(e)}
    return out


def facts(iid, inv, ctx) -> dict:
    row = inv.items[iid]
    names = names_of(row)
    rt, sc = ctx["b2"]
    test = None
    fe = row.get("fl_equivalent", "")
    rt_names = [x for x in (fe, re.sub(r"^Fruity ", "", fe), row["name"]) if fe and fe != "-"]
    for n in rt_names:
        for cand in (RT_ALIAS.get(n), n, "Fruity " + n):
            if cand and norm(cand) in rt:
                test = rt[norm(cand)]
                break
        if test:
            break
    score = next(({"engine": n, "score": sc["scores"][n], "source": (sc.get("source") or {}).get(n)}
                  for n in rt_names if n in sc.get("scores", {})), None)
    led = [r for r in ctx["ledger"] if r.get("inventory_id") == iid]
    f = {"id": iid, "names": names, "inventory": row,
         "ledger": {"n": len(led), "by_status": {s: sum(1 for r in led if r["status"] == s) for s in
                                                 sorted({r["status"] for r in led})}, "rows": led[:80]},
         "rendertest": test, "native_score": score,
         "nativebench": nb_rows(ctx["nb"], names), "nativebench_src": ctx["nb_path"],
         "bugs": bug_entry(ctx["bc"], iid), "crashes": (ctx["cm"].get("items") or {}).get(iid),
         "catalog": catalog_entry(ctx["cat"], names), "editorshot": shot_entry(ctx["shots"], names),
         "parity3p": p3_rows(names, iid), "w1": w1_evidence(iid), "tool": TOOL, "date": al.today()}
    return f


def summary(f) -> str:
    inv = f["inventory"]
    L = [f"## {f['id']} · {inv['name']} ({inv['kind']}; {inv['tier']}/{inv['depth']}; {inv['usage']})"]
    L.append(f"tests: {inv['tests']} | rea: {inv['rea_notes']} | measured: {inv['measured']} | flags: {inv['flags']}")
    L.append(f"ledger: {f['ledger']['n']} rows {f['ledger']['by_status']}")
    for r in f["ledger"]["rows"][:12]:
        L.append(f"   - [{r['status']}] v{r['value']} {r['group']}/{r['area']}: {r['item'][:90]} :: {r['evidence'][:90]}")
    if f["rendertest"]:
        t = f["rendertest"]
        L.append(f"render test {t.get('test')}: score {t.get('score')} ESR {t.get('esr_db')} RMS {t.get('rms_db')} spec {t.get('spec_db')} env {t.get('env_corr')} lag {t.get('lag')}")
    if f["native_score"]:
        L.append(f"190we engine score: {f['native_score']}")
    nb = f["nativebench"]
    if nb:
        keys = [k for k in nb if k.startswith("48000/128") or k.startswith("44100/512")]
        L.append("nativebench " + nb.get("_name", "") + ": " + "; ".join(
            f"{k} {nb[k]['instr_per_sample']} i/s w/m {nb[k]['worst_over_median']} allocs {nb[k]['allocs']} heap {nb[k]['heap_first_kb']}+{nb[k]['heap_next_kb']}"
            for k in keys))
    b = f["bugs"]
    L.append(f"bugs: {b['n']} fix commits {json.dumps(b['summary'])[:200] if b['summary'] else ''}")
    for c in b["commits"][:6]:
        L.append(f"   - {c['commit']} {c['release']} {c['caught']} test={c['test_added']}: {c['subject'][:110]}")
    L.append(f"crashes: {f['crashes']}")
    c = f["catalog"]
    L.append(f"catalog: {c['id'] + ' controls ' + str(c['wiki_controls']) + ' intro ' + str(c['wiki_intro']) if c else 'NONE'}")
    s = f["editorshot"]
    L.append(f"editorshot: {s['file'] + ' ' + s['width'] + 'x' + s['height'] + ' ' + s['note'] + ' cuts ' + str(len(s['cuts'])) if s else 'NONE'}")
    for r in f["parity3p"][:10]:
        L.append(f"   3P {r['id']} ({r['plugin']}→{r['lynx_counterpart']}): {r['score']} {r['metric']} tail {r['verb_tail']} [{r['rea_status']}/{r['reference_today']}] {r['round']}")
    L.append(f"w1 evidence: {sorted(f['w1'])}")
    return "\n".join(L)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ids", nargs="*")
    ap.add_argument("--tier")
    ap.add_argument("--domains", default="A,B")
    ap.add_argument("--nb", default=NB_DEFAULT)
    ap.add_argument("--editorshots", default=SHOTS_DEFAULT)
    ap.add_argument("--print", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        with al.SelfTest("audit-w1facts") as t:
            t.check(norm("Fruity Parametric EQ 2") == "fruityparametriceq2", "norm")
            t.check(names_of({"name": "EQ Eight (Live)", "fl_equivalent": "-", "kind": "Live device -> LYNX Facet EQ"})[-1] == "Facet EQ", "names")
        return 0
    inv = al.Inventory()
    ids = list(a.ids)
    if a.tier:
        doms = a.domains.split(",")
        ids += [i for i, r in inv.items.items() if r["tier"] == a.tier and r["domain"] in doms]
    ctx = {"b2": load_b2(), "nb": load_nb(a.nb), "nb_path": a.nb,
           "bc": json.load(open(os.path.join(str(al.AUDIT_ROOT), "evidence", "L", "bugcatch.json"))),
           "cm": json.load(open(os.path.join(str(al.AUDIT_ROOT), "evidence", "L", "crashmap.json"))),
           "cat": json.load(open(CATALOG)) if os.path.exists(CATALOG) else [], "shots": a.editorshots,
           "ledger": al.read_tsv(os.path.join(str(al.AUDIT_ROOT), "INVENTORY-LEDGER.tsv"))}
    for iid in ids:
        iid = inv.find(iid) if hasattr(inv, "find") and iid not in inv.items else iid
        if isinstance(iid, dict):
            iid = iid["id"]
        f = facts(iid, inv, ctx)
        al.write_json(os.path.join(str(al.evidence_dir(iid)), "facts.json"), f)
        if a.print:
            print(summary(f))
            print()
    return 0


if __name__ == "__main__":
    sys.exit(main())
