#!/usr/bin/env bash
# round 192c: no button of LYNX's own pages covers a section's title or a label (src/Round192cLabelCheck.inc: every page, every
# language; it also finds Sawer's page as it was). The pictures at 100 and 150 % come from windows-100 and windows-150
set -uo pipefail
timeout 300 "$APP" --round192clabeltest "$OUT/labels.txt" > /dev/null 2>&1; rc=$?
cat "$OUT/labels.txt"; exit "$rc"
