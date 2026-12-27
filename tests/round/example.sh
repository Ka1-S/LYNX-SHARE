#!/usr/bin/env bash
# An example of a check for tools/ci-round-linux.sh (its environment: scripts/ci-round-check.sh): every menu entry that opens
# a window opens one, and a picture of the main window comes back in $OUT.
set -uo pipefail
timeout 1500 "$APP" --menuwindows190sktest "$OUT/menus.txt"; rc=$?
tail -n 2 "$OUT/menus.txt"
"$APP" > "$OUT/start.log" 2>&1 & app=$!
sleep 25
import -window root "$OUT/start.png" 2> /dev/null || xwd -root -silent > "$OUT/start.xwd" || true
kill -0 "$app" && kill "$app"
scripts/ended.sh "$rc" "the menu sweep" && grep -q '^menuwindows190sk=OK' "$OUT/menus.txt"
