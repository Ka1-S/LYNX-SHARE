#!/usr/bin/env bash
# Round 193d: a switch, a list and a slot button that report are recorded, played back, undone and linked as a knob is; entries
# picked in real menus report once. The base (kept as the red run) shows what stayed silent.
set -uo pipefail
timeout 1500 "$APP" --tweaksrecord193d "$OUT/head.txt" > "$OUT/head.log" 2>&1; rc=$?; echo "== head: exit $rc"; cut -c1-700 "$OUT/head.txt"
if [[ -n "${BASE_APP:-}" ]]; then
    timeout 1500 "$BASE_APP" --tweaksrecord193d "$OUT/base.txt" > "$OUT/base.log" 2>&1; echo "== base: exit $?"; cut -c1-700 "$OUT/base.txt"
    grep -Eq '^FAIL (a switch, Utility: reported|Facet EQ, band 1.s own attack: named)' "$OUT/base.txt" || { echo "the base is not red: the check says nothing"; rc=1; }
fi
exit $rc
