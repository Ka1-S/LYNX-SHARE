#!/usr/bin/env bash
# Round 193c (Q61): an export with the project's video. "Writing the video..." was a 4 s hint however long the writing took, with
# no way to stop it. Now it stays until the video is written, with Cancel. By hand: a project with a 90 s film on a video
# track, Ctrl+R, the Export window's "Video" ticked and its Export button clicked (the control API only says where they are),
# the file name typed into the save dialog; once LYNX's log says the note is shown, 8 s later its Cancel is clicked.
# Read: whether a "Cancel" control is on the screen 8 s into the writing (the note still there, with its button), LYNX's log
# ("Video export cancelled"), and the folder: no video and no unfinished file may be left.
# Green (head): all three. With LYNX_CI_BASE (0.1.35.1) the base's row is printed beside it (red: no Cancel).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
on() { python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); print(str((a.get("control") or {}).get("on", "?")).lower())' "$1"; }
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
W="$(mktemp -d)"
ffmpeg -v error -nostdin -y -f lavfi -i "testsrc=s=1280x720:r=30:d=90" -f lavfi -i "sine=frequency=440:duration=90" -shortest -c:v libx264 -preset ultrafast -pix_fmt yuv420p -c:a aac "$W/film.mp4" || exit 2
python3 -I - "$W/film.mp4" "$W/project.lynx" << 'EOF'
import json, sys
BAR = 4 * 960
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "mode": "song",
           "patterns": [{"name": "Pattern 1", "notes": []}], "playlist": [[0, 0, 0, 45 * BAR, 0]],
           "video": {"rate": "30", "tracks": [{"name": "Video 1", "clips": [{"path": sys.argv[1], "start": 0.0, "offset": 0.0, "length": 90.0, "duration": 90.0, "uid": 7}]}]}},
          open(sys.argv[2], "w"))
EOF
click() { local x y w h; read -r x y w h <<< "$(rect "$1")"; [[ "$x" -ge 0 ]] || return 1; xdotool mousemove $((x + w / 2)) $((y + h / 2)) click 1; }
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" O prof pid out said cancel cancelled left row=ok
    O="$OUT/$who"; mkdir -p "$O/export"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 > "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once)
    out="$O/export/song.wav"
    LYNX_PROFILE_DIR="$prof" "$app" --demo "$W/project.lynx" > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: no control API"; kill "$pid" 2> /dev/null; return 2; }
    op ui.open "{\"file\":\"$W/project.lynx\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 15
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    xdotool key ctrl+r; sleep 4; import -window root "$O/export-window.png"
    [[ "$(on "$(op ui.find '{"target":"export.alsoVideo"}')")" == true ]] || click "$(op ui.find '{"target":"export.alsoVideo"}')"; sleep 0.5
    echo "$who: the Video box ticked: $(on "$(op ui.find '{"target":"export.alsoVideo"}')")" >> "$OUT/table.txt"
    click "$(op ui.find '{"target":"export.start"}')"; sleep 4
    xdotool key ctrl+a; xdotool type --delay 20 "$out"; sleep 0.5; xdotool key Return
    # wait for the video's writing to begin (the head's log says so; the base: give it the same time after the sound)
    for _ in $(seq 1 120); do grep -q 'LYNX notice: Writing the video' "$O/lynx.log" && break; ls "$O/export"/*.mp4 > /dev/null 2>&1 && break; sleep 1; done
    sleep 8; import -window root "$O/writing-8s.png"
    cancel="$(rect "$(op ui.find '{"target":"text:Cancel"}')")"
    click "$(op ui.find '{"target":"text:Cancel"}')" && sleep 6
    import -window root "$O/after-cancel.png"
    cancelled="$(grep -c 'LYNX notice: Video export cancelled' "$O/lynx.log")"
    sleep 60 # (a base that goes on writing finishes or not: what is left counts)
    left="$(ls "$O/export" | grep -ci '\.mp4$' || true)"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ "$cancel" != -1* && "$cancelled" -ge 1 && "$left" -eq 0 ]] || row=RED
    echo "$who: Cancel on the screen 8 s into the writing: $([[ "$cancel" != -1* ]] && echo yes || echo no); the log says cancelled: $cancelled; video files left: $left ($(ls "$O/export" | tr '\n' ' ')) -> $row" | tee -a "$OUT/table.txt"
    [[ $row == ok ]]
}
: > "$OUT/table.txt"
one head "$APP"; h=$?
b=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; b=$?; fi
cat "$OUT/table.txt"
echo "== head $h, base ${BASE_APP:+$b}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $h -eq 2 ]] && exit 2
exit $h
