#!/usr/bin/env bash
# Round 193d: the right-click menu of every control of LYNX's own plug-ins, before and after: only the controls that automation
# doesn't move (Facet EQ: a dynamic band's own times and its side chain's low frequency) lose the automation entries.
set -uo pipefail
"$APP" --tweaksweep193d "$OUT/names.txt" @list || exit 1
export OUT LYNX_SWEEP_MENUS=1
one() {
    mkdir -p "$OUT/$2"
    local file="$OUT/$2/$(tr -c 'A-Za-z0-9\n' _ <<< "$3")"
    /usr/bin/env bash -c 'ulimit -v 12000000; exec timeout 1500 "$0" "$@"' "$1" --tweaksweep193d "$file.tsv" "$3" > "$file.log" 2>&1
    echo "$? $2 $3" >> "$OUT/exits.txt"
}
export -f one
while read -r name; do printf '%s\0%s\0%s\0' "$BASE_APP" base "$name" "$APP" head "$name"; done < "$OUT/names.txt" | xargs -0 -n 3 -P 4 bash -c 'one "$1" "$2" "$3"' _
echo "$(wc -l < "$OUT/names.txt") plug-ins, twice each; not finished:"; grep -v '^0 ' "$OUT/exits.txt"
python3 tests/round/deadclips193d.py "$OUT/base" "$OUT/head"; rc=$?
[[ $rc == 0 ]] && ! grep -qv '^0 ' "$OUT/exits.txt"
