#!/usr/bin/env bash
# round 192c: a channel window partly past the screen's edge stays there on the way back to its tab (src/Round192cPlaceCheck.inc). The build
# before the repair has the check too, and has to be red in that row and in no other
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
rc=0; export DISPLAY=":$((140 + RANDOM % 800))"; Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp -noreset > /dev/null 2>&1 & x=$!
sleep 2; row="partly past the screen's edge, another tab and back three times: still there"
run() { LYNX_DOCKED_PLUGINS=0 LYNX_PROFILE_DIR="$TMPDIR/edge-$1" timeout 600 "$2" --round192cplacetest "$OUT/$1.txt" > /dev/null 2>&1; echo "== $1 (exit $?)"; command grep "^FAIL\|$row" "$OUT/$1.txt"; }
run now "$APP"; command grep -qF "ok   $row" "$OUT/now.txt" && ! command grep -q "^FAIL" "$OUT/now.txt" || { echo "FAIL now"; rc=1; }
if base_has "--round192cplacetest"; then # (0.1.35.1 has not: then only this build is judged, and the last line says so)
    run before "$BASE_APP"; command grep -qF "FAIL $row" "$OUT/before.txt" && [[ "$(command grep -c "^FAIL" "$OUT/before.txt")" == 1 ]] || { echo "FAIL the build before is not red in that row alone"; rc=1; }
fi
kill "$x" 2> /dev/null; sides_end $rc
