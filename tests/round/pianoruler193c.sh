#!/usr/bin/env bash
# Round 193c, issue #592, by hand in the Playlist and the Piano roll (LYNX starts with --demo only so that its control API can say where the
# Piano roll and its cells are: tests/round/ctl193c.py; every action is real input with xdotool):
#   playlist-seek  the same in the Playlist first (its ruler, step 24, the tracks' column)
#   seek   the Select tool (key E), Ctrl+click on the ruler at step 24: the song position's line appears in the grid there
#   (seek and playlist-seek with the LYNX extra "A click on the ruler moves the song position with every tool" on, ui-options.txt
#   rulerSeeksAnyTool=1; a second run without it must leave the position where it was: FL's Ctrl+click only clears)
#   move   with the LYNX extra "Move notes with the Select tool" on (ui-options.txt selectToolMoves=1), a note drawn with the
#          Draw tool (key P, a click at key 60 step 8) and dragged with the Select tool to step 16: it is there afterwards and
#          gone from step 8
# Each read from pictures of the screen (the pointer parked away). Red: any fails on the head. With LYNX_CI_BASE (0.1.35.1)
# the base has to be red in all three (it has none).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() { # <answer of ui.find> -> "x y w h" of control.screen (or of the cell when there is one)
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
cell() { rect "$(op ui.find "{\"target\":\"pianoRoll\",\"cell\":{\"row\":$1,\"column\":$2}}")"; }
diffpx() { # <a.png> <b.png> <x> <y> <w> <h>: how many pixels differ in that area
    compare -metric AE <(convert "$1" -crop "${5}x${6}+${3}+${4}" +repage png:-) <(convert "$2" -crop "${5}x${6}+${3}+${4}" +repage png:-) null: 2>&1 | awk '{print int($1)}'
}
shot() { xdotool mousemove 2 2; sleep 1.2; import -window root "$1"; }
column() { # <before.png> <after.png> <x> <top> <bottom>: "changed rows" of a 7 px column at x, every 4th row
    local rows=0 changed=0 y
    for ((y = $4; y < $5; y += 4)); do
        rows=$((rows + 1))
        [[ "$(diffpx "$1" "$2" $(($3 - 3)) "$y" 7 1)" -gt 0 ]] && changed=$((changed + 1))
    done
    echo "$changed $rows"
}
one() { # <who> <app> [ui-options.txt]: prints its lines, returns 0 all green, 1 any red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof pid px py pw ph cx cy cw ch x24 y8 x8 x16 ry rows=0 changed=0 seek move
    mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    printf '%b' "${3:-selectToolMoves=1\nrulerSeeksAnyTool=1\n}" > "$prof/LYNX/ui-options.txt"
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 10
    # --- the Playlist first: Ctrl+click on its ruler at step 24 with the Select tool (the same rule as the Piano roll's)
    op ui.show '{"panel":"playlist"}' > /dev/null; sleep 2
    xdotool mousemove 2 2; xdotool key F6; sleep 1 # (the Channel rack floats over the ruler's first bars: hidden, as a user does)
    local lx ly lw lh l4 l24 lry lseek
    read -r lx ly lw lh <<< "$(rect "$(op ui.find '{"target":"playlist"}')")"
    read -r cx cy cw ch <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":4}}')")"; l4=$((cx + cw / 2))
    read -r cx cy cw ch <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":24}}')")"; l24=$((cx + cw / 2))
    if [[ "$lx" -ge 0 && "$l4" -gt 0 && "$l24" -gt 0 ]]; then
        lry=$((ly + 60)) # the ruler's middle (PlaylistComponent: rulerTop 48 + timeline 24 / 2)
        xdotool mousemove "$l4" "$lry" click 1; sleep 0.5
        xdotool key e; sleep 0.5
        shot "$O/pl-before.png"
        xdotool mousemove "$l24" "$lry"; sleep 0.3; xdotool keydown ctrl; sleep 0.2; xdotool click 1; sleep 0.2; xdotool keyup ctrl
        shot "$O/pl-after.png"
        read -r changed rows <<< "$(column "$O/pl-before.png" "$O/pl-after.png" "$l24" "$cy" $((cy + 200)))"
        lseek=RED; [[ $rows -gt 10 && $changed -ge $((rows * 6 / 10)) ]] && lseek=ok
    else
        lseek=NOTHING; changed=0; rows=0
    fi
    echo "$who playlist-seek: Ctrl+click on the Playlist ruler at x $l24 with the Select tool; the tracks' column there changed in $changed of $rows rows -> $lseek" | tee -a "$OUT/table.txt"
    op ui.show '{"panel":"pianoRoll","channel":0}' > "$O/show.json"; sleep 3
    read -r px py pw ph <<< "$(rect "$(op ui.find '{"target":"pianoRoll"}')")"
    read -r cx cy cw ch <<< "$(cell 60 24)"; x24=$((cx + cw / 2))
    read -r cx cy cw ch <<< "$(cell 60 8)"; x8=$((cx + cw / 2)); y8=$((cy + ch / 2))
    read -r cx cy cw ch <<< "$(cell 60 16)"; x16=$((cx + cw / 2))
    [[ "$px" -ge 0 && "$x24" -gt 0 && "$x8" -gt 0 && "$x16" -gt 0 ]] || { echo "$who: the Piano roll was not found"; kill "$pid"; return 2; }
    ry=$((py + 59)) # the ruler's middle (PianoRollComponent: rulerTop 48 + timeline 22 / 2)
    import -window root "$O/start.png"
    # (the notes reach down to about 80 % of the window; the velocity lane is below: key 60 was at 62 % of it on the runner)
    [[ $y8 -gt $((py + 80)) && $y8 -lt $((py + ph * 75 / 100)) ]] || { echo "$who: key 60 is not in the Piano roll's view (y $y8, window $py + $ph)"; kill "$pid"; return 2; }
    # the keys go to the Piano roll: a plain click on the ruler at step 4 (the Draw tool: the song position goes there)
    xdotool mousemove "$((x8 - (x16 - x8) / 2))" "$ry" click 1; sleep 0.5
    # --- seek: the Select tool, Ctrl+click on the ruler at step 24
    xdotool key e; sleep 0.5
    shot "$O/seek-before.png"
    xdotool mousemove "$x24" "$ry"; sleep 0.3; xdotool keydown ctrl; sleep 0.2; xdotool click 1; sleep 0.2; xdotool keyup ctrl
    shot "$O/seek-after.png"
    # the song position's line: a column of changed pixels at the click across the notes' grid (rows that changed / rows)
    read -r changed rows <<< "$(column "$O/seek-before.png" "$O/seek-after.png" "$x24" $((py + 80)) $((py + ph * 55 / 100)))"
    seek=RED; [[ $rows -gt 10 && $changed -ge $((rows * 6 / 10)) ]] && seek=ok
    echo "$who seek: Ctrl+click on the ruler at x $x24 with the Select tool; the grid column there changed in $changed of $rows rows -> $seek" | tee -a "$OUT/table.txt"
    # --- move: a note drawn at key 60 step 8, dragged with the Select tool to step 16
    xdotool key p; sleep 0.4
    shot "$O/move-0.png"
    xdotool mousemove "$x8" "$y8" click 1; sleep 0.6
    shot "$O/move-1.png"
    xdotool key e; sleep 0.4
    xdotool mousemove "$x8" "$y8"; sleep 0.3; xdotool mousedown 1; sleep 0.2
    local s; for s in 1 2 3 4 5 6 7 8; do xdotool mousemove "$((x8 + (x16 - x8) * s / 8))" "$y8"; sleep 0.08; done
    sleep 0.2; xdotool mouseup 1; sleep 0.4
    shot "$O/move-2.png"
    local drawn at16 left8 w=$((cw > 6 ? cw - 4 : 2)) h=$((ch > 6 ? ch - 4 : 2))
    drawn="$(diffpx "$O/move-0.png" "$O/move-1.png" $((x8 - w / 2)) $((y8 - h / 2)) "$w" "$h")"
    at16="$(diffpx "$O/move-1.png" "$O/move-2.png" $((x16 - w / 2)) $((y8 - h / 2)) "$w" "$h")"
    left8="$(diffpx "$O/move-0.png" "$O/move-2.png" $((x8 - w / 2)) $((y8 - h / 2)) "$w" "$h")"
    local area=$((w * h))
    move=RED; [[ $drawn -gt $((area / 2)) && $at16 -gt $((area / 2)) && $left8 -lt $((area / 5)) ]] && move=ok
    [[ $drawn -le $((area / 2)) ]] && move=NOTHING
    echo "$who move: the note drawn at step 8 changed $drawn of $area pixels; after the Select tool's drag, step 16 changed $at16, step 8 differs from before the note by $left8 -> $move" | tee -a "$OUT/table.txt"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ $seek == RED || $move == RED || $lseek == RED ]] && return 1
    [[ $seek == ok && $move == ok && $lseek == ok ]] && return 0
    return 2
}
: > "$OUT/table.txt"
one head "$APP"; head=$?
# without the ruler extra, FL's gesture stays exactly: a Ctrl+click on either ruler only clears, the position stays (red)
one head-fl "$APP" 'selectToolMoves=1\n'
base=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
cat "$OUT/table.txt"
echo "== head $head, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
for what in seek playlist-seek; do
    grep -q "^head-fl $what: .*-> RED" "$OUT/table.txt" || { echo "without the ruler extra a Ctrl+click moved the position ($what): FL's gesture changed"; exit 1; }
done
if [[ -n "${BASE_APP:-}" ]]; then
    for what in seek move playlist-seek; do
        grep -q "^base $what: .*-> RED" "$OUT/table.txt" || { echo "the base is not red in $what: this proves nothing"; exit 1; }
    done
fi
exit 0
