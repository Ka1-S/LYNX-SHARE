#!/usr/bin/env bash
# Round 197a: LYNX's own CJK face holds every character of the ja / ko / zh-Hans / zh-Hant tables (the app's check round190zpA).
# Red-first by itself: the base (LYNX_CI_BASE, an R6 head before this fix) must be red, its report naming characters of 197a's texts that
# the face lacked (仮 坛 帖 迅 壇); the head must be green. Without a base build nothing is known (exit 2).
set -uo pipefail
[[ -n "${BASE_APP:-}" ]] || { echo "no base build (LYNX_CI_BASE): the red side is missing -- nothing is known (not green)"; exit 2; }
bad=0
for who in base head; do
    app="$APP"; [[ $who == base ]] && app="$BASE_APP"
    timeout 900 xvfb-run -a -s "-screen 0 1600x900x24" "$app" --round190zpatest "$OUT/$who-zpa.txt" > "$OUT/$who-zpa.log" 2>&1
    echo "$who exit $?: $(tail -n 1 "$OUT/$who-zpa.txt")"
    grep -aE '^FAIL' "$OUT/$who-zpa.txt" | cut -c1-300
done
grep -q '^round190zpA=OK' "$OUT/head-zpa.txt" || { echo "FAIL head: round190zpA is not OK"; bad=1; }
named="$(grep -aE '^FAIL' "$OUT/base-zpa.txt" | grep -oE '仮|坛|帖|迅|壇' | sort -u | paste -sd' ')"
if grep -q '^round190zpA=OK' "$OUT/base-zpa.txt" || [[ -z "$named" ]]; then
    echo "FAIL the base is not red on 197a's characters (named: '${named}'): this row proves nothing"; bad=1
else
    echo "base red as expected, naming: $named"
fi
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"; exit $bad
