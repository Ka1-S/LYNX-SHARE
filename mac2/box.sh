#!/bin/bash
# Where is the box a start shows (issue #441, throw-away)? Plain starts of the app the run 52107373184 built, and of the released
# 0.1.35.1 with a failed update of its own kind (result.txt). Full screen or a window, Start page on or off.
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; fetch 0.1.35.1; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
lynx() { pgrep -f '^/Applications/LYNX.app/Contents/MacOS/LYNX' | head -1; }
see() { echo "  -- $2"; "$W/box" list; screencapture -x "$out/$1-$2.png"; }
one() { # <name> <the app> <fs or ""> <start page 1/0> <swap | result>
  say "== $1"; stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" /Applications/LYNX.app*; mkdir -p "$S" "$HOME/Library/Caches/LYNX/LYNX-update"; ditto "$2" "$A"
  cp mac2/profile/* "$S/"; printf '%s' "${3:+fs }40 60 940 600" > "$S/main-window.txt"; sed -i '' "s/^startPage=.*/startPage=$4/" "$S/ui-options.txt"; grep -c "^startPage=$4" "$S/ui-options.txt"
  [ "$5" = swap ] && echo "not-swapped the update did not begin after LYNX closed" > "$S/update-swap-result.txt" || printf 'result=failed\ndetail=test\n' > "$HOME/Library/Caches/LYNX/LYNX-update/result.txt"
  /usr/bin/open -n "$A"; sleep 14; see "$1" 1-start; grep -h "after start" "$HOME/Library/Caches/LYNX/LYNX-update/update.log"
  "$W/box" click 512 700; sleep 2; see "$1" 2-clicked
  osascript -e 'tell application "System Events" to key code 53'; sleep 2; see "$1" 3-esc
  osascript -e 'tell application "System Events" to key code 53'; sleep 2; see "$1" 4-esc-again
  [ -n "$(lynx)" ] && echo "  LYNX runs" || echo "  LYNX is gone"
}
N="$1"
one full-page "$N" fs 1 swap; one full-nopage "$N" fs 0 swap; one window-page "$N" "" 1 swap; one window-nopage "$N" "" 0 swap
one released-full-page "$W/0.1.35.1.app" fs 1 result; one released-full-nopage "$W/0.1.35.1.app" fs 0 result
stop
