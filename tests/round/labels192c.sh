#!/usr/bin/env bash
# round 192c: no button of LYNX's own pages covers a section's title or a label (src/Round192cLabelCheck.inc: every page, every
# language; it also finds Sawer's page as it was). Pictures of the pages it named in every language, before and after
set -uo pipefail
timeout 300 "$APP" --round192clabeltest "$OUT/labels.txt" > /dev/null 2>&1; rc=$?
cat "$OUT/labels.txt"
for lang in en de es fr id it ja ko nl pl pt-BR ru tr zh-Hans zh-Hant; do
    for app in "${BASE_APP:-}" "$APP"; do
        [[ -n "$app" ]] || continue
        to="$OUT/$lang-$([[ "$app" == "$APP" ]] && echo after || echo before)"
        timeout 300 "$app" --lang "$lang" --editorshots "$to" --only "vintage phaser,lattice mod,aether,luxeverb,sawer" > /dev/null 2>&1 || { echo "FAIL no pictures: $to"; rc=1; }
    done
done
exit "$rc"
