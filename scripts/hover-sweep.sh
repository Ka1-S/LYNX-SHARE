#!/usr/bin/env bash
# The X11 hover-dwell sweep (round 190xq; QUALITY-SCORECARD gap 1, NOTES-SWEEP A7 / C11: 0.1.33 crashed when the pointer
# rested on a control until its hint bubble came up and then moved onto the bubble; no gate rested the pointer anywhere).
#
#   scripts/hover-sweep.sh <LYNX> <run folder, outside $HOME and /mnt> <X display with a window manager, e.g. :97>
#
# tools/ui_monkey.py --hover-sweep inside the monkey's sandbox (scripts/ui-monkey.sh): the real X pointer rests DWELL seconds
# (default 1.6) on every control with a component ID, in the three layouts and with each main panel shown, and on any
# bubble / tooltip window that came up. Pass: no crash, no API answer slower than 2 s after a point, no hang-watch sample
# (LYNX's own UI-stall files). The run's points are in <run>/actions.jsonl: `ui_monkey.py --replay` repeats them.
# env: APP_LD_LIBRARY_PATH, XDOTOOL, DWELL, MINUTES (a safety limit, default 60), PROJECT (a project to open first)
set -u
here="$(cd "$(dirname "$0")/.." && pwd)"
app="$1"; out="$2"; display="$3"
xdo=(); [ -n "${XDOTOOL:-}" ] && xdo=(--xdotool "$XDOTOOL")
project=(); [ -n "${PROJECT:-}" ] && project=(--project "$PROJECT")
timeout -k 10 $(( ${MINUTES:-60} * 60 + 600 )) nice -n 10 "$here/scripts/ui-monkey.sh" "$out" --app "$app" --display "$display" "${xdo[@]}" \
    "${project[@]}" --hover-sweep --dwell "${DWELL:-1.6}" --minutes "${MINUTES:-60}" --layout pattern > "$out.log" 2>&1
rc=$?
summary=$(python3 -c '
import json, sys
r = json.load(open(sys.argv[1] + "/result.json")); h = json.load(open(sys.argv[1] + "/hover.json"))
bad = r.get("sanitizer_reports") or r.get("ui_stalls")
print("%d points, %d brought a window, %d slow answers, status %s%s"
      % (len(h["points"]), h.get("windows", 0), len(h["stalls"]), r.get("status"), " +reports" if bad else ""))
sys.exit(0 if r.get("status") == "timeout" and not bad and not h["stalls"] else 1)' "$out" 2>&1)
ok=$?
echo "hover sweep: $summary"
[ $rc = 0 ] && [ $ok = 0 ] && echo "hover sweep: passed" || { echo "hover sweep: FAILED (see $out.log, $out/hover.json)"; exit 1; }
