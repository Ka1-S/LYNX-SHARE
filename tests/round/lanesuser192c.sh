#!/usr/bin/env bash
# round 192c: the Piano roll's automation clip lane used as a user does (lanesuser192c.py: real program, window manager, mouse and keys, and
# the level of every note in the render). The build before the repair has to be red where the repair is, and in nothing else
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
sudo apt-get install -y -q openbox xdotool imagemagick > /dev/null || exit 2
export DISPLAY=:134; rc=0
Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
# (openbox keeps Alt + a mouse button for moving windows, so no program gets it; these bindings are left out: the Alt+click is LYNX's here,
# and a last pass has openbox as it comes: a point goes with its right-click menu there)
sleep 2; python3 -c 'import re, sys; print(re.sub(r"<mousebind button=\"A-(Left|Right|Middle)\".*?</mousebind>", "", open("/etc/xdg/openbox/rc.xml").read(), flags=re.S))' > "$OUT/openbox.xml"
openbox --config-file "$OUT/openbox.xml" > /dev/null 2>&1 & wm=$!
sleep 2
python3 "$here/lanesuser192c.py" "$APP" "$OUT/now" | tee "$OUT/now.txt"; [[ "${PIPESTATUS[0]}" == 0 ]] || rc=1
if [[ -n "${BASE_APP:-}" ]]; then
    python3 "$here/lanesuser192c.py" "$BASE_APP" "$OUT/before" > "$OUT/before.txt"; sed 's/^/before: /' "$OUT/before.txt"
    for l in 'FAIL a press far below on the same beat moves that point' 'FAIL a press where the other automation decides changes neither' 'ok   as opened: each beat sounds as drawn' 'ok   a press and a drag on the second beat: one point there' 'ok   Ctrl+Z takes the last change back' 'ok   Alt+click takes the point away'; do
        grep -qF "$l" "$OUT/before.txt" || { echo "FAIL the build before the repair does not say: $l"; rc=1; }
    done
fi
kill "$wm"; sleep 1; openbox > /dev/null 2>&1 & wm=$!
sleep 2; echo "== openbox keeps Alt + the mouse"
ALT_TAKEN=1 python3 "$here/lanesuser192c.py" "$APP" "$OUT/taken" | tee "$OUT/taken.txt"; [[ "${PIPESTATUS[0]}" == 0 ]] || rc=1
kill "$wm" "$x" 2> /dev/null
exit $rc
