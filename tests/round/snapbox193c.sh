#!/usr/bin/env bash
# Round 193c (#590, on 804abca604): the Piano roll at 800 and 1000 px with every snap option in turn, in English, German and
# Russian (LYNX --snapbox193cshot, src/Round193cCheck.inc): the width each option's text needs against the box's, and a
# picture of each width with the longest option shown. Exit 1 when any option is cut or the scale box is hidden.
set -uo pipefail
rc=0
for lang in en de ru; do
    timeout 120 "$APP" --snapbox193cshot "$OUT/$lang" --lang "$lang" > "$OUT/$lang.log" 2>&1
    echo "== $lang"; sed "s/^/$lang | /" "$OUT/$lang.txt" 2> /dev/null || { echo "$lang: no report"; rc=1; }
    grep -q "CUT\|HIDDEN" "$OUT/$lang.txt" 2> /dev/null && rc=1
done
exit $rc
