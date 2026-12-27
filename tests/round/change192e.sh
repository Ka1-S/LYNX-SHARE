#!/usr/bin/env bash
# Round 192e: a loop region and a time selection changed while they play, render ahead on against off, four changes at the same
# places of the same pattern. The base app (0.1.35.1 with the same check, the loop region alone) shows what was there before.
set -uo pipefail
bad=0
for v in base head; do
    app="$APP"; [[ $v == base ]] && app="${BASE_APP:-}"
    [[ -n "$app" ]] || continue
    for b in 128 512 1024 2048; do
        for n in 1 2 3; do
            LYNX_PROFILE_DIR="$TMPDIR/p-$v-$b-$n" LYNX_RENDERAHEAD_ONLY="changed while" timeout 900 "$app" --renderaheadtest "$OUT/$v-$b-$n.txt" --buffer "$b" --seconds 15 > "$OUT/$v-$b-$n.log" 2>&1
            echo "== $v, blocks of $b, run $n"; grep -aE '^(ok|FAIL|result)|change [1-4] at|dropped' "$OUT/$v-$b-$n.txt"
            grep -q '^result=OK' "$OUT/$v-$b-$n.txt" || { [[ $v == head ]] && bad=1; }
        done
    done
done
exit $bad
