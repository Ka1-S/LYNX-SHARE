# shared by cause.sh and route.sh
here=$(cd "$(dirname "$0")" && pwd); out=$PWD/out; W=$RUNNER_TEMP/w2; mkdir -p "$out" "$W"
S="$HOME/Library/Application Support/LYNX"; A=/Applications/LYNX.app
say() { echo "$(date +%T) $*"; }
procs() { ps -axo pid,ppid,pgid,lstart,command | grep '[/]MacOS/LYNX' | grep -v -- '--browser-indexer'; } # (LYNX's own browser indexer is no second LYNX)
stop() { local p; p=$(ps -axo pid,command | awk '/\/MacOS\/LYNX/ && !/awk/ {print $1}'); [ -n "$p" ] && kill -9 $p; sleep 2; }
fetch() { # <version>: $W/<version>.dmg and .app
  local v=$1; [ -d "$W/$v.app" ] && return; mkdir -p "$W/$v" "$W/$v.m"
  for f in "LYNX-$v-beta-macos-universal.dmg" SHA256SUMS.txt; do curl -fsSL --retry 4 -o "$W/$v/$f" "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v$v-beta/$f" || exit 1; done
  (cd "$W/$v" && grep " \*\{0,1\}LYNX-$v-beta-macos-universal.dmg\$" SHA256SUMS.txt | shasum -a 256 -c -) || exit 1
  mv "$W/$v/LYNX-$v-beta-macos-universal.dmg" "$W/$v.dmg"
  hdiutil attach -nobrowse -readonly -mountpoint "$W/$v.m" "$W/$v.dmg" > /dev/null || exit 1
  ditto "$W/$v.m/LYNX.app" "$W/$v.app"; hdiutil detach "$W/$v.m" > /dev/null
}
sum() { shasum -a 256 "$1/Contents/MacOS/LYNX" | cut -c1-16; }
indexers() { # <name>: a browser indexer whose LYNX is gone (its parent is then launchd, ppid 1) is a finding, not a fault of the check;
  # the indexer looks at its parent every 2 s (BrowserComponent.cpp waitForParentEnd), so a few seconds after its LYNX it must be gone
  local o; o=$(ps -axwwo pid=,ppid=,lstart=,command= | awk '$2 == 1 && /--browser-indexer/ && !/awk/')
  echo "-- browser indexers whose LYNX is gone (ppid 1):"; echo "${o:-   none}"
  [ -z "$o" ] && echo "RESULT $1-indexer: ok" || echo "RESULT $1-indexer: FAIL (an indexer outlived its LYNX)"
}
watch() { # <pid> <file>: 60 s long, each 0.1 s, what is in LYNX's process group, and the script wherever it is
  local k; for k in $(seq 300); do echo "-- $(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
    ps -axwwo pid=,ppid=,pgid=,stat=,command= | awk -v g="$1" '($3 == g || /lynx-swap-update/) && !/awk/ {print substr($0, 1, 170)}'; sleep 0.1; done > "$2"
}
route() { # <name> <the old app> <project or ""> <dirty or ""> <back | gone>: opened as the Finder does, updated through its own bar
  local name=$1 pid k rc watcher now want
  echo; echo "== $name"; stop; rm -rf "$S" "$A"*; mkdir -p "$out/$name" "$(dirname "$A")"
  ditto "$2" "$A"
  if [ -n "${PROFILE:-}" ]; then mkdir -p "$S"; cp "$here"/profile/* "$S/"; printf '%s\n' "$PROFILE" > "$S/whats-new-shown.txt"; printf '%s\n' "$PROFILE" > "$S/defaults-seen.txt"; fi # (a used profile)
  local env=(--env "LYNX_UPDATE_URL=http://127.0.0.1:8765/releases.json"); [ -n "${WAY:-}" ] && env+=(--env "DYLD_INSERT_LIBRARIES=$W/way.dylib" --env "WAY=$WAY" --env "WAY_LOG=$out/$name/way.txt")
  [ -n "${LYNX_PROFILE_DIR:-}" ] && { mkdir -p "$LYNX_PROFILE_DIR"; env+=(--env "LYNX_PROFILE_DIR=$LYNX_PROFILE_DIR"); }
  [ -n "${TRACE:-}" ] && trace "$out/$name/trace.txt"
  if [ -n "$3" ]; then /usr/bin/open -n ${env[@]+"${env[@]}"} "$A" --args "$3" --demo; else /usr/bin/open -n ${env[@]+"${env[@]}"} "$A" --args --demo; fi; echo "open: $?"
  for k in $(seq 60); do pid=$(ps -axwwo pid=,command= | grep -F "$A/Contents/MacOS/LYNX" | grep -v grep | awk '{print $1}' | head -1); [ -n "$pid" ] && break; sleep 1; done
  sleep 3
  # (the watcher starts when the new app is staged: until then nothing is of interest)
  ( while [ ! -d "$A.update" ] && kill -0 "$pid" 2>/dev/null; do sleep 0.3; done; watch "$pid" "$out/$name/group.ps" ) & watcher=$!
  if [ -n "${BEFORE:-}" ]; then BOX="$W/box" python3 "$here/drive.py" "$out/$name" "${4:-clean}" "$BEFORE"; else BOX="$W/box" python3 "$here/drive.py" "$out/$name" $4; fi; rc=$?; echo "drive.py: $rc" # (BEFORE: a script run just before "Restart now")
  for k in $(seq 300); do kill -0 "$pid" 2>/dev/null || break; sleep 0.1; done; say "the old one ($pid) has ended"
  local t; t=$(date -v-4S '+%Y-%m-%d %H:%M:%S'); sleep 14; [ -n "${TRACE:-}" ] && untrace
  [ -n "${TRACE:-}" ] && sudo log show --start "$t" --end "$(date -v-9S '+%Y-%m-%d %H:%M:%S')" --info --debug --style compact 2>/dev/null | cut -c1-400 | gzip > "$out/$name/system.log.gz"
  gzip -f "$out/$name/trace.txt.es" 2>/dev/null
  cat "$out/$name/way.txt" 2>/dev/null
  [ -n "${TRACE:-}" ] && echo "-- every start, signal and end from 0.5 s before the script to 3 s after LYNX ($pid):"
  [ -n "${TRACE:-}" ] && python3 "$here/last.py" "$out/$name/trace.txt" "$pid"
  procs || echo "   (no LYNX)"
  kill -0 "$pid" 2>/dev/null || indexers "$name" # (the old one ended: the swap, or the rollback)
  ls -la "$(dirname "$A")" | grep -i lynx; echo "-- update-swap.log:"; cat "$S/update-swap.log" 2>/dev/null || echo "(none)"
  now=$(sum "$A"); want=$(sum "$W/0.1.35.1.app"); echo "program $now, the released 0.1.35.1 is $want; Info.plist says $(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$A/Contents/Info.plist")"
  screencapture -x "$out/$name/after.png"; cp "$S"/*.log "$S"/*.txt "$S/lynx-swap-update.sh" "$out/$name/" 2>/dev/null
  cp "$HOME"/Library/Logs/DiagnosticReports/* "$out/$name/" 2>/dev/null; ls "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports 2>/dev/null | grep -iE 'lynx|sh[-_]' | sed 's/^/crash report: /'
  if [ $rc != 0 ]; then kill "$watcher" 2>/dev/null; echo "RESULT $name: FAIL, never got to Restart now (drive.py $rc)"; return 3; fi
  local good=1; [ $rc = 0 ] || good=0
  if [ "$5" = back ]; then
    [ "$now" = "$want" ] || { echo "  not replaced"; good=0; }
    procs > /dev/null || { echo "  not running"; good=0; }
    [ -e "$A.update" ] && { echo "  LYNX.app.update is still there"; good=0; }
    grep -q ' swapped$' "$S/update-swap.log" 2>/dev/null || { echo "  the log in $S does not say swapped"; good=0; }
    [ -e "$S/update-swap-result.txt" ] && { echo "  a note for the next start is left"; good=0; }
    [ -z "$3" ] || procs | grep -qF "LYNX $3" || { echo "  the project was not opened"; good=0; }
    [ -z "$4" ] || grep -q '"bpm": *97' "$3" || { echo "  the change was not saved"; good=0; }
    [ $good = 1 ] && echo "RESULT $name: replaced, LYNX is back" || echo "RESULT $name: FAIL"
  else
    [ "$now" != "$want" ] && ! procs > /dev/null && [ $rc = 0 ] && echo "RESULT $name: not replaced, no LYNX (as in 0.1.35)" || echo "RESULT $name: it worked, or never got there"
    echo "-- result file: $(cat "$S/update-swap-result.txt" 2>/dev/null || echo none)"
  fi
  kill "$watcher" 2>/dev/null; wait "$watcher" 2>/dev/null
  # the group: every line once, with the first and the last time it was seen
  awk '/^-- /{t=$2; next} {if (!($0 in a)) {a[$0]=t; o[++n]=$0} z[$0]=t} END {for (i=1;i<=n;i++) print a[o[i]], z[o[i]], o[i]}' "$out/$name/group.ps" 2>/dev/null | cut -c1-200
}

trace() { # <file>: every program started, every signal and every end, with the sender (System Integrity Protection is off on GitHub's Macs)
  sudo dtrace -q -o "$1" -n '
    proc:::exec-success { printf ("%Y.%03d exec   %d %s parent %d: %s\n", walltimestamp, (walltimestamp / 1000000) % 1000, pid, execname, ppid, curpsinfo->pr_psargs); }
    proc:::signal-send  { printf ("%Y.%03d signal %d by %d %s -> %d %s\n", walltimestamp, (walltimestamp / 1000000) % 1000, args[2], pid, execname, args[1]->pr_pid, args[1]->pr_fname); }
    proc:::exit         { printf ("%Y.%03d exit   %d %s how %d\n", walltimestamp, (walltimestamp / 1000000) % 1000, pid, execname, args[0]); }' > "$1.err" 2>&1 &
  sudo eslogger signal exec exit > "$1.es" 2> "$1.es.err" &
  sleep 4; head -3 "$1.err" "$1.es.err"
}
untrace() { local p; for p in $(pgrep -x dtrace) $(pgrep -x eslogger); do sudo kill -INT "$p"; done; sleep 2; }

serve() { # the real release list (LYNX asks without a login: HTTP 403 when the runner's address is over the limit); an own step of
  # the workflow has fetched it, only the public list lies in the folder
  mkdir -p "$W/list"; cp "$RUNNER_TEMP/releases.json" "$W/list/" || exit 1
  # (python3 -I: nothing of the checkout's folders is imported; up to 30 s: a fresh Python on the runner starts slowly, 2 s were too
  # few in run 52180256426; what the server says goes to serve.log)
  python3 -I -m http.server 8765 --bind 127.0.0.1 --directory "$W/list" > "$out/serve.log" 2>&1 &
  local k; for k in $(seq 30); do curl -fsS -o /dev/null http://127.0.0.1:8765/releases.json 2>/dev/null && break; sleep 1; done
  curl -fsS http://127.0.0.1:8765/releases.json | python3 -c 'import json,sys; print("the list:", [r["tag_name"] for r in json.load(sys.stdin)][:3])' || { cat "$out/serve.log"; exit 1; }
}
