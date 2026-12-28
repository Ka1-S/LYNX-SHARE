#!/usr/bin/env bash
# round 192c (Discussion 534): the instructions one paint of the Piano roll with its note lane takes (callgrind, --windowshots), before
# (BASE_APP) and after: the clip lanes may not make the note properties and velocity lanes dearer. Limit 2 %.
set -uo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
command -v valgrind > /dev/null || for i in 1 2 3 4 5; do sudo apt-get update -q > /dev/null; sudo apt-get install -y -q valgrind > /dev/null && break; sleep 30; done
export HOME="$TMPDIR/home" EDITORS=""
mkdir -p "$HOME"
[[ -n "${BASE_APP:-}" ]] || { echo "no app from before: LYNX_CI_BASE is needed"; exit 1; }
for which in before after; do
    app=$APP; [[ $which == before ]] && app=$BASE_APP
    python3 "$root/scripts/window_paint_callgrind.py" measure "$app" "$OUT/$which" || echo "$which: exit $?"
done
python3 - "$OUT/before/counts.tsv" "$OUT/after/counts.tsv" <<'PY'
import sys
b, a = ({l.split("\t")[0]: (l.split("\t")[1], int(l.split("\t")[2])) for l in open(p).read().splitlines()[1:]} for p in sys.argv[1:])
for name in b:
    if name in a:
        print("%-24s %-10s %12d -> %12d  %+.2f %%" % (name, b[name][0], b[name][1], a[name][1], 100.0 * (a[name][1] - b[name][1]) / b[name][1]))
ok = "piano-roll" in a and "piano-roll" in b and a["piano-roll"][0] == b["piano-roll"][0] and a["piano-roll"][1] <= 1.02 * b["piano-roll"][1]
print("lanespaint192c:", "OK" if ok else "FAIL")
sys.exit(0 if ok else 1)
PY
