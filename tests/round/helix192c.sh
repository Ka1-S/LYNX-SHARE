#!/usr/bin/env bash
# round 192c's own check with its pictures, then the real window's
set -uo pipefail
timeout 2400 "$APP" --round192ctest "$OUT/round192c.txt" "$OUT/shots"; rc=$?
grep -v '^ok' "$OUT/round192c.txt" | head -c 6000
python3 -m pip install --quiet --break-system-packages pillow
python3 -B tools/helix_page_shots.py --app "$APP" --out "$OUT/helix-page" || echo "pictures: some are missing"
LYNX_DOCKED_PLUGINS=1 python3 -B tools/helix_page_shots.py --app "$APP" --out "$OUT/helix-page-docked" || echo "docked pictures: some are missing"
find "$OUT/helix-page" "$OUT/helix-page-docked" -type d -name 'profile-*' -prune -exec rm -rf {} +
exit "$rc"
