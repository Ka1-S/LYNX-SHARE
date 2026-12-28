#!/bin/bash
# The whole way on a Mac (issue #441, throw-away): route.sh <this checkout's app, which takes itself for 0.1.35>. Every step prints as it goes.
set -u; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; uname -m; echo "session: $(launchctl managername)"
fetch 0.1.35; fetch 0.1.35.1; serve
N="$W/new.app"; ditto "$1" "$N"; /usr/libexec/PlistBuddy -c 'Set CFBundleShortVersionString 0.1.35' "$N/Contents/Info.plist"; codesign --force --deep --sign - "$N"
clang -dynamiclib -arch arm64 -o "$W/kill.dylib" mac2/kill.c && codesign --force --sign - "$W/kill.dylib"
P="$HOME/My 'song' ü.lynx"; U=(--env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json")
lynx() { pgrep -f '^/Applications/LYNX.app/Contents/MacOS/LYNX' | head -1; }
fresh() { echo; echo "== $1"; stop; rm -rf "$S" /Applications/LYNX.app*; mkdir -p "$out/$1"; ditto "$N" "$A"; cp mac2/song.lynx "$P"; }
result() { [ "$2" = 1 ] && echo "RESULT $1: ok" || echo "RESULT $1: FAIL"; }
keep() { screencapture -x "$out/$1/after.png"; cp "$S"/*.log "$S"/*.txt "$out/$1/" 2>/dev/null; cat "$HOME/Library/Caches/LYNX/LYNX-update/update.log" 2>/dev/null | tail -4; }

cp mac2/song.lynx "$P"; route released "$W/0.1.35.app" "$P" "" gone || { echo "the job ends here"; exit 3; }
for i in 1 2 3; do cp mac2/song.lynx "$P"; route "repaired$i" "$N" "$P" "" back; done
cp mac2/song.lynx "$P"; route unsaved "$N" "$P" dirty back
# the settings folder, and so the script and its log, below a path with spaces, a quote and accents, as a user name can bring them
own="$HOME/José Müller's ü/profile"; keepS=$S; S="$own/LYNX"; export LYNX_PROFILE_DIR="$own"
cp mac2/song.lynx "$P"; route accents "$N" "$P" "" back; ls -la "$S" | grep swap; S=$keepS; unset LYNX_PROFILE_DIR

stays() { # <name>: the script never gets to its first line: LYNX stays open, nothing is swapped, the bar leads to the release page
  local good=1 pid=$(lynx); echo "LYNX: $pid"
  python3 mac2/drive.py "$out/$1" || { echo "  drive.py failed"; good=0; }
  sleep 6; [ -n "$pid" ] && [ "$(lynx)" = "$pid" ] && echo "  LYNX is still open ($pid)" || { echo "  LYNX is gone"; good=0; }
  python3 mac2/find.py "Open the release page" 10 || good=0
  [ "$(sum "$A")" = "$(sum "$N")" ] || { echo "  swapped all the same"; good=0; }
  [ -e "$S/update-swap-result.txt" ] && { echo "  a note for the next start is left"; good=0; }
  pgrep -fl lynx-swap-update && { echo "  the script still runs"; good=0; }
  keep "$1"; result "$1" $good
}
fresh killed-at-once; /usr/bin/open -n "${U[@]}" --env "DYLD_INSERT_LIBRARIES=$W/kill.dylib" --env "KILL_LOG=$out/killed-at-once/kill.txt" "$A" --args "$P" --demo; sleep 8
stays killed-at-once; cat "$out/killed-at-once/kill.txt" || echo "RESULT killed-at-once: FAIL (the script was not killed)"
fresh log-unwritable; mkdir -p "$S/update-swap.log"; /usr/bin/open -n "${U[@]}" "$A" --args "$P" --demo; sleep 8; stays log-unwritable

fresh next-start; good=1; /usr/bin/open -n "${U[@]}" "$A" --args "$P" --demo; sleep 8; old=$(lynx)
( for k in $(seq 60000); do if grep -q "waiting for" "$S/update-swap.log" 2>/dev/null; then kill -9 $(pgrep -f lynx-swap-update.sh); echo "  the script was ended after its first line"; break; fi; sleep 0.005; done ) &
python3 mac2/drive.py "$out/next-start" || good=0; sleep 8; [ -z "$(lynx)" ] || { echo "  LYNX did not quit"; good=0; }
echo "  note: $(cat "$S/update-swap-result.txt")"; /usr/bin/open -n "${U[@]}" "$A" --args --demo; sleep 6
python3 mac2/find.py "Open the release page" 60 || good=0; keep next-start; [ -e "$S/update-swap-result.txt" ] && { echo "  the note is still there"; good=0; }
# told once: the start after that says nothing
stop; /usr/bin/open -n "${U[@]}" "$A" --args --demo; sleep 8; python3 mac2/find.py "Open the release page" 15 && { echo "  told a second time"; good=0; }
[ -n "$(lynx)" ] || { echo "  LYNX does not run"; good=0; }; screencapture -x "$out/next-start/second.png"
result next-start $good

restart() { # <name>: after the click, a new LYNX of its own, not under a Terminal
  local good=1 k new; for k in $(seq 40); do new=$(lynx); [ -n "$new" ] && [ "$new" != "$old" ] && ! kill -0 "$old" 2>/dev/null && break; sleep 1; done; sleep 5
  procs; new=$(lynx); [ -n "$new" ] && [ "$new" != "$old" ] || { echo "  no new LYNX"; good=0; }
  [ -n "$new" ] && [ "$(ps -o ppid= -p "$new" | tr -d ' ')" = 1 ] || { echo "  its parent is not launchd"; good=0; }
  pgrep -x Terminal && { echo "  a Terminal is open"; good=0; }
  keep "$1"; result "$1" $good
}
osascript -e 'quit app "Terminal"' 2>/dev/null; for p in $(pgrep -x Terminal); do kill "$p"; done
fresh language; /usr/bin/open -n "$A" --args --demo; sleep 8; old=$(lynx); python3 mac2/language.py "$out/language"; restart language; echo "  language: $(cat "$S/language.txt")"
fresh safe-start; /usr/bin/open -n "$A" --args --safe-mode --demo; sleep 8; old=$(lynx); python3 mac2/find.py "Restart normally" 60 click; restart safe-start
stop
echo; echo "== scripts/ci-mac-swap.sh with this build"; bash scripts/ci-mac-swap.sh "$1" "$out/ci" && echo "RESULT ci-mac-swap: ok" || echo "RESULT ci-mac-swap: FAIL"
echo; grep '^RESULT' "$out/route.log"
! grep -q '^RESULT.*FAIL' "$out/route.log" && grep -q '^RESULT released: not replaced' "$out/route.log"
