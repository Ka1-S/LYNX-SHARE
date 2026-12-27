#!/usr/bin/env bash
# Round 193d (Discussion #486): the Tracker's switch, its own check on this commit (has to pass) and on the base commit (the
# red run). Pictures in $OUT.
set -uo pipefail
timeout 600 "$APP" --tracker193dtest "$OUT/head.txt" "$OUT/head"; echo "head exit $?"
[[ -z "${BASE_APP:-}" ]] || { timeout 600 "$BASE_APP" --tracker193dtest "$OUT/base.txt" "$OUT/base"; echo "base exit $?"; }
for r in head base; do f="$OUT/$r.txt"; [[ -f "$f" ]] && { echo "== $r: $(grep -c '^ok' "$f") ok, $(grep -c '^FAIL' "$f") red"; grep '^FAIL' "$f" | cut -c1-300; }; done
[[ -s "$OUT/head.txt" ]] && grep -q '^tracker193d=OK' "$OUT/head.txt"
