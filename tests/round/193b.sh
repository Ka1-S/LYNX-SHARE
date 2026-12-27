#!/usr/bin/env bash
# Round 193b: its own check on this commit (has to pass) and on the base commit (kept as the red run), and the script form's
# check (round 190zp-a, whose title went into the window's title bar); pictures in $OUT.
set -uo pipefail
one() { timeout 1500 "$1" --round193btest "$OUT/$2.txt" "$OUT/$2"; echo "$2 exit $?"; }
one "$APP" head
# ... and once as a user runs LYNX, without the test mode's quiet paths
env -u LYNX_TEST_MODE timeout 1500 "$APP" --round193btest "$OUT/head-plain.txt"; echo "head-plain exit $?"
timeout 1200 "$APP" --round190zpatest "$OUT/head-190zpa.txt"; echo "190zpa exit $?"
# the older checks of the code this round touched: the cables, the header icons on light tracks, the scrolling dialogs, the
# dialogs' keyboard ring; then the text-fit gate as the Tests job runs it (on the baseline's screen)
older=0
for c in round191mtest batch292test190sw round190vmtest round190vltest round190wmtest; do
    timeout 1200 "$APP" "--$c" "$OUT/head-$c.txt" || older=1
    echo "$c exit $older"
done
xvfb-run -a -s "-screen 0 1600x900x24" timeout 1500 "$APP" --textfitgate "$OUT/textfit" "en pt-BR es fr de it ru pl tr id nl" --baseline "$PWD/tests/textfit-baseline.tsv" || older=1
cat "$OUT/textfit/report.txt"
[[ -z "${BASE_APP:-}" ]] || one "$BASE_APP" base
# issue #562 with real title bars: under this screen's openbox (it does as LYNX asks), and under fvwm3 told to put its frame on
# every window whatever it asked for
frames() { DISPLAY="$4" timeout 300 "$1" --round193bframetest "$OUT/$2-frame-$3.txt" "$OUT/$2-$3" "$3"; echo "$2 frame $3 exit $?"; }
frames "$APP" head plain "$DISPLAY"; [[ -z "${BASE_APP:-}" ]] || frames "$BASE_APP" base plain "$DISPLAY"
command -v fvwm3 > /dev/null || { sudo apt-get update -qq; sudo apt-get install -y -qq fvwm3; } > "$OUT/fvwm3-install.log" 2>&1
printf 'Style * NoDecorHint, NoFuncHint, NoOLDecor, Title, Handles, BorderWidth 4\nStyle * MinOverlapPlacement, ClickToFocus\n' > "$TMPDIR/force.fvwm"
Xvfb :193 -screen 0 1600x1000x24 -nolisten tcp > "$TMPDIR/xvfb193.log" 2>&1 & x=$!; sleep 2
DISPLAY=:193 fvwm3 -f "$TMPDIR/force.fvwm" > "$OUT/fvwm3.log" 2>&1 & w=$!; sleep 2
kill -0 "$w" || echo "fvwm3 does not run"
frames "$APP" head forced :193; [[ -z "${BASE_APP:-}" ]] || frames "$BASE_APP" base forced :193
kill "$w" "$x" 2> /dev/null
for f in "$OUT"/*.txt; do echo "== $f"; grep -c '^ok' "$f"; grep '^FAIL' "$f"; tail -n 1 "$f"; done
bad=$older
for f in head head-plain head-frame-plain head-frame-forced; do [[ -s "$OUT/$f.txt" ]] && grep -q '^ok' "$OUT/$f.txt" && ! grep -q '^FAIL' "$OUT/$f.txt" || bad=1; done
grep -q '^FAIL' "$OUT/head-190zpa.txt" && bad=1
exit $bad
