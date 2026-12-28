#!/usr/bin/env bash
# Round 193c (Q42): a film on a video track that is missing when the project opens (a drive not there yet, a file being
# copied) and then comes back: its Playlist thumbnails stayed empty until its window, playback or an export looked at it.
# LYNX starts with the project while the film is not at its place (--demo only so that its control API can say where the
# Playlist is; nothing is done through it), the film is then put there (as a copy finishing), and nothing else is touched.
# Read: the colourful pixels of the film's test picture (ffmpeg's testsrc bars) in the Playlist, 20 s after the film came back.
# Green (head): thousands; with LYNX_CI_BASE (0.1.35.1) the base's count is printed beside it (red: none).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
W="$(mktemp -d)"
ffmpeg -v error -nostdin -y -f lavfi -i "testsrc=s=640x360:r=25:d=20" -c:v libx264 -preset ultrafast -pix_fmt yuv420p "$W/source.mp4" || exit 2
colourful() { # <png> <x> <y> <w> <h>: pixels with a strong colour (testsrc's bars), not LYNX's greys
    python3 -I - "$@" << 'EOF'
import subprocess, sys
p, x, y, w, h = sys.argv[1], *map(int, sys.argv[2:6])
d = subprocess.run(["convert", p, "-crop", f"{w}x{h}+{x}+{y}", "+repage", "-depth", "8", "rgb:-"], check=True, capture_output=True).stdout
n = 0
for i in range(0, len(d) - 2, 3):
    r, g, b = d[i], d[i + 1], d[i + 2]
    if max(r, g, b) - min(r, g, b) > 90 and max(r, g, b) > 120:
        n += 1
print(n)
EOF
}
one() { # <who> <app>: prints the count
    local who="$1" app="$2" O prof pid film x y w h before after
    O="$OUT/$who"; mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 > "$prof/LYNX/ui-options.txt"
    printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt"
    film="$O/film.mp4"; rm -f "$film"
    python3 -I - "$film" "$O/project.lynx" << 'EOF'
import json, sys
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "mode": "song",
           "video": {"tracks": [{"name": "Film", "height": 120, "clips": [{"path": sys.argv[1], "start": 0.0, "offset": 0.0, "length": 20.0, "duration": 20.0, "uid": 11}]}]}},
          open(sys.argv[2], "w"))
EOF
    LYNX_PROFILE_DIR="$prof" "$app" --demo "$O/project.lynx" > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    op ui.open "{\"file\":\"$O/project.lynx\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 12
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"playlist"}')")"
    xdotool mousemove 2 2; sleep 1; import -window root "$O/missing.png"
    before="$(colourful "$O/missing.png" "$x" "$y" "$w" "$h")"
    cp "$W/source.mp4" "$film.part" && mv "$film.part" "$film" # (the copy finishes: the film is at its place at once)
    sleep 20; import -window root "$O/back.png"
    after="$(colourful "$O/back.png" "$x" "$y" "$w" "$h")"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    echo "$who: the film's colours in the Playlist while it was missing $before, 20 s after it came back $after" | tee -a "$OUT/table.txt" >&2
    echo "$after"
}
: > "$OUT/table.txt"
h="$(one head "$APP")"
if [[ -n "${BASE_APP:-}" ]]; then one base "$BASE_APP" > /dev/null; fi
cat "$OUT/table.txt"
[[ "$h" -gt 2000 ]] && exit 0
exit 1
