#!/usr/bin/env bash
# Round 193c, issue #591: with the extra "Grid lines follow the snap value" OFF, is the Playlist's grid exactly as before?
# Run with LYNX_CI_BASE = the commit before the extra (b39119c8f3). The same steps on both builds, every one real input with
# xdotool (LYNX starts with --demo only so that its control API can say where the snap box and the grid are; it reads only):
# F5 brings up the Playlist when it is not shown; then for 3 zooms (as it starts, Ctrl+wheel up 2 notches over the grid, 4 more)
# and 3 snap values (as it starts, the wheel 3 notches down over the snap box, then 5 more), a picture of the grid area under
# the toolbar (700 x 300 px). At 100 % and at 150 % (ui-options.txt uiScale).
# Green: every picture of the head equals the base's, pixel for pixel. Control: the head with the extra on
# (gridFollowsSnap=1) has to differ from the base in at least one picture, else the comparison could not see the extra.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
shown() { read -r a _ w _ <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":0}}')")"; [[ "$a" -ge 0 && "$w" -gt 0 ]]; }
pictures() { # <who> <app> <percent> [ui-options line]: the 9 pictures in $OUT/<who>-<percent>/
    local who="$1" app="$2" pct="$3" O="$OUT/$1-$3" prof pid win bx by bw bh gx gy s z k s2 sx sy
    mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    printf 'uiScale=%s\n%s\n' "$pct" "${4:-}" > "$prof/LYNX/ui-options.txt"
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who $pct%: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 10
    win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    for k in 1 2 3; do shown && break; xdotool key F5; sleep 1.5; done
    shown || { echo "$who $pct%: F5 did not bring up the Playlist"; kill "$pid"; return 2; }
    s="$(python3 -c "print($pct / 100)")"
    bx=-1; for t in "Main: Line" "Snap: Line"; do read -r bx by bw bh <<< "$(rect "$(op ui.find "{\"target\":\"text:$t\"}")")"; [[ "$bx" -ge 0 ]] && break; done
    read -r gx gy _ _ <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":0}}')")"
    [[ "$bx" -ge 0 && "$gx" -ge 0 ]] || { echo "$who $pct%: the snap box or the grid was not found"; kill "$pid"; return 2; }
    read -r bx by bw bh gx gy <<< "$(python3 -c "s = $s; print(*(round(v * s) for v in ($bx, $by, $bw, $bh, $gx, $gy)))")"
    for z in 0 1 2; do
        if [[ $z -gt 0 ]]; then
            xdotool mousemove $((gx + 300)) $((gy + 40)); sleep 0.3; xdotool keydown ctrl
            for k in $(seq 1 $((z == 1 ? 2 : 4))); do xdotool click 4; sleep 0.2; done
            xdotool keyup ctrl; sleep 0.6
        fi
        for s2 in 0 1 2; do
            if [[ $s2 -gt 0 ]]; then
                xdotool mousemove $((bx + bw / 2)) $((by + bh / 2)); sleep 0.3
                for k in $(seq 1 $((s2 == 1 ? 3 : 5))); do xdotool click 5; sleep 0.2; done
            fi
            xdotool mousemove 2 2; sleep 1
            import -window root -crop "700x300+${gx}+${gy}" +repage "$O/z$z-s$s2.png"
        done
        # back to the first snap value for the next zoom: the wheel up over the box, past its first option
        xdotool mousemove $((bx + bw / 2)) $((by + bh / 2)); sleep 0.3
        for k in $(seq 1 12); do xdotool click 4; sleep 0.15; done
    done
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    return 0
}
differ() { # <dirA> <dirB>: how many of the 9 pictures differ (and the pixel counts)
    local n=0 f a
    for f in "$1"/z*-s*.png; do
        a="$(compare -metric AE "$f" "$2/$(basename "$f")" null: 2>&1 | awk '{print int($1)}')"
        [[ "$a" -gt 0 ]] && n=$((n + 1))
        printf '%s %s; ' "$(basename "$f" .png)" "$a" >&2
    done
    echo "$n"
}
: > "$OUT/table.txt"
[[ -n "${BASE_APP:-}" ]] || { echo "needs LYNX_CI_BASE (the commit before the extra)"; exit 1; }
red=0
for pct in 100 150; do
    pictures head "$APP" "$pct" || red=2
    pictures base "$BASE_APP" "$pct" || red=2
    pictures headon "$APP" "$pct" "gridFollowsSnap=1" || red=2
    off="$(differ "$OUT/head-$pct" "$OUT/base-$pct" 2> "$OUT/off-$pct.txt")"
    on="$(differ "$OUT/headon-$pct" "$OUT/base-$pct" 2> "$OUT/on-$pct.txt")"
    echo "$pct%: extra off, head vs base: $off of 9 pictures differ ($(cat "$OUT/off-$pct.txt")); extra on (control), head vs base: $on of 9 differ ($(cat "$OUT/on-$pct.txt"))" | tee -a "$OUT/table.txt"
    [[ "$off" -eq 0 ]] || red=1
    [[ "$on" -gt 0 ]] || { echo "$pct%: the control saw no difference: this proves nothing" | tee -a "$OUT/table.txt"; red=1; }
done
cat "$OUT/table.txt"
exit $red
