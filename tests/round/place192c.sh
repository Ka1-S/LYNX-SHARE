#!/usr/bin/env bash
# round 192c: a channel's window of its own (not docked) has its page's size, also after another instrument's on that channel
# with BASE_APP (a build with the check and without the fix): that one has to be red
set -uo pipefail
if [[ -n "${BASE_APP:-}" ]]; then
    timeout 300 "$BASE_APP" --round192cplacetest "$OUT/place-base.txt" > /dev/null 2>&1; base=$?
    echo "--- without the fix (exit $base)"; cat "$OUT/place-base.txt"
    [[ "$base" == 1 ]] || { echo "the check is not red without the fix"; exit 3; }
fi
timeout 300 "$APP" --round192cplacetest "$OUT/place.txt" > /dev/null 2>&1; rc=$?
echo "--- with the fix (exit $rc)"; cat "$OUT/place.txt"; exit $rc
