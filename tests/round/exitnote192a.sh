#!/usr/bin/env bash
# Round 192a, issue #572 (tools/ci-round-linux.sh tests/round/exitnote192a.sh): exit() called by a library is named in the
# session file, with the last X error; a clean end and a forked child leave nothing.
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
LYNX_PROFILE_DIR="$TMPDIR/profile" timeout 900 "$APP" --qa190rbtest "$OUT/qa190rb.txt" > "$OUT/qa190rb.log" 2>&1
rc=$?; echo "exit $rc"; grep -E 'exit\(\)|Exit with|none of round 192a|Display connection|Xlib ends|^qa190rb=' "$OUT/qa190rb.txt"
ok=0; [ $rc = 0 ] && [ "$(grep -cE '^ok.*(exit\(\)|Xlib ends|Display connection|Exit with)' "$OUT/qa190rb.txt")" -ge 11 ] && grep -q '^ok.*none of round 192a' "$OUT/qa190rb.txt" && grep -q '^qa190rb=OK' "$OUT/qa190rb.txt" || ok=1
# Red, as it was before: exit() with nobody watching leaves a session that says nothing
mkdir -p "$OUT/before"; "$APP" --qa190rfchild exit "$OUT/before" > /dev/null 2>&1; echo "exit() as before: exit $?, steps: $(grep -c '^step=' "$OUT/before/session.txt")"
grep -q 'exit called' "$OUT/before/session.txt" && ok=1
# The session's file is written on a thread of its own (round 192b), which ends with the process: the note has to be there 20 times
# of 20, at rest and with every processor taken four times over. The base (LYNX_CI_BASE) without the wait: none on a slow disk
notes() { # <app> <mode> <code> <what for>: how many of 20 sessions name the caller, and the median time of the whole process
  local n=0 c=0 d t i rc; : > "$OUT/times"
  for i in $(seq 20); do
    d="$(mktemp -d "$TMPDIR/notes.XXXXXX")"; t=$(date +%s%3N)
    timeout 60 "$1" --qa190rfchild "$2" "$d" > "$d/out.log" 2>&1; rc=$?; echo $(($(date +%s%3N) - t)) >> "$OUT/times"
    if [ $rc = "$3" ]; then c=$((c + 1)); elif [ $((i - c)) = 1 ]; then echo "$2: exit $rc, left: $(ls "$d" | tr '\n' ' ')"; head -n 25 "$d"/*rash* "$d/out.log" 2> /dev/null | cut -c1-200; fi # (the first of them tells why)
    grep -q "^step=.*exit called (code $3) by [^?]" "$d/session.txt" 2> /dev/null && n=$((n + 1))
  done
  echo "$4 $2: named in $n of 20, exit code $3 in $c of 20, median $(sort -n "$OUT/times" | sed -n 10p) ms, longest $(sort -n "$OUT/times" | tail -1) ms"
  named=$n; coded=$c
}
all="watched:3 thread:3 slowdisk:3 xerror:1"
for m in $all; do notes "$APP" "${m%:*}" "${m#*:}" "at rest,"; [ "$named $coded" = "20 20" ] || ok=1; done
busy=(); for _ in $(seq $((4 * $(nproc)))); do while :; do :; done & busy+=($!); done
for m in $all; do notes "$APP" "${m%:*}" "${m#*:}" "$((4 * $(nproc))) busy loops on $(nproc) processors,"; [ "$named $coded" = "20 20" ] || ok=1; done
kill "${busy[@]}"; wait "${busy[@]}" 2> /dev/null
if [ -n "${BASE_APP:-}" ]; then
  for m in $all; do notes "$BASE_APP" "${m%:*}" "${m#*:}" "without the wait, at rest,"; [ "${m%:*}" != slowdisk ] || [ "$named" = 0 ] || { echo "WRONG: should be red"; ok=1; }; done
fi
# A full disk: nothing can be written, and the process ends as fast as ever
full="$TMPDIR/full"; mkdir -p "$full"; sudo mount -t tmpfs -o size=64k,mode=777 tmpfs "$full"
"$APP" --qa190rfchild closed "$full" > /dev/null 2>&1; dd if=/dev/zero of="$full/fill" bs=1k > /dev/null 2>&1; echo "full disk: $(df --output=avail -k "$full" | tail -1) KB free"
t=$(date +%s%3N); timeout 60 "$APP" --qa190rfchild watched "$full" > /dev/null 2>&1; rc=$?; t=$(($(date +%s%3N) - t)); sudo umount "$full"
echo "full disk: exit $rc after $t ms"; [ $rc = 3 ] && [ "$t" -lt 9000 ] || ok=1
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
