#!/usr/bin/env bash
# PR #583 (round 193d): several takes / automations picked in the Playlist's picker, clicked in LYNX's own window; pictures in $OUT.
# BASE_APP: a build that has to be red (without the PR, or the PR without the picks that follow their takes).
set -uo pipefail
drive() { # <name> <app>
    local d="$OUT/$1" p="$TMPDIR/$1" pid; mkdir -p "$d" "$p/home" "$p/tmp"
    export LYNX_PROFILE_DIR="$p" HOME="$p/home"
    TMPDIR="$p/tmp" "$2" --demo > "$d/app.log" 2>&1 & pid=$!
    timeout 400 python3 tests/round/picker583.py run "$TMPDIR/proj/a.lynx" "$d" | tee "$d/report.txt"; local rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $1: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    return "$rc"
}
python3 tests/round/picker583.py make "$TMPDIR/proj" || exit 2
rc=0
if [[ -n "${BASE_APP:-}" ]]; then echo "== base"; drive base "$BASE_APP" && { echo "FAIL the base is green too"; rc=1; }; fi
echo "== head"; drive head "$APP" || rc=1
[[ $rc == 0 ]] && echo "picker583.sh: OK"; exit $rc
