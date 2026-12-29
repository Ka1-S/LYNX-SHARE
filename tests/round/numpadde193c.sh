#!/usr/bin/env bash
# Round 193c (192d's row for the numpad fallback): on Linux the numeric keypad has always reached LYNX as itself, so the
# fallback that keeps old Windows keys working ("+" recorded from Numpad +) must not run here. A user with a German layout,
# where '+' is a key of its own, binds that main '+' to the metronome (keys.json, as the Shortcut manager saves it). Then:
#   pad     Numpad + (xdotool KP_Add) must still go to the next pattern (FL's default) and leave the metronome alone
#   main    the main '+' (xdotool plus, one key on the German layout) must switch the metronome (the binding is loaded)
# Read: the current pattern from a save of the project (file.save to a copy), the metronome button's state from ui.find
# (both only read; every action is a real key through the X server). Green: both rows on the head. With LYNX_CI_BASE the
# result of the base is printed beside it; LYNX_EXPECT_BASE=red|green says what the base must show.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
if ! command -v setxkbmap > /dev/null; then
    sudo apt-get install -y -q x11-xkb-utils > /dev/null 2>&1 || { sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q x11-xkb-utils > /dev/null 2>&1; }
fi
setxkbmap de || { echo "could not set the German layout"; exit 2; }
echo "layout: $(setxkbmap -query | tr '\n' ' ')"
echo "the main '+' key: $(xmodmap -pke 2> /dev/null | grep -E '= plus ' | head -n 1)"
project="$OUT/three.lynx"
python3 -I - "$project" << 'EOF'
import json, sys
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0,
           "patterns": [{"name": "Pattern 1", "notes": []}, {"name": "Pattern 2", "notes": []}, {"name": "Pattern 3", "notes": []}]},
          open(sys.argv[1], "w"))
EOF
pattern() { # the current pattern, from a save of the project
    local f="$1"; rm -f "$f"
    op file.save "{\"path\":\"$f\"}" > /dev/null
    for _ in $(seq 1 20); do [[ -s "$f" ]] && break; sleep 0.25; done
    python3 -I -c 'import json, sys; print(json.load(open(sys.argv[1])).get("currentPattern", "?"))' "$f" 2> /dev/null || echo "?"
}
metronome() {
    python3 -I -c 'import json, sys; a = json.loads(sys.argv[1]).get("result") or {}; print(str((a.get("control") or {}).get("on", "?")).lower())' "$(op ui.find '{"target":"metronome"}')"
}
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof pid win p0 m0 p1 m1 p2 m2 pad main
    mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    printf '{\n  "transport.metronome": ["+"]\n}\n' > "$prof/LYNX/keys.json"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 > "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no welcome card or start page over the window)
    LYNX_PROFILE_DIR="$prof" "$app" --demo "$project" > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    op ui.open "{\"file\":\"$project\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 10
    win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    # (the Channel rack floats over the Playlist and had the keys: Numpad + played a note, "Note off: G6" in the runner's
    # picture. F6 hides it and a click on the Playlist's header gives the Playlist the keys, as a user does)
    xdotool mousemove 2 2; xdotool key F6; sleep 1
    local hx hy hw hh; read -r hx hy hw hh <<< "$(python3 -I -c 'import json, sys; r = ((json.loads(sys.argv[1]).get("result") or {}).get("control") or {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$(op ui.find '{"target":"text:Playlist"}')")"
    [[ "$hx" -ge 0 ]] && { xdotool mousemove $((hx + hw / 2)) $((hy + hh / 2)) click 1; sleep 0.6; }
    xdotool mousemove 2 2; sleep 1
    p0="$(pattern "$O/s0.lynx")"; m0="$(metronome)"
    xdotool key KP_Add; sleep 1.2
    p1="$(pattern "$O/s1.lynx")"; m1="$(metronome)"
    import -window root "$O/after-pad.png"
    [[ "$p0" == 0 && "$p1" == 1 && "$m1" == "$m0" ]] && pad=ok || pad=RED
    echo "$who pad: Numpad + -> pattern $p0 -> $p1 (want 0 -> 1), metronome $m0 -> $m1 (want unchanged) -> $pad" | tee -a "$OUT/table.txt"
    xdotool key plus; sleep 1.2
    p2="$(pattern "$O/s2.lynx")"; m2="$(metronome)"
    import -window root "$O/after-main.png"
    [[ "$m2" != "$m1" && "$m2" != "?" && "$p2" == "$p1" ]] && main=ok || main=RED
    echo "$who main: the main '+' (bound to the metronome) -> metronome $m1 -> $m2 (want switched), pattern $p1 -> $p2 (want unchanged) -> $main" | tee -a "$OUT/table.txt"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ "$p0" == "?" || "$m0" == "?" ]] && return 2
    [[ $pad == ok && $main == ok ]] && return 0
    return 1
}
: > "$OUT/table.txt"
one head "$APP"; h=$?
b=0
if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; b=$?; fi
setxkbmap us
cat "$OUT/table.txt"
[[ $h -eq 2 || $b -eq 2 ]] && exit 2
[[ $h -ne 0 ]] && exit 1
case "${LYNX_EXPECT_BASE:-}" in
    red) [[ $b -eq 1 ]] || { echo "the base was not red: this proves nothing"; exit 1; } ;;
    green) [[ $b -eq 0 ]] || { echo "the base was red: the head must be no worse than it, and the base row says it was fine"; exit 1; } ;;
esac
exit 0
