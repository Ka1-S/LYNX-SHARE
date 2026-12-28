#!/usr/bin/env bash
# Round 193c, issue #593: while a Playlist track header is dragged, the picture must say what the release will do: one sign at
# a time (the frame round a group the track joins, or the line where it lands), never both. LYNX starts with --demo (only so
# that its control API can say where the rows are and open the project); every drag is real input with xdotool: D's header
# (row 3) down into the lower half of J's row (row 9), drifting 0, 30, 60 and 90 px to the right on the way (right = into a
# group), held still, a picture (tests/round/dropsign193c.py reads the accent's line over the grid and frame in the headers),
# then released; the project is opened again before the next drag.
# Green: no held picture has both, and some had the frame (else the join was never asked and this proves nothing). With
# LYNX_CI_BASE (0.1.35.1, or the head before the repair) the base's table is printed beside it.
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
held() { # <dx>: drags, holds, reads the signs, releases; prints "line N frame M"
    local dx="$1" fx fy fw fh tx ty tw th hx s
    read -r fx fy fw fh <<< "$(row 3)"; read -r tx ty tw th <<< "$(row 9)"
    hx=$((fx - 100))
    xdotool mousemove "$hx" "$((fy + fh / 2))"; sleep 0.3; xdotool mousedown 1; sleep 0.25
    for s in 1 2 3 4 5 6 7 8 9 10 11 12; do
        xdotool mousemove "$((hx + dx * s / 12))" "$((fy + fh / 2 + (ty + th * 3 / 4 - fy - fh / 2) * s / 12))"; sleep 0.07
    done
    sleep 0.6; import -window root "$O/held-$dx.png"
    xdotool mouseup 1; sleep 0.6
    python3 -I "$here/dropsign193c.py" "$O/held-$dx.png" "$((fx + 10))" "$((fx - 340))" "$fx" "$(row 0 | awk '{print $2}')" "$((ty + 3 * th))" "$fh"
}
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    who="$1"; local app="$2" prof pid dx signs both=0 frames=0
    O="$OUT/$who"; mkdir -p "$O"; prof="$(mktemp -d)"
    project "$O/named.lynx" 1
    mkdir -p "$prof/LYNX"; date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window)
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 8
    for dx in 0 30 60 90; do
        op ui.open "{\"file\":\"$O/named.lynx\"}" > /dev/null; sleep 3
        op ui.show '{"panel":"playlist"}' > /dev/null; sleep 1
        signs="$(held "$dx")"
        local l f; read -r _ l _ f <<< "$signs"
        local verdict=ok; [[ "$l" -gt 0 && "$f" -gt 0 ]] && { verdict=RED; both=1; }
        [[ "$f" -gt 0 ]] && frames=1
        echo "$who drift $dx px: $signs -> $verdict" | tee -a "$OUT/table.txt"
    done
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ $frames -eq 1 ]] || { echo "$who: no held picture had the group frame: the join was never shown" | tee -a "$OUT/table.txt"; return 2; }
    return $both
}
: > "$OUT/table.txt"
one head "$APP"; h=$?
b=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; b=$?; fi
cat "$OUT/table.txt"
echo "== head $h, base ${BASE_APP:+$b}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $h -eq 2 ]] && exit 2
exit $h
