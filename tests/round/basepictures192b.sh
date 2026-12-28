#!/usr/bin/env bash
# Round 192b as a check for tools/ci-round-linux.sh: the instrument pages' base pictures (src/BasePictures192bCheck.inc) at the
# interface's 200 %, as scripts/selftest-wm.sh (the pages are painted at drawing scale 1 all the same, the only one at which LYNX
# uses the picture). RUNS processes (10) one after the other, and as many with twice as many busy loops as the machine has
# cores; with LYNX_CI_BASE each build in turn. Each page chooses 3 times a process. Red: a run of the head that did not end
# well. The reports hold each page's numbers; the lines here hold how many pages chose the picture.
set -uo pipefail
runs="${RUNS:-10}"; bad=0; load=()
trap 'kill "${load[@]}" 2> /dev/null' EXIT
printf 'Gdk/WindowScalingFactor 2\nXft/DPI 196608\n' > "$TMPDIR/xsettingsd.conf"
xsettingsd -c "$TMPDIR/xsettingsd.conf" > "$OUT/xsettingsd.log" 2>&1 & load+=($!)
sleep 1
one() { # <name> <app>
    mkdir -p "$TMPDIR/$1/cfg" "$TMPDIR/$1/prof"
    env HOME="$TMPDIR/$1" XDG_CONFIG_HOME="$TMPDIR/$1/cfg" LYNX_PROFILE_DIR="$TMPDIR/$1/prof" GDK_SCALE=2 GDK_DPI_SCALE=0.5 \
        timeout -k 5 600 "$2" --basepictures192btest "$OUT/$1.txt" 3 > "$OUT/$1.out" 2>&1
    local rc=$?
    echo "$1 rc=$rc $(grep -a '^K pages' "$OUT/$1.txt" | cut -c1-300) | $(tail -n 1 "$OUT/$1.txt" | cut -c1-300)"
    return $rc
}
for part in quiet busy; do
    if [[ $part == busy ]]; then
        for _ in $(seq $((2 * $(nproc)))); do (while :; do :; done) & load+=($!); done
    fi
    for k in $(seq "$runs"); do
        [[ -z "${BASE_APP:-}" ]] || one "$part-base-$k" "$BASE_APP" || true
        one "$part-head-$k" "$APP" || bad=1
    done
done
exit $bad
