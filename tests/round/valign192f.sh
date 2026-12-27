#!/usr/bin/env bash
# Round 192f (#550): the "Align to a lead vocal" window's check and its pictures (tools/ci-round-linux.sh).
set -uo pipefail
timeout 900 "$APP" --round192ftest "$OUT/valign.txt" "$OUT/valign"
cat "$OUT/valign.txt"
grep -q '^round192f=OK' "$OUT/valign.txt"
