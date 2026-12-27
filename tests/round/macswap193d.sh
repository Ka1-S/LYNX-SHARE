#!/usr/bin/env bash
# Round 193d (issue #441): LYNX as the macOS version (LYNX_UPDATE_FLAVOUR) after an in-place update that went wrong.
# - What the swap script left in its result file is told at the next start (test-mode.log), the file is gone, and the start
#   after that says nothing. "not-swapped": the box has a button to the release page. Without a result file, nothing.
# - "LYNX.app.update" beside the app, left by 0.1.35 and 0.1.35.1: gone at the start when it is a LYNX bundle not newer than
#   the running one and no switch is pending; anything else stays.
# A base build does none of it. Pictures: <name>/start1.png.
set -uo pipefail
rc=0; here="$(cd "$(dirname "$0")/../.." && pwd)"
bad() { echo "FAIL $*"; rc=1; }
shot() { if command -v import > /dev/null; then import -window root "$1"; else ffmpeg -loglevel error -y -f x11grab -video_size "${SHOT_SIZE:-2560x1440}" -i "$DISPLAY" -frames:v 1 "$1" < /dev/null; fi; }
begin() { # <folder> <app> <start> [arguments]: $pid runs; $P is its settings folder
    local dir="$1" app="$2" n="$3"; shift 3
    P="$dir/profile/LYNX"; mkdir -p "$P" "$dir/home"; rm -f "$P/test-mode.log"
    HOME="$dir/home" LYNX_PROFILE_DIR="$dir/profile" LYNX_TEST_MODE=1 LYNX_UPDATE_FLAVOUR=macos LYNX_UPDATE_VERSION="${AS:-0.1.36}" "$app" "$@" > "$dir/app$n.log" 2>&1 & pid=$!
}
finish() { local i; kill "$pid"; for i in $(seq 20); do kill -0 "$pid" 2>/dev/null || break; sleep 0.5; done; kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null; }
one() { # <name> <app> <the result file's text, "" = no file> <what the message has to hold, "" = no message>
    local dir="$OUT/$1" app="$2" i start said; mkdir -p "$dir/profile/LYNX"
    [[ -n "$3" ]] && printf '%s\n' "$3" > "$dir/profile/LYNX/update-swap-result.txt"
    for start in 1 2; do
        begin "$dir" "$app" "$start" --demo
        for i in $(seq 60); do sleep 1; grep -q 'update: Update:' "$P/test-mode.log" 2>/dev/null && break; [[ -z "$4" || $start == 2 ]] && (( i >= 25 )) && break; done
        sleep 2; shot "$dir/start$start.png"
        kill -0 "$pid" 2>/dev/null || bad "$1: LYNX is not running at start $start"
        said="$(grep -oE 'update: Update:.*' "$P/test-mode.log" 2>/dev/null)"
        echo "$1, start $start: ${said:-(no message)}"
        if [[ $start == 1 && -n "$4" ]]; then
            [[ "$said" == *"$4"* ]] || bad "$1: the message is missing"
            if [[ "$3" == not-swapped* ]]; then # its button (the test mode writes the address down instead of opening it)
                HOME="$dir/home" LYNX_PROFILE_DIR="$dir/profile" PYTHONPATH="$here/examples" python3 - <<'PY'
import time, remote_control as rc
for k in range(20):
    try:
        print("  the button:", rc.Client(rc.default_discovery()).call("ui.click", {"target": "text:Open the release page"})); break
    except Exception as e:
        last = e; time.sleep(1)
else: print("  the button:", repr(last))
PY
                sleep 2; grep -q 'update: open https://github.com/Ka1-S/LYNX-SHARE/releases' "$P/test-mode.log" || bad "$1: the button does not lead to the releases"
            fi
        else
            [[ -z "$said" ]] || bad "$1: a message at start $start"
        fi
        finish
        [[ -f "$P/update-swap-result.txt" ]] && bad "$1: the result file is still there"
    done
}
left() { # <name> <app> <identifier> <version> <pending note 0/1> <gone | stays>
    local dir="$OUT/left-$1" i; mkdir -p "$dir/profile/LYNX" "$dir/a b/LYNX.app/Contents/MacOS" "$dir/a b/LYNX.app.update/Contents/MacOS" "$dir/a b/LYNX.app.old"
    cp "$2" "$dir/a b/LYNX.app/Contents/MacOS/LYNX"
    printf '<plist version="1.0">\n<dict>\n\t<key>CFBundleIdentifier</key>\n\t<string>%s</string>\n\t<key>CFBundleShortVersionString</key>\n\t<string>%s</string>\n</dict>\n</plist>\n' "$3" "$4" > "$dir/a b/LYNX.app.update/Contents/Info.plist"
    echo x > "$dir/a b/LYNX.app.update/Contents/MacOS/LYNX"
    [[ $5 == 1 ]] && printf 'version=%s\nfrom=0.1.36\nrollback=1\n' "$4" > "$dir/profile/LYNX/appimage-update.txt"
    begin "$dir" "$dir/a b/LYNX.app/Contents/MacOS/LYNX" 1
    for i in $(seq 30); do sleep 1; [[ $6 == gone && ! -e "$dir/a b/LYNX.app.update" ]] && break; done
    kill -0 "$pid" 2>/dev/null || bad "left-$1: LYNX is not running"
    finish
    local is=stays; [[ -e "$dir/a b/LYNX.app.update" ]] || is=gone
    echo "left-$1: $is"; [[ $is == "$6" ]] || bad "left-$1: it should be: $6"
    [[ -d "$dir/a b/LYNX.app.old" && -f "$dir/a b/LYNX.app/Contents/MacOS/LYNX" ]] || bad "left-$1: something else went too"
    rm -f "$dir/a b/LYNX.app/Contents/MacOS/LYNX"
}
# the script as LYNX itself writes it to the disk: no carriage return in it (0.1.35's had one at every line end)
mkdir -p "$OUT/written/home"
HOME="$OUT/written/home" LYNX_PROFILE_DIR="$OUT/written/profile" timeout 120 "$APP" --macswap193dtest "$OUT/written/report.txt" > "$OUT/written/app.log" 2>&1
cat "$OUT/written/report.txt"; tr -d '\r' < "$OUT/written/report.txt" | grep -qx 'macswap193d=OK' || bad "the script LYNX writes"
one notswapped "$APP" "not-swapped the installed app could not be moved" "The update could not be installed (the installed app could not be moved). This version of LYNX SHARE is still installed"
one notbegun "$APP" "not-swapped the update did not begin after LYNX closed" "The update could not be installed (the update did not begin after LYNX closed)"
one notstarted "$APP" "not-started LYNX did not start" "is installed, but it did not open again by itself after the update"
one nothing "$APP" "" ""
one nonsense "$APP" "something else" ""
left older "$APP" com.ka1-s.lynx 0.1.35.1 0 gone
left same "$APP" com.ka1-s.lynx 0.1.36 0 gone
left newer "$APP" com.ka1-s.lynx 0.1.37 0 stays
left another "$APP" com.other.app 0.1.35 0 stays
left pending "$APP" com.ka1-s.lynx 0.1.35 1 stays
if [[ -n "${BASE_APP:-}" ]]; then # red without the change
    was=$rc
    rc=0; one base "$BASE_APP" "not-started LYNX did not start" "did not open again by itself"; a=$rc
    rc=0; left base "$BASE_APP" com.ka1-s.lynx 0.1.35.1 0 gone; b=$rc
    rc=$was; if [[ $a == 0 || $b == 0 ]]; then bad "the base passes too"; else echo "the base is red, as it should be"; fi
fi
[[ $rc == 0 ]] && echo "macswap193d: OK"; exit $rc
