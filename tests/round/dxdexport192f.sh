#!/usr/bin/env bash
# Round 192f (discussion #577): exports, stems, consolidate, Freeze and the real-time export at 352.8 and 384 kHz, the
# converter with such files (#548) and the project's video with a 384 kHz mix (#579), all read back (OUT).
set -uo pipefail
rc=0
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
one() { # switch, name in the report
    LYNX_NEEDS_FFMPEG=1 timeout 1800 "$APP" "--$1" "$OUT/$1.txt" > "$OUT/$1.log" 2>&1; echo "$1: exit $?"
    tr -d '\r' < "$OUT/$1.txt" | grep -vE '^ok   (32 bit|a |the |an |C clips|A |B |E )'; grep -q "^$2=OK" "$OUT/$1.txt" || rc=1
}
one rates192ftest rates192f; one round193ctest round193c; one round193cvtest round193cv
exit $rc
