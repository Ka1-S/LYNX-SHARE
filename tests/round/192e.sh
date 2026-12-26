#!/usr/bin/env bash
# Round 192e: its own check on this commit (has to pass) and on the base commit (kept as the red run), pictures in $OUT.
set -uo pipefail
export LYNX_SCROLLCHECK_DUMP="$OUT/dump"
timeout 1200 "$APP" --issues192etest "$OUT/head.txt" "$OUT/head"; echo "head exit $?"
[[ -z "${BASE_APP:-}" ]] || { timeout 1200 "$BASE_APP" --issues192etest "$OUT/base.txt" "$OUT/base"; echo "base exit $?"; }
for r in head base; do echo "== $r"; grep -c '^ok' "$OUT/$r.txt"; grep '^FAIL' "$OUT/$r.txt"; done
[[ -s "$OUT/head.txt" ]] && grep -q '^ok' "$OUT/head.txt" && ! grep -q '^FAIL' "$OUT/head.txt"
