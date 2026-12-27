#!/bin/bash
# The safer swap script on a Mac (issue #441, throw-away): swapsafe.sh <this checkout's app, which takes itself for 0.1.35>.
set -u; export LC_ALL=en_US.UTF-8; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/route.log") 2>&1
sw_vers; fetch 0.1.35.1; serve; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
N="$W/new.app"; ditto "$1" "$N"; /usr/libexec/PlistBuddy -c 'Set CFBundleShortVersionString 0.1.35' "$N/Contents/Info.plist"; codesign --force --deep --sign - "$N"
P="$HOME/My 'song' ü.lynx"

# 1 the good way, through LYNX's own bar
cp mac2/song.lynx "$P"; route good "$N" "$P" "" back
grep -q 'try 2' "$S/update-swap.log" && echo "RESULT good-once: FAIL (opened more than once)" || echo "RESULT good-once: ok"; ls -d "$A".* 2>/dev/null && echo "RESULT good-clean: FAIL (a copy is left)" || echo "RESULT good-clean: ok"

# 2 the same with the app in a folder with an umlaut
keepA=$A; A="/Applications/Töne ü/LYNX.app"; cp mac2/song.lynx "$P"; route umlaut "$N" "$P" "" back
grep -c "open, try" "$S/update-swap.log" | sed "s/^/  opens by the script: /"; echo "-- ps as an app's script has it (no LANG), then with the locale the script sets:"; env -i /bin/ps -axwwo pid=,command= | grep '[/]MacOS/LYNX'; env -i LC_ALL=en_US.UTF-8 /bin/ps -axwwo pid=,command= | grep '[/]MacOS/LYNX'
[ "$(procs | wc -l | tr -d ' ')" = 1 ] && ! grep -q 'try 2' "$S/update-swap.log" && echo "RESULT umlaut-once: ok" || echo "RESULT umlaut-once: FAIL (opened more than once)"
stop; rm -rf "/Applications/Töne ü"; A=$keepA

# 3 the new version ends at once: the staged app's program is changed before "Restart now"
echo; echo "== rollback"; good=1; bad() { echo "  FAIL $*"; good=0; }
stop; rm -rf "$S" "$HOME/Library/Caches/LYNX" "$A"*; mkdir -p "$S" "$out/rollback"; ditto "$N" "$A"; cp mac2/profile/* "$S/"; cp mac2/song.lynx "$P"
echo 'int main() { return 1; }' > "$W/ends.c"; cc -arch arm64 -arch x86_64 -o "$W/ends" "$W/ends.c"
printf 'cp "%s" "%s.update/Contents/MacOS/LYNX" && codesign --force --deep --sign - "%s.update" && codesign --verify --deep --strict "%s.update"\n' "$W/ends" "$A" "$A" "$A" > "$W/before.sh"
/usr/bin/open -n --env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json" "$A" --args "$P" --demo; sleep 8
python3 mac2/drive.py "$out/rollback" clean "$W/before.sh" || bad "drive.py"; t=$(date +%s)
for k in $(seq 150); do grep -q 'new version did not start' "$S/update-swap.log" 2>/dev/null && [ "$(grep -c 'LYNX runs' "$S/update-swap.log")" -ge 1 ] && break; sleep 1; done; say "LYNX is back $(( $(date +%s) - t )) s after the click"
sleep 8; "$W/box" list; screencapture -x "$out/rollback/card.png"; procs; sed 's/^/  | /' "$S/update-swap.log"; ls -la /Applications | grep -i lynx
[ "$(sum "$A")" = "$(sum "$N")" ] || bad "the old version is not in place"
[ "$(procs | wc -l | tr -d ' ')" = 1 ] || bad "not one LYNX"
procs | grep -qF "LYNX $P" || bad "the project was not opened"
ls -d "$A".* 2>/dev/null && bad "a copy is left"
[ -e "$S/update-swap-result.txt" ] && bad "the note was not read"
tail -3 "$HOME/Library/Caches/LYNX/LYNX-update/update.log"; grep -q 'the app swap left the new version did not start' "$HOME/Library/Caches/LYNX/LYNX-update/update.log" || bad "LYNX did not tell it"
cp "$S"/*.log "$S"/recentes.txt "$out/rollback/" 2>/dev/null; [ $good = 1 ] && echo "RESULT rollback: ok" || echo "RESULT rollback: FAIL"; stop
echo "-- does the app in /Applications start now?"; /usr/bin/open -n "$A"; sleep 20; procs; [ "$(procs | wc -l | tr -d ' ')" -ge 1 ] && echo "RESULT rollback-starts: ok" || echo "RESULT rollback-starts: FAIL (no LYNX starts from /Applications)"; stop

echo; echo "== scripts/ci-mac-swap.sh with this build"; bash scripts/ci-mac-swap.sh "$1" "$out/ci" && echo "RESULT ci-mac-swap: ok" || echo "RESULT ci-mac-swap: FAIL"
echo; echo "== all"; grep '^RESULT' "$out/route.log" | sort -u; [ "$(grep -c '^RESULT' "$out/route.log")" -ge 7 ] && ! grep -q '^RESULT.*FAIL' "$out/route.log"
