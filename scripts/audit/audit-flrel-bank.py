#!/usr/bin/env python3
"""audit-flrel-bank.py (round 190wl): FL-relative D2 for banks of engines FL itself does not render twice the same (W1-CALIBRATION).
A row passes when phase-blind (|RMS| <= 0.5 dB, spectrum <= 0.6 dB, envelope >= 0.98) or, where an FL repeat render
exists, when LYNX-vs-FL stays within FL-vs-FL's own deviation (+0.5 dB RMS / spectrum, -0.03 envelope).
D2: all pass 8, >= 80 % 6, >= 50 % 5, >= 25 % 4, some 3, none 2. The card takes the higher of this and the standard
bank score (FL-relative scoring only corrects for FL's own randomness). Writes <bank>-flrel.json."""
import json, sys
import os
EV = os.environ.get("AUDIT_ROOT", "/mnt/e/lynx-work/audit035") + "/evidence"
def passes_pb(r):
    return r.get("rms_db") is not None and abs(r["rms_db"]) <= 0.5 and (r.get("spec_db") or 99) <= 0.6 and (r.get("env_corr") or 0) >= 0.98
def passes_rel(lf, ff):
    if ff.get("env_corr") is None or lf.get("env_corr") is None:
        return False
    return (abs(lf["rms_db"]) <= abs(ff["rms_db"]) + 0.5 and lf["spec_db"] <= ff["spec_db"] + 0.5 and lf["env_corr"] >= ff["env_corr"] - 0.03)
for iid in sys.argv[1:]:
    kind = "presetbank" if iid[0] == "A" else "fxbank"
    rows = list({r["key"]: r for r in (json.loads(l) for l in open(f"{EV}/{iid[0]}/{iid}/{kind}.jsonl") if l.strip())}.values())
    rows = [r for r in rows if isinstance(r.get("score"), (int, float))]
    try:
        rep = {r["key"]: r for r in json.load(open(f"{EV}/{iid[0]}/{iid}/flrep.json"))["rows"]}
    except FileNotFoundError:
        rep = {}
    res = []
    for r in rows:
        if r["key"] in rep and not rep[r["key"]]["fl_deterministic"]:
            ok, how = passes_rel(r, rep[r["key"]]["fl_vs_fl"]), "within FL's own variation"
        elif r["key"] in rep:
            ok, how = r["score"] >= 8, "FL deterministic: wave score"
        else:
            ok, how = r["score"] >= 8 or passes_pb(r), "wave score ≥ 8 or phase-blind"
        res.append({"key": r["key"], "pass": ok, "how": how, "score": r["score"]})
    n = len(res); p = sum(1 for x in res if x["pass"])
    frac = p / n if n else 0
    dim = 8 if p == n else 6 if frac >= 0.8 else 5 if frac >= 0.5 else 4 if frac >= 0.25 else 3 if p else 2
    out = {"item": iid, "rows": res, "pass": p, "n": n, "dim2": dim,
           "reason": f"FL-relative bank (FL does not repeat its own renders): {p}/{n} presets within FL's own variation or phase-blind → {dim}"}
    json.dump(out, open(f"{EV}/{iid[0]}/{iid}/{kind}-flrel.json", "w"), indent=1)
    fails = [x["key"].split("__")[-1] for x in res if not x["pass"]]
    print(f"{iid:38s} {p}/{n} pass → D2 {dim}; fail: {', '.join(fails[:6])}")
