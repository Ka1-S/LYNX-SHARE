#!/usr/bin/env bash
# Issue #322 (round 193d, 192d's must): --batch292test190sw's line "322 a passing hint (Waiting for input) does not move the
# hint to the strip on a resize": red on the base (b092f5d222 + the check: the strip chosen by the passing hint), green here.
set -uo pipefail
line='322 a passing hint (Waiting for input) does not move the hint to the strip'
one() { # <app> <name>
    local d="$TMPDIR/hs-$2"; mkdir -p "$d/home/.config" "$d/profile"
    env HOME="$d/home" XDG_CONFIG_HOME="$d/home/.config" LYNX_PROFILE_DIR="$d/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 \
        timeout -k 5 600 "$1" --batch292test190sw "$OUT/$2.txt" > "$OUT/$2.log" 2>&1
    grep -a "$line" "$OUT/$2.txt" | head -1
}
h=$(one "$APP" head); b=$(one "${BASE_APP:?}" base)
echo "base: $b"; echo "head: $h"
ok=1; [[ "$h" == ok* ]] || ok=0; [[ "$b" == FAIL* ]] || { echo "the base is not red"; ok=0; }
grep -a "^FAIL" "$OUT/head.txt" | head -5
echo "hintstrip322=$([[ $ok == 1 ]] && echo OK || echo FAIL)"; [[ $ok == 1 ]]
