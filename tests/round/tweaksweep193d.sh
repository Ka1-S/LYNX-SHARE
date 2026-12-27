#!/usr/bin/env bash
# Round 193d: moves every control of every page of LYNX's own plugins and lists those that report no last tweaked parameter.
# One process per plugin (three at a time), so that one that runs out of time or memory doesn't take the others along.
set -uo pipefail
mkdir -p "$OUT/each"
"$APP" --tweaksweep193d "$OUT/names.txt" @list || exit 1
export APP OUT
one() {
    local name="$1" file="$OUT/each/$(tr -c 'A-Za-z0-9\n' _ <<< "$1")"
    /usr/bin/env bash -c 'ulimit -v 12000000; exec timeout 1200 "$0" "$@"' "$APP" --tweaksweep193d "$file.tsv" "$name" > "$file.log" 2>&1
    echo "$? $name" >> "$OUT/exits.txt"
}
export -f one
tr '\n' '\0' < "$OUT/names.txt" | xargs -0 -P 3 -I{} bash -c 'one "$1"' _ {}
head -1 "$(ls "$OUT"/each/*.tsv | grep -v -- '-now' | head -1)" > "$OUT/summary.tsv"
for f in "$OUT"/each/*.tsv; do awk -F'\t' -v s="$OUT/summary.tsv" -v d="$OUT/silent.tsv" '/^plugin\tpages/{part=1;next} /^plugin\tpage\t/{part=2;next} /^swept/||NF<2{next} part==1&&$2!~/own/{print>>s} part==2{print>>d}' "$f"; done
echo "$(wc -l < "$OUT/names.txt") plugins, not finished:"; grep -v '^0 ' "$OUT/exits.txt"
cat "$OUT/summary.tsv"
# a silent control that isn't in the known list is red, and a listed one that isn't silent any more (silent-knobs.py ... --write makes the list anew)
python3 tests/round/silent-knobs.py "$OUT/silent.tsv" tests/round/silent-knobs.txt; new=$?
! grep -qv '^0 ' "$OUT/exits.txt" && [[ $new == 0 ]]
