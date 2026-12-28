#!/usr/bin/env bash
# Round 192e (issue #493): --recoverytest (its "device lost" part: the stand-in devices, row 6 a real-time export unplugged)
set -uo pipefail
LYNX_PROFILE_DIR="$TMPDIR/p-recovery" timeout 900 "$APP" --recoverytest "$OUT/recovery.txt" > "$OUT/recovery.log" 2>&1; echo "exit $?"
grep -a "device lost\|FAIL" "$OUT/recovery.txt" | cut -c1-400
grep -aq "^ok .*device lost" "$OUT/recovery.txt"
