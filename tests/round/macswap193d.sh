#!/usr/bin/env bash
# Round 193d (issue #441): what the Mac's swap script could not do is told at the next start. LYNX as the macOS version
# (LYNX_UPDATE_FLAVOUR) finds the script's result file: the message is there (test-mode.log), the file is gone, and the start
# after that says nothing. Without a result file, nothing. A base build does none of it.
set -uo pipefail
rc=0
one() { # <name> <app> <the result file's text, "" = no file> <what the message has to hold, "" = no message>
    local dir="$OUT/$1" app="$2" pid i; mkdir -p "$dir/profile" "$dir/home"
    [[ -n "$3" ]] && printf '%s\n' "$3" > "$dir/profile/update-swap-result.txt"
    for start in 1 2; do
        rm -f "$dir/profile/test-mode.log"
        HOME="$dir/home" LYNX_PROFILE_DIR="$dir/profile" LYNX_TEST_MODE=1 LYNX_UPDATE_FLAVOUR=macos "$app" > "$dir/app$start.log" 2>&1 & pid=$!
        for i in $(seq 60); do sleep 1; grep -q 'update: Update:' "$dir/profile/test-mode.log" 2>/dev/null && break; [[ -z "$4" || $start == 2 ]] && (( i >= 25 )) && break; done
        sleep 2; ffmpeg -loglevel error -y -f x11grab -video_size 2560x1440 -i "$DISPLAY" -frames:v 1 "$dir/start$start.png" < /dev/null || import -window root "$dir/start$start.png"
        kill -0 "$pid" 2>/dev/null || { echo "FAIL $1: LYNX is not running at start $start"; rc=1; }
        kill "$pid"; for i in $(seq 20); do kill -0 "$pid" 2>/dev/null || break; sleep 0.5; done; kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
        said="$(grep -oE 'update: Update:.*' "$dir/profile/test-mode.log" 2>/dev/null)"
        echo "$1, start $start: ${said:-(no message)}"
        if [[ $start == 1 && -n "$4" ]]; then
            [[ "$said" == *"$4"* ]] || { echo "FAIL $1: the message is missing"; rc=1; }
        else
            [[ -z "$said" ]] || { echo "FAIL $1: a message at start $start"; rc=1; }
        fi
        [[ -f "$dir/profile/update-swap-result.txt" ]] && { echo "FAIL $1: the result file is still there"; rc=1; }
    done
}
one notswapped "$APP" "not-swapped the installed app could not be moved" "The update could not be installed (the installed app could not be moved). This version of LYNX SHARE is still installed"
one notstarted "$APP" "not-started LYNX did not start" "is installed, but it did not open again by itself after the update"
one nothing "$APP" "" ""
one nonsense "$APP" "something else" ""
if [[ -n "${BASE_APP:-}" ]]; then # red without the change
    was=$rc; rc=0; one base "$BASE_APP" "not-started LYNX did not start" "did not open again by itself"
    if [[ $rc == 0 ]]; then echo "FAIL the base passes too"; rc=1; else echo "the base is red, as it should be"; rc=$was; fi
fi
[[ $rc == 0 ]] && echo "macswap193d: OK"; exit $rc
