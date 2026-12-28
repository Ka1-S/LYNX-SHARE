#!/usr/bin/env bash
# Rounds 192b and 193a: Cancel, clicked while an export waits for a Soundfont font that still loads (tests/round/slowopen193a.c: 48 sample files, each
# 2.5 s late), then the same export to its end. A fresh LYNX and profile each time, Cancel 1, 2, 3... seconds after the export's box is up. Right: the box gone
# within 3 s, LYNX alive, no thread killed by force, no file left (tests/round/exportfreeze192b.py), and every note in the export after it
# (fontwait193a.py, against an export with the font loaded at once). The export after it has to take 20 s or more: else the font was there already
# and nothing is proven. Environment: APP, OUT, DISPLAY (with a window manager), TIMES (10), LABEL, WANT (right | wrong: every try dies or hangs).
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"; work="$(mktemp -d)"; mkdir -p "$OUT"; label="${LABEL:-new}"; times="${TIMES:-10}"
cc -shared -fPIC -O2 -o "$work/slowopen.so" "$here/tests/round/slowopen193a.c" -ldl || exit 2
python3 "$here/tests/round/fontwait193a.py" make "$work/set" || exit 2
export LYNX_FILE_DIALOG=builtin LYNX_OFFLINE=1 LYNX_NO_FL=1
start() { # <file> <late ms, or nothing>
    { echo '#!/bin/bash'; [ -n "$2" ] && echo "export LD_PRELOAD='$work/slowopen.so' LYNX_SLOWOPEN_MATCH=/slowlib/ LYNX_SLOWOPEN_MS=$2"; echo "exec '$APP' \"\$@\""; } > "$1"; chmod +x "$1"
}
row() { python3 "$here/tests/round/exportfreeze192b.py" "$here" "$@"; }
mkdir -p "$OUT/$label-reference"; start "$OUT/$label-reference/lynx.sh" ""
if [ "${WANT:-right}" = right ]; then
    KEEP="$work/reference.wav" row "$OUT/$label-reference/lynx.sh" "$OUT/$label-reference" "$label-reference" --project "$work/set/song.lynx" --rounds 1 > "$OUT/$label-reference/row.log" 2>&1
    [ -s "$work/reference.wav" ] || { echo "no reference export"; tail -5 "$OUT/$label-reference/row.log"; exit 1; }
fi
good=0; proven=0
for k in $(seq "$times"); do
    d="$OUT/$label-$k"; mkdir -p "$d"; start "$d/lynx.sh" 2500; rm -f "$work/after.wav"
    KEEP="$work/after.wav" row "$d/lynx.sh" "$d" "$label-$k" --project "$work/set/song.lynx" --rounds 2 --every 2 --then cancel --after "$k" > "$d/row.log" 2>&1; rc=$?
    grep "^$label-$k {" "$d/row.log" || { echo "$label-$k: NO ROW"; tail -5 "$d/row.log"; }
    late=$(grep "^$label-$k {" "$d/row.log" | sed -n 2p | python3 -c 'import json,sys; t=sys.stdin.read(); print(int(json.loads(t[t.index("{"):]).get("seconds", 0)) if "{" in t else 0)')
    notes=1; [ -s "$work/after.wav" ] && [ -s "$work/reference.wav" ] && { python3 "$here/tests/round/fontwait193a.py" check "$work/reference.wav" "$work/after.wav" | tee "$d/notes.txt"; notes=${PIPESTATUS[0]}; }
    if [ "${WANT:-right}" = wrong ]; then # (an old build: the first round, the Cancel, is what counts)
        grep "^$label-$k {" "$d/row.log" | head -1 | grep -q '"right": false' && ! grep -q '"problem"' "$d/row.log" && good=$((good + 1)); continue
    fi
    [ "${late:-0}" -ge 20 ] && proven=$((proven + 1)) || echo "$label-$k: the export after it took ${late:-0} s: the font had loaded, not proven"
    [ $rc = 0 ] && [ "$notes" = 0 ] && [ "${late:-0}" -ge 20 ] && good=$((good + 1)) || echo "$label-$k: NOT RIGHT (row $rc, notes $notes)"
done
echo "$label: ${WANT:-right} in $good of $times"
[ "$good" = "$times" ]
