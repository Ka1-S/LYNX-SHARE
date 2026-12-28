#!/usr/bin/env bash
# Round 193c, Q36: in Convert audio files, do the column headings stand over their columns' texts when the list has its scroll
# bar? As a user: 40 short WAV files in ~/Music (HOME is a fresh folder), Tools > Convert audio files (the control API's
# ui.action only opens the window), a real click on "Add folder...", Return in the folder chooser (it opens in ~/Music: Return
# takes that folder), then a picture. The system dialogs are kept out (a zenity and a kdialog on PATH that do not answer), so
# JUCE's own chooser opens on every runner. tests/round/convheads193c.py reads, in the picture, the left edge of the headings
# "Source" and "New file" and of the first row's texts under them: green when both stand within 1 px. LYNX_CI_BASE (R5, before
# the repair): the headings stood 4-6 px right of their texts; the base has to be red.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof home shim pid conn x y w h r
    mkdir -p "$O"; prof="$(mktemp -d)"; home="$(mktemp -d)"; shim="$(mktemp -d)"
    mkdir -p "$prof/LYNX" "$home/Music"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 > "$prof/LYNX/ui-options.txt"
    printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt"
    python3 -I - "$home/Music" << 'PY'
import struct, sys, wave
for i in range(1, 41):
    with wave.open(f"{sys.argv[1]}/tone-{i:02d}.wav", "wb") as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(44100)
        f.writeframes(b"".join(struct.pack("<h", 0) for _ in range(4410)))
PY
    printf '#!/bin/sh\nexit 1\n' > "$shim/zenity"; cp "$shim/zenity" "$shim/kdialog"; chmod +x "$shim/zenity" "$shim/kdialog"
    HOME="$home" PATH="$shim:$PATH" LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: LYNX's control API did not start"; kill "$pid" 2> /dev/null; return 2; }
    sleep 8
    op ui.action '{"id":"tools.convertAudio"}' > "$O/open.json"; sleep 2
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"convert.addFolder"}')")"
    [[ "$x" -ge 0 && "$w" -gt 0 ]] || { echo "$who: no \"Add folder...\" button"; import -window root "$O/no-button.png"; kill "$pid"; return 2; }
    xdotool mousemove $((x + w / 2)) $((y + h / 2)) click 1; sleep 2.5
    import -window root "$O/chooser.png"
    xdotool key Return; sleep 4
    xdotool mousemove 2 2; sleep 1
    import -window root "$O/list.png"
    op ui.find '{"target":"convert.list"}' > "$O/list.json"
    read -r x y w h <<< "$(rect "$(cat "$O/list.json")")"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    [[ "$x" -ge 0 && "$w" -gt 0 ]] || { echo "$who: the list was not found"; return 2; }
    python3 -I "$here/convheads193c.py" "$O/list.png" "$x" "$y" "$w" "$h" | tee "$O/verdict.txt"
    r=${PIPESTATUS[0]}; echo "$who: $(tail -n 1 "$O/verdict.txt")" >> "$OUT/table.txt"; return "$r"
}
: > "$OUT/table.txt"
one head "$APP"; head=$?
base=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
cat "$OUT/table.txt"
echo "== head $head, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
if [[ -n "${BASE_APP:-}" && $base -ne 1 ]]; then echo "the base is not red: this proves nothing"; exit 1; fi
exit 0
