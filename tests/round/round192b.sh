#!/usr/bin/env bash
# Round 192b as a check for tools/ci-round-linux.sh: --round192btest with windows of their own, docked, and the scale checks at
# LYNX's own UI scale of 125, 150 and 200 %. With LYNX_CI_BASE the first run is made with the base build too (red beside green);
# the base's result is shown, only the head's counts.
set -uo pipefail
bad=0
one() { # <name> <app> <switch> <environment...>
    local name="$1" app="$2" switch="$3"; shift 3
    mkdir -p "$OUT/$name" "$TMPDIR/$name/cfg" "$TMPDIR/$name/prof"
    env "$@" HOME="$TMPDIR/$name" XDG_CONFIG_HOME="$TMPDIR/$name/cfg" LYNX_PROFILE_DIR="$TMPDIR/$name/prof" \
        timeout -k 5 900 "$app" "--${switch}test" "$OUT/$name/report.txt" "$OUT/$name" > "$OUT/$name/out.txt" 2>&1
    local rc=$?
    echo "$name rc=$rc $(grep -a "^$switch=\|^result=" "$OUT/$name/report.txt" | tail -n 1 | cut -c1-400)"
    return $rc
}
one plain "$APP" round192b LYNX_X=1 || bad=1
one docked "$APP" round192b LYNX_DOCKED_PLUGINS=1 || bad=1
one drag-out "$APP" batch334sv LYNX_X=1 || bad=1 # (a file dragged out of LYNX, under the window manager)
for scale in 125 150 200; do
    for check in issues191c round191m round190znB round192b; do
        one "$check-$scale" "$APP" "$check" "LYNX_UI_SCALE=$scale" || bad=1
    done
done
[[ -z "${BASE_APP:-}" ]] || one base "$BASE_APP" round192b LYNX_X=1 || true
exit $bad
