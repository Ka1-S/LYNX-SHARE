#!/usr/bin/env bash
# round 192c: every control of every designed page: the places painted again give the whole page's picture
set -uo pipefail
timeout 1500 "$APP" --round192cplaces "$OUT/places.txt" > /dev/null 2>&1; rc=$?
cat "$OUT/places.txt"; exit $rc
