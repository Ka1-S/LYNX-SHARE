#!/usr/bin/env bash
# Round 193d: moves every control of every page of LYNX's own plugins and lists those that report no last tweaked parameter.
set -uo pipefail
timeout 9000 "$APP" --tweaksweep193d "$OUT/tweaks.tsv"; rc=$?
echo "exit $rc, last plugin: $(cat "$OUT/tweaks-now.txt" 2>/dev/null)"; cat "$OUT/tweaks.tsv"
[[ $rc -eq 0 ]] && grep -q '^swept' "$OUT/tweaks.tsv"
