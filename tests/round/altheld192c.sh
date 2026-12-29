#!/usr/bin/env bash
# round 192c, JUCE fix 745: no modifier key stays pressed in LYNX when it was let go in another window (altheld192c.py: real program, window
# manager, real keys). 0.1.35.1 has to be red after Alt+F4 and Alt+Tab, and green with the keys that are really held
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
sudo apt-get install -y -q openbox xdotool imagemagick > /dev/null || exit 2
[[ -n "${BASE_APP:-}" ]] || { echo "FAIL no build to compare with (LYNX_CI_BASE): nothing proven"; exit 2; }
export DISPLAY=:134; rc=0
Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
sleep 2; openbox > /dev/null 2>&1 & wm=$!
sleep 2; echo "== now"
python3 "$here/altheld192c.py" "$APP" "$OUT/now" | tee "$OUT/now.txt"; [[ "${PIPESTATUS[0]}" == 0 ]] || rc=1
echo "== before"
python3 "$here/altheld192c.py" "$BASE_APP" "$OUT/before" > "$OUT/before.txt"; sed 's/^/before: /' "$OUT/before.txt"
for l in "ok   from the start: F10 opens Settings" "FAIL Settings closed with a quick Alt+F4: F10 opens Settings again" "FAIL Alt+Tab to another program and back: F10 opens Settings" \
         "ok   Ctrl+O opens File > Open" "ok   Alt+F7 with Alt held opens the Touch keyboard" \
         "ok   Num Lock on: Ctrl+O, and digits typed on the keypad open that project"; do
    grep -qF "$l" "$OUT/before.txt" || { echo "FAIL the build before does not say: $l"; rc=1; }
done
kill "$wm" "$x" 2> /dev/null
exit $rc
