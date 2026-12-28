#!/usr/bin/env bash
# Round 192f, issue #575: does a frame grid per display (core/FramePacing.h gridForClock, ui/FrameTicker.h clockKey) cost
# anything? 0.1.35.1 (the release this one must not be worse than), the base (the same pacing moved into core/FramePacing.h,
# one grid) and this commit in turn, three takes each on this machine: --uiperf's moving scenes (the playheads, meters,
# rack, mixer; playing and idle) with the self-tests' stand-in audio device. Medians per scene and measure, side by side.
set -uo pipefail
[[ -n "${BASE_APP:-}" ]] || { echo "needs LYNX_CI_BASE"; exit 2; }
rel="$TMPDIR/rel135"; mkdir -p "$rel"; relapp=""
if gh release download v0.1.35.1-beta -R "${GITHUB_REPOSITORY:-Ka1-S/LYNX-SHARE}" -p 'LYNX-0.1.35.1-beta-linux-x86_64.tar.gz' -D "$rel" > /dev/null 2>&1 \
   && tar -xzf "$rel"/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz -C "$rel"; then
    relapp=$(find "$rel" -type f -name LYNX -perm -u+x | head -n 1)
fi
[[ -n "$relapp" ]] || { echo "FAIL 0.1.35.1 could not be downloaded"; exit 2; }
"$BASE_APP" --perfgen "$TMPDIR/projects" "$OUT/perfgen.txt" q3big > "$OUT/perfgen.log" 2>&1
project="$TMPDIR/projects/q3big.lynx"; [[ -s "$project" ]] || { cat "$OUT/perfgen.txt"; exit 2; }
scenes="pattern playing|song playing|, playing|idle: desktop|idle: simple layout, stopped"
for i in 1 2 3; do
    case $i in 1) order="rel base head";; 2) order="head rel base";; *) order="base head rel";; esac
    for who in $order; do
        case $who in rel) bin="$relapp";; base) bin="$BASE_APP";; *) bin="$APP";; esac
        LYNX_UIPERF_STANDIN=1 LYNX_UIPERF_ONLY="$scenes" timeout 900 "$bin" --uiperf "$project" "$OUT/$who-uiperf-$i.txt" > "$OUT/$who-uiperf-$i.log" 2>&1
        echo "$who uiperf $i exit $?"
    done
done
python3 -I - "$OUT" <<'PY' | tee "$OUT/compare.txt"
import re, statistics, sys, pathlib
out = pathlib.Path(sys.argv[1]); data = {}
def add(who, step, what, value): data.setdefault((step, what), {}).setdefault(who, []).append(float(value))
for who in ("rel", "base", "head"):
    for f in sorted(out.glob(f"{who}-uiperf-*.txt")):
        step = None
        for line in f.read_text(errors="replace").splitlines():
            if m := re.match(r"(\S.*): show [\d.]+ ms", line): step = m[1]
            if step is None: continue
            if m := re.search(r"painted frames: (\d+)", line): add(who, step, "painted frames", m[1])
            if m := re.search(r"painted frames: .*?mean ([\d.]+).*?p95 ([\d.]+)", line): add(who, step, "paint mean ms", m[1]); add(who, step, "paint p95 ms", m[2])
            if m := re.search(r"message thread ([\d.]+)%", line): add(who, step, "message thread %", m[1])
            if m := re.search(r"over the deadline (\d+)", line): add(who, step, "sound callbacks over the deadline", m[1])
print("scene\tmeasure\t0.1.35.1 median (min..max)\tbase median (min..max)\thead median (min..max)")
for (step, what), v in sorted(data.items()):
    t = [f"{statistics.median(v[w]):.1f} ({min(v[w]):.1f}..{max(v[w]):.1f}, n{len(v[w])})" if w in v else "-" for w in ("rel", "base", "head")]
    print(step, what, *t, sep="\t")
if not any(w == "message thread %" for _, w in data) or not any("head" in v for v in data.values()): print("NOTHING MEASURED")
PY
grep -q "NOTHING MEASURED" "$OUT/compare.txt" && exit 1
exit 0
