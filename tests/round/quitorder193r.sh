#!/usr/bin/env bash
# R6 (193r), after the merge of 197a + 192a: a quit while Help > Check this Linux system... still reads (a reader held past the quit's
# 3.5 s wait, LYNX_TEST_SYSCHECK_HANG_MS, test mode only). 192a's rule: the windows go first, then LYNX waits. Row: Alt+F4 as a user
# presses it; the main window is gone within 0.1 s, the process ends with exit 0 and leaves no session marker.
# Runs on the head and on the base (LYNX_CI_BASE = the R6 tree before the move: there the quit waited with the window on the screen).
set -u
here="$(cd "$(dirname "$0")" && pwd)"
source "$here/lib197a.sh"
install197a pipewire
bad=0
rt="$TMPDIR/xdg-runtime"; mkdir -p "$rt"; chmod 700 "$rt"
for who in base head; do
    if [[ $who == base ]]; then app="${BASE_APP:-}"; [[ -n "$app" ]] || { echo "base: no base app"; continue; }; else app="$APP"; fi
    start197a "$who-quitorder" "$app" LYNX_TEST_MODE=1 XDG_RUNTIME_DIR="$rt" LYNX_TEST_SYSCHECK_HANG_MS=20000 || { echo "$who quitorder: no main window"; [[ $who == head ]] && bad=1; continue; }
    palette197a "Check this Linux system"
    xdotool windowactivate --sync "$MAIN" 2> /dev/null; sleep 0.5
    t0=$(date +%s%N); xdotool key --clearmodifiers alt+F4
    gone=""
    for i in {1..1500}; do # (every ~10 ms, 15 s at most)
        if [[ -z "$(xdotool search --onlyvisible --pid "$PID" 2> /dev/null | head -n 1)" ]]; then gone=$(( ($(date +%s%N) - t0) / 1000000 )); break; fi
        sleep 0.005
    done
    for i in {1..60}; do kill -0 "$PID" 2> /dev/null || break; sleep 0.25; done
    ended=$(( ($(date +%s%N) - t0) / 1000000 ))
    if kill -0 "$PID" 2> /dev/null; then rc=hung; kill -9 "$PID"; wait "$PID" 2> /dev/null; else wait "$PID"; rc=$?; fi
    PID=""
    waited="$(grep -a 'the quit waited' "$OUT/$who-quitorder-app.log" | tail -n 1)"
    # (both marks: the session's folder and session-running-<pid>.txt in the settings folder, which makes the next start say
    # "did not close properly"; 192a)
    left="$(find "$HOME197A" \( -path '*/sessions/*' -o -name 'session-running-*' \) -type f 2> /dev/null | head -n 3 | paste -sd' ')"
    hangs="$(find "$HOME197A/profile" -name 'hang *.txt' -type f 2> /dev/null | head -n 3 | sed 's#.*/##' | paste -sd' ')" # (round 192a: a wait of the quit is no frozen LYNX)
    echo "$who quitorder: 'not responding' files: ${hangs:-none}"
    echo "$who quitorder: window gone after ${gone:-never} ms; exit $rc after $ended ms; ${waited:-no wait line}; session markers left: ${left:-none}"
    if [[ $who == head ]]; then
        [[ -n "$gone" ]] && ((gone <= 100)) || { echo "FAIL head quitorder: the window was not gone within 100 ms (${gone:-never})"; bad=1; }
        [[ "$rc" == 0 ]] || { echo "FAIL head quitorder: exit $rc"; bad=1; }
        [[ "$waited" == *"still reading"* ]] || { echo "FAIL head quitorder: the quit did not meet a reader still at work (the row proved nothing)"; bad=1; }
        [[ -z "$hangs" ]] || { echo "FAIL head quitorder: LYNX noted itself as not responding while it closed: $hangs"; bad=1; }
        [[ -z "$left" ]] || { echo "FAIL head quitorder: an unclean session was left: $left"; bad=1; }
    fi
done
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
