#!/usr/bin/env bash
# Round 192e: recording in a loop with the time selection made before the recording, or moved during it: every layout, against the base app (LYNX_CI_BASE:
# 0.1.35.1 with src/LoopTakes192eCheck.inc).
set -uo pipefail
bad=0
for v in base head; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:?}"
    LYNX_PROFILE_DIR="$TMPDIR/p-$v" timeout 1800 "$app" --looptakes192etest "$OUT/$v.txt" > "$OUT/$v.log" 2>&1
    echo "== $v: $(grep -c '^== ' "$OUT/$v.txt") cases"; grep -aE '^(FAIL|result)' "$OUT/$v.txt" | sort | uniq -c
    grep -q '^result=OK' "$OUT/$v.txt" || bad=1
done
python3 tests/round/looptakes192e.py "$OUT/base.txt" "$OUT/head.txt" || bad=1
exit $bad
