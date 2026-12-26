#!/usr/bin/env bash
# round 192c: every instrument's window, then Braid's page with its pictures
LYNX_DOCKED_PLUGINS=1 timeout 1500 "$APP" --round192cwindowstest "$OUT/windows.txt" "$OUT/braid"; r=$?
head -c 6000 "$OUT/windows.txt"; exit $r
