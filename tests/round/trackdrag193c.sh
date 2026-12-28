#!/usr/bin/env bash
# Round 193c, issue #593 (a finding run, not yet a check of a repair): dragging Playlist track headers by hand. LYNX starts
# with --demo (only so that its control API can say where the rows are, open the project and save it) and a project of 12 empty
# tracks named A..L, D and J coloured. Real drags with xdotool on the header (100 px left of the grid):
#   straight   D's header straight down into the lower half of J's row (the reporter's move without any sideways drift)
#   sideways   the same from the row now at place 4 with 60 px to the right on the way (the picture of #593: the orange box)
#   unnamed    a second project without names or colours, the straight drag again
# After each: a picture (the pointer parked away) and the project saved by the control API; the table prints the track order,
# the groups and how many pixels of the headers changed. Exit 0 when every step ran (2 when one could not).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
row() { rect "$(op ui.find "{\"target\":\"playlist\",\"cell\":{\"row\":$1,\"column\":0}}")"; }
diffpx() {
    compare -metric AE <(convert "$1" -crop "${5}x${6}+${3}+${4}" +repage png:-) <(convert "$2" -crop "${5}x${6}+${3}+${4}" +repage png:-) null: 2>&1 | awk '{print int($1)}'
}
shot() { xdotool mousemove 2 2; sleep 1.2; import -window root "$1"; }
tracks() { # <saved .lynx>: the order of names, the colours and the groups
    python3 -I -c '
import json, sys
p = json.load(open(sys.argv[1]))
names = {t[0]: t[1] for t in p.get("playlistTracks", [])}
print("order", " ".join(names.get(i, "-") or "-" for i in range(12)), "| colours", p.get("playlistTrackColours", []), "| groups", p.get("playlistTrackGroups", []), "| nest", p.get("playlistTrackNest", []))' "$1"
}
project() { # <file> <named 0/1>
    python3 -I -c '
import json, sys
named = sys.argv[2] == "1"
p = {"format": "lynx-project", "version": 1, "bpm": 120}
if named:
    p["playlistTracks"] = [[i, chr(65 + i), False] for i in range(12)]
    p["playlistTrackColours"] = [[3, 0x30A0F0], [9, 0xF0A030]]
json.dump(p, open(sys.argv[1], "w"))' "$1" "$2"
}
drag() { # <from row> <to row> <dx> <name>: a real drag from the header of one row into the lower half of another
    local from="$1" to="$2" dx="$3" name="$4" fx fy fw fh tx ty tw th hx s
    read -r fx fy fw fh <<< "$(row "$from")"; read -r tx ty tw th <<< "$(row "$to")"
    hx=$((fx - 100))
    xdotool mousemove "$hx" "$((fy + fh / 2))"; sleep 0.3; xdotool mousedown 1; sleep 0.25
    for s in 1 2 3 4 5 6 7 8 9 10 11 12; do
        xdotool mousemove "$((hx + dx * s / 12))" "$((fy + fh / 2 + (ty + th * 3 / 4 - fy - fh / 2) * s / 12))"; sleep 0.07
    done
    sleep 0.4; import -window root "$O/$name-held.png"
    xdotool mouseup 1; sleep 0.5
    shot "$O/$name.png"
    op file.save "{\"path\":\"$O/$name.lynx\"}" > "$O/$name-save.json"; sleep 1.5
    echo "$who $name: drag from row $from to the lower half of row $to, $dx px sideways; $(tracks "$O/$name.lynx" 2> /dev/null || echo 'no saved project'); header pixels changed $(diffpx "$O/$prev.png" "$O/$name.png" "$((fx - 330))" "$fy" 320 "$(((to - from + 2) * fh))")" | tee -a "$OUT/table.txt"
    prev="$name"
}
one() { # <who> <app>
    who="$1"; local app="$2" prof pid
    O="$OUT/$who"; mkdir -p "$O"; prof="$(mktemp -d)"
    project "$O/named.lynx" 1; project "$O/plain.lynx" 0
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; [[ -s "$prof/LYNX/language.txt" ]] || echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window) # (no welcome card or setup wizard over the window, as for a user who has set LYNX up)
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 8
    op ui.open "{\"file\":\"$O/named.lynx\"}" > "$O/open1.json"; sleep 3
    op ui.show '{"panel":"playlist"}' > /dev/null; sleep 1
    shot "$O/start.png"; prev=start
    drag 3 9 0 straight
    drag 3 9 60 sideways
    op ui.open "{\"file\":\"$O/plain.lynx\"}" > "$O/open2.json"; sleep 3
    shot "$O/plain-start.png"; prev=plain-start
    drag 3 9 0 unnamed
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    return 0
}
: > "$OUT/table.txt"
one head "$APP"
[[ -n "${BASE_APP:-}" ]] && one base "$BASE_APP"
cat "$OUT/table.txt"
exit 0
