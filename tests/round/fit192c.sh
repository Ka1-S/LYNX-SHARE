#!/usr/bin/env bash
# round 192c: a window made smaller to fit the screen has its page's proportion (src/Round192cFitCheck.inc: each case red with
# the law before the repair, green with it), on seven screens with a window manager, and twice with docking on (off on Linux by
# default): docked and undocked in turn, once on a small screen with a taskbar. Pictures of the windows before and after
set -uo pipefail
rc=0; n=0
for screen in "1920x1080 100 desktop" "1920x1080 150 notebook" "1280x720 100 small" "900x1400 100 narrow" "1920x1080 100 docked" "1366x768 100 taskbar" "1024x768 150 tiny"; do
    read -r size scale name <<< "$screen"; n=$((n + 1)); d=":$((110 + n))"
    Xvfb "$d" -screen 0 "${size}x24" -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; DISPLAY="$d" openbox > /dev/null 2>&1 & wm=$!
    sleep 2
    DISPLAY="$d" LYNX_UI_SCALE=$scale LYNX_DOCKED_PLUGINS=$([[ $name == docked || $name == taskbar ]] && echo 1 || echo 0) LYNX_FIT_TASKBAR=$([[ $name == taskbar ]] && echo 40 || echo 0) LYNX_PROFILE_DIR="$TMPDIR/fit-$name" timeout 900 "$APP" --round192cfittest "$OUT/fit-$name.txt" "$OUT/$name" > /dev/null 2>&1; code=$?
    echo "--- $name: $size at $scale % (exit $code)"; cat "$OUT/fit-$name.txt"; [[ "$code" == 0 ]] || rc=1
    [[ $name != taskbar ]] || grep -q "^ok   the taskbar was there until the end" "$OUT/fit-$name.txt" || { echo "FAIL no taskbar in this run"; rc=1; }
    [[ $name != docked && $name != taskbar ]] || grep -q "^ok   docked and undocked six times" "$OUT/fit-$name.txt" || { echo "FAIL the docking part did not run"; rc=1; }
    [[ $name != desktop ]] || grep -q "^ok   two screens" "$OUT/fit-$name.txt" || { echo "FAIL two screens did not run"; rc=1; }
    kill "$wm" "$x" 2> /dev/null; wait "$wm" "$x" 2> /dev/null
done
exit $rc
