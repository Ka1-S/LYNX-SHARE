#!/bin/bash
# Only the next start after a swap that did not begin (issue #441, throw-away), with the app the run 52107373184 built.
# That run started LYNX with --demo here, and --demo leaves out the whole update check at the start (Main.cpp, startAfterWindow):
# so these starts are plain ones, as a user's. ui.find needs --demo: the box is read through the Mac's accessibility and by eye.
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; serve
N="$W/new.app"; ditto "$1" "$N"; /usr/libexec/PlistBuddy -c 'Set CFBundleShortVersionString 0.1.35' "$N/Contents/Info.plist"; codesign --force --deep --sign - "$N"
P="$HOME/My 'song' ü.lynx"; U=(--env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json"); L="$HOME/Library/Caches/LYNX/LYNX-update/update.log"
lynx() { pgrep -f '^/Applications/LYNX.app/Contents/MacOS/LYNX' | head -1; }
texts() { osascript -e 'tell application "System Events" to tell (first process whose unix id is '"$(lynx)"') to get {name, value, description} of every UI element of every window' 2>&1 | cut -c1-1500; }
told() { grep -c "the app swap left" "$L" 2>/dev/null; }
say "== next-start"; stop; rm -rf "$S" /Applications/LYNX.app*; mkdir -p "$out/n"; ditto "$N" "$A"; cp mac2/song.lynx "$P"; good=1
/usr/bin/open -n "${U[@]}" "$A" --args "$P" --demo; sleep 8
( for k in $(seq 60000); do if grep -q "waiting for" "$S/update-swap.log" 2>/dev/null; then kill -9 $(pgrep -f lynx-swap-update.sh); echo "  the script was ended after its first line"; break; fi; sleep 0.005; done ) &
python3 mac2/drive.py "$out/n" || good=0; sleep 8; [ -z "$(lynx)" ] || { echo "  LYNX did not quit"; good=0; }
echo "  note: $(cat "$S/update-swap-result.txt")"; echo "  told before: $(told)"
[ "$(sum "$A")" = "$(sum "$N")" ] && echo "  the old version is still installed" || { echo "  swapped"; good=0; }
: > "$S/setup-done.txt" # (whoever updates has answered the first run's wizard)
echo "-- first plain start"; /usr/bin/open -n "${U[@]}" "$A"; sleep 15; screencapture -x "$out/n/first.png"; echo "  the box: $(texts)"
[ -e "$S/update-swap-result.txt" ] && { echo "  the note is still there"; good=0; } || echo "  the note is gone"
[ "$(told)" = 1 ] || { echo "  told $(told) times"; good=0; }
[ -n "$(lynx)" ] || { echo "  LYNX does not run"; good=0; }
osascript -e 'tell application "System Events" to key code 53' ; sleep 2; screencapture -x "$out/n/first-closed.png"
osascript -e 'tell application "/Applications/LYNX.app" to quit'; sleep 6; [ -z "$(lynx)" ] && echo "  quit" || { echo "  (ended by hand)"; stop; }
echo "-- second plain start"; /usr/bin/open -n "${U[@]}" "$A"; sleep 15; screencapture -x "$out/n/second.png"; echo "  windows: $(texts)"
[ "$(told)" = 1 ] || { echo "  told $(told) times"; good=0; }
[ -n "$(lynx)" ] || { echo "  LYNX does not run"; good=0; }
tail -8 "$L"; cp "$L" "$S"/*.log "$S"/*.txt "$out/n/" 2>/dev/null; stop
[ $good = 1 ] && echo "RESULT next-start: ok" || { echo "RESULT next-start: FAIL"; sleep 1; exit 1; }
