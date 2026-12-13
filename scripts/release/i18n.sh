#!/usr/bin/env bash
# Translation checks after a merge (round 190yh: the rollups' i18n.sh, in the repository): duplicate keys per table, the
# generated header unchanged after tools/make_i18n.py, tools/i18n_tool.py lint of every language, the pending keys and the
# number of strings per table. Exit 1 on a duplicate, a lint problem or a header that changed.
#   scripts/release/i18n.sh
set -u
cd "$(dirname "$0")/../.." || exit 2
bad=0
for f in resources/i18n/*.txt; do
    d=$(grep -oE '^"([^"\\]|\\.)*"' "$f" | sort | uniq -d | wc -l)
    [ "$d" != 0 ] && { echo "DUP $f $d"; bad=1; }
done
python3 tools/make_i18n.py > /dev/null 2>&1
changed=$(git status --short src/ui | wc -l); echo "make_i18n: $changed changed files under src/ui"; [ "$changed" != 0 ] && bad=1
for f in resources/i18n/*.txt; do
    l=$(basename "$f" .txt); r=$(python3 tools/i18n_tool.py lint "$l" 2>&1 | tail -1); echo "$r"
    echo "$r" | grep -qE ' 0 missing, 0 problem' || bad=1
done
echo "pending: $( (cat resources/i18n/pending.keys 2> /dev/null || true) | grep -vcE '^\s*(#|$)')"
for f in resources/i18n/*.txt; do echo -n "$(basename "$f" .txt)=$(grep -vcE '^\s*(#|$)' "$f") "; done; echo
exit $bad
