#!/usr/bin/env bash
# Round 193c (Q11, Disc. #404 follow-up): a section made from a time selection that is not on whole bars. A project with one
# section (Intro, bars 1-2: the Pattern layout shows the Sections lane for it) and a time selection from bar 3 beat 2 (and
# a little) to bar 4 beat 3. As a user: a right click on the lane's empty part, "Add a section from the time selection" in
# its menu (real clicks, xdotool; the control API only says where the lane and the menu item are, opens the project and
# saves a copy to read). Read: the sections of the saved copy.
#   made     a second section starts exactly at the selection's start and ends exactly at its end
# Green on the head. With LYNX_CI_BASE the base's row is printed beside it (red there: the menu has no such item).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
W="$(mktemp -d)"
BEAT=960; FROM=$((2 * 4 * BEAT + BEAT + 120)); TO=$((3 * 4 * BEAT + 2 * BEAT))
python3 -I - "$W" "$FROM" "$TO" << 'EOF'
import json, sys
BAR = 4 * 960
a, b = int(sys.argv[2]), int(sys.argv[3])
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "mode": "song", "loop": [a, b],
           "arrangements": [{"name": "Arrangement 1", "loop": [a, b], "sections": [[0, 2 * BAR, "Intro", 0, 1]]}]},
          open(sys.argv[1] + "/one.lynx", "w"))
EOF
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" prof pid conn lx ly lw lh ix iy iw ih saved
    mkdir -p "$OUT/$who"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 > "$prof/LYNX/ui-options.txt"
    printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt"
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$OUT/$who/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: no control API"; kill "$pid" 2> /dev/null; return 2; }
    sleep 6
    op ui.open "{\"file\":\"$W/one.lynx\"}" > "$OUT/$who/open.json"; sleep 4
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    op ui.show '{"panel":"playlist"}' > /dev/null; sleep 1
    xdotool mousemove 2 2; xdotool key F6; sleep 1 # (the Channel rack floats over the Playlist: hidden, as a user does)
    read -r lx ly lw lh <<< "$(rect "$(op ui.find '{"target":"playlist.sectionsLane"}')")"
    [[ "$lx" -ge 0 && "$lw" -gt 0 ]] || { echo "$who: the Sections lane is not shown"; import -window root "$OUT/$who/no-lane.png"; kill "$pid"; return 2; }
    import -window root "$OUT/$who/before.png"
    xdotool mousemove $((lx + lw - 60)) $((ly + lh / 2)) click 3; sleep 1.2
    import -window root "$OUT/$who/menu.png"
    read -r ix iy iw ih <<< "$(rect "$(op ui.find '{"target":"menu:Add a section from the time selection"}')")"
    if [[ "$ix" -ge 0 && "$iw" -gt 0 ]]; then
        xdotool mousemove $((ix + 20)) $((iy + ih / 2)); sleep 0.4; xdotool mousemove $((ix + iw / 3)) $((iy + ih / 2)) click 1; sleep 1.5
    else
        echo "$who: the lane's menu has no \"Add a section from the time selection\""; xdotool key Escape; sleep 0.5
    fi
    xdotool mousemove 2 2; sleep 0.8; import -window root "$OUT/$who/after.png"
    saved="$OUT/$who/saved.lynx"; op file.save "{\"path\":\"$saved\"}" > /dev/null
    for _ in $(seq 1 20); do [[ -s "$saved" ]] && break; sleep 0.25; done
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    python3 -I - "$saved" "$FROM" "$TO" "$who" << 'EOF'
import json, sys
a, b, who = int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
try:
    song = json.load(open(sys.argv[1]))
except Exception as e:
    print(f"{who}: the saved copy could not be read ({e})"); sys.exit(2)
arr = (song.get("arrangements") or [{}])[0]
sections = arr.get("sections") or song.get("sections") or []
print(f"{who}: sections {sections}; the selection {a} to {b}")
ok = any(s[0] == a and s[0] + s[1] == b for s in sections)
print(f"{who}: made {'ok' if ok else 'RED'} (a section exactly over the selection, {a - 2 * 3840 - 960} ticks after bar 3 beat 2)")
sys.exit(0 if ok else 1)
EOF
}
one head "$APP"; head=$?
base=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
echo "== head $head, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
if [[ -n "${BASE_APP:-}" && $base -ne 1 ]]; then echo "the base is not red: this proves nothing"; exit 1; fi
exit 0
