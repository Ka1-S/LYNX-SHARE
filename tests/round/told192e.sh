#!/usr/bin/env bash
# Round 192e: the tick and the tempo a plugin is told, the pattern's events and its notes, block by block, when a loop region or
# the Piano roll's time selection changes while it plays (--told192etest). The base app's report is there for comparison
# (0.1.35.1 with src/LoopTakes192eCheck.inc: the loop region).
set -uo pipefail
bad=0
for v in base head; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    LYNX_PROFILE_DIR="$TMPDIR/p-told-$v" timeout 900 "$app" --told192etest "$OUT/$v-told.txt" > "$OUT/$v-told.log" 2>&1
    echo "== $v"; cat "$OUT/$v-told.txt" | cut -c1-600
done
grep -q '^result=OK' "$OUT/head-told.txt" || bad=1
exit $bad
