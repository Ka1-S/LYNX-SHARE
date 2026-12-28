#!/usr/bin/env bash
# Round 193c: with no audio device running, does the song position still move while stopped? (LYNX moves it in its audio
# callback; with none running nothing applied a ruler click, a marker jump or a frame step: 0.1.35.1 on a machine with no sound
# card.) The runner has no sound card; the LYNX log's device lines are printed as the evidence. LYNX starts with --demo only so
# that its control API can say where the Playlist's cells are (it reads only); every action is real input with xdotool:
#   ruler   a plain click on the Playlist's ruler at step 16 (the Draw tool, as LYNX starts): the song position's line appears in
#           the tracks there
#   marker  Alt+Numpad* (the next song marker; the project has one at bar 3 = step 32): the line appears there
#   frame   the video window's Next frame button, when this build has one (a film in the project): its frame label moves on
# Each read from pictures of the screen (the pointer parked away): a column of changed pixels across the tracks at the place
# (tracks 5 to 13: the Channel rack covers the first rows of the Playlist on the runner's screen).
# Green: all on the head; with LYNX_CI_BASE the base must be red in ruler and marker.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
diffpx() {
    compare -metric AE <(convert "$1" -crop "${5}x${6}+${3}+${4}" +repage png:-) <(convert "$2" -crop "${5}x${6}+${3}+${4}" +repage png:-) null: 2>&1 | awk '{print int($1)}'
}
shot() { xdotool mousemove 2 2; sleep 1.5; import -window root "$1"; }
column() { # <before.png> <after.png> <x> <top> <bottom>: "changed rows" of a 7 px column at x, every 4th row
    local rows=0 changed=0 y
    for ((y = $4; y < $5; y += 4)); do
        rows=$((rows + 1))
        [[ "$(diffpx "$1" "$2" $(($3 - 3)) "$y" 7 1)" -gt 0 ]] && changed=$((changed + 1))
    done
    echo "$changed $rows"
}
verdict() { [[ $2 -gt 10 && $1 -ge $(($2 * 6 / 10)) ]] && echo ok || echo RED; }
project="$OUT/marker.lynx"
python3 -I - "$project" << 'EOF'
import json, sys
# 960 ticks a quarter note: bar 3 = 2 bars of 4 beats. Song mode: in Pattern mode the first ruler click only switches to Song
# (the runner's pictures: the mode switched, the position stayed at 1:01:00 in every build)
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "mode": "song",
           "arrangements": [{"name": "Arrangement 1", "markers": [[2 * 4 * 960, "Bar 3", 0, 4]]}]}, open(sys.argv[1], "w"))
EOF
one() { # <who> <app>: 0 all green, 1 any red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof pid win cx cy cw ch lx ly x16 x32 ry rows changed r m
    mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" --demo "$project" > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    op ui.open "{\"file\":\"$project\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 10
    echo "$who: the log's audio device lines: $(grep -iE 'audio device|no device|alsa|jack|pipewire|pulse' "$O/lynx.log" | head -n 4 | tr '\n' '|')" | tee -a "$OUT/table.txt"
    win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    # the Channel rack floats over the Playlist's ruler where the click goes (the runner's pictures: the click opened its
    # pattern menu): F6 hides it, as a user does
    xdotool mousemove 2 2; xdotool key F6; sleep 1
    for _ in 1 2 3; do read -r cx _ cw _ <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":16}}')")"; [[ "$cx" -ge 0 && "$cw" -gt 0 ]] && break; xdotool key F5; sleep 1.5; done
    read -r lx ly _ _ <<< "$(rect "$(op ui.find '{"target":"playlist"}')")"
    read -r cx cy cw ch <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":16}}')")"; x16=$((cx + cw / 2))
    read -r cx cy cw ch <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":32}}')")"; x32=$((cx + cw / 2))
    [[ "$lx" -ge 0 && "$cx" -ge 0 && "$cw" -gt 0 ]] || { echo "$who: the Playlist was not found"; kill "$pid"; return 2; }
    # the ruler's numbers row: just above the first track row (ly + 60 was inside track 1, where the Draw tool's click placed a
    # clip: the runner's pictures)
    ry=$((cy - 14))
    # --- ruler: a plain click at step 16
    shot "$O/ruler-before.png"
    xdotool mousemove "$x16" "$ry"; sleep 0.3; xdotool click 1
    shot "$O/ruler-after.png"
    read -r changed rows <<< "$(column "$O/ruler-before.png" "$O/ruler-after.png" "$x16" $((cy + 230)) $((cy + 630)))"; r="$(verdict "$changed" "$rows")"
    echo "$who ruler: a click on the Playlist ruler at step 16 (x $x16); the tracks' column there changed in $changed of $rows rows -> $r" | tee -a "$OUT/table.txt"
    # --- marker: Alt+Numpad*, the next marker (bar 3)
    shot "$O/marker-before.png"
    xdotool key alt+KP_Multiply
    shot "$O/marker-after.png"
    read -r changed rows <<< "$(column "$O/marker-before.png" "$O/marker-after.png" "$x32" $((cy + 230)) $((cy + 630)))"; m="$(verdict "$changed" "$rows")"
    echo "$who marker: Alt+Numpad* to the marker at bar 3 (step 32, x $x32); the tracks' column there changed in $changed of $rows rows -> $m" | tee -a "$OUT/table.txt"
    echo "$who frame: not in this build's video window on this base (R5 has no frame buttons; the Windows frame proof covers them)" | tee -a "$OUT/table.txt"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ $r == ok && $m == ok ]] && return 0
    return 1
}
: > "$OUT/table.txt"
one head "$APP"; h=$?
b=0
if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; b=$?; fi
# the released 0.1.35.1 as a third column (its AppImage from the release, run without FUSE)
rel="$(mktemp -d)"
if gh release download v0.1.35.1-beta -R Ka1-S/LYNX-SHARE -p 'LYNX-0.1.35.1-beta-x86_64.AppImage' -D "$rel" > /dev/null 2>&1; then
    chmod +x "$rel"/*.AppImage
    printf '#!/bin/sh\nexec "%s" --appimage-extract-and-run "$@"\n' "$(ls "$rel"/*.AppImage)" > "$rel/lynx135"; chmod +x "$rel/lynx135"
    one rel135 "$rel/lynx135"
else
    echo "rel135: the 0.1.35.1 AppImage could not be downloaded" | tee -a "$OUT/table.txt"
fi
cat "$OUT/table.txt"
[[ $h -eq 2 || $b -eq 2 ]] && exit 2
[[ $h -ne 0 ]] && exit 1
if [[ -n "${BASE_APP:-}" ]]; then
    grep -q '^base ruler: .*-> RED' "$OUT/table.txt" && grep -q '^base marker: .*-> RED' "$OUT/table.txt" || { echo "the base was not red in ruler and marker: this proves nothing"; exit 1; }
fi
exit 0
