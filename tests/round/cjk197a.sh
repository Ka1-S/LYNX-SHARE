#!/usr/bin/env bash
# Round 197a: LYNX's own CJK face holds every character of the ja / ko / zh-Hans / zh-Hant tables (the app's check round190zpA).
# With LYNX_CI_BASE the base too: R6 at 4d2e9a9e23 lacked 仮 坛 帖 迅 壇 from 197a's texts (expected red there).
set -uo pipefail
bad=0
for who in base head; do
    app="$APP"; [[ $who == base ]] && app="${BASE_APP:-}"; [[ -n "$app" ]] || continue
    timeout 900 xvfb-run -a -s "-screen 0 1600x900x24" "$app" --round190zpatest "$OUT/$who-zpa.txt" > "$OUT/$who-zpa.log" 2>&1
    echo "$who exit $?: $(tail -n 1 "$OUT/$who-zpa.txt")"
    grep -aE '^FAIL' "$OUT/$who-zpa.txt" | cut -c1-300
    [[ $who == head ]] && { grep -q '^round190zpA=OK' "$OUT/head-zpa.txt" || bad=1; }
done
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"; exit $bad
