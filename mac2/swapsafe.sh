#!/bin/bash
# The safer swap script on a Mac (issue #441, throw-away): swapsafe.sh <this checkout's app, which takes itself for 0.1.35>.
set -u; export LC_ALL=en_US.UTF-8; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; fetch 0.1.35.1; serve; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
N="$W/new.app"; ditto "$1" "$N"; /usr/libexec/PlistBuddy -c 'Set CFBundleShortVersionString 0.1.35' "$N/Contents/Info.plist"; codesign --force --deep --sign - "$N"
P="$HOME/My 'song' ü.lynx"

# 0 the same real wheel event over Settings and over the Playlist, in 0.1.35.1 and in this build (a real wheel did not scroll
# Settings in run 52197750626: a user's bug, or the check's?); a view "moved" when its picture changed
# (Settings' window as macOS has it: "x y w h", or nothing; opened with command + comma only when it is not open, closed with its
# own red button: command + comma does not close it, and run 52252053003 lost count of it)
setwin() { "$W/box" list | sed -n 's/.*layer 0 on screen  *\(-\{0,1\}[0-9]*\),\(-\{0,1\}[0-9]*\) \([0-9]*\)x\([0-9]*\) "Settings".*/\1 \2 \3 \4/p' | head -1; }
setopen() { [ -n "$(setwin)" ] || { "$W/box" key 43 cmd; sleep 3; }; [ -n "$(setwin)" ]; }
setclose() { local w; w=$(setwin); [ -z "$w" ] && return 0; set -- $w; "$W/box" click $(( $1 + 14 )) $(( $2 + 13 )); sleep 2; }
wheel() { # <name> <app>
  local name=$1 d="$out/wheel/$1" st how n pl se x y where; mkdir -p "$d"
  stop; rm -rf "$S" "$A"*; mkdir -p "$S"; ditto "$2" "$A"; cp mac2/profile/* "$S/"
  /usr/bin/open -n "$A" --args --demo; sleep 25; /usr/bin/osascript -e 'tell application id "com.ka1-s.lynx" to activate'; sleep 2
  "$W/box" list; screencapture -x "$d/0-start.png"
  "$W/box" key 53; sleep 2; screencapture -x "$d/0-no-start-page.png" # (Esc: the Start page keeps the current project, as it says)
  if BOX="$W/box" python3 mac2/real.py shown "Show the start page when LYNX starts" 2; then echo "RESULT wheel $name: INVALID (the Start page did not close)"; stop; return; fi
  for how in line pixel; do n=-5; [ $how = pixel ] && n=-120
    setclose
    # (the Playlist's track names and grid; the mouse is put there first, with no turn, so a hover look is in both pictures)
    "$W/box" scroll 550 450 0 $how; sleep 0.7; screencapture -x -R 376,280,244,330 "$d/playlist-$how-a.png"
    for k in 1 2 3; do "$W/box" scroll 550 450 $n $how; done; sleep 1
    screencapture -x -R 376,280,244,330 "$d/playlist-$how-b.png"
    cmp -s "$d/playlist-$how-a.png" "$d/playlist-$how-b.png" && pl=still || pl=moved
    if ! setopen; then echo "RESULT wheel $name $how: Settings did not open; Playlist $pl"; continue; fi
    set -- $(setwin); local r="$(( $1 + 20 )),$(( $2 + 90 )),$(( $3 - 60 )),$(( $4 - 170 ))"
    se=""
    # (two places on the page: its middle, and its left margin beside a row's name, where no control is under the mouse)
    for where in middle margin; do
      if [ $where = middle ]; then x=$(( $1 + $3 / 2 )); else x=$(( $1 + 40 )); fi; y=$(( $2 + $4 / 2 ))
      "$W/box" scroll $x $y 0 $how; sleep 0.7; screencapture -x -R "$r" "$d/settings-$how-$where-a.png"
      for k in 1 2 3; do "$W/box" scroll $x $y $n $how; done; sleep 1
      screencapture -x -R "$r" "$d/settings-$how-$where-b.png"; screencapture -x "$d/settings-$how-$where-full.png"
      cmp -s "$d/settings-$how-$where-a.png" "$d/settings-$how-$where-b.png" && se="$se $where still" || se="$se $where moved"
    done
    echo "RESULT wheel $name $how: Settings$se; Playlist $pl"
  done
  # Settings' search as a user does it (command + F in Settings, the words typed with real keys): does "Check now" come into view?
  for word in "check now" "update" "check"; do
    setclose; if ! setopen; then echo "RESULT search $name \"$word\": Settings did not open"; continue; fi
    "$W/box" key 3 cmd; sleep 0.5; "$W/box" type "$word"; sleep 2; f="$d/search-${word// /-}"
    screencapture -x "$f.png"
    if BOX="$W/box" python3 mac2/real.py inview "Check now"; then echo "RESULT search $name \"$word\": Check now in view (typed)"
    else "$W/box" key 36; sleep 2; screencapture -x "$f-return.png"
      BOX="$W/box" python3 mac2/real.py inview "Check now" && echo "RESULT search $name \"$word\": Check now in view after Return" || echo "RESULT search $name \"$word\": Check now NOT in view (typed, and after Return)"
    fi
  done
  stop
}
wheel 0.1.35.1 "$W/0.1.35.1.app"; wheel this-build "$N"

# 1 the good way, through LYNX's own bar
cp mac2/song.lynx "$P"; route good "$N" "$P" "" back
grep -q 'try 2' "$S/update-swap.log" && echo "RESULT good-once: FAIL (opened more than once)" || echo "RESULT good-once: ok"; ls -d "$A".* 2>/dev/null && echo "RESULT good-clean: FAIL (a copy is left)" || echo "RESULT good-clean: ok"

# 1b a used profile, as a real 0.1.35 user has it (set up, its "what's new" seen): after the update, does 0.1.35.1 show the
# Welcome / setup wizard again? (in "good" the profile is new, and only --demo had skipped it)
# (the start-up trace emptied just before "Restart now": a mark in it can only come from the start after the update (192d))
printf ': > "%s/startup.log"\n' "$S" > "$W/empty-trace.sh"
cp mac2/song.lynx "$P"; PROFILE=0.1.35 BEFORE="$W/empty-trace.sh" route used "$N" "$P" "" back
sleep 6; screencapture -x "$out/used/after-20s.png"; ls "$S" | tr '\n' ' '; echo; cp "$S/startup.log" "$out/used/startup-after.log" 2>/dev/null
# (0.1.35.1 marks it in its start-up trace: "after the window: setup wizard shown" / "welcome card shown" / "... asked again")
w=$(grep -ao 'after the window: \(setup wizard shown\|welcome card shown\|welcome card asked again\)' "$S/startup.log" 2>/dev/null | tail -1)
[ -f "$S/startup.log" ] || w="unknown (no startup.log)"
echo "RESULT used 0.1.35.1 after the update: ${w:-no wizard, no welcome card} (the profile is made up: mac2/profile with whats-new and defaults at 0.1.35; a real 0.1.35 profile may hold more that decides it)"

# 2 the same with the app in a folder with an umlaut
keepA=$A; A="/Applications/Töne ü/LYNX.app"; cp mac2/song.lynx "$P"; route umlaut "$N" "$P" "" back
grep -c "open, try" "$S/update-swap.log" | sed "s/^/  opens by the script: /"; echo "-- ps as an app's script has it (no LANG), then with the locale the script sets:"; env -i /bin/ps -axwwo pid=,command= | grep '[/]MacOS/LYNX'; env -i LC_ALL=en_US.UTF-8 /bin/ps -axwwo pid=,command= | grep '[/]MacOS/LYNX'
[ "$(procs | wc -l | tr -d ' ')" = 1 ] && ! grep -q 'try 2' "$S/update-swap.log" && echo "RESULT umlaut-once: ok" || echo "RESULT umlaut-once: FAIL (opened more than once)"
stop; rm -rf "/Applications/Töne ü"; A=$keepA

# 2b two windows of the same app: "Restart now" in one of them swaps nothing under the other (192d's reading); once it is closed, it does
echo; echo "== two"; good=1; bad() { echo "  FAIL $*"; good=0; }
stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" "$A"*; mkdir -p "$S" "$out/two"; ditto "$N" "$A"; cp mac2/profile/* "$S/"; cp mac2/song.lynx "$P"
# (a window of its own, not full screen: two full-screen LYNXes are two desktops (Spaces), and run 52204784735 clicked on the empty one)
printf '0 25 1024 700\n' > "$S/main-window.txt"
/usr/bin/open -n "$A"; sleep 12; first=$(procs | awk '{print $1}' | head -1); echo "  the first window: process $first"
/usr/bin/open -n --env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json" "$A" --args "$P" --demo; sleep 8; procs
BOX="$W/box" python3 mac2/drive.py "$out/two" || bad "drive.py"
# (the box is a window of its own, named "Update": LYNX's ui.find only looks in the main window, so run 52252053003 did not see it
# although it was there (two/5-clicked.png); it is found in macOS's window list, and OK is its default button: Return)
upbox() { "$W/box" list | grep -q 'layer [0-9]* on screen .*"Update"'; }
for k in $(seq 15); do upbox && break; sleep 1; done
if upbox; then
  screencapture -x "$out/two/box.png"; "$W/box" list; procs
  [ "$(sum "$A")" = "$(sum "$N")" ] && [ ! -e "$S/update-swap.log" ] || bad "swapped, or the script started, all the same"
  "$W/box" key 36; sleep 2; upbox && bad "the box's OK (Return) did not close it"
  kill -9 "$first"; sleep 4; echo "  the first window is closed" # (as the user does it)
  BOX="$W/box" python3 mac2/real.py click "Restart now" 20 || bad "Restart now, the second time"
  BOX="$W/box" python3 mac2/real.py click Discard 4 || true
  for k in $(seq 90); do grep -q 'LYNX runs' "$S/update-swap.log" 2>/dev/null && break; sleep 1; done; sleep 6
  sed 's/^/  | /' "$S/update-swap.log"; procs; screencapture -x "$out/two/after.png"; indexers two
  [ "$(sum "$A")" = "$(sum "$W/0.1.35.1.app")" ] || bad "the new version is not in place after the other window was closed"
  [ "$(procs | wc -l | tr -d ' ')" = 1 ] && procs | grep -qF "LYNX $P" || bad "not one LYNX with the project"
else
  bad "no box about the other window"; sleep 25; screencapture -x "$out/two/after.png"; procs
  if kill -0 "$first" 2>/dev/null && [ "$(sum "$A")" != "$(sum "$N")" ]; then bad "the app was swapped under the first window, which still runs (process $first)"; fi
  sed 's/^/  | /' "$S/update-swap.log" 2>/dev/null
fi
[ $good = 1 ] && echo "RESULT two: ok" || echo "RESULT two: FAIL"; stop

# 3 the new version ends at once: the staged app's program is changed before "Restart now"
echo; echo "== rollback"; good=1; bad() { echo "  FAIL $*"; good=0; }
stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" "$A"*; mkdir -p "$S" "$out/rollback"; ditto "$N" "$A"; cp mac2/profile/* "$S/"; cp mac2/song.lynx "$P"
echo 'int main() { return 1; }' > "$W/ends.c"; cc -arch arm64 -arch x86_64 -o "$W/ends" "$W/ends.c"
printf 'cp "%s" "%s.update/Contents/MacOS/LYNX" && codesign --force --deep --sign - "%s.update" && codesign --verify --deep --strict "%s.update"\n' "$W/ends" "$A" "$A" "$A" > "$W/before.sh"
/usr/bin/open -n --env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json" "$A" --args "$P" --demo; sleep 8
BOX="$W/box" python3 mac2/drive.py "$out/rollback" clean "$W/before.sh" || bad "drive.py"; t=$(date +%s)
for k in $(seq 150); do grep -q 'new version did not start' "$S/update-swap.log" 2>/dev/null && [ "$(grep -c 'LYNX runs' "$S/update-swap.log")" -ge 1 ] && break; sleep 1; done; say "LYNX is back $(( $(date +%s) - t )) s after the click"
sleep 8; "$W/box" list; screencapture -x "$out/rollback/card.png"; procs; indexers rollback; sed 's/^/  | /' "$S/update-swap.log"; ls -la /Applications | grep -i lynx
[ "$(sum "$A")" = "$(sum "$N")" ] || bad "the old version is not in place"
[ "$(procs | wc -l | tr -d ' ')" = 1 ] || bad "not one LYNX"
procs | grep -qF "LYNX $P" || bad "the project was not opened"
ls -d "$A".* 2>/dev/null && bad "a copy is left"
[ -e "$S/update-swap-result.txt" ] && bad "the note was not read"
tail -3 "$HOME/Library/Caches/LYNX/LYNX-update/update.log"; grep -q 'the app swap left the new version did not start' "$HOME/Library/Caches/LYNX/LYNX-update/update.log" || bad "LYNX did not tell it"
cp "$S"/*.log "$S"/recentes.txt "$out/rollback/" 2>/dev/null; [ $good = 1 ] && echo "RESULT rollback: ok" || echo "RESULT rollback: FAIL"; stop
echo "-- does the app in /Applications start now?"; /usr/bin/open -n "$A"; sleep 20; procs; [ "$(procs | wc -l | tr -d ' ')" -ge 1 ] && echo "RESULT rollback-starts: ok" || echo "RESULT rollback-starts: FAIL (no LYNX starts from /Applications)"; stop

# 4 a normal quit (command + Q, a real key press): the browser indexer ends with its LYNX
echo; echo "== quit"; good=1; bad() { echo "  FAIL $*"; good=0; }
stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" "$A"*; mkdir -p "$S" "$out/quit"; ditto "$N" "$A"; cp mac2/profile/* "$S/"
/usr/bin/open -n "$A" --args --demo; q=""; ix=""
for k in $(seq 60); do q=$(procs | awk 'NR == 1 {print $1}'); [ -n "$q" ] && ix=$(ps -axo pid=,ppid=,command= | awk -v p="$q" '$2 == p && /--browser-indexer/ && !/awk/ {print $1}' | head -1); [ -n "$ix" ] && break; sleep 1; done
echo "  LYNX: process ${q:-none}, its browser indexer: process ${ix:-none}"; ps -axwwo pid=,ppid=,command= | grep '[/]MacOS/LYNX' | sed 's/^/  /'
if [ -z "$q" ] || [ -z "$ix" ]; then bad "no LYNX with a browser indexer to quit"; else
  BOX="$W/box" PYTHONPATH="$here" python3 -c 'import real; real.until("LYNX answers", "status", 60); print(real.call("ui.welcome", choice="skip"))'; sleep 2
  /usr/bin/osascript -e 'tell application id "com.ka1-s.lynx" to activate'; sleep 1; screencapture -x "$out/quit/1-before.png"
  "$W/box" key 12 cmd; say "command + Q pressed"
  for k in $(seq 50); do kill -0 "$q" 2>/dev/null || break; sleep 0.2; done
  if kill -0 "$q" 2>/dev/null; then screencapture -x "$out/quit/2-asked.png"; BOX="$W/box" python3 mac2/real.py click Discard 4 || true; fi # (only when it asks)
  for k in $(seq 100); do kill -0 "$q" 2>/dev/null || break; sleep 0.2; done
  if kill -0 "$q" 2>/dev/null; then bad "LYNX did not quit on command + Q"; screencapture -x "$out/quit/x-still.png"; else say "LYNX ($q) has quit"; fi
  sleep 5; ps -axwwo pid=,ppid=,command= | grep '[/]MacOS/LYNX' | sed 's/^/  /'
  kill -0 "$q" 2>/dev/null || ! kill -0 "$ix" 2>/dev/null || bad "its browser indexer ($ix) still runs 5 s after LYNX quit"
  indexers quit
fi
[ $good = 1 ] && echo "RESULT quit: ok" || echo "RESULT quit: FAIL"; stop

echo; echo "== scripts/ci-mac-swap.sh with this build"; bash scripts/ci-mac-swap.sh "$1" "$out/ci" && echo "RESULT ci-mac-swap: ok" || echo "RESULT ci-mac-swap: FAIL"
echo; echo "== all"; grep '^RESULT' "$out/route.log" | sort -u; [ "$(grep -c '^RESULT' "$out/route.log")" -ge 9 ] && ! grep -q '^RESULT.*FAIL' "$out/route.log"
