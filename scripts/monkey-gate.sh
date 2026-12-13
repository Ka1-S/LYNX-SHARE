#!/usr/bin/env bash
# The Clip-launch monkey gate (round 190xd, audit W6 gap 3 / W3: the 0.1.34 window-order recursion and the layout-switch
# crash were found by the UI monkey within a minute, never by a gate): round 190wq's crashing runs again, on any build.
#
#   scripts/monkey-gate.sh <LYNX> <run folder, outside $HOME and /mnt> <X display with a window manager, e.g. :97>
#
#   1. the minimal repros (tests/monkey/cliplaunch-*.jsonl, 190wq/monkey/min-repro): Pattern → Clip-launch → Simple →
#      Clip-launch with Space, on an empty project, on Patience (PATIENCE=<.als>) and on Thief (THIEF=<.flp>);
#   2. the seeds that died on 0.1.34: Clip-launch 3211-3214 (`--skip layout`, 190wq: every one hit the window-order
#      recursion within 12-55 s) and 3201-3204 (layout switches allowed), MINUTES (default 3) each.
# Pass: every run ends by its timer or the end of its replay, with no crash report, sanitizer report or hang (a clean
# quit right after an F4 / Alt+F4 key, File > Exit, counts as a pass; the monkey no longer sends F4, round 190yn).
# env: PATIENCE, THIEF (projects; their runs are skipped without them), MINUTES, APP_LD_LIBRARY_PATH, XDOTOOL
set -u
here="$(cd "$(dirname "$0")/.." && pwd)"
app="$1"; out="$2"; display="$3"; minutes="${MINUTES:-3}"
mkdir -p "$out"; summary="$out/summary.txt"; : > "$summary"
xdo=(); [ -n "${XDOTOOL:-}" ] && xdo=(--xdotool "$XDOTOOL")
fail=0
run() { # <name> <ui_monkey arguments...>
    local name="$1"; shift
    timeout -k 10 $(( minutes * 60 + 600 )) nice -n 10 "$here/scripts/ui-monkey.sh" "$out/$name" --app "$app" --display "$display" "${xdo[@]}" "$@" \
        > "$out/$name.log" 2>&1
    local status
    status=$(python3 -c 'import json,sys; r=json.load(open(sys.argv[1])); bad=r.get("sanitizer_reports") or r.get("ui_stalls"); print(r.get("status","?") + (" +reports" if bad else ""))' \
             "$out/$name/result.json" 2> /dev/null || echo "no result")
    echo "$name: $status" | tee -a "$summary"
    # (round 190yn: "quit-f4" = a clean quit (exit 0) right after an F4 / Alt+F4 key, File > Exit since #378: no finding)
    [ "$status" = timeout ] || [ "$status" = quit-f4 ] || fail=1
}
for r in empty empty-pcsc; do run "replay-$r" --layout pattern --replay "$here/tests/monkey/cliplaunch-$r.jsonl"; done
if [ -n "${PATIENCE:-}" ]; then run replay-patience --layout pattern --project "$PATIENCE" --replay "$here/tests/monkey/cliplaunch-patience.jsonl"; fi
if [ -n "${THIEF:-}" ]; then
    for r in thief-p2c thief-p2s2c thief-pcsc; do run "replay-$r" --layout pattern --project "$THIEF" --replay "$here/tests/monkey/cliplaunch-$r.jsonl"; done
fi
project=(); [ -n "${PATIENCE:-}" ] && project=(--project "$PATIENCE")
for s in 3211 3212 3213 3214; do run "cliplaunch-s$s-skip" --layout clipLaunch --seed $s --minutes "$minutes" --skip layout "${project[@]}"; done
for s in 3201 3202 3203 3204; do run "cliplaunch-s$s" --layout clipLaunch --seed $s --minutes "$minutes" "${project[@]}"; done
[ $fail = 0 ] && echo "monkey gate: passed" | tee -a "$summary" || echo "monkey gate: FAILED" | tee -a "$summary"
[ $fail = 0 ]
