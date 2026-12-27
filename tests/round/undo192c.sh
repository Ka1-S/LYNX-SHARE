#!/usr/bin/env bash
# round 192c: an instrument's open page follows undo, redo, presets (3x Osc, FL Keys, Harmor and Sytrus did not)
# with BASE_APP (a build with the check and without the fix): that one has to be red
set -uo pipefail
if [[ -n "${BASE_APP:-}" ]] && ! grep -q round192cundotest "$BASE_APP"; then
    echo "--- without the fix: NOT RUN, that build does not have the check (run 52032763599: it only ran into the time limit)"
elif [[ -n "${BASE_APP:-}" ]]; then
    timeout 700 "$BASE_APP" --round192cundotest "$OUT/undo-base.txt" > /dev/null 2>&1; base=$?
    echo "--- without the fix (exit $base)"; cat "$OUT/undo-base.txt"
    [[ "$base" == 1 ]] || { echo "the check is not red without the fix"; exit 3; }
fi
timeout 700 "$APP" --round192cundotest "$OUT/undo.txt" > /dev/null 2>&1; rc=$?
echo "--- with the fix (exit $rc)"; cat "$OUT/undo.txt"; exit $rc
