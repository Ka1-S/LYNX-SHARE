#!/usr/bin/env bash
# round 192c: every effect's window at its own size, where another effect had its window before, at 100 % and 150 %. The base is a build whose
# gate opens each effect in a fresh slot ("# own" lines): no effect's size may differ from it, and where the machine counts instructions the
# cost at that size is compared
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
Xvfb :122 -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
sleep 2; DISPLAY=:122 openbox > /dev/null 2>&1 & wm=$!
sleep 2; DISPLAY=:122 xdotool mousemove 1919 1079
DISPLAY=:122 SCALES="${SCALES:-100 150}" RUNS=2 "$here/scripts/window-gate.sh" "$APP" "$BASE_APP" "$OUT/gate" > "$OUT/gate.log" 2>&1; rc=$?
kill "$wm" "$x" 2> /dev/null
grep -v '^| ' "$OUT/gate.log"
for md in "$OUT"/gate/window-gate-*.md; do
    grep -E "^- (FAIL|LOOK) effect .*(size |missing|opens nothing|alone in a fresh)" "$md" | grep -vE "^- LOOK effect .*, expected: " && rc=1 # (a change with its line and reason is none)
    grep -qE "effects at their own size ([1-9][0-9]*) of \1$" "$md" || { echo "FAIL $(basename "$md"): not every effect at its own size"; rc=1; }
done
exit $rc
