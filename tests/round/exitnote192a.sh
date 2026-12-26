#!/usr/bin/env bash
# Round 192a, issue #572 (tools/ci-round-linux.sh tests/round/exitnote192a.sh): exit() called by a library is named in the
# session file, with the last X error; a clean end and a forked child leave nothing.
set -uo pipefail
LYNX_PROFILE_DIR="$TMPDIR/profile" timeout 900 "$APP" --qa190rbtest "$OUT/qa190rb.txt" > "$OUT/qa190rb.log" 2>&1
rc=$?; echo "exit $rc"; grep -E 'exit\(\)|Exit with|none of round 192a|Display connection|Xlib ends|^qa190rb=' "$OUT/qa190rb.txt"
ok=0; [ $rc = 0 ] && [ "$(grep -cE '^ok.*(exit\(\)|Xlib ends|Display connection|Exit with)' "$OUT/qa190rb.txt")" -ge 8 ] && grep -q '^ok.*none of round 192a' "$OUT/qa190rb.txt" && grep -q '^qa190rb=OK' "$OUT/qa190rb.txt" || ok=1
# Red, as it was before: exit() with nobody watching leaves a session that says nothing
mkdir -p "$OUT/before"; "$APP" --qa190rfchild exit "$OUT/before" > /dev/null 2>&1; echo "exit() as before: exit $?, steps: $(grep -c '^step=' "$OUT/before/session.txt")"
grep -q 'exit called' "$OUT/before/session.txt" && ok=1
# A real-time thread that never pauses, under the limit RealtimeKit and PipeWire set: before, the kernel ends the process (137).
# (setpriv, not a second sudo: its login session puts the real-time permission back to none)
for m in rtlimit-before rtlimit; do
  mkdir -p "$OUT/$m"; chmod 777 "$OUT/$m"
  sudo prlimit --rtprio=80:80 setpriv --reuid="$(id -u)" --regid="$(id -g)" --init-groups env DISPLAY="${DISPLAY:-}" HOME="$HOME" LYNX_PROFILE_DIR="$TMPDIR/profile" timeout 60 "$APP" --qa190rfchild "$m" "$OUT/$m" > "$OUT/$m/log" 2>&1; rc=$?
  echo "$m: exit $rc; $(grep -h '^step=' "$OUT/$m/session.txt" | tail -1)"
  case "$m:$rc" in rtlimit-before:137|rtlimit:0) ;; *) ok=1;; esac
done
grep -q "worked without a pause" "$OUT/rtlimit/session.txt" || ok=1
# LYNX's own ways to end write nothing: its window closed, and a command-line mode
sudo apt-get install -y -q openbox wmctrl > /dev/null || exit 2
openbox > /dev/null 2>&1 & wm=$!
export LYNX_PROFILE_DIR="$TMPDIR/profile2" LYNX_OFFLINE=1
"$APP" > "$OUT/app.log" 2>&1 & p=$!
for i in $(seq 60); do find "$LYNX_PROFILE_DIR" -name 'session-*.txt' 2>/dev/null | xargs -r grep -l 'start-up finished' | grep -q . && break; sleep 1; done
echo "session after $i s:"; find "$LYNX_PROFILE_DIR" -name 'session-*.txt' -exec cat {} \;
sleep 3; wmctrl -l; for w in $(wmctrl -l | awk '{print $1}'); do wmctrl -i -c "$w"; done
for i in $(seq 30); do kill -0 $p 2>/dev/null || break; sleep 1; done
if kill -0 $p 2>/dev/null; then echo "FAIL the window's close button did not end LYNX"; kill -9 $p; ok=1; else wait $p; echo "window closed: exit $? after $i s"; fi
echo 'LYNX+0x1000' > "$OUT/frames.txt"; timeout 60 "$APP" --symbolize "$OUT/frames.txt" "$OUT/frames-out.txt" > /dev/null 2>&1; echo "a command-line mode: exit $?"
left="$(grep -rl 'exit called' "$LYNX_PROFILE_DIR" 2>/dev/null; find "$LYNX_PROFILE_DIR" -name 'session-*.txt'; find "$LYNX_PROFILE_DIR" -name 'crash-history.log')"
[ -z "$left" ] && echo "nothing written about an exit, no session left" || { echo "FAIL left: $left"; ok=1; }
kill "$wm" 2> /dev/null
exit $ok
