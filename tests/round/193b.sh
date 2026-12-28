#!/usr/bin/env bash
# Round 193b: its own check on this commit (has to pass) and on the base commit (kept as the red run), and the script form's
# check (round 190zp-a, whose title went into the window's title bar); pictures in $OUT.
set -uo pipefail
# a check of this commit counts as green only with exit code 0 and a whole report: ok lines, no FAIL line, "=OK" at its end
bad=0
judge() { # <name> <exit code> <report>
    local why=""
    [[ "$2" == 0 ]] || why=" (its exit code)"
    if [[ ! -s "$3" ]]; then why+=" (no report)"
    else
        grep -q '^ok' "$3" || why+=" (no ok line)"; ! grep -q '^FAIL' "$3" || why+=" (a FAIL line)"
        tail -n 1 "$3" | grep -q '=OK$' || why+=" (its report does not end with OK)"
    fi
    echo "$1 exit $2${why:+: RED$why}"; [[ -z "$why" ]] || bad=1
}
timeout 1500 "$APP" --round193btest "$OUT/head.txt" "$OUT/head"; judge head $? "$OUT/head.txt"
# ... and once as a user runs LYNX, without the test mode's quiet paths
env -u LYNX_TEST_MODE timeout 1500 "$APP" --round193btest "$OUT/head-plain.txt"; judge head-plain $? "$OUT/head-plain.txt"
timeout 1200 "$APP" --round190zpatest "$OUT/head-190zpa.txt"; judge 190zpa $? "$OUT/head-190zpa.txt"
# the older checks of the code this round touched: the cables, the header icons on light tracks, the scrolling dialogs, the
# dialogs' keyboard ring; then the text-fit gate as the Tests job runs it (on the baseline's screen)
for c in round191mtest batch292test190sw round190vmtest round190vltest round190wmtest; do
    timeout 1200 "$APP" "--$c" "$OUT/head-$c.txt"; judge "$c" $? "$OUT/head-$c.txt"
done
xvfb-run -a -s "-screen 0 1600x900x24" timeout 1500 "$APP" --textfitgate "$OUT/textfit" "en pt-BR es fr de it ru pl tr id nl" --baseline "$PWD/tests/textfit-baseline.tsv"; e=$?
echo "text-fit gate exit $e"; [[ "$e" == 0 && -s "$OUT/textfit/report.txt" ]] || { echo "text-fit gate: RED"; bad=1; }
cat "$OUT/textfit/report.txt"
[[ -z "${BASE_APP:-}" ]] || { timeout 1500 "$BASE_APP" --round193btest "$OUT/base.txt" "$OUT/base"; echo "base exit $?"; }
# issue #562 with real title bars: under this screen's openbox (it does as LYNX asks), and under fvwm3 told to put its frame on
# every window whatever it asked for
frames() { DISPLAY="$4" timeout 300 "$1" --round193bframetest "$OUT/$2-frame-$3.txt" "$OUT/$2-$3" "$3"; local e=$?; if [[ "$2" == head ]]; then judge "head frame $3" $e "$OUT/head-frame-$3.txt"; else echo "$2 frame $3 exit $e"; fi; }
frames "$APP" head plain "$DISPLAY"; [[ -z "${BASE_APP:-}" ]] || frames "$BASE_APP" base plain "$DISPLAY"
command -v fvwm3 > /dev/null || { sudo apt-get update -qq; sudo apt-get install -y -qq fvwm3; } > "$OUT/fvwm3-install.log" 2>&1
printf 'Style * NoDecorHint, NoFuncHint, NoOLDecor, Title, Handles, BorderWidth 4\nStyle * MinOverlapPlacement, ClickToFocus\n' > "$TMPDIR/force.fvwm"
Xvfb :193 -screen 0 1600x1000x24 -nolisten tcp > "$TMPDIR/xvfb193.log" 2>&1 & x=$!; sleep 2
DISPLAY=:193 fvwm3 -f "$TMPDIR/force.fvwm" > "$OUT/fvwm3.log" 2>&1 & w=$!; sleep 2
kill -0 "$w" || echo "fvwm3 does not run"
frames "$APP" head forced :193; [[ -z "${BASE_APP:-}" ]] || frames "$BASE_APP" base forced :193
kill "$w" "$x" 2> /dev/null
for f in "$OUT"/*.txt; do echo "== $f"; grep -c '^ok' "$f"; grep '^FAIL' "$f"; tail -n 1 "$f"; done
exit $bad
