#!/usr/bin/env bash
# Round 193c (Q63, the coordinator's decision): in the Pattern layout the Sections lane (a LYNX extra, off) stayed hidden for a
# project that has sections. Now, until the user sets its switch, the lane follows the project. LYNX starts with --demo only so
# that its control API can say where the Playlist's first row is and open a project (it reads only); the switch is set by hand
# (the Playlist's menu > View > "Sections lane (LYNX)", real clicks). Read: the first track row's top on the screen (the lane
# pushes it down).
#   sections   a project with three sections, a fresh profile: the row lower than with the empty project (the lane shows)
#   empty      a project without sections: no lane
#   set off    with the sections project, the menu item clicked: no lane
#   kept       LYNX started again with the same profile and the sections project: still no lane (the switch decides now)
# Green: all four on the head. With LYNX_CI_BASE (0.1.35.1) the base's rows are printed beside it (red: no lane in "sections").
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
W="$(mktemp -d)"
python3 -I - "$W" << 'EOF'
import json, sys
BAR = 4 * 960
base = {"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "mode": "song"}
json.dump(dict(base), open(sys.argv[1] + "/empty.lynx", "w"))
json.dump(dict(base, arrangements=[{"name": "Arrangement 1", "sections": [[0, 4 * BAR, "Intro", 0, 1], [4 * BAR, 8 * BAR, "Verse", 0, 2], [12 * BAR, 8 * BAR, "Chorus", 0, 3]]}]),
          open(sys.argv[1] + "/sections.lynx", "w"))
EOF
launch() { # <who> <app> <profile> <project>
    LYNX_PROFILE_DIR="$3" "$2" --demo "$4" >> "$OUT/$1/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$3" -name connection.json -newer "$OUT/$1/stamp" 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || return 1
    op ui.open "{\"file\":\"$4\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 10
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    op ui.show '{"panel":"playlist"}' > /dev/null; sleep 1
}
rowtop() { local x y w h; read -r x y w h <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":0,"column":0}}')")"; echo "$y"; }
open() { op ui.open "{\"file\":\"$1\"}" > /dev/null; sleep 3; op ui.show '{"panel":"playlist"}' > /dev/null; sleep 1; }
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" prof yS yE yE2 yOff yKept mx my mw mh vx vy vw vh ix iy iw ih r1=ok r2=ok r3=ok r4=ok
    mkdir -p "$OUT/$who"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window)
    touch "$OUT/$who/stamp"; sleep 1
    launch "$who" "$app" "$prof" "$W/sections.lynx" || { echo "$who: no control API"; kill "$pid" 2> /dev/null; return 2; }
    yS="$(rowtop)"; import -window root "$OUT/$who/sections.png"
    open "$W/empty.lynx"; yE="$(rowtop)"; import -window root "$OUT/$who/empty.png"
    open "$W/sections.lynx"
    # the switch, by hand: the Playlist's menu button, View, the item
    read -r mx my mw mh <<< "$(rect "$(op ui.find '{"target":"panelmenu:playlist"}')")"
    xdotool mousemove $((mx + mw / 2)) $((my + mh / 2)) click 1; sleep 1
    read -r vx vy vw vh <<< "$(rect "$(op ui.find '{"target":"menu:View"}')")"
    xdotool mousemove $((vx + vw / 3)) $((vy + vh / 2)); sleep 1.2
    read -r ix iy iw ih <<< "$(rect "$(op ui.find '{"target":"menu:Sections lane (LYNX)"}')")"
    [[ "$ix" -ge 0 ]] && { xdotool mousemove $((ix + 20)) $((iy + ih / 2)); sleep 0.4; xdotool mousemove $((ix + iw / 3)) $((iy + ih / 2)) click 1; sleep 1.5; }
    yOff="$(rowtop)"; import -window root "$OUT/$who/set-off.png"
    xdotool key alt+F4; for _ in $(seq 1 40); do kill -0 "$pid" 2> /dev/null || break; sleep 0.5; done; kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    touch "$OUT/$who/stamp"; sleep 1
    launch "$who" "$app" "$prof" "$W/sections.lynx" || { echo "$who: no control API the second time"; kill "$pid" 2> /dev/null; return 2; }
    yKept="$(rowtop)"; import -window root "$OUT/$who/kept.png"
    # (the same start's own reference: the empty project in this second start; the first start's rows sat 20 px lower for
    # other reasons, the runner's pictures)
    open "$W/empty.lynx"; yE2="$(rowtop)"; import -window root "$OUT/$who/kept-empty.png"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ "$yS" -gt "$yE" ]] || r1=RED
    [[ "$ix" -ge 0 && "$yOff" -eq "$yE" ]] || r3=RED
    [[ "$yKept" -eq "$yE2" ]] || r4=RED
    echo "$who: first row's top with sections $yS, without $yE -> sections $r1; set off by hand $yOff (menu item found: $([[ $ix -ge 0 ]] && echo yes || echo no)) -> $r3; after a restart $yKept (the empty project then $yE2) -> $r4" | tee -a "$OUT/table.txt"
    [[ $r1 == ok && $r3 == ok && $r4 == ok ]]
}
: > "$OUT/table.txt"
one head "$APP"; h=$?
b=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; b=$?; fi
cat "$OUT/table.txt"
echo "== head $h, base ${BASE_APP:+$b}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $h -eq 2 ]] && exit 2
exit $h
