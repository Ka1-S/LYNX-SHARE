#!/usr/bin/env bash
# round 192c: an effect's window has its own size where another effect's window was (moved up or down in the slots), and keeps the size drawn by
# hand. With the mouse in the real program, under openbox. The build before it has to give both effects the other one's size.
# RESIZE_BIT: openbox obeys JUCE's missing "may be resized" (JUCE fix 731); it is set from outside for the drag
set -uo pipefail
[[ -n "${BASE_APP:-}" ]] || { echo "fxsize192c: no base build (BASE_APP): nothing is proven"; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"; rc=0
sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q python3-pil openbox xdotool imagemagick > "$OUT/apt.txt" 2>&1 || { tail -5 "$OUT/apt.txt"; exit 2; }
under() { # <name> <program>
    local n=$((140 + RANDOM % 800)) x wm r
    export DISPLAY=":$n"; Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; openbox > /dev/null 2>&1 & wm=$!
    sleep 3; echo "== $1"; RESIZE_BIT=1 timeout 900 python3 "$here/fxsize192c.py" "$2" "$OUT/$1" | tee "$OUT/$1.txt"; r=${PIPESTATUS[0]}
    kill "$wm" "$x" 2> /dev/null; wait 2> /dev/null
    return "$r"
}
if [[ -n "${BASE_APP:-}" ]]; then # a project of 0.1.35.1 with a remembered size, and Edison: every size as in the build before
    for v in "now-old $APP" "before-old $BASE_APP"; do OLD=1 under ${v% *} "${v#* }" || { echo "FAIL ${v% *}"; rc=1; }; done
    [[ "$(grep -c "^old: " "$OUT/now-old.txt")" == 6 ]] || { echo "FAIL not every old row ran"; rc=1; }
    diff <(grep "^old: " "$OUT/now-old.txt") <(grep "^old: " "$OUT/before-old.txt") || { echo "FAIL a size differs from the build before"; rc=1; }
fi
SWITCH=1 under now "$APP" || { echo "FAIL now"; rc=1; }
if [[ -n "${BASE_APP:-}" ]]; then
    under before "$BASE_APP"; [[ $? == 1 ]] && grep -q "ANOTHER EFFECT'S SIZE" "$OUT/before.txt" || { echo "FAIL the build before does not mix the sizes up: nothing proven"; rc=1; }
fi
exit $rc
