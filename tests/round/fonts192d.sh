#!/usr/bin/env bash
# Round 192d: a check with pictures finds a CJK font.
set -uo pipefail
fc-list :lang=ko family | sort -u | tee "$OUT/fonts-ko.txt"; grep -q "Noto Sans CJK" "$OUT/fonts-ko.txt" || { echo "no CJK font"; exit 1; }
scripts/editor-pictures.sh "$APP" "$OUT/pictures" | tail -n 3
exit "${PIPESTATUS[0]}"
