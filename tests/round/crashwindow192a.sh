#!/usr/bin/env bash
# Round 192a (tools/ci-round-linux.sh tests/round/crashwindow192a.sh): what the "closed unexpectedly" window says of 17 made-up
# sessions, in English, German and Russian, with pictures; then a real start in each language on two of them, from the screen
set -uo pipefail
ok=0
for l in en de ru; do
  LYNX_OFFLINE=1 LYNX_PROFILE_DIR="$TMPDIR/check-$l" timeout 600 "$APP" --crashwindow192atest "$OUT/$l.txt" "$OUT/$l" --lang "$l" > "$OUT/$l.log" 2>&1
  rc=$?; echo "== $l: exit $rc"; cat "$OUT/$l.txt"; [ $rc = 0 ] && grep -q '^crashwindow192a=OK' "$OUT/$l.txt" && [ "$(grep -c '^ok ' "$OUT/$l.txt")" -ge 160 ] || ok=1
done
if [ -n "${BASE_APP:-}" ]; then # as it was: "while its window was opening" of a window open for an hour, and no word of not knowing
  LYNX_OFFLINE=1 LYNX_PROFILE_DIR="$TMPDIR/check-base" timeout 600 "$BASE_APP" --crashwindow192atest "$OUT/base.txt" > "$OUT/base.log" 2>&1; echo "== before: exit $?, $(grep -c '^FAIL' "$OUT/base.txt") lines red"
  grep -q '^FAIL open for an hour: and not "It happened while' "$OUT/base.txt" && grep -q '^FAIL nothing on file: it says' "$OUT/base.txt" && grep -q '^ok   opening: it says "It happened' "$OUT/base.txt" || { echo "WRONG: should be red"; ok=1; }
fi
sudo apt-get install -y -q openbox > /dev/null || exit 2
openbox > /dev/null 2>&1 & wm=$!
real() { # <language> <name> <steps...>: LYNX's own start after such a session, the whole screen
  local p="$TMPDIR/real-$1-$2" l="$1" n="$2" i s; shift 2; mkdir -p "$p"
  LYNX_OFFLINE=1 LYNX_PROFILE_DIR="$p" timeout -k 5 60 "$APP" --lang "$l" > /dev/null 2>&1 & s=$!
  for i in $(seq 40); do find "$p" -name 'session-*.txt' | grep -q . && break; sleep 1; done; sleep 5
  local folder; folder="$(dirname "$(find "$p" -name 'session-*.txt' | head -1)")"; kill -9 "$(basename "$(find "$p" -name 'session-*.txt' | head -1)" .txt | cut -d- -f2)"; wait $s 2> /dev/null
  rm "$folder"/session-*.txt; : > "$folder/session-999999999.txt"
  [ $# = 0 ] || { printf 'LYNX session\nversion=0.1.36\npid=999999999\nstart=1\n'; printf 'step=%s\n' "$@"; } > "$folder/session-999999999.txt"
  LYNX_OFFLINE=1 LYNX_PROFILE_DIR="$p" timeout -k 5 60 "$APP" --lang "$l" > /dev/null 2>&1 & s=$!
  sleep 25; import -window root "$OUT/real-$l-$n.png"; kill "$s"; wait "$s" 2> /dev/null
  echo "real start, $l, $n: $(find "$p" -name crash-history.log | wc -l) history file, picture $(stat -c %s "$OUT/real-$l-$n.png") bytes"
}
for l in en de ru; do
  real $l open "09:00:01 opening the editor of Fresh Synth" "09:00:02 editor open: Fresh Synth" "09:00:02 editor shown: Fresh Synth" "10:01:00 opened the project settings"
  real $l nothing
done
kill "$wm" 2> /dev/null
exit $ok
