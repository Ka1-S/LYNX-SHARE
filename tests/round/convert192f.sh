#!/usr/bin/env bash
# Round 192f (#577, #548): Convert audio files with 352.8 and 384 kHz, every format read back; the build before the repair
# (BASE_APP) has to show the fault.
set -uo pipefail
one() { timeout 1200 "$1" --round193ctest "$OUT/$2.txt" > "$OUT/$2.log" 2>&1; tr -d '\r' < "$OUT/$2.txt" | grep -E " Hz (chosen|as the source)|^FAIL|^round193c=" | sed "s/^/$2: /"; }
if [[ -n "${BASE_APP:-}" ]]; then
    one "$BASE_APP" before
    grep -q "^FAIL 384000 Hz as the source to OGG" "$OUT/before.txt" || { echo "the build before the repair doesn't show the fault"; exit 1; }
fi
one "$APP" now
grep -q "^round193c=OK" "$OUT/now.txt"
