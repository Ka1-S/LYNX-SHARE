#!/usr/bin/env bash
# Round 192f (discussion #577): exports, stems, consolidate and the real-time export at 352.8 and 384 kHz, read back (OUT).
set -uo pipefail
timeout 1800 "$APP" --rates192ftest "$OUT/rates.txt" > "$OUT/app.log" 2>&1; echo "exit $?"
cat "$OUT/rates.txt"; grep -q "^rates192f=OK" "$OUT/rates.txt"
