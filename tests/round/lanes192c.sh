#!/usr/bin/env bash
# round 192c (Discussion 534): the Playlist's automation clips in the Piano roll's lane (src/Lanes192cCheck.inc), with pictures at 100 % and
# 150 %; then --uiperf: the Piano roll while playing, before (BASE_APP) and after with the lane closed, and with it open
set -uo pipefail
timeout 300 "$APP" --lanes192ctest "$OUT/lanes.txt" "$OUT/shot" > /dev/null 2>&1; rc=$?
echo "--- lanes192c (exit $rc)"; cat "$OUT/lanes.txt"
# (the same check in the build it is compared with, only told: the build may be from before the check, or before a repair)
if [[ -n "${BASE_APP:-}" ]]; then
    timeout 300 "$BASE_APP" --lanes192ctest "$OUT/lanes-before.txt" > /dev/null 2>&1; code=$?
    echo "--- before (exit $code)"; grep -v "^ok" "$OUT/lanes-before.txt" 2> /dev/null
fi
python3 - "$OUT/lanes.lynx" <<'PY'
import json, sys
uid = lambda i: "%016x" % (0x10000000000 + i)
bar = 3840
notes = [[s * 240, 0, 0, 55 + s % 12, 0.78] for s in range(0, 64)]
points = [[i * 480, (i * 37 % 100) / 100.0, 0.3] for i in range(0, 33)]
json.dump({"format": "lynx-project", "version": 1, "bpm": 130.0, "beatsPerBar": 4, "mode": "song", "currentPattern": 0,
           "channels": [{"instrument": "kick", "mixer": 0, "muted": False, "name": "Kick", "pan": 0.0, "uid": uid(1), "volume": 0.6}],
           "automations": [{"name": "Kick volume", "target": ["channelVolume", 0, 0, 0], "points": points, "uid": uid(30)}],
           "playlist": [[0, 0, 0, 4 * bar, 0, 0, 0], [0, 1, 0, 4 * bar, 0, 2, 0]],
           "patterns": [{"name": "", "notes": notes, "uid": uid(20)}]}, open(sys.argv[1], "w"))
PY
for i in 1 2 3; do
    for which in before after; do
        app=$APP; [[ $which == before ]] && app=${BASE_APP:-}; [[ -n "$app" ]] || continue
        LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$TMPDIR/l-$which-$i" LYNX_UIPERF_STANDIN=1 LYNX_UIPERF_ONLY="piano roll maximised, pattern playing|roll lane:" \
            timeout 300 "$app" --uiperf "$OUT/lanes.lynx" "$OUT/perf-$which-$i.txt" > /dev/null 2>&1; code=$?
        echo "== run $i, $which (exit $code)"; cat "$OUT/perf-$which-$i.txt" || rc=1
    done
done
exit $rc
