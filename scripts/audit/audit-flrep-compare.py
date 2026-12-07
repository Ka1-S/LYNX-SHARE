#!/usr/bin/env python3
"""audit-flrep-compare.py (round 190wl): FL-vs-FL determinism check. For each repeat render (tools-data/flrep/<ID>/<key>.flp) compare FL's two renders
of the same project (original bank flp and the copy) with flref_compare; write evidence/<D>/<ID>/flrep.json.

The repeat set: copy the worst bank projects (tools-data/<presetbank|fxbank>/<ID>/flp/<key>.flp) to
tools-data/flrep/<ID>/, list them in tools-data/flrep/fl-list.txt and render that list with audit-flqueue.sh (a new path =
a new FL render). FL-vs-FL ESR <= -40 dB = FL deterministic on that preset."""
import json, os, sys, glob, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flplib
ROOT = os.environ.get("AUDIT_ROOT", "/mnt/e/lynx-work/audit035"); TD = ROOT + "/tools-data"; EV = ROOT + "/evidence"
CMP = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "flref_compare.py")
summary = {}
for d in sorted(glob.glob(f"{TD}/flrep/*/")):
    iid = os.path.basename(d.rstrip("/")); kind = "presetbank" if iid[0] == "A" else "fxbank"
    bank = {r["key"]: r for r in (json.loads(l) for l in open(f"{EV}/{iid[0]}/{iid}/{kind}.jsonl") if l.strip())}
    rows = []
    for flp in sorted(glob.glob(d + "*.flp")):
        key = os.path.basename(flp)[:-4]
        a = flplib.flref_wav_path(f"{TD}/{kind}/{iid}/flp/{key}.flp", f"{TD}/flref-bank")
        b = flplib.flref_wav_path(flp, f"{TD}/flref-bank")
        if not (os.path.exists(a) and os.path.exists(b)):
            continue
        out = subprocess.run(["python3", CMP, "pair", a, b], capture_output=True, text=True).stdout
        try:
            m = json.loads(out[out.index("{"):])
        except ValueError:
            continue
        lr = bank.get(key, {})
        rows.append({"key": key, "fl_vs_fl": {k: m.get(k) for k in ("esr_db", "rms_db", "spec_db", "env_corr", "lag")},
                     "lynx_vs_fl": {k: lr.get(k) for k in ("score", "esr_db", "rms_db", "spec_db", "env_corr", "lag")},
                     "fl_deterministic": (m.get("esr_db") is not None and m["esr_db"] <= -40)})
    if rows:
        s = {"item": iid, "rows": rows, "n": len(rows), "fl_nondeterministic": sum(1 for r in rows if not r["fl_deterministic"])}
        json.dump(s, open(f"{EV}/{iid[0]}/{iid}/flrep.json", "w"), indent=1)
        summary[iid] = s
        print(f"{iid:38s} {s['fl_nondeterministic']}/{s['n']} FL renders differ from themselves: " +
              "; ".join(f"{r['key'].split('__')[-1][:20]} FL-FL ESR {r['fl_vs_fl']['esr_db']} / LYNX {r['lynx_vs_fl']['score']}" for r in rows))
