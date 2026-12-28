#!/usr/bin/env bash
# Round 192e: a recording that ends with nothing on the Playlist keeps its file and is offered (src/KeepTakes192eCheck.inc). With a base
# app (LYNX_CI_BASE: 0.1.35.1 with that file) the same runs there, for comparison: its files are gone.
set -uo pipefail
bad=0
for v in head base; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    LYNX_PROFILE_DIR="$TMPDIR/p-keep-$v" timeout 1500 "$app" --keeptakes192etest "$OUT/keep-$v.txt" "$OUT/keep-$v" > "$OUT/keep-$v.log" 2>&1
    echo "== $v: $(grep -c '^ok' "$OUT/keep-$v.txt") ok"; grep -aE '^(FAIL|result|the message)' "$OUT/keep-$v.txt" | cut -c1-330
    [[ $v == base ]] || grep -q '^result=OK' "$OUT/keep-$v.txt" || bad=1
done
exit $bad
