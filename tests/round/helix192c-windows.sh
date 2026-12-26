#!/usr/bin/env bash
# round 192c: every instrument's channel window, docked and placed
set -uo pipefail
rc=0
for d in 1 0; do
    LYNX_DOCKED_PLUGINS=$d timeout 1500 "$APP" --round192cwindowstest "$OUT/windows-$d.txt"; r=$?
    echo "docked=$d exit $r"; head -c 9000 "$OUT/windows-$d.txt"
    [[ $r == 0 ]] || rc=1
done
exit $rc
