#!/usr/bin/env bash
# Round 193c (issue #589): the Global sampler, as a user. A project with a tone (an 8 s WAV) on the Playlist; LYNX starts
# with --demo only so that its control API can say where things are, open the project, start and stop the song and save
# a copy to read. With real clicks and drags (xdotool): Tools › "Global sampler... (LYNX)", its switch "Keep the last
# seconds", the song plays 5 s, "Show now", a drag over the strip selects a part of it, a drag from inside the selection
# drops it onto the Playlist's fourth track. Read: the saved copy.
#   window   the menu item opens the window
#   clip     a new audio clip on the Playlist whose file is a "Global sampler ....wav" that exists, holds sound (not
#            silence) and is about as long as the selection
# Green on the head. With LYNX_CI_BASE (0.1.35.1) the base's rows are printed beside it (red there: no such item).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("cell") or a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
W="$(mktemp -d)"
python3 -I - "$W" << 'EOF'
import json, math, struct, sys, wave
w = sys.argv[1]
with wave.open(w + "/tone.wav", "wb") as f:
    f.setnchannels(1); f.setsampwidth(2); f.setframerate(44100)
    f.writeframes(b"".join(struct.pack("<h", int(12000 * math.sin(2 * math.pi * 220 * k / 44100))) for k in range(8 * 44100)))
BAR = 3840
song = {"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0, "mode": "song",
        "channels": [{"name": "Tone", "instrument": "audioClip", "samplePath": w + "/tone.wav", "sample": w + "/tone.wav",
                      "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 0}],
        "patterns": [{"name": "Pattern 1", "notes": []}],
        "playlist": [[0, 0, 0, 4 * BAR, 0, 1, 0]], "currentArrangement": 0, "arrangements": [{"name": "Arrangement 1"}]}
json.dump(song, open(w + "/tone.lynx", "w"))
EOF
click() { # <x> <y>: a real click
    xdotool mousemove "$1" "$2"; sleep 0.3; xdotool click 1; sleep 0.8
}
drag() { # <x0> <y0> <x1> <y1>: a real drag in steps
    local k; xdotool mousemove "$1" "$2"; sleep 0.3; xdotool mousedown 1; sleep 0.2
    for k in 1 2 3 4 5 6 7 8 9 10; do xdotool mousemove $(($1 + ($3 - $1) * k / 10)) $(($2 + ($4 - $2) * k / 10)); sleep 0.12; done
    sleep 0.3; xdotool mouseup 1; sleep 1
}
one() { # <who> <app>: 0 green, 1 red, 2 could not tell
    local who="$1" app="$2" O="$OUT/$1" prof pid conn x y w h mx my mw mh sx sy sw sh tx ty tw th
    mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 > "$prof/LYNX/ui-options.txt"
    printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt"
    LYNX_PROFILE_DIR="$prof" "$app" --demo > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "$who: no control API"; kill "$pid" 2> /dev/null; return 2; }
    sleep 6
    op ui.open "{\"file\":\"$W/tone.lynx\"}" > "$O/open.json"; sleep 4
    local win; win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; [[ -n "$win" ]] && xdotool windowactivate --sync "$win" 2> /dev/null
    op ui.show '{"panel":"playlist"}' > /dev/null; sleep 1
    xdotool mousemove 2 2; xdotool key F6; sleep 1 # (the Channel rack floats over the Playlist: hidden, as a user does)
    # Tools › Global sampler... (LYNX)
    read -r mx my mw mh <<< "$(rect "$(op ui.find '{"target":"text:Tools"}')")"
    [[ "$mx" -ge 0 ]] && click $((mx + mw / 2)) $((my + mh / 2))
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"menu:Global sampler... (LYNX)"}')")"
    if [[ "$x" -lt 0 || "$w" -le 0 ]]; then
        echo "$who: window RED (Tools has no \"Global sampler... (LYNX)\")"; import -window root "$O/no-item.png"
        xdotool key Escape; kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null; return 1
    fi
    xdotool mousemove $((x + 20)) $((y + h / 2)); sleep 0.3; click $((x + w / 3)) $((y + h / 2)); sleep 1
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"globalsampler.keep"}')")"
    [[ "$x" -ge 0 && "$w" -gt 0 ]] || { echo "$who: window RED (the window did not open)"; import -window root "$O/no-window.png"; kill "$pid"; return 1; }
    echo "$who: window ok"
    click $((x + 12)) $((y + h / 2)) # the switch
    import -window root "$O/switched-on.png"
    op ui.action '{"id":"transport.play"}' > /dev/null; sleep 5; op ui.action '{"id":"transport.stop"}' > /dev/null; sleep 0.5
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"globalsampler.show"}')")"
    [[ "$x" -ge 0 ]] && click $((x + w / 2)) $((y + h / 2))
    read -r sx sy sw sh <<< "$(rect "$(op ui.find '{"target":"globalsampler.strip"}')")"
    import -window root "$O/shown.png"
    [[ "$sx" -ge 0 && "$sw" -gt 0 ]] || { echo "$who: no strip"; kill "$pid"; return 2; }
    drag $((sx + sw * 30 / 100)) $((sy + sh / 2)) $((sx + sw * 60 / 100)) $((sy + sh / 2)) # select
    import -window root "$O/selected.png"
    read -r tx ty tw th <<< "$(rect "$(op ui.find '{"target":"playlist","cell":{"row":3,"column":2}}')")"
    [[ "$tx" -ge 0 ]] || { echo "$who: the Playlist's fourth track was not found"; kill "$pid"; return 2; }
    drag $((sx + sw * 45 / 100)) $((sy + sh / 2)) $((tx + tw / 2)) $((ty + th / 2)) # out, onto the Playlist
    xdotool mousemove 2 2; sleep 1; import -window root "$O/dropped.png"
    local saved="$O/saved.lynx"; op file.save "{\"path\":\"$saved\"}" > /dev/null
    for _ in $(seq 1 20); do [[ -s "$saved" ]] && break; sleep 0.25; done
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    python3 -I - "$saved" "$who" << 'EOF'
import json, os, sys, wave, struct
path, who = sys.argv[1], sys.argv[2]
try:
    song = json.load(open(path))
except Exception as e:
    print(f"{who}: clip could not tell (no saved copy: {e})"); sys.exit(2)
channels = song.get("channels", [])
found = None
for c in (song.get("playlist") or (song.get("arrangements") or [{}])[0].get("clips") or []):
    if len(c) >= 7 and c[5] == 1 and 0 <= c[6] < len(channels):
        p = channels[c[6]].get("samplePath") or channels[c[6]].get("sample") or ""
        if "Global sampler" in os.path.basename(p):
            found = (c, p)
if found is None:
    print(f"{who}: clip RED (no audio clip of a Global sampler file on the Playlist)"); sys.exit(1)
clip, p = found
ok = os.path.isfile(p)
seconds, peak = 0.0, 0.0
if ok:
    import subprocess
    # (32-bit float WAV: read with Python's own struct, frames after the 'data' chunk)
    data = open(p, "rb").read()
    i = data.find(b"data")
    n = struct.unpack("<I", data[i + 4:i + 8])[0]
    floats = struct.unpack(f"<{n // 4}f", data[i + 8:i + 8 + n - n % 4])
    rate = struct.unpack("<I", data[24:28])[0]
    seconds = len(floats) / 2 / rate
    peak = max((abs(v) for v in floats), default=0.0)
good = ok and seconds > 0.3 and peak > 0.01
print(f"{who}: clip {'ok' if good else 'RED'} (track {clip[1]}, file {os.path.basename(p)}, {seconds:.2f} s, peak {peak:.3f})")
sys.exit(0 if good else 1)
EOF
}
one head "$APP"; head=$?
base=0; if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP"; base=$?; fi
echo "== head $head, base ${BASE_APP:+$base}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $head -eq 0 ]] || exit 1
if [[ -n "${BASE_APP:-}" && $base -ne 1 ]]; then echo "the base is not red: this proves nothing"; exit 1; fi
exit 0
