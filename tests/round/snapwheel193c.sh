#!/usr/bin/env bash
# Round 193c, issue #590: the wheel over an editor's snap box, by hand. LYNX starts (--demo only so that its control API can
# say where the box is: tests/round/ctl193c.py), the pointer goes to the right end of the Playlist's snap box (where a box that
# gets narrower leaves the pointer behind) and the wheel turns 10 notches down with xdotool; then the same in the Piano roll.
# Pictures of the screen before and after, the pointer parked away both times, show
#   the box stepped            the box's own picture changed (else the wheel did nothing and this proves nothing)
#   the tools stayed           the 360 px of toolbar to the right of the box are the same picture
#   the view stayed            the tracks / keys under the toolbar are the same picture (no scrolling)
# Red: the tools moved or the view scrolled in the head. With LYNX_CI_BASE (0.1.35.1, or the head without the repair) the
# base has to be red at least once (else nothing is proven).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() { # <answer of ui.find> -> "x y w h" of control.screen
    python3 -I -c 'import json, sys; a = json.loads(sys.argv[1]); r = (a.get("result") or {}).get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
same() { # <a.png> <b.png> <x> <y> <w> <h>: how many pixels differ in that area
    # (a pixel counts when it differs by more than 10 % of the range: a button's hover fading out left 23 faint ones)
    compare -metric AE -fuzz 10% <(convert "$1" -crop "${5}x${6}+${3}+${4}" +repage png:-) <(convert "$2" -crop "${5}x${6}+${3}+${4}" +repage png:-) null: 2>&1 | awk '{print int($1)}'
}
wheel() { # <who> <editor: playlist | pianoRoll> <cell arguments of ui.find>
    local who="$1" ed="$2" cellArgs="$3" O="$OUT/$1-$2" box="" t a bx by bw bh cx cy cw ch steps tools view verdict
    mkdir -p "$O"
    for t in "Main: Line" "Snap: Line" "Line (follows zoom)"; do
        a="$(op ui.find "{\"target\":\"text:$t\"}")"; read -r bx by bw bh <<< "$(rect "$a")"
        if [[ "$bx" -ge 0 && "$bw" -gt 0 ]]; then box="$t"; break; fi
    done
    [[ -n "$box" ]] || { echo "$who $ed: no snap box found"; echo "$a" > "$O/find.json"; return 2; }
    read -r cx cy cw ch <<< "$(rect "$(op ui.find "$cellArgs")")"
    [[ "$cx" -ge 0 ]] || { echo "$who $ed: the view was not found"; return 2; }
    xdotool mousemove 2 2; sleep 1.5; import -window root "$O/before.png"
    xdotool mousemove $((bx + bw - 12)) $((by + bh / 2)); sleep 0.8
    for _ in 1 2 3 4 5 6 7 8 9 10; do xdotool click 5; sleep 0.25; done
    sleep 0.8; xdotool mousemove 2 2; sleep 1.5; import -window root "$O/after.png"
    steps="$(same "$O/before.png" "$O/after.png" "$bx" "$by" "$bw" "$bh")"
    tools="$(same "$O/before.png" "$O/after.png" $((bx + bw + 2)) "$by" 360 "$bh")"
    # the view: the column left of the grid (the Playlist's track headers, the Piano roll's keys), which moves when the view
    # scrolls. Not the grid: the Piano roll draws its finest lines at the snap step, so a new snap value redraws them
    # (the runner's pictures: the keys stood still, the grid's lines changed)
    view="$(same "$O/before.png" "$O/after.png" $((cx - 70)) "$cy" 60 260)"
    verdict=ok; [[ "$tools" -eq 0 && "$view" -eq 0 ]] || verdict=RED
    [[ "$steps" -gt 0 ]] || verdict=NOTHING
    echo "$who $ed: box \"$box\" at $bx,$by ${bw}x$bh; pixels changed: box $steps, tools to its right $tools, view $view -> $verdict" | tee -a "$OUT/table.txt"
    [[ $verdict == ok ]] && return 0
    [[ $verdict == RED ]] && return 1
    return 2
}
one() { # <who> <app>: 1 red (in either editor), else 2 could not tell, else 0 green
    local who="$1" app="$2" prof pid red=0 unknown=0 r
    prof="$(mktemp -d)"; mkdir -p "$OUT/$who"
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$OUT/$who/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 10; import -window root "$OUT/$who/start.png"
    wheel "$who" playlist '{"target":"playlist","cell":{"row":0,"column":0}}'; r=$?; [[ $r -eq 1 ]] && red=1; [[ $r -eq 2 ]] && unknown=1
    op ui.show '{"panel":"pianoRoll","channel":0}' > "$OUT/$who/editor.json"; sleep 3
    wheel "$who" pianoRoll '{"target":"pianoRoll","cell":{"row":60,"column":0}}'; r=$?; [[ $r -eq 1 ]] && red=1; [[ $r -eq 2 ]] && unknown=1
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ $red -eq 1 ]] && return 1
    [[ $unknown -eq 1 ]] && return 2
    return 0
}
: > "$OUT/table.txt"
one head "$APP"; head=$?
base=0
if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
echo "== head $head, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
if [[ -n "${BASE_APP:-}" && $base -ne 1 ]]; then echo "the base is not red: this proves nothing"; exit 1; fi
exit 0
