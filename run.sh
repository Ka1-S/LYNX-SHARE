#!/bin/bash
# Issue #441 (round 193d, throw-away): the released 0.1.35 updates itself to 0.1.35.1 on a Mac. Does the new one start?
set -u
here=$PWD; out=$here/out; W=$RUNNER_TEMP/w; mkdir -p "$out/shots" "$W"
S="$HOME/Library/Application Support/LYNX"
exec > >(tee "$out/run.log") 2>&1
say() { echo "$(date +%T) $*"; }
echo "== system"; sw_vers; uname -m; echo "session: $(launchctl managername)"; csrutil status; who; spctl --status

echo "== the two releases"
for v in 0.1.35 0.1.35.1; do
  mkdir -p "$W/$v"
  gh release download "v$v-beta" -R Ka1-S/LYNX-SHARE -D "$W/$v" -p "LYNX-$v-beta-macos-universal.dmg" -p SHA256SUMS.txt || exit 1
  (cd "$W/$v" && grep " \*\{0,1\}LYNX-$v-beta-macos-universal.dmg\$" SHA256SUMS.txt | shasum -a 256 -c -) || exit 1
  hdiutil attach -nobrowse -readonly -mountpoint "$W/$v/m" "$W/$v/LYNX-$v-beta-macos-universal.dmg" > /dev/null || exit 1
  ditto "$W/$v/m/LYNX.app" "$W/$v/LYNX.app"; hdiutil detach "$W/$v/m" > /dev/null
  codesign -dv "$W/$v/LYNX.app" 2>&1 | grep -E 'Identifier|Signature|flags'
done
c++ -std=c++20 -o "$W/genscript" genscript.cpp || exit 1

procs() { ps -axo pid,ppid,lstart,command | grep '[/]MacOS/LYNX' ; }
stop() { local p; p=$(ps -axo pid,command | awk '/\/MacOS\/LYNX/ && !/awk/ {print $1}'); [ -n "$p" ] && kill -9 $p; sleep 2; }
version() { /usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$1/Contents/Info.plist"; }
syslog() { # <from> <name>
  sudo log show --start "$1" --style compact --info --predicate 'process == "open" OR ((process == "launchservicesd" OR process == "lsd" OR process == "runningboardd" OR process == "syspolicyd" OR process == "kernel" OR process == "launchd" OR process == "CoreServicesUIAgent" OR process == "loginwindow" OR process == "tccd") AND (eventMessage CONTAINS[c] "lynx"))' 2> /dev/null | tail -n 1500 > "$out/syslog-$2.txt"
}
after() { # <name> <target>: what is there 3, 10 and 30 s after the old one ended
  local n
  for n in 3 7 20; do sleep $n; echo "-- processes:"; procs || echo "   (no LYNX)"; done
  echo "-- $2 is $(version "$2") now"; ls -la "$(dirname "$2")" | grep -i lynx
  echo "-- update-swap.log:"; cat "$S/update-swap.log" 2>/dev/null || echo "(none)"
  screencapture -x "$out/shots/$1-after.png" || true
  if procs > /dev/null; then echo "RESULT $1: LYNX is back"; else echo "RESULT $1: LYNX IS NOT BACK"; fi
}
keep() { mkdir -p "$out/$1"; cp "$S/update-swap.log" "$S/lynx-swap-update.sh" "$out/$1/" 2>/dev/null; cp -R "$S/autosave" "$out/$1/" 2>/dev/null
  find "$S" -maxdepth 3 \( -name '*.log' -o -name 'session*' \) -size -300k -exec cp {} "$out/$1/" \; 2>/dev/null
  cp -R "$HOME/Library/Logs/DiagnosticReports" "$out/$1/" 2>/dev/null; true; }

for i in 1 2 3; do
  echo; echo "== whole $i: the released program updates itself, clicked through its own bar"
  stop; rm -rf "$S" /Applications/LYNX.app*; ditto "$W/0.1.35/LYNX.app" /Applications/LYNX.app
  t="$(date '+%Y-%m-%d %H:%M:%S')"
  /usr/bin/open -n /Applications/LYNX.app --args --demo; echo "open: $?"
  mkdir -p "$out/shots/$i"
  python3 drive.py "$out/shots/$i"; rc=$?; echo "drive.py: $rc"
  if [ $rc = 0 ]; then
    for k in $(seq 60); do procs | grep -q -- --demo || break; sleep 1; done
    say "the old one ended after $k s"
    after "whole$i" /Applications/LYNX.app
    if ! procs > /dev/null; then
      for k in 1 2 3; do /usr/bin/open -n /Applications/LYNX.app; echo "by hand, open $k: exit $?"; sleep 6; procs && break; done
    fi
  fi
  syslog "$t" "whole$i"; keep "whole$i"
done

T="$HOME/lynx test/LYNX.app"
swap() { # <name> <project> <quarantine 0/1>: the unchanged script beside the running 0.1.35, its exit code kept
  echo; echo "== script $1"
  stop; rm -rf "$S" "$HOME/lynx test"; mkdir -p "$HOME/lynx test"
  ditto "$W/0.1.35/LYNX.app" "$T"; ditto "$W/0.1.35.1/LYNX.app" "$T.update"
  [ "$3" = 1 ] && xattr -w com.apple.quarantine "0083;$(printf %x "$(date +%s)");LYNX;" "$T.update"
  [ -n "$2" ] && printf '{}' > "$2"
  t="$(date '+%Y-%m-%d %H:%M:%S')"
  /usr/bin/open -n "$T" --args --demo; echo "open: $?"
  for k in $(seq 90); do [ -f "$S/control/connection.json" ] && break; sleep 1; done; sleep 5
  pid=$(ps -axo pid,command | awk '/\/MacOS\/LYNX/ && !/awk/ {print $1; exit}'); echo "old LYNX: $pid"
  "$W/genscript" "$pid" "$T.update" "$T" "$2" "$S/update-swap.log" > "$S/lynx-swap-update.sh"
  rm -f "$W/code"; ( /bin/sh "$S/lynx-swap-update.sh"; echo $? > "$W/code" ) &
  python3 -c "import remote_control as r; print(r.Client(r.default_discovery()).call('app.quit', {'discard': True}))"
  for k in $(seq 60); do kill -0 "$pid" 2>/dev/null || break; sleep 1; done; say "the old one ended after $k s"
  after "$1" "$T"; echo "the script's exit code (= open's): $(cat "$W/code" 2>/dev/null || echo 'still running')"
  syslog "$t" "$1"; keep "$1"
}
swap plain "" 0
swap project "$HOME/My 'song' ü.lynx" 0
swap quarantine "" 1
stop
echo; grep '^RESULT' "$out/run.log"
exit 0
