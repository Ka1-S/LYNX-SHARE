#!/usr/bin/env python3
"""audit-presetbank.py: an instrument's FL factory presets, rendered by FL and by LYNX, scored (A.md §4.1 / §6).

Audit 0.1.35, round 190wi (lane A1). Card dimension 2 (output quality) of FL-port instruments; also feeds dimension 7
(the preset loads) and the "presets" coverage line.

Steps (each resumable; ``run`` does all of them in order):
  plan         stratified sample of the plugin's .fst presets by sub-folder (Plugin presets/Generators/<plugin> and
               Channel presets/<plugin>; read-only), "Default" always in → manifest.tsv
  make-fl      one .flp per preset: FL's own render test of the plugin (Data/System/Render tests/<plugin>.flp, or
               --template) with the channel generator's plugin-state event (0xD5) replaced by the preset's
               (scripts/audit/flplib.py) → <work>/flp/<key>.flp and <work>/fl-list.txt. FL is NOT started: the
               command for scripts/flref-fl.sh (the FL render queue round, FL lock) is printed
  render-lynx  LYNX renders the same .flp with ``renderwav`` (default: the same notes, tempo and mixer as FL's render),
               or ``--lynx-mode genrender`` (genrender <plugin> --state <preset.fst>: a load / health check only,
               never scored against FL because the notes differ)
  score        each pair: scripts/flref_compare.py (alignment, ESR, level, spectrum, envelope) + fxparity's 0-10
               scale; the bank: A.md §4.1 table (mean, worst block = sub-folder, coverage) → dimension-2 score
  status       counts of planned / FL-rendered / LYNX-rendered / scored presets

Outputs:
  <tools-data>/presetbank/<ID>/manifest.tsv, flp/, fl-list.txt, lynx/        (work files; WAVs may be deleted after scoring)
  <root>/evidence/A/<ID>/presetbank.jsonl   one row per preset: key, preset, block, loads, notes, metrics, score
  <root>/evidence/A/<ID>/presetbank.json    summary: mean, blocks, coverage, dim2 + reason, evidence records
  --card-lines prints the card's evidence lines (value unit — tool args — build — date) and the dimension-2 score.

Limits: the template trick replaces only the plugin state (0xD5); a Channel preset's other channel settings
(envelopes, filter, arpeggiator) keep the template's values on both sides, so the pair stays comparable but is not the
full channel preset. Random-phase engines: --phase-blind (A.md §4.1).

Examples:
  audit-presetbank.py run --plugin "3x Osc" --item A-3xOsc --n 60 --renderwav ~/projetos/lynx-wt/rollup034/build-local/renderwav
  audit-presetbank.py score --plugin "3x Osc" --item A-3xOsc --card-lines
  audit-presetbank.py --selftest
"""
from __future__ import annotations

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.path.dirname(HERE)))  # scripts/: flref_compare, fxparity

import auditlib as al  # noqa: E402
import flplib  # noqa: E402

KIND = "gen"          # audit-fxbank.py sets "fx"
DOMAIN = "A"
TOOL = "audit-presetbank.py"
WORKNAME = "presetbank"
WHERE = "channel"     # which plugin record of the template takes the preset ("slot" for effects)


def _scorers():
    import flref_compare as fc
    rl = fc.read_lynx
    import fxparity as fx
    fc.read_lynx = rl  # (fxparity swaps the readers for its WAV-only ones; renderwav writes raw float32)
    return fc, fx


def paths(a):
    work = os.path.join(a.tools_data, WORKNAME, a.item)
    ev = os.path.join(a.root, "evidence", DOMAIN, a.item)
    os.makedirs(work, exist_ok=True)
    os.makedirs(ev, exist_ok=True)
    return work, ev


def read_manifest(work):
    p = os.path.join(work, "manifest.tsv")
    if not os.path.exists(p):
        raise SystemExit(f"no manifest: run 'plan' first ({p})")
    return al.read_tsv(p)


def cmd_plan(a):
    work, _ = paths(a)
    dirs = flplib.preset_dirs(a.fl_root, a.plugin, KIND)
    if not dirs:
        raise SystemExit(f"no preset folder for {a.plugin!r} under {a.fl_root}")
    allp = flplib.list_presets(dirs)
    pick = flplib.stratified_sample(allp, a.n, a.seed)
    rows = [{"key": flplib.safe_key(p), "block": p["folder"], "name": p["name"], "preset": p["path"]} for p in pick]
    al.write_tsv(os.path.join(work, "manifest.tsv"), rows, ["key", "block", "name", "preset"])
    print(f"plan: {len(rows)} of {len(allp)} presets in {len({p['folder'] for p in allp})} folders → {work}/manifest.tsv")
    return rows


def cmd_make_fl(a):
    work, _ = paths(a)
    rows = read_manifest(work)
    tpl = a.template or flplib.default_template(a.fl_root, a.plugin)
    if not tpl:
        raise SystemExit(f"no template: FL has no render test named {a.plugin!r}; pass --template <project.flp>")
    template = flplib.read_file(tpl)
    os.makedirs(os.path.join(work, "flp"), exist_ok=True)
    made, failed = [], 0
    for r in rows:
        out = os.path.join(work, "flp", r["key"] + ".flp")
        try:
            if not os.path.exists(out):
                flplib.write_file(out, flplib.replace_state(template, flplib.read_file(r["preset"]), WHERE, a.template_plugin or a.plugin))
            made.append(out)
        except (ValueError, OSError) as e:
            failed += 1
            print(f"  skip {r['key']}: {e}")
    lst = os.path.join(work, "fl-list.txt")
    with open(lst, "w") as f:
        f.write("\n".join(made) + "\n")
    print(f"make-fl: {len(made)} .flp from template {tpl} ({failed} failed) → {lst}")
    print(f"FL side (FL render queue round only, FL lock): bash {os.path.join(al.REPO, 'scripts', 'flref-fl.sh')} {lst} {a.cache}")
    return made


def lynx_out(work, key):
    return os.path.join(work, "lynx", key + ".raw")


def cmd_render_lynx(a):
    work, _ = paths(a)
    rows = read_manifest(work)
    os.makedirs(os.path.join(work, "lynx"), exist_ok=True)
    status = {}
    stp = os.path.join(work, "lynx", "status.json")
    if os.path.exists(stp):
        status = json.load(open(stp))
    for r in rows:
        if r["key"] in status and not a.force:
            continue
        al.quietwait()
        if a.lynx_mode == "renderwav":
            binp = a.renderwav or al.find_binary("renderwav", "AUDIT_RENDERWAV")
            if not binp:
                raise SystemExit("renderwav not found: --renderwav <path> or $AUDIT_BIN_DIR")
            flp = os.path.join(work, "flp", r["key"] + ".flp")
            if not os.path.exists(flp):
                status[r["key"]] = {"loads": False, "notes": "no .flp (make-fl failed)"}
                continue
            out = lynx_out(work, r["key"])
            rc, so, se, wall, rss = al.run([binp, flp, "/dev/null", "song"], timeout=a.timeout,
                                           env={"LYNX_RAW": out, "FL_ROOT": a.fl_root})
        else:
            binp = a.genrender or al.find_binary("genrender", "AUDIT_GENRENDER")
            if not binp:
                raise SystemExit("genrender not found: --genrender <path> or $AUDIT_BIN_DIR")
            out = os.path.join(work, "lynx", r["key"] + ".wav")
            rc, so, se, wall, rss = al.run(_lynx_preset_cmd(binp, a, r, out), timeout=a.timeout)
        ok = rc == 0 and os.path.exists(out) and os.path.getsize(out) > 0
        notes = [l.strip() for l in (so + "\n" + se).splitlines() if any(w in l.lower() for w in ("unsupported", "not reproduced", "approximat", "missing", "error", "warning"))]
        status[r["key"]] = {"loads": ok, "rc": rc, "wall_s": round(wall, 2), "notes": notes[:5], "mode": a.lynx_mode}
        al.write_json(stp, status)
    print(f"render-lynx: {sum(1 for v in status.values() if v.get('loads'))}/{len(rows)} rendered ({a.lynx_mode})")
    return status


def _lynx_preset_cmd(binp, a, r, out):
    """genrender mode (instruments); audit-fxbank.py overrides it with fxrender --fst."""
    return [binp, a.plugin, "--state", r["preset"], "--fl", os.path.join(a.fl_root, "Data"), "--notes", "builtin:chordline", out]


def cmd_score(a):
    work, ev = paths(a)
    rows = read_manifest(work)
    fc, fx = _scorers()
    stp = os.path.join(work, "lynx", "status.json")
    status = json.load(open(stp)) if os.path.exists(stp) else {}
    log = al.JsonlLog(os.path.join(ev, f"{WORKNAME}.jsonl"))
    build = al.git_build(binary=a.renderwav)
    for r in rows:
        if log.done(r["key"]) and not a.force:
            continue
        st = status.get(r["key"], {})
        flp = os.path.join(work, "flp", r["key"] + ".flp")
        flwav = flplib.flref_wav_path(flp, a.cache, a.fl_root)
        row = {"key": r["key"], "preset": r["preset"], "block": r["block"], "loads": bool(st.get("loads")),
               "notes": st.get("notes", []), "build": build, "date": al.today()}
        if st.get("mode", "renderwav") != "renderwav":
            row["score"] = None
            row["why"] = "LYNX-only render (genrender / fxrender mode): load check, not scored against FL"
        elif not os.path.exists(flwav):
            print(f"  pending FL render: {r['key']}")
            continue  # (not logged: a later run scores it)
        elif not row["loads"]:
            row["score"] = 0
            row["silent"] = "lynx"
            row["why"] = "LYNX did not render the project"
        else:
            al.quietwait()
            fc.SR = fx.rate_of(flwav)
            m = fc.compare(flwav, lynx_out(work, r["key"]), mask=fx.demo_mask(flwav))
            row.update({k: m.get(k) for k in ("lag", "esr_db", "gesr_db", "rms_db", "spec_db", "env_corr", "silent", "match60")})
            row["score"] = fx.score(m)
            if m.get("silent") == "both":  # nothing sounds on either side: no evidence either way (was scored 4)
                row["score"] = None
                row["why"] = "both renders silent: nothing to compare"
        log.add(row)
    latest = {r["key"]: r for r in log.rows}  # --force appends a new row per key: the last one counts
    fl_rows = [r for r in latest.values() if not str(r.get("why", "")).startswith("LYNX-only")]
    summ = flplib.bank_score(fl_rows, phase_blind=a.phase_blind, total=len(rows))
    if status:  # coverage = presets that load in LYNX (render status), whether or not FL's render exists yet
        summ["loaded"] = sum(1 for r in rows if status.get(r["key"], {}).get("loads"))
        summ["coverage_pct"] = round(100.0 * summ["loaded"] / len(rows), 1) if rows else 0.0
    args = f"score --plugin \"{a.plugin}\" --item {a.item}"
    recs = [al.evidence("preset bank mean score", summ.get("mean", "unmeasured"), "/10", TOOL, args, build=build, item=a.item, ref="FL 2026 /R renders"),
            al.evidence("preset coverage", summ["coverage_pct"], f"% ({summ['loaded']}/{len(rows)} load)", TOOL, args, build=build, item=a.item),
            al.evidence("scored pairs", summ.get("scored", 0), "renders", TOOL, args, build=build, item=a.item)]
    if "worst_block" in summ:
        recs.append(al.evidence("worst block mean", summ["worst_block"], "/10", TOOL, args, build=build, item=a.item))
    summ["evidence"] = recs
    al.write_json(os.path.join(ev, f"{WORKNAME}.json"), summ)
    print(f"score: {summ.get('scored', 0)} scored, mean {summ.get('mean', '-')}, coverage {summ['coverage_pct']} %, "
          f"dimension 2 → {summ['dim2']} ({summ.get('reason', '')})")
    if a.card_lines:
        for rec in recs:
            print("  " + al.evidence_line(rec))
        print(f"  dimension 2 score: {summ['dim2']} — {summ.get('reason', '')}" + (f"; {summ['cap_note']}" if summ.get("cap_note") else ""))
    return summ


def cmd_status(a):
    work, ev = paths(a)
    rows = read_manifest(work)
    fl = sum(1 for r in rows if os.path.exists(flplib.flref_wav_path(os.path.join(work, "flp", r["key"] + ".flp"), a.cache, a.fl_root)))
    stp = os.path.join(work, "lynx", "status.json")
    st = json.load(open(stp)) if os.path.exists(stp) else {}
    sc = al.JsonlLog(os.path.join(ev, f"{WORKNAME}.jsonl"))
    print(f"planned {len(rows)} · FL rendered {fl} · LYNX rendered {sum(1 for v in st.values() if v.get('loads'))} · scored {len(sc.rows)}")


def parser(desc=None):
    ap = argparse.ArgumentParser(description=desc or __doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", nargs="?", choices=["plan", "make-fl", "render-lynx", "score", "run", "status"])
    ap.add_argument("--plugin", help="FL plugin name as in FL's preset folders, e.g. \"3x Osc\" / \"Fruity Limiter\"")
    ap.add_argument("--item", help="inventory ID (A-3xOsc / B-…); default: looked up by plugin name")
    ap.add_argument("--n", type=int, default=60, help="presets to sample (default 60; 0 = all)")
    ap.add_argument("--seed", type=int, default=35)
    ap.add_argument("--fl-root", default=flplib.FL_ROOT_DEFAULT)
    ap.add_argument("--template", help="template .flp (default: FL's render test of the plugin)")
    ap.add_argument("--template-plugin", help="plugin name in the template when it differs from --plugin")
    ap.add_argument("--cache", help="flref-fl.sh cache (default <tools-data>/flref-bank)")
    ap.add_argument("--renderwav", help="renderwav binary (default $AUDIT_RENDERWAV / $AUDIT_BIN_DIR)")
    ap.add_argument("--genrender", help="genrender binary (instruments, --lynx-mode genrender)")
    ap.add_argument("--fxrender", help="fxrender binary (effects, --lynx-mode fxrender)")
    ap.add_argument("--lynx-mode", default="renderwav", help="renderwav (default, scored vs FL) | genrender | fxrender (load checks)")
    ap.add_argument("--phase-blind", action="store_true", help="random-phase engine: score phase-blind metrics only (A.md §4.1)")
    ap.add_argument("--timeout", type=float, default=300)
    ap.add_argument("--force", action="store_true", help="redo items already done")
    ap.add_argument("--card-lines", action="store_true", help="print the card's evidence lines and the dimension score")
    ap.add_argument("--tools-data", default=str(al.TOOLS_DATA))
    al.add_common_args(ap)
    return ap


def resolve(a):
    if not a.plugin:
        raise SystemExit("--plugin is required")
    if not a.item:
        inv_p = os.path.join(a.root, "INVENTORY.tsv")
        it = al.Inventory(a.root).find(a.plugin) if os.path.exists(inv_p) else None
        a.item = it["id"] if it else f"{DOMAIN}-" + "".join(c for c in a.plugin.title() if c.isalnum())
    a.cache = a.cache or os.path.join(a.tools_data, "flref-bank")


def main(argv=None):
    a = parser().parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.cmd:
        parser().print_help()
        return 2
    resolve(a)
    if a.cmd in ("plan", "run"):
        cmd_plan(a)
    if a.cmd in ("make-fl", "run"):
        cmd_make_fl(a)
    if a.cmd in ("render-lynx", "run"):
        cmd_render_lynx(a)
    if a.cmd in ("score", "run"):
        cmd_score(a)
    if a.cmd == "status":
        cmd_status(a)
    return 0


# ------------------------------------------------------------------------------------------------- self-test
STUB_RENDERWAV = r'''#!/usr/bin/env python3
# stub renderwav: reads the .flp, plays a tone whose pitch comes from the plugin state's first byte, writes LYNX_RAW
import os, sys
sys.path.insert(0, {libdir!r})
import numpy as np, flplib
f = flplib.read_file(sys.argv[1])
recs = [r for r in flplib.plugin_records(f) if r.where == {where!r} and r.state_event >= 0]
b = f.events[recs[0].state_event].data[0]
if b == 255:
    sys.exit(3)  # "fails to load"
t = np.arange(44100) / 44100.0
x = (0.3 * np.sin(2 * np.pi * (200 + b) * t)).astype('<f4')
open(os.environ['LYNX_RAW'], 'wb').write(np.concatenate([x, x]).tobytes())
'''


def make_fake_fl(tmp, plugin, kind):
    """A fake FL install: presets in two sub-folders + a render test template; returns fl_root."""
    root = os.path.join(tmp, "FL")
    sub = "Generators" if kind == "gen" else "Effects"
    base = os.path.join(root, "Data", "Patches", "Plugin presets", sub, plugin)
    states = {"Default": 10, "Bass/B1": 20, "Bass/B2": 30, "Bass/B3": 40, "Lead/L1": 50, "Lead/L2": 255}
    for rel, b in states.items():
        p = os.path.join(base, rel + ".fst")
        os.makedirs(os.path.dirname(p), exist_ok=True)
        flplib.write_file(p, flplib.FlpFile(0, 1, 96, b"", [
            flplib.Event(flplib.EV_PLUGIN_INTERNAL_NAME, data=plugin.encode("utf-16-le") + b"\0\0"),
            flplib.Event(flplib.EV_PLUGIN_STATE, data=bytes([b, 1, 2]))]))
    rt = os.path.join(root, "Data", "System", "Render tests")
    os.makedirs(rt, exist_ok=True)
    fx = flplib.make_fixture(gen_name=plugin if kind == "gen" else "3x Osc", fx_name=plugin)
    flplib.write_file(os.path.join(rt, plugin + ".flp"), fx)
    return root


def selftest_bank(name, plugin, kind, where):
    import numpy as np
    with al.SelfTest(name) as t:
        tmp = str(t.tmp)
        fl_root = make_fake_fl(tmp, plugin, kind)
        stub = os.path.join(tmp, "renderwav")
        with open(stub, "w") as f:
            f.write(STUB_RENDERWAV.format(libdir=HERE, where=where))
        os.chmod(stub, 0o755)
        common = ["--plugin", plugin, "--item", f"{DOMAIN}-Test", "--root", os.path.join(tmp, "audit"),
                  "--tools-data", os.path.join(tmp, "td"), "--fl-root", fl_root, "--renderwav", stub, "--n", "5"]
        a = parser().parse_args(["plan"] + common)
        resolve(a)
        rows = cmd_plan(a)
        t.check(len(rows) == 5 and any(r["name"] == "Default" for r in rows), "plan: 5 presets, Default included")
        t.check({r["block"].split("/")[-1] for r in rows} >= {plugin, "Bass", "Lead"}, "plan: every sub-folder sampled")
        made = cmd_make_fl(a)
        t.check(len(made) == 5, "make-fl: one .flp per preset")
        recs = [r for r in flplib.plugin_records(flplib.read_file(made[0])) if r.where == where]
        t.check(len(recs) == 1, f"make-fl: the {where} record is present")
        st = cmd_render_lynx(a)
        t.check(sum(1 for v in st.values() if v["loads"]) == len(rows) - sum(1 for r in rows if r["name"] == "L2"),
                "render-lynx: the stub's failing preset is reported as not loading")
        # FL's renders (what flref-fl.sh would write): same tone, except B1 a semitone off
        for r in rows:
            b = flplib.read_file(r["preset"]).events[-1].data[0]
            if b == 255:
                b = 60
            tt = np.arange(44100) / 44100.0
            fr = 200 + b + (12 if r["name"] == "B1" else 0)
            w = flplib.flref_wav_path(os.path.join(a.tools_data, WORKNAME, a.item, "flp", r["key"] + ".flp"), a.cache, fl_root)
            os.makedirs(os.path.dirname(w), exist_ok=True)
            al.write_wav(w, np.stack([0.3 * np.sin(2 * np.pi * fr * tt)] * 2, axis=1), 44100, 16)
        a.card_lines = True
        s = cmd_score(a)
        log = al.JsonlLog(os.path.join(a.root, "evidence", DOMAIN, a.item, f"{WORKNAME}.jsonl"))
        sc = {r["preset"].rsplit("/", 1)[-1][:-4]: r["score"] for r in log.rows}
        t.check(all(sc[k] >= 9 for k in sc if k not in ("B1", "L2")), f"identical pairs score ≥ 9 ({sc})")
        t.check(sc.get("B1", 10) <= 4 and sc.get("L2") == 0, "detuned pair scores low, failed load scores 0")
        t.check(s["coverage_pct"] == 80.0 and s["dim2"] == 5 and s["worst_block"] == 0, f"bank: coverage 80 %, mean 6.4 → dim2 5 ({s['dim2']})")
        t.check(os.path.exists(os.path.join(a.root, "evidence", DOMAIN, a.item, f"{WORKNAME}.json")), "summary JSON written")
        t.check(flplib.flref_wav_path("/x/FL/Data/Patches/a b/c.flp", "/c", "/x/FL") == "/c/fl/Patches-a_b/c.wav", "flref-fl.sh group rule")
    return 0


def selftest():
    return selftest_bank("audit-presetbank", "TestSynth", "gen", "channel")


if __name__ == "__main__":
    sys.exit(main())
