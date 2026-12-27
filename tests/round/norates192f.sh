#!/usr/bin/env bash
# Round 192f (#577): the Export window offers no rate above 192 kHz, and settings saved at 384 kHz open at 192 kHz. Real input
# (xdotool: Ctrl+R, a click on the rate box) in LYNX's own window; pictures in $OUT. BASE_APP: a build that offers them (red).
set -uo pipefail
drive() { # <name> <app> <saved: fresh | 384>
    local d="$OUT/$1-$3" p="$TMPDIR/$1-$3" pid rc; mkdir -p "$d" "$p/home" "$p/tmp"
    export LYNX_PROFILE_DIR="$p" HOME="$p/home"
    [[ "$3" == 384 ]] && mkdir -p "$p/LYNX" && printf 'format=0\nwavBits=24\nsampleRate=384000\n' > "$p/LYNX/export-settings.txt"
    TMPDIR="$p/tmp" "$2" --demo > "$d/app.log" 2>&1 & pid=$!
    timeout 300 python3 tests/round/norates192f.py "$d" "$3" | tee "$d/report.txt"; rc=${PIPESTATUS[0]}
    kill -0 "$pid" 2> /dev/null || { echo "FAIL $1 $3: LYNX has ended"; rc=1; }
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    ls "$p" "$p/LYNX" > "$d/profile-files.txt" 2> /dev/null
    return "$rc"
}
rc=0
if [[ -n "${BASE_APP:-}" ]]; then
    for s in fresh 384; do echo "== base $s"; drive base "$BASE_APP" "$s" && { echo "FAIL the base is green too ($s)"; rc=1; }; done
fi
for s in fresh 384; do echo "== head $s"; drive head "$APP" "$s" || rc=1; done
[[ $rc == 0 ]] && echo "norates192f.sh: OK"; exit $rc
