#!/usr/bin/env bash
# Round 193d: the Playlist's toolbar in every language, four layouts, 400 to 1600 px, with pictures at 200 % in $OUT.
# With BASE_APP: the same there, for the record.
set -uo pipefail
run() { timeout 2400 "$1" --round193dbars "$OUT/$2.txt" ${3:+"$3"} > "$OUT/$2.log" 2>&1; echo "== $2: exit $?, $(grep -c '^ok' "$OUT/$2.txt") ok, $(grep -c '^FAIL' "$OUT/$2.txt") red"; grep '^FAIL' "$OUT/$2.txt" | cut -c1-700; }
[[ -z "${BASE_APP:-}" ]] || run "$BASE_APP" base "$OUT/base"
run "$APP" head "$OUT/head"
grep -q '^ok' "$OUT/head.txt" && ! grep -q '^FAIL' "$OUT/head.txt"
