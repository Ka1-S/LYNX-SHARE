#!/usr/bin/env bash
# Round 193r (rule 3 after the crash of 27 Dec: in no row worse than 0.1.35.1): this commit against the base commit (LYNX_CI_BASE,
# v0.1.35.1-beta) on ONE GitHub machine, the two sides in turn, with the release gate's own scripts:
#   1. scripts/perf-gate.sh ab: perfbench's cells (audio CPU per block 64 / 128 / 256, import / first build / rebuild / edit,
#      peak memory), 5 rounds base / new alternating, median against median (summary-ab.md)
#   2. scripts/perf-gate.sh measure with the app, 3 runs a side alternating (no bench cells): .lynx save and load, open time
#      and memory, paint per view, the start-up with the project (--opentime, a window on the round's X screen)
#   3. offline render (perfbench --offline, block 512) of the five synthetic scenarios, 3 runs a side alternating
#   4. instructions counted by valgrind (callgrind, exact, no runner noise) for perfbench synth100 / inserts50 / automation
#      @128 and the offline render of synth100, once a side
# Every metric is "lower is better". compare.tsv lists each with both medians; worse.txt the rows where this commit's is higher.
set -uo pipefail
[[ -n "${BASE_APP:-}" && -x "${BASE_TOOLS:-}/perfbench" && -x "$TOOLS/perfbench" ]] || { echo "needs LYNX_CI_BASE and LYNX_CI_TARGETS=perfbench"; exit 2; }
NEW_PB="$TOOLS/perfbench"; BASE_PB="$BASE_TOOLS/perfbench"
echo "new: $APP / $NEW_PB"; echo "base: $BASE_APP / $BASE_PB"
# PART=bench (1 + 3), app (2), instr (4) or all: tests/round/perf193r-<part>.sh, one machine each
PART="${PART:-all}"; want () { [[ $PART == all || $PART == "$1" ]]; }

if want bench; then
echo "== 1. perfbench cells, ab"
PROFILE=ci-ubuntu APP=0 PERFBENCH="$NEW_PB" BASE_PERFBENCH="$BASE_PB" ROUNDS=5 scripts/perf-gate.sh ab "$OUT/ab" > "$OUT/ab.log" 2>&1
echo "ab exit $?"; cat "$OUT/ab/summary-ab.md" 2> /dev/null
fi

if want app; then
echo "== 2. app cells"
for n in 1 2 3; do
    order="base new"; [[ $((n % 2)) == 1 ]] || order="new base"
    for who in $order; do
        app="$APP"; [[ $who == new ]] || app="$BASE_APP"
        PROFILE=ci-ubuntu BLOCKS="" OPENTIME=1 LYNX_APP="$app" PERFBENCH="$NEW_PB" scripts/perf-gate.sh measure "$OUT/app-$who-$n" > "$OUT/app-$who-$n.log" 2>&1
        echo "app $who $n exit $?"; cat "$OUT/app-$who-$n/errors.txt" 2> /dev/null
    done
done
fi

if want bench; then
echo "== 3. offline render"
for n in 1 2 3; do
    order="base new"; [[ $((n % 2)) == 1 ]] || order="new base"
    for who in $order; do
        pb="$NEW_PB"; [[ $who == new ]] || pb="$BASE_PB"
        for s in synth100 inserts50 stream big200 automation; do
            timeout 1200 "$pb" "$s" --offline --block 512 --seconds 8 --reps 3 --gate > "$OUT/render-$who-$s-$n.txt" 2>&1 || echo "render $who $s $n exit $?"
        done
        "$pb" calibrate > "$OUT/render-calib-$who-$n.txt" 2>&1
    done
done
fi

if want instr; then
echo "== 4. instructions (callgrind)"
command -v valgrind > /dev/null || sudo apt-get install -y -q valgrind > /dev/null 2>&1 || true
if command -v valgrind > /dev/null; then
    for who in base new; do
        pb="$NEW_PB"; [[ $who == new ]] || pb="$BASE_PB"
        for c in "synth100 --block 128" "inserts50 --block 128" "automation --block 128" "synth100 --offline --block 512"; do
            tag="$(echo "$c" | tr -d ' -')"
            # shellcheck disable=SC2086 # the cell's own arguments
            timeout 3000 valgrind --tool=callgrind --callgrind-out-file="$OUT/cg-$who-$tag.out" "$pb" $c --seconds 1 --reps 1 > "$OUT/cg-$who-$tag.log" 2>&1
            echo "callgrind $who $tag exit $?"
        done
    done
else echo "instructions: skipped, because valgrind could not be installed" | tee -a "$OUT/skipped.txt"; fi
fi

python3 -I - "$OUT" "$PWD/scripts" <<'PY'
import json, re, statistics, sys, pathlib
out = pathlib.Path(sys.argv[1]); rows = {}
sys.path.insert(0, sys.argv[2]); import perf_gate
def add(metric, who, v):
    if v is not None and v == v: rows.setdefault(metric, {}).setdefault(who, []).append(float(v))
# 1. ab: the collected runs of each side
for who in ("base", "new"):
    d = out / "ab" / who
    if d.is_dir():
        try:
            for k, vs in perf_gate.collect(str(d), pick=statistics.median).get("runs", {}).items():
                for v in vs: add("bench " + k, who, v)
        except Exception as e: print("ab collect", who, e)
# 2. app cells
for p in sorted(out.glob("app-*-*/results.json")):
    who = p.parent.name.split("-")[1]
    for k, v in json.load(open(p)).get("metrics", {}).items(): add("app " + k, who, v)
# 3. offline render: ns per sample divided by the side's calibration of that run
def gate(path):
    for line in open(path, errors="replace"):
        if line.startswith("GATE "): return dict(kv.split("=", 1) for kv in line.split()[1:] if "=" in kv)
    return {}
for p in sorted(out.glob("render-calib-*-*.txt")):
    who, n = p.stem.split("-")[2:4]
    cm = re.search(r"calib_ms=([\d.]+)", p.read_text(errors="replace")); calib = float(cm.group(1)) if cm else None
    for s in ("synth100", "inserts50", "stream", "big200", "automation"):
        r = out / f"render-{who}-{s}-{n}.txt"
        if not r.exists(): continue
        g = gate(r)
        for key in ("ns_per_sample", "rss_mb", "instr_per_sample"):
            if key in g:
                try:
                    if float(g[key]) >= 0: add(f"render {s}@512 offline {key}", who, float(g[key]))
                except ValueError: pass
        if calib and "ns_per_sample" in g:
            try: add(f"render {s}@512 offline ns_per_sample/calib", who, float(g["ns_per_sample"]) / calib)
            except ValueError: pass
# 4. callgrind totals
for p in sorted(out.glob("cg-*-*.out")):
    who, tag = p.stem.split("-", 2)[1:]
    for line in open(p, errors="replace"):
        if line.startswith(("summary:", "totals:")): add("instructions (callgrind) " + tag, who, float(line.split()[1])); break
lines = ["metric\tbase (0.1.35.1) median\tnew median\tnew/base\tn base\tn new"]; worse = []
for k in sorted(rows):
    b, n = rows[k].get("base"), rows[k].get("new")
    if not b or not n: lines.append(f"{k}\t{statistics.median(b) if b else '-'}\t{statistics.median(n) if n else '-'}\t-\t{len(b or [])}\t{len(n or [])}"); continue
    mb, mn = statistics.median(b), statistics.median(n); r = mn / mb if mb else float("inf") if mn else 1.0
    lines.append(f"{k}\t{mb:.6g}\t{mn:.6g}\t{r:.4f}\t{len(b)}\t{len(n)}")
    if mn > mb: worse.append(f"{k}\tbase {mb:.6g}\tnew {mn:.6g}\t{(r - 1) * 100:+.2f} %\t(base {min(b):.6g}..{max(b):.6g}, new {min(n):.6g}..{max(n):.6g})")
(out / "compare.tsv").write_text("\n".join(lines) + "\n"); (out / "worse.txt").write_text("\n".join(worse) + "\n")
print("\n".join(lines)); print(f"\nROWS WHERE NEW IS HIGHER (worse): {len(worse)}"); print("\n".join(worse))
PY
exit 0
