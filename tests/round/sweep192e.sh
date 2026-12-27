#!/usr/bin/env bash
# Round 192e: a loop region and a time selection changed at every moment of the loop they play, render ahead on against off, in the
# base app (0.1.35.1 with the same check, the loop region alone) and in the head (both). Blocks of 2048: the loop is 14 of them.
set -uo pipefail
bad=0
one() { # <base|head> <pause>
    local v=$1 pause=$2 app="$APP" k
    [[ $v == base ]] && app="${BASE_APP:?}"
    for k in $(seq 0 13); do
        LYNX_PROFILE_DIR="$TMPDIR/p-$v-$pause-$k" LYNX_RENDERAHEAD_ONLY="changed while" LYNX_RENDERAHEAD_SHIFT=$k LYNX_RENDERAHEAD_PAUSE=$pause timeout 300 "$app" --renderaheadtest "$OUT/$v-$pause-$k.txt" --buffer 2048 --seconds 20 > "$OUT/$v-$pause-$k.log" 2>&1
        grep -q '^result=OK' "$OUT/$v-$pause-$k.txt" || { echo "$v, pause $pause, shift $k: not OK"; [[ $v == head ]] && bad=1; }
    done
}
for pause in 40 0; do one base $pause; one head $pause; done
python3 - "$OUT" <<'P'
import re, sys
def read (v, pause, k, name):
    try: t = open (f'{sys.argv[1]}/{v}-{pause}-{k}.txt', encoding = 'utf-8').read()
    except OSError: return [None] * 4
    out = []
    for c in range (1, 5):
        m = re.search (rf'{name} changed while it plays, change {c} at block (\d+): (.*)', t)
        n = m and re.match (r'([\d.]+) % of the level, from (\S+) to (\S+) ms', m[2])
        out.append (None if m is None else (int (m[1]), float (n[1]) if n else 0.0, float (n[3]) if n else 0.0))
    return out
show = lambda x: 'missing' if x is None else f'{x[1]:7.3f} % {x[2]:6.0f} ms'
worse = 0
for pause in (40, 0):
    print (f'pause {pause} ms before each change; shift, change: loop region in the base | loop region in the head | time selection in the head')
    for k in range (14):
        rows = read ('base', pause, k, 'loop region'), read ('head', pause, k, 'loop region'), read ('head', pause, k, 'time selection')
        for c in range (4):
            a, b, r = (x[c] for x in rows)
            mark = ''
            if None in (a, b, r) or (pause and (r[1] > max (a[1], b[1]) + 3.0 or r[2] > max (a[2], b[2]) + 100.0)): mark = '   <-- MORE'; worse += 1
            print (f'  {k:2d} {c + 1}: {show (a)} | {show (b)} | {show (r)}{mark}')
print ('worse or missing:', worse)
sys.exit (1 if worse else 0)
P
[[ $? == 0 ]] || bad=1
exit $bad
