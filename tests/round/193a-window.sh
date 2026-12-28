#!/usr/bin/env bash
# Round 193a (#568): a display whose window was hidden (with a window manager also minimised) draws again when it is back. With
# LYNX_CI_BASE = this tree with the timer tied to isShowing(), the base one has to go wrong there.
set -u
run() { # <name> <app>
    mkdir -p "$OUT/window-$1"
    timeout 600 "$2" --jsfxtest "$OUT/window-$1" > "$OUT/window-$1/log.txt" 2>&1
    echo "window $1: exit $? $(cat "$OUT/window-$1/report.txt" 2> /dev/null)" | tee -a "$OUT/summary.txt"
}
run head "$APP"
grep -q '^jsfx190pj=OK' "$OUT/window-head/report.txt"; rc=$?
if [[ -n "${BASE_APP:-}" ]]; then
    run base "$BASE_APP"
    grep -q 'and is back: 0 frames' "$OUT/window-base/report.txt" || { echo "the base build does not go wrong as expected" | tee -a "$OUT/summary.txt"; rc=1; }
fi
exit $rc
