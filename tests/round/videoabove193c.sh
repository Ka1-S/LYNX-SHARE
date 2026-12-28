#!/usr/bin/env bash
# Round 193c (Q60, decision D6): the video window went behind LYNX's main window at any click in it. Now (a LYNX extra, on)
# it stays above the main window. By hand: a project with a film on a video track, View > Video window opened from the
# menu bar, then a click in the Playlist's empty grid (the control API only says where the menu items are). Read: the window
# manager's stacking order (_NET_CLIENT_LIST_STACKING, xprop): the video window must be above the main window after the
# click. And with the extra off (ui-options.txt videoWindowAbove=0, as the Settings switch saves it) it goes behind as before.
# Green (head): above with the extra, behind without. With LYNX_CI_BASE (R5, where the video window came in) the base's row is
# printed beside it (red: behind).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
command -v xprop > /dev/null || sudo apt-get install -y -qq x11-utils > /dev/null 2>&1
W="$(mktemp -d)"
ffmpeg -v error -nostdin -y -f lavfi -i "testsrc=s=640x360:r=25:d=10" -c:v libx264 -preset ultrafast -pix_fmt yuv420p "$W/film.mp4" || exit 2
python3 -I - "$W/film.mp4" "$W/project.lynx" << 'EOF'
import json, sys
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "mode": "song",
           "video": {"tracks": [{"name": "Film", "clips": [{"path": sys.argv[1], "start": 0.0, "offset": 0.0, "length": 10.0, "duration": 10.0, "uid": 9}]}]}},
          open(sys.argv[2], "w"))
EOF
order() { # <main window id> <video window id>: "above" when the video window is later (higher) in the stacking list
    python3 -I -c '
import sys
stack = [int(w, 16) for w in sys.argv[1].split("#", 1)[-1].replace(",", " ").split()]
m, v = int(sys.argv[2]), int(sys.argv[3])
print("above" if m in stack and v in stack and stack.index(v) > stack.index(m) else "behind" if m in stack and v in stack else "?")' "$(xprop -root _NET_CLIENT_LIST_STACKING)" "$1" "$2"
}
one() { # <who> <app> <extra on: 1|0>: prints "above" / "behind" / "?"
    local who="$1-$3" app="$2" O prof pid main video mx my mw mh x y w h
    O="$OUT/$who"; mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; printf 'startPage=0\nvideoWindowAbove=%s\n' "$3" > "$prof/LYNX/ui-options.txt"
    printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt"
    [[ $3 == 0 ]] && echo 'extrasUserSet=video.windowAboveLynx' >> "$prof/LYNX/ui-options.txt"
    LYNX_PROFILE_DIR="$prof" "$app" --demo "$W/project.lynx" > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    [[ -n "$conn" ]] || { echo "?"; kill "$pid" 2> /dev/null; return; }
    op ui.open "{\"file\":\"$W/project.lynx\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 12
    main="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"; xdotool windowactivate --sync "$main" 2> /dev/null
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"menu:View"}')")"; xdotool mousemove $((x + w / 2)) $((y + h / 2)) click 1; sleep 1
    read -r x y w h <<< "$(rect "$(op ui.find '{"target":"menu:Video window"}')")"
    [[ "$x" -ge 0 ]] && { xdotool mousemove $((x + w / 3)) $((y + h / 2)) click 1; sleep 3; }
    video="$(xdotool search --onlyvisible --name 'film.mp4|Film|Video' 2> /dev/null | grep -v "^$main$" | head -n 1)"
    read -r mx my mw mh <<< "$(rect "$(op ui.find '{"target":"playlist"}')")"
    xdotool mousemove $((mx + mw - 80)) $((my + mh - 60)) click 1; sleep 2   # (the Playlist's grid, away from the video window)
    import -window root "$O/after-click.png"
    [[ -n "$video" && -n "$main" ]] && order "$main" "$video" || echo "?"
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
}
: > "$OUT/table.txt"
h1="$(one head "$APP" 1)"; h0="$(one head "$APP" 0)"
echo "head: with the extra (default) the video window is $h1 the main window after a click in it (want above); switched off: $h0 (want behind)" | tee -a "$OUT/table.txt"
if [[ -n "${BASE_APP:-}" ]]; then b1="$(one base "$BASE_APP" 1)"; echo "base: $b1 (no such extra there)" | tee -a "$OUT/table.txt"; fi
[[ $h1 == "?" || $h0 == "?" ]] && exit 2
[[ $h1 == above && $h0 == behind ]] && exit 0
exit 1
