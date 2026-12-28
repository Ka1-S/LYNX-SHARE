#!/usr/bin/env bash
# Round 193c, issue #591, by hand in the Playlist (LYNX starts with --demo only so that its control API can say where the snap
# box and the first track's lane are, and which option the box shows; every action is real input with xdotool):
#   1  a picture of the grid as it starts (snap "Main: Line", the extra off)
#   2  the wheel over the Playlist's snap box until it shows "Bar" (its last option): picture. The extra is off, so the
#      grid must be the zoom's as before (FL): the same lines as in 1
#   3  a click on the box opens its list; a click on its last item, "Grid lines follow the snap value (LYNX)": picture.
#      The grid must now draw bars only: fewer line columns than in 2
# Lines are counted along the middle row of the first track's lane (columns whose colour is not the lane's own).
# Red: 2 differs from 1, or 3 has not fewer lines than 2. With LYNX_CI_BASE (0.1.35.1, no such item) the base has to be red.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
lines() { # <png> <x> <y> <width>: the line columns along that row (runs of columns not in the row's most common colour)
    python3 -I -c '
import subprocess, sys
png, x, y, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
data = subprocess.run(["convert", png, "-crop", f"{w}x1+{x}+{y}", "+repage", "-depth", "8", "ppm:-"], check=True, capture_output=True).stdout
parts = data.split(b"\n", 3); px = parts[3]
cols = [tuple(px[i * 3:i * 3 + 3]) for i in range(w)]
fill = max(set(cols), key=cols.count)
runs, inside = 0, False
for c in cols:
    off = any(abs(a - b) > 3 for a, b in zip(c, fill))
    runs += 1 if off and not inside else 0
    inside = off
print(runs)' "$1" "$2" "$3" "$4"
}
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof pid bx by bw bh cx cy cw ch t a gx gy n0 n1 n2 shown=""
    mkdir -p "$O"; prof="$(mktemp -d)"
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 10
    # (F5 "shows, focuses or hides" the Playlist: pressed until its first lane is there; ui.find only reads)
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    for _ in 1 2 3; do read -r cx _ cw _ <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":0}}')")"; [[ "$cx" -ge 0 && "$cw" -gt 0 ]] && break; xdotool key F5; sleep 1.5; done
    bx=-1; for t in "Main: Line" "Snap: Line"; do read -r bx by bw bh <<< "$(rect "$(op ui.find "{\"target\":\"text:$t\"}")")"; [[ "$bx" -ge 0 ]] && break; done
    read -r cx cy cw ch <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":0}}')")"
    [[ "$bx" -ge 0 && "$cx" -ge 0 ]] || { echo "$who: the snap box or the lane was not found"; kill "$pid"; return 2; }
    gx=$cx; gy=$((cy + ch / 2))
    xdotool mousemove 2 2; sleep 1; import -window root "$O/1-start.png"
    xdotool mousemove $((bx + bw / 2)) $((by + bh / 2)); sleep 0.5
    for _ in $(seq 1 30); do
        read -r t a _ _ <<< "$(rect "$(op ui.find '{"target":"text:Bar"}')")"
        [[ "$t" -ge $((bx - 4)) && "$t" -le $((bx + 4)) && "$a" -ge $((by - 4)) && "$a" -le $((by + 4)) ]] && { shown=Bar; break; }
        xdotool click 5; sleep 0.25
    done
    xdotool mousemove 2 2; sleep 1; import -window root "$O/2-bar.png"
    [[ $shown == Bar ]] || { echo "$who: the box never showed Bar"; kill "$pid"; return 2; }
    xdotool mousemove $((bx + bw / 2)) $((by + bh / 2)) click 1; sleep 1.2
    import -window root "$O/3-list.png"
    # the item, clicked where the menu shows it (Up from the ticked Bar went to Beat: the runner's pictures); none (0.1.35.1):
    # the list closes and nothing changes
    read -r t a w h <<< "$(rect "$(op ui.find '{"target":"menu:Grid lines follow the snap value (LYNX)"}')")"
    if [[ "$t" -ge 0 && "$w" -gt 0 ]]; then xdotool mousemove $((t + 20)) $((a + h / 2)); sleep 0.3; xdotool mousemove $((t + w / 3)) $((a + h / 2)) click 1; sleep 1
    else echo "$who: the list has no \"Grid lines follow the snap value (LYNX)\""; xdotool key Escape; sleep 0.5; fi
    xdotool mousemove 2 2; sleep 1.2; import -window root "$O/3-after.png"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    n0="$(lines "$O/1-start.png" "$gx" "$gy" 800)"; n1="$(lines "$O/2-bar.png" "$gx" "$gy" 800)"; n2="$(lines "$O/3-after.png" "$gx" "$gy" 800)"
    local keeps=ok follows=ok
    [[ "$n1" -eq "$n0" ]] || keeps=RED
    [[ "$n2" -lt "$n1" ]] || follows=RED
    echo "$who: line columns along 800 px of the first lane: start $n0, snap Bar with the extra off $n1 (FL's zoom grid kept: $keeps), after the list's last item $n2 (bars only: $follows)" | tee -a "$OUT/table.txt"
    [[ $keeps == ok && $follows == ok ]] && return 0
    return 1
}
: > "$OUT/table.txt"
one head "$APP"; head=$?
base=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
cat "$OUT/table.txt"
echo "== head $head, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
if [[ -n "${BASE_APP:-}" && $base -ne 1 ]]; then echo "the base is not red: this proves nothing"; exit 1; fi
exit 0
