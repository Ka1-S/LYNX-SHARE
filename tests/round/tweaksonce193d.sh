#!/usr/bin/env bash
# Round 193d: an effect's on / off button is a last tweaked parameter, told once per click; opening, painting and presets tell
# nothing. The base (kept as the red run) shows the buttons that were silent.
set -uo pipefail
timeout 1200 "$APP" --tweaksonce193d "$OUT/head.txt" > "$OUT/head.log" 2>&1; rc=$?; echo "== head: exit $rc"; cut -c1-900 "$OUT/head.txt"
if [[ -n "${BASE_APP:-}" ]]; then
    timeout 1200 "$BASE_APP" --tweaksonce193d "$OUT/base.txt" > "$OUT/base.log" 2>&1; echo "== base: exit $?"; cut -c1-900 "$OUT/base.txt"
    grep -q '^FAIL a click on the on / off button' "$OUT/base.txt" || { echo "the base is not red: the check says nothing"; rc=1; }
fi
exit $rc
