#!/usr/bin/env bash
# round 192c: the Channel rack's "+ add channel" row and its step lights stay in view (src/Round192cRowCheck.inc), pictures too
# with BASE_APP (a build with the check and without the repair): that one has to be red
set -uo pipefail
if [[ -n "${BASE_APP:-}" ]]; then
    timeout 300 "$BASE_APP" --round192crowtest "$OUT/row-base.txt" "$OUT/base" > /dev/null 2>&1; base=$?
    echo "--- without the repair (exit $base)"; cat "$OUT/row-base.txt"
    [[ "$base" == 1 ]] || { echo "the check is not red without the repair"; exit 3; }
fi
timeout 300 "$APP" --round192crowtest "$OUT/row.txt" "$OUT/pictures" > /dev/null 2>&1; rc=$?
echo "--- with the repair (exit $rc)"; cat "$OUT/row.txt"; exit $rc
