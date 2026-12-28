#!/usr/bin/env bash
# PR #427 (round 196n): drags while the song plays, with the X server's mouse in LYNX's real window (dragedits196n.py).
# BASE_APP (R5 or 0.1.35.1): has to be red (a snapshot for every move).
set -uo pipefail
drive() { # <name> <app>
    local d="$OUT/$1" p="$TMPDIR/$1" pid; mkdir -p "$d" "$p/home" "$p/tmp"
    export LYNX_PROFILE_DIR="$p" HOME="$p/home" LYNX_TRACE_EDITS=1 LYNX_TRACE_UI=1
    TMPDIR="$p/tmp" "$2" --demo > "$d/app.log" 2>&1 & pid=$!
    timeout 400 python3 tests/round/dragedits196n.py run "$TMPDIR/proj/a.lynx" "$d" "$p/LYNX/edits.log" | tee "$d/report.txt"; local rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $1: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    return "$rc"
}
python3 tests/round/dragedits196n.py make "$TMPDIR/proj" || exit 2
rc=0
if [[ -n "${BASE_APP:-}" ]]; then echo "== base"; drive base "$BASE_APP" && { echo "FAIL the base is green too"; rc=1; }; fi
echo "== head"; drive head "$APP" || rc=1
[[ $rc == 0 ]] && echo "dragedits196n.sh: OK"; exit $rc
