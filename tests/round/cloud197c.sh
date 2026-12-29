#!/usr/bin/env bash
# Round 197c: cloud copies like a user (tests/round/cloud197c.py) against a local server; pictures and logs in $OUT.
# BASE_APP (0.1.35.1): has to be red at the first row, and with the switch off the same as this build (no connection).
set -uo pipefail
for i in 1 2 3; do
    /usr/bin/python3 -c "import aiohttp" 2> /dev/null && command -v strace > /dev/null && break
    sudo apt-get install -y -q python3-aiohttp strace > /dev/null 2>&1 || { sudo apt-get update -q > /dev/null 2>&1; sleep 10; }
done
/usr/bin/python3 -c "import aiohttp" || { echo "cloud197c: skipped, because aiohttp is missing" > "$OUT/skipped.txt"; exit 0; }
rc=0
if [[ -n "${BASE_APP:-}" ]]; then
    echo "== base: rows (must be red)"
    timeout 600 /usr/bin/python3 tests/round/cloud197c.py rows "$BASE_APP" "$OUT/base" && { echo "FAIL the base is green too"; rc=1; }
    echo "== base: switch off"
    timeout 400 /usr/bin/python3 tests/round/cloud197c.py off "$BASE_APP" "$OUT" base || rc=1
fi
echo "== head: rows"
timeout 1200 /usr/bin/python3 tests/round/cloud197c.py rows "$APP" "$OUT/head" || rc=1
echo "== head: switch off"
timeout 400 /usr/bin/python3 tests/round/cloud197c.py off "$APP" "$OUT" head || rc=1
if [[ -n "${BASE_APP:-}" ]]; then
    echo "== 0.1.35.1 against this build, switch off"
    /usr/bin/python3 tests/round/cloud197c.py compare "$OUT" || rc=1
fi
[[ $rc == 0 ]] && echo "cloud197c.sh: OK"; exit $rc
