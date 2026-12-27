#!/usr/bin/env bash
# Round 193b2: its own check on this commit (has to pass) and on the base commit (kept as the red run); knobs dragged with a
# real mouse (#569); the effect search's keyboard under four window managers (#244); the text-fit gate; pictures in $OUT.
set -uo pipefail
one() { timeout 1800 "$1" --round193b2test "$OUT/$2.txt" "$OUT/$2"; echo "$2 exit $?"; }
one "$APP" head
# ... and once as a user runs LYNX, without the test mode's quiet paths
env -u LYNX_TEST_MODE timeout 1800 "$APP" --round193b2test "$OUT/head-plain.txt"; echo "head-plain exit $?"
[[ -z "${BASE_APP:-}" ]] || one "$BASE_APP" base
drag() { timeout 400 "$1" --round193b2wintest "$OUT/$2-drag.txt" "$OUT/$2" drag; echo "$2 drag exit $?"; }
drag "$APP" head; [[ -z "${BASE_APP:-}" ]] || drag "$BASE_APP" base
# the search's keyboard: as each window manager does it, and with the clicked window getting the focus back on release, as
# COSMIC's compositor does since December 2026
focus() { DISPLAY="$4" timeout 300 "$1" --round193b2wintest "$OUT/$2-focus-$3-$5.txt" "$OUT/$2-$3" focus "$5"; echo "$2 focus $3 $5 exit $?"; }
both() { for how in plain release; do focus "$APP" head "$1" "$2" $how; [[ -z "${BASE_APP:-}" ]] || focus "$BASE_APP" base "$1" "$2" $how; done; }
both openbox "$DISPLAY"
{ sudo apt-get update -qq; sudo apt-get install -y -qq metacity xfwm4 kwin-x11 dbus-x11 xfconf x11-utils; } > "$OUT/wm-install.log" 2>&1
n=193
under() { # <name> <command...>: that window manager on a screen of its own
    local name="$1"; shift; n=$((n + 1))
    Xvfb ":$n" -screen 0 1600x1000x24 -nolisten tcp > "$TMPDIR/xvfb$n.log" 2>&1 & local x=$!; sleep 2
    DISPLAY=":$n" dbus-run-session -- "$@" > "$OUT/wm-$name.log" 2>&1 & local w=$!; sleep 6
    DISPLAY=":$n" xprop -root _NET_SUPPORTING_WM_CHECK _NET_SUPPORTED > "$OUT/wm-$name-props.txt" 2>&1
    grep -q "window id" "$OUT/wm-$name-props.txt" && both "$name" ":$n" || echo "SKIP $name did not start"
    kill "$w" "$x" 2> /dev/null; sleep 1
}
under metacity metacity
under xfwm4 bash -c 'xfconf-query -c xfwm4 -p /general/prevent_focus_stealing -n -t bool -s true; exec xfwm4 --compositor=off'
mkdir -p "$TMPDIR/kwin"; printf '[Windows]\nFocusStealingPreventionLevel=2\n' > "$TMPDIR/kwin/kwinrc"
under kwin env XDG_CONFIG_HOME="$TMPDIR/kwin" QT_QPA_PLATFORM=xcb KWIN_COMPOSE=N kwin_x11
# the older checks of the code this round touched, then the text-fit gate as the Tests job runs it (its screen and languages:
# Japanese is drawn with another font here, the round check above measures the welcome box in all 15)
older=0
for c in round193btest round190vmtest round190vltest round191utest; do
    timeout 1200 "$APP" "--$c" "$OUT/head-$c.txt"; e=$?; [[ $e == 0 ]] || older=1
    echo "$c exit $e"
done
# (two lines of the self-test that were red with this round's first run: the sound engine's, on the base too?)
for who in head ${BASE_APP:+base}; do
    bin="$APP"; [[ $who == head ]] || bin="$BASE_APP"
    timeout 900 "$bin" --exportparitytest "$OUT/known-$who-exportparity.txt" > /dev/null 2>&1; echo "$who exportparity exit $?"
    timeout 900 "$bin" --issues192etest "$OUT/known-$who-issues192e.txt" > /dev/null 2>&1; echo "$who issues192e exit $?"
done
# the check of the window hint on a display without a window manager, as the self-test has it
xvfb-run -a timeout 600 "$APP" --round193btest "$OUT/head-bare-round193btest.txt"; e=$?; echo "round193btest, bare display, exit $e"; [[ $e == 0 ]] || older=1
# (a line that is red here and on the base as well isn't this round's: the menu window's first picture, seen red once)
for i in 1 2 3; do
    timeout 600 "$APP" --round190vmtest "$OUT/again-head-190vm-$i.txt"; echo "head 190vm again $i exit $?"
    [[ -z "${BASE_APP:-}" ]] || { timeout 600 "$BASE_APP" --round190vmtest "$OUT/again-base-190vm-$i.txt"; echo "base 190vm again $i exit $?"; }
done
gate() { xvfb-run -a -s "-screen 0 1600x900x24" timeout 1500 "$1" --textfitgate "$OUT/$2" "$3" --baseline "$PWD/tests/textfit-baseline.tsv"; }
gate "$APP" textfit "en pt-BR es fr de it ru pl tr id nl" || older=1
cat "$OUT/textfit/report.txt"
[[ -z "${BASE_APP:-}" ]] || { gate "$BASE_APP" textfit-base "en ru de"; echo "base text-fit exit $?"; }
for f in "$OUT"/*.txt; do echo "== $f"; grep -c '^ok' "$f"; grep '^FAIL' "$f" | cut -c1-900; tail -n 1 "$f" | cut -c1-300; done
bad=$older
for f in head head-plain head-drag; do [[ -s "$OUT/$f.txt" ]] && grep -q '^ok' "$OUT/$f.txt" && ! grep -q '^FAIL' "$OUT/$f.txt" || bad=1; done
for f in "$OUT"/head-focus-*.txt; do grep -q '^ok' "$f" && ! grep -q '^FAIL' "$f" || bad=1; done
exit $bad
