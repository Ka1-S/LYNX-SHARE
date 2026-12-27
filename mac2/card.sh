#!/bin/bash
# The next start after a swap that did not begin, with the message as a card in the main window (issue #441, throw-away).
# The first time over the whole way (drive.py); then full screen and in a window, with the start page and without it: the fault came by timing.
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; serve; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
N="$W/new.app"; ditto "$1" "$N"; /usr/libexec/PlistBuddy -c 'Set CFBundleShortVersionString 0.1.35' "$N/Contents/Info.plist"; codesign --force --deep --sign - "$N"
P="$HOME/My 'song' ü.lynx"; U=(--env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json"); L="$HOME/Library/Caches/LYNX/LYNX-update/update.log"; all=1
lynx() { pgrep -f '^/Applications/LYNX.app/Contents/MacOS/LYNX' | head -1; }
told() { grep -c "the app swap left" "$L" 2>/dev/null; }
bad() { echo "  FAIL $*"; good=0; all=0; }
start() { # <name>: a plain start with the note there: said once, in the main window, over the start page; the button leads to the page
  for p in $(pgrep -x Safari); do kill "$p"; done
  /usr/bin/open -n "${U[@]}" "$A"; sleep 14; "$W/box" list; screencapture -x "$out/$1-1-start.png"
  "$W/box" list | grep -q '"Update"' && bad "a window of its own"
  [ -e "$S/update-swap-result.txt" ] && bad "the note is still there"; [ "$(told)" = 1 ] || bad "told $(told) times"
  [ -n "$(lynx)" ] || bad "LYNX does not run"
}
click() { # <name>: the card's button (the card 380 wide, 16 from the right and 52 from the bottom of the main window)
  local x y w h; read -r x y w h < <("$W/box" list | sed -nE 's/.*layer 0 on screen +(-?[0-9]+),(-?[0-9]+) ([0-9]+)x([0-9]+) "LYNX SHARE.*/\1 \2 \3 \4/p' | head -1)
  "$W/box" click $((x + w - 346)) $((y + h - 76)); sleep 5; screencapture -x "$out/$1-2-clicked.png"; pgrep -x Safari > /dev/null && echo "  the button opened the browser" || bad "the button opened nothing"
}
if [ -z "${CASES:-}" ]; then say "== next-start"; good=1; stop; rm -rf "$S" /Applications/LYNX.app*; mkdir -p "$out/n"; ditto "$N" "$A"; cp mac2/song.lynx "$P"
/usr/bin/open -n "${U[@]}" "$A" --args "$P" --demo; sleep 8
( for k in $(seq 60000); do if grep -q "waiting for" "$S/update-swap.log" 2>/dev/null; then kill -9 $(pgrep -f lynx-swap-update.sh); echo "  the script was ended after its first line"; break; fi; sleep 0.005; done ) &
python3 mac2/drive.py "$out/n" || bad "drive.py"; sleep 8; [ -z "$(lynx)" ] || bad "LYNX did not quit"
echo "  note: $(cat "$S/update-swap-result.txt")"; [ "$(sum "$A")" = "$(sum "$N")" ] && echo "  the old version is still installed" || bad "swapped"
: > "$S/setup-done.txt"; start next; click next; stop
echo "-- the start after that"; /usr/bin/open -n "${U[@]}" "$A"; sleep 14; screencapture -x "$out/next-3-second.png"; [ "$(told)" = 1 ] || bad "told $(told) times"; tail -3 "$L"; cp "$L" "$S"/*.log "$S"/*.txt "$out/n/" 2>/dev/null; stop; fi
result() { [ $good = 1 ] && echo "RESULT $1: ok" || echo "RESULT $1: FAIL"; }; [ -n "${CASES:-}" ] || result next-start
for i in ${CASES:-full1 full2 full3 full4 full5 full-nopage1 full-nopage2 window1 window-nopage1}; do
  say "== $i"; good=1; stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" /Applications/LYNX.app*; mkdir -p "$S"; ditto "$N" "$A"; cp mac2/profile/* "$S/"
  case $i in full*) printf 'fs 40 60 940 600' ;; *) printf '40 60 940 600' ;; esac > "$S/main-window.txt"
  case $i in *nopage*) sed -i '' "s/^startPage=.*/startPage=0/; s/^extrasUserSet=.*/extrasUserSet=general.startPage/" "$S/ui-options.txt"; want=0 ;; *) want=1 ;; esac; grep "^startPage\|^extrasUserSet" "$S/ui-options.txt" # (as LYNX writes a user's choice)
  echo "not-swapped the update did not begin after LYNX closed" > "$S/update-swap-result.txt"; start $i; n=$(grep -c "start page shown" "$S/startup.log"); echo "  start page shown: $n"; [ "$n" = "$want" ] || bad "start page $n, wanted $want"; click $i; result $i
done
stop; grep '^RESULT' "$out/route.log"; [ $all = 1 ]
