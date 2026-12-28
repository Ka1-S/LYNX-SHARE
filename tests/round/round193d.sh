#!/usr/bin/env bash
# Round 193d (issue #504): its own check on this commit (has to pass) and on the base commit (kept as the red run), and the
# "same:" lines, hashes of pictures and sound of songs without a signature change, which must not differ. Pictures in $OUT.
set -uo pipefail
one() { timeout 1500 "$1" --round193dtest "$OUT/$2.txt" "$OUT/$2"; echo "$2 exit $?"; }
one "$APP" head
[[ -z "${BASE_APP:-}" ]] || one "$BASE_APP" base
for r in head base; do f="$OUT/$r.txt"; [[ -f "$f" ]] || continue; echo "== $r: $(grep -c '^ok' "$f") ok, $(grep -c '^FAIL' "$f") red"; grep '^FAIL' "$f" | cut -c1-260 | head -120; done
[[ -s "$OUT/head.txt" ]] && grep -q '^ok' "$OUT/head.txt" && ! grep -q '^FAIL' "$OUT/head.txt" || bad=1
if [[ -s "$OUT/base.txt" ]]; then
    grep '^same:' "$OUT/head.txt" > "$OUT/same-head.txt"; grep '^same:' "$OUT/base.txt" > "$OUT/same-base.txt"
    echo "same lines: $(wc -l < "$OUT/same-head.txt")"
    [[ -s "$OUT/same-head.txt" ]] && diff "$OUT/same-base.txt" "$OUT/same-head.txt" || { echo "songs without a signature change differ"; bad=1; }
fi
exit "${bad:-0}"
