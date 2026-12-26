#!/usr/bin/env bash
# Round 193b2, issue #569: does letting paints through between the moves of a drag cost anything? The base and this commit in turn,
# five times each on this machine: --uiperf's drag scenes with a song playing (paint times, input -> paint, late sound callbacks)
# and a knob under a real mouse (frames a second, the last value). Then round 192b's sweep: every control, dragged.
set -uo pipefail
[[ -n "${BASE_APP:-}" ]] || { echo "needs LYNX_CI_BASE"; exit 2; }
"$BASE_APP" --perfgen "$TMPDIR/projects" "$OUT/perfgen.txt" q3big > "$OUT/perfgen.log" 2>&1
project="$TMPDIR/projects/q3big.lynx"; [[ -s "$project" ]] || { cat "$OUT/perfgen.txt"; exit 2; }
bad=0
for i in 1 2 3 4 5; do
    order="base head"; [[ $((i % 2)) == 1 ]] || order="head base"
    for who in $order; do
        bin="$APP"; [[ $who == head ]] || bin="$BASE_APP"
        LYNX_UIPERF_STANDIN=1 LYNX_UIPERF_ONLY="drag" timeout 400 "$bin" --uiperf "$project" "$OUT/$who-uiperf-$i.txt" > "$OUT/$who-uiperf-$i.log" 2>&1; echo "$who uiperf $i exit $?"
        timeout 400 "$bin" --round193b2wintest "$OUT/$who-rate-$i.txt" "$OUT/$who" rate > /dev/null 2>&1; echo "$who rate $i exit $?"
        [[ $who == base ]] || ! grep '^FAIL' "$OUT/$who-rate-$i.txt" || bad=1
    done
done
python3 -I - "$OUT" <<'PY' | tee "$OUT/compare.txt"
import re, statistics, sys, pathlib
out = pathlib.Path(sys.argv[1]); data = {}
def add(who, step, what, value): data.setdefault((step, what), {}).setdefault(who, []).append(float(value))
for who in ("base", "head"):
    for f in out.glob(f"{who}-uiperf-*.txt"):
        step = None
        for line in f.read_text(errors="replace").splitlines():
            if m := re.match(r"(\S.*): show [\d.]+ ms", line): step = m[1]
            if step is None: continue
            if m := re.search(r"painted frames: .*?mean ([\d.]+).*?p95 ([\d.]+)", line): add(who, step, "paint mean ms", m[1]); add(who, step, "paint p95 ms", m[2])
            if m := re.search(r"input -> paint \(.*?\): p50 ([\d.]+) / p95 ([\d.]+)", line): add(who, step, "input->paint p50 ms", m[1]); add(who, step, "input->paint p95 ms", m[2])
            if m := re.search(r"message thread ([\d.]+)%", line): add(who, step, "message thread %", m[1])
            if m := re.search(r"over the deadline (\d+)", line): add(who, step, "sound callbacks over the deadline", m[1])
            if m := re.search(r"(\d+) events shown, (\d+) missed", line): add(who, step, "events missed", m[2])
    for f in out.glob(f"{who}-rate-*.txt"):
        for line in f.read_text().splitlines():
            if m := re.search(r"rate\t(.*?)\t(.*?)\t([\d.]+) frames/s\tlongest wait ([\d.]+) ms", line):
                add(who, f"real mouse, {m[1]}, {m[2]}", "frames/s", m[3]); add(who, f"real mouse, {m[1]}, {m[2]}", "longest wait ms", m[4])
print("step\tmeasure\tbase median (min..max)\thead median (min..max)")
for (step, what), v in sorted(data.items()):
    t = [f"{statistics.median(v[w]):.1f} ({min(v[w]):.1f}..{max(v[w]):.1f}, n{len(v[w])})" if w in v else "-" for w in ("base", "head")]
    print(step, what, *t, sep="\t")
if not any("input->paint" in w for _, w in data) or not any(w == "frames/s" for _, w in data): print("NOTHING MEASURED")
PY
grep -q "NOTHING MEASURED" "$OUT/compare.txt" && bad=1
mkdir -p "$OUT/sweep"; ( export OUT="$OUT/sweep"; bash "$PWD/tests/round/dragsweep192b.sh" ); e=$?; echo "drag sweep exit $e"
[[ $e == 0 ]] || bad=1
exit $bad
