#!/usr/bin/env bash
# Round 193a: notes from the window and from a keyboard at once, on the normal build, five times (src/MidiQueue193aCheck.inc)
set -u
rc=0
for k in 1 2 3 4 5; do
    timeout 300 "$APP" --midiqueue193atest "$OUT/$k.txt" > "$OUT/$k.log" 2>&1 || rc=1
    cat "$OUT/$k.txt"; grep -q '^result=OK' "$OUT/$k.txt" || rc=1
done
exit "$rc"
