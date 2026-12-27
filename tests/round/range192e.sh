#!/usr/bin/env bash
# Round 192e: the Piano roll's time selection in Pattern mode and the one reading of the play state a device block plays with
# (round 192a), together (tools/ci-round-linux.sh tests/round/range192e.sh). --renderaheadtest with small and large blocks,
# --issues192etest and --exportparitytest have to pass; with a base app (LYNX_CI_BASE) the same runs there, for comparison.
set -uo pipefail
bad=0
one() { # <app> <tag>
    local worst=0 b
    for b in 64 480 512 2048; do
        LYNX_PROFILE_DIR="$TMPDIR/profile-$2-$b" timeout 900 "$1" --renderaheadtest "$OUT/$2-ahead-$b.txt" --buffer "$b" > "$OUT/$2-ahead-$b.log" 2>&1
        echo "== $2, render ahead, blocks of $b"; grep -aE '^(ok|FAIL|result)' "$OUT/$2-ahead-$b.txt"
        grep -q '^result=OK' "$OUT/$2-ahead-$b.txt" || worst=1
    done
    LYNX_PROFILE_DIR="$TMPDIR/profile-$2-issues" timeout 1200 "$1" --issues192etest "$OUT/$2-issues.txt" > "$OUT/$2-issues.log" 2>&1
    echo "== $2, issues192e: $(grep -c '^ok' "$OUT/$2-issues.txt") ok"; grep -a '^FAIL' "$OUT/$2-issues.txt" | cut -c1-240
    grep -q '^ok' "$OUT/$2-issues.txt" && ! grep -q '^FAIL' "$OUT/$2-issues.txt" || worst=1
    LYNX_PROFILE_DIR="$TMPDIR/profile-$2-parity" timeout 1200 "$1" --exportparitytest "$OUT/$2-parity.txt" > "$OUT/$2-parity.log" 2>&1
    echo "== $2, export parity"; tail -n 14 "$OUT/$2-parity.txt" | cut -c1-900
    grep -q '^result=OK' "$OUT/$2-parity.txt" || worst=1
    return $worst
}
one "$APP" head || bad=1
# (a base without these checks, 0.1.35.1 for the other scripts of a run, would only open its window)
[[ -z "${BASE_APP:-}" ]] || ! grep -aq -- '--issues192etest' "$BASE_APP" || one "$BASE_APP" base
exit $bad
