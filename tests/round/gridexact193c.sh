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
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who $pct%: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 10
    win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    for k in 1 2 3; do shown && break; xdotool key F5; sleep 1.5; done
    shown || { echo "$who $pct%: F5 did not bring up the Playlist"; kill "$pid"; return 2; }
    xdotool mousemove 2 2; xdotool key F6; sleep 1 # (the Channel rack floats over the Playlist's first bars, where the wheel and the pictures are: hidden, as a user does)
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
            # (a picture of the snap box itself: the 3 snap values of a zoom must be 3 different pictures)
            xdotool mousemove 2 2; sleep 1
            import -window root -crop "${bw}x${bh}+${bx}+${by}" +repage "$O/z$z-s$s2-box.png"
            import -window root -crop "700x300+${gx}+${gy}" +repage "$O/z$z-s$s2.png"
        done
        # back to the first snap value for the next zoom: the wheel up over the box, past its first option
        xdotool mousemove $((bx + bw / 2)) $((by + bh / 2)); sleep 0.3
        for k in $(seq 1 12); do xdotool click 4; sleep 0.15; done
    done
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    return 0
}
differ() { # <dirA> <dirB>: how many of the 9 pictures differ (and the pixel counts); a missing picture or one compare
    # cannot read or size-match counts as 99 (red), never as equal
    local n=0 f g a rc
    for z in 0 1 2; do for s2 in 0 1 2; do
        f="$1/z$z-s$s2.png"; g="$2/z$z-s$s2.png"
        if [[ ! -s "$f" || ! -s "$g" ]]; then n=$((n + 99)); printf 'z%s-s%s missing; ' "$z" "$s2" >&2; continue; fi
        a="$(compare -metric AE "$f" "$g" null: 2>&1)"; rc=$?
        case $rc in
            0) printf 'z%s-s%s 0; ' "$z" "$s2" >&2 ;;
            1) n=$((n + 1)); printf 'z%s-s%s %s; ' "$z" "$s2" "${a%% *}" >&2 ;;
            *) n=$((n + 99)); printf 'z%s-s%s compare failed (%s); ' "$z" "$s2" "$rc" >&2 ;;
        esac
    done; done
    echo "$n"
}
steps() { # <dir>: did the zoom and the snap really change? (z0/z1/z2 at the first snap differ; the box shows 3 values per zoom)
    local d="$1" ok=1 z
    for p in "0 1" "1 2" "0 2"; do set -- $p
        compare -metric AE "$d/z$1-s0.png" "$d/z$2-s0.png" null: > /dev/null 2>&1; [[ $? -eq 1 ]] || { echo "zoom $1 and $2 look the same"; ok=0; }
    done
    for z in 0 1 2; do for p in "0 1" "1 2" "0 2"; do set -- $p
        compare -metric AE "$d/z$z-s$1-box.png" "$d/z$z-s$2-box.png" null: > /dev/null 2>&1; [[ $? -eq 1 ]] || { echo "zoom $z: the snap box looks the same at snap $1 and $2"; ok=0; }
    done; done
    [[ $ok -eq 1 ]]
}
: > "$OUT/table.txt"
[[ -n "${BASE_APP:-}" ]] || { echo "needs LYNX_CI_BASE (the commit before the extra)"; exit 1; }
red=0
for pct in 100 150; do
    pictures head "$APP" "$pct" || red=2
    pictures base "$BASE_APP" "$pct" || red=2
    pictures headon "$APP" "$pct" "gridFollowsSnap=1" || red=2
    for w in head base; do why="$(steps "$OUT/$w-$pct")" || { echo "$pct% $w: $why: the 9 pictures prove nothing" | tee -a "$OUT/table.txt"; red=1; }; done
    off="$(differ "$OUT/head-$pct" "$OUT/base-$pct" 2> "$OUT/off-$pct.txt")"
    on="$(differ "$OUT/headon-$pct" "$OUT/base-$pct" 2> "$OUT/on-$pct.txt")"
    echo "$pct%: extra off, head vs base: $off of 9 pictures differ ($(cat "$OUT/off-$pct.txt")); extra on (control), head vs base: $on of 9 differ ($(cat "$OUT/on-$pct.txt"))" | tee -a "$OUT/table.txt"
    [[ "$off" -eq 0 ]] || red=1
    [[ "$on" -gt 0 ]] || { echo "$pct%: the control saw no difference: this proves nothing" | tee -a "$OUT/table.txt"; red=1; }
done
cat "$OUT/table.txt"
exit $red
