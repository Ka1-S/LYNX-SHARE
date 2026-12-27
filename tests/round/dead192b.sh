#!/usr/bin/env bash
# Round 192b: three LYNX that ended without closing, the one that ended last is told (src/Dead192bCheck.inc), as a check for
# tools/ci-round-linux.sh. With LYNX_CI_BASE the same on the base build (expected to fail); only the head's result counts.
# (The Plugin database's part is in the core suite: plugindb192b_*.)
set -uo pipefail
one() { # <head or base> <app>
    mkdir -p "$OUT/$1" "$TMPDIR/$1/cfg" "$TMPDIR/$1/prof"
    env HOME="$TMPDIR/$1" XDG_CONFIG_HOME="$TMPDIR/$1/cfg" LYNX_PROFILE_DIR="$TMPDIR/$1/prof" \
        timeout -k 5 1200 "$2" --recoverytest "$OUT/$1/report.txt" > "$OUT/$1/out.txt" 2>&1
    echo "$1 rc=$? $(tail -n 1 "$OUT/$1/report.txt" | cut -c1-200)"
    grep -a 'three sessions ended' "$OUT/$1/report.txt"
    grep -aq '^stab190rp=OK' "$OUT/$1/report.txt"
}
bad=0
one head "$APP" || bad=1
[[ -z "${BASE_APP:-}" ]] || one base "$BASE_APP" || true
exit $bad
