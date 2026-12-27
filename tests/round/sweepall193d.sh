#!/usr/bin/env bash
# Round 193d: the sweep over every control of LYNX's own plugins in ONE process, twice (it died with "free(): invalid pointer").
set -uo pipefail
for i in 1 2; do
    ( timeout 4000 "$APP" --tweaksweep193d "$OUT/all$i.tsv" > "$OUT/all$i.log" 2>&1; echo "$?" > "$OUT/all$i.rc" ) &
done
wait
for i in 1 2; do echo "run $i: exit $(cat "$OUT/all$i.rc"), last: $(cat "$OUT/all$i-now.txt")"; grep -a 'free()\|corrupt\|invalid' "$OUT/all$i.log"; done
[[ "$(cat "$OUT/all1.rc")$(cat "$OUT/all2.rc")" == 00 ]]
