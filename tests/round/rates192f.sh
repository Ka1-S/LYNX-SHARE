#!/usr/bin/env bash
# Round 192f (discussion #577): the real-time export at each device rate, this tree's app and the base commit's (the same test
# without the repair: LYNX_CI_BASE). The base has to be red, for the rates above 192 kHz; up to there both write the same bytes (OUT).
set -uo pipefail
run() { timeout 1200 "$1" --rates192ftest "$OUT/$2.txt" "$OUT/$2" > "$OUT/$2.log" 2>&1; echo "$2: exit $?"; tail -n 60 "$OUT/$2.txt"; }
run "$APP" new
grep -q "^rates192f=OK" "$OUT/new.txt" || { echo "the repaired app is red"; exit 1; }
[[ -n "${BASE_APP:-}" ]] || { echo "no base to compare with"; exit 1; }
run "$BASE_APP" old
grep -q "^rates192f=ERROR" "$OUT/old.txt" && grep -qE "384000.wav: the file says 192000" "$OUT/old.txt" || { echo "the test doesn't see the fault in the base"; exit 1; }
rc=0; n=0
for f in "$OUT"/new/{44100,48000,96000,176400,192000}.*; do
    if cmp "$f" "$OUT/old/$(basename "$f")"; then n=$((n + 1)); else rc=1; fi
done
echo "$n files up to 192 kHz are the same bytes"; ((n >= 13)) || rc=1
rm -rf "$OUT/new" "$OUT/old"; exit "$rc"
