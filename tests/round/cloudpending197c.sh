#!/usr/bin/env bash
# Round 197c, 192a's case: project B saved while A's upload hangs, then quit; the next start must send B (tests/round/cloud197c.py
# pendingquit). BASE_APP: R6 before the fix, which must be red; APP: this build.
set -uo pipefail
for i in 1 2 3; do
    /usr/bin/python3 -c "import aiohttp" 2> /dev/null && break
    sudo apt-get install -y -q python3-aiohttp > /dev/null 2>&1 || { sudo apt-get update -q > /dev/null 2>&1; sleep 10; }
done
/usr/bin/python3 -c "import aiohttp" || { echo "cloudpending197c: skipped, because aiohttp is missing" > "$OUT/skipped.txt"; exit 0; }
rc=0
if [[ -n "${BASE_APP:-}" ]]; then
    echo "== base (must be red)"
    timeout 600 /usr/bin/python3 tests/round/cloud197c.py pendingquit "$BASE_APP" "$OUT/base" && { echo "FAIL the base is green too"; rc=1; }
fi
echo "== head"
timeout 600 /usr/bin/python3 tests/round/cloud197c.py pendingquit "$APP" "$OUT/head" || rc=1
[[ $rc == 0 ]] && echo "cloudpending197c.sh: OK"; exit $rc
