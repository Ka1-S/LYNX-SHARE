#!/usr/bin/env bash
# round 192c: an effect's window has its own size where another effect's window was (moved up or down in the slots), and keeps the size drawn by
# hand. With the mouse in the real program, under openbox. The build before it has to give both effects the other one's size.
# RESIZE_BIT: openbox obeys JUCE's missing "may be resized" (JUCE fix 731); it is set from outside for the drag
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; rc=0
sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q openbox xdotool imagemagick > "$OUT/apt.txt" 2>&1 || { tail -5 "$OUT/apt.txt"; exit 2; }
under() { # <name> <program>
    local n=$((140 + RANDOM % 800)) x wm r
    export DISPLAY=":$n"; Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; openbox > /dev/null 2>&1 & wm=$!
    sleep 3; echo "== $1"; RESIZE_BIT=1 timeout 900 python3 "$here/fxsize192c.py" "$2" "$OUT/$1" | tee "$OUT/$1.txt"; r=${PIPESTATUS[0]}
    kill "$wm" "$x" 2> /dev/null; wait 2> /dev/null
    return "$r"
}
under now "$APP" || { echo "FAIL now"; rc=1; }
if [[ -n "${BASE_APP:-}" ]]; then
    under before "$BASE_APP"; [[ $? == 1 ]] && grep -q "ANOTHER EFFECT'S SIZE" "$OUT/before.txt" || { echo "FAIL the build before does not mix the sizes up: nothing proven"; rc=1; }
fi
exit $rc
