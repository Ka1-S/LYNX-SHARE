#!/usr/bin/env bash
# Round 193d (issue #441): the portable zip unpacked and swapped in, the bar's words, and the restart that waits for a recording or an
# export. The whole way on Windows: .github/workflows/updater-windows.yml, "portable". Pictures in $OUT.
set -uo pipefail
timeout 600 "$APP" --portable193dtest "$OUT/head.txt" "$OUT/head"; echo "head exit $?"
[[ -f "$OUT/head.txt" ]] && { grep -c '^ok' "$OUT/head.txt"; grep '^FAIL' "$OUT/head.txt" | cut -c1-300; }
[[ -s "$OUT/head.txt" ]] && grep -q '^portable193d=OK' "$OUT/head.txt"
