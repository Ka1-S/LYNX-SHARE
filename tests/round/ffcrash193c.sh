#!/usr/bin/env bash
# Round 193c (Q57): FFmpeg that crashes while it reads a film's sound (a static FFmpeg 7.0.2 on every .ts file of Ubuntu 26.04:
# exit 139). LYNX took the sound up to the crash, or nothing, for the whole sound and said nothing; an export came out silent.
# A stand-in "ffmpeg" (the profile's ffmpeg-location.txt) runs the real one, but crashes (SIGSEGV) when asked for the sound
# ("-vn"):
#   gconv   ...unless GCONV_PATH is set and empty (the stand-in for "that FFmpeg reads the file with an empty GCONV_PATH")
#   always  ...every time
# A project with a Video Player channel playing a 4 s film (a 440 Hz tone) over two bars. LYNX starts with it, then the export
# as a user makes it: Ctrl+R, the file name typed into the save dialog, Enter, Enter on the Export window. Read: LYNX's log
# ("LYNX notice:" / "LYNX export notice:", the texts the notice and the finished export show) and the exported WAV's level.
# Green (head): gconv: no failure said and the WAV has the tone; always: the notice and the export both name the film and exit
# code 139, and the WAV has no tone from it. With LYNX_CI_BASE (0.1.35.1) the base's rows are printed beside it (red: silent
# in both modes and nothing said).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
op() { python3 -I "$here/ctl193c.py" "$conn" "$@"; }
rect() {
    python3 -I -c 'import json, sys; a = (json.loads(sys.argv[1]).get("result") or {}); r = a.get("control", {}).get("screen") or {}; print(r.get("x", -1), r.get("y", -1), r.get("width", 0), r.get("height", 0))' "$1"
}
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
real="$(command -v ffmpeg)"; echo "real ffmpeg: $real ($("$real" -version | head -n 1))"
W="$(mktemp -d)"; mkdir -p "$W/bin"
cat > "$W/bin/ffmpeg" << EOF
#!/bin/sh
case " \$* " in *" -vn "*)
    if [ "\$(cat "$W/mode")" = always ] || [ "\${GCONV_PATH-unset}" != "" ]; then echo "\$*" >> "$W/crashes"; kill -SEGV \$\$; fi ;;
esac
exec "$real" "\$@"
EOF
chmod +x "$W/bin/ffmpeg"
"$real" -v error -nostdin -y -f lavfi -i "color=c=navy:s=320x180:r=25:d=4" -f lavfi -i "sine=frequency=440:duration=4" -shortest -c:v libx264 -pix_fmt yuv420p -c:a aac "$W/film.mp4" || exit 2
python3 -I - "$W/film.mp4" "$W/project.lynx" << 'EOF'
import base64, json, struct, sys
film, out = sys.argv[1], sys.argv[2]
# the Video Player's state (core/VideoPlayer.cpp write): FL's version 3 + LYNX's tail; slaved, sound on, volume 100
b = bytearray()
b += struct.pack("<i", 3)
b += struct.pack("<I", 2 | 0x10 | 0x80)          # keep aspect, audio on, slave
b += struct.pack("<iiiii", 0, 3, 100, 0, 0)       # time display, 3, volume, mute, play
w = film.encode("utf-16-le")
b += bytes([len(w) // 2]) + w
b += struct.pack("<ii", 375, 0) + struct.pack("<qq", 0, 0)
b += b"LYNXvp1\0" + struct.pack("<q", 0)
BAR = 4 * 960
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0, "mode": "song",
           "channels": [{"name": "Video", "instrument": "videoplayer", "pluginState": base64.b64encode(bytes(b)).decode(), "volume": 0.78,
                         "pan": 0.0, "muted": False, "mixer": 0}],
           "patterns": [{"name": "Pattern 1", "notes": [[0, 240, 0, 60, 0.8]]}],
           "playlist": [[0, 0, 0, 2 * BAR, 0]]}, open(out, "w"))
EOF
level() { # <wav>: the RMS in dBFS of its first 3 s (ffmpeg's astats), or "none"
    [[ -s "$1" ]] || { echo none; return; }
    "$real" -v error -nostdin -t 3 -i "$1" -af astats=metadata=1:reset=0,ametadata=print:key=lavfi.astats.Overall.RMS_level:file=- -f null - 2> /dev/null | grep -o 'RMS_level=[-0-9.inf]*' | tail -n 1 | cut -d= -f2
}
one() { # <who> <app> <mode>: prints its row; 0 green, 1 red, 2 could not tell
    local who="$1-$3" app="$2" mode="$3" O prof pid win wav said exp lv row=ok
    O="$OUT/$who"; mkdir -p "$O"; prof="$(mktemp -d)"; mkdir -p "$prof/LYNX"
    echo "$mode" > "$W/mode"; : > "$W/crashes"
    echo "$W/bin/ffmpeg" > "$prof/LYNX/ffmpeg-location.txt"
    date > "$prof/LYNX/setup-done.txt"; echo en > "$prof/LYNX/language.txt"; echo startPage=0 >> "$prof/LYNX/ui-options.txt"; printf 'choice=keep\ntipsOff=1\n' > "$prof/LYNX/onboarding.txt" # (the welcome card answered once) # (no start page over the window)
    wav="$W/out-$who.wav"; rm -f "$wav"
    LYNX_PROFILE_DIR="$prof" "$app" --demo "$W/project.lynx" > "$O/lynx.log" 2>&1 & pid=$!
    conn=""; for _ in $(seq 1 120); do conn="$(find "$prof" -name connection.json 2> /dev/null | head -n 1)"; [[ -n "$conn" ]] && break; sleep 0.5; done
    op ui.open "{\"file\":\"$W/project.lynx\"}" > /dev/null; sleep 3 # (opened as File > Open does: a project after --demo on the command line was not opened)
    sleep 20
    win="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | head -n 1)"
    [[ -n "$win" ]] || { echo "$who: no LYNX window"; kill "$pid" 2> /dev/null; return 2; }
    xdotool windowactivate --sync "$win" 2> /dev/null; xdotool mousemove 2 2; sleep 1
    import -window root "$O/opened.png"
    # the export, by hand: Ctrl+R opens the Export window, a click on its Export button opens the save dialog, the name typed
    # into it and Enter (the control API only says where the button is)
    xdotool key ctrl+r; sleep 4; import -window root "$O/export-1.png"
    local bx by bw bh; read -r bx by bw bh <<< "$(rect "$(op ui.find '{"target":"export.start"}')")"
    [[ "$bx" -ge 0 ]] && xdotool mousemove $((bx + bw / 2)) $((by + bh / 2)) click 1; sleep 4; import -window root "$O/export-2.png"
    # (the name box, clicked first: the keys went to the file list, the name stayed project.wav and an older one was there to
    # overwrite, the runner's pictures)
    local fx fy fw fh; read -r fx fy fw fh <<< "$(rect "$(op ui.find '{"target":"text:project.wav"}')")"
    [[ "$fx" -ge 0 && "$fw" -gt 0 ]] && { xdotool mousemove $((fx + fw / 2)) $((fy + fh / 2)) click 1; sleep 0.4; }
    xdotool key ctrl+a; xdotool type --delay 20 "$wav"; sleep 0.5; xdotool key Return; sleep 25; import -window root "$O/export-3.png"
    xdotool key Return; sleep 1 # (a box that says it is done)
    kill "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
    said="$(grep -o 'LYNX notice: FFmpeg crashed[^|]*' "$O/lynx.log" | head -n 1)"
    exp="$(grep -o 'LYNX export notice: .*' "$O/lynx.log" | head -n 1)"
    lv="$(level "$wav")"
    echo "$who: the stand-in crashed $(wc -l < "$W/crashes") time(s); exported WAV RMS ${lv:-?} dBFS; notice: ${said:-none}; export: ${exp:-none}" | tee -a "$OUT/table.txt"
    [[ "$lv" == none ]] && { echo "$who: no WAV was exported (pictures export-*.png)" | tee -a "$OUT/table.txt"; return 2; }
    local loud=no; python3 -I -c 'import sys; v = sys.argv[1]; sys.exit(0 if v not in ("", "-inf") and float(v) > -40 else 1)' "$lv" && loud=yes
    if [[ $mode == gconv ]]; then
        [[ $loud == yes && -z "$said" && -z "$exp" ]] || row=RED
    else
        [[ $loud == no && "$said" == *"film.mp4 (exit code 139)"* && "$exp" == *"film.mp4"*"exit code 139"* ]] || row=RED
    fi
    echo "$who -> $row (the tone in the WAV: $loud)" | tee -a "$OUT/table.txt"
    [[ $row == ok ]]
}
: > "$OUT/table.txt"
h=0; for m in gconv always; do one head "$APP" $m; r=$?; [[ $r -eq 1 || ($r -eq 2 && $h -eq 0) ]] && h=$r; done
b=0; if [[ -n "${BASE_APP:-}" ]]; then for m in gconv always; do one base "$BASE_APP" $m; r=$?; [[ $r -eq 1 || ($r -eq 2 && $b -eq 0) ]] && b=$r; done; fi
cat "$OUT/table.txt"
echo "== head $h, base ${BASE_APP:+$b}${BASE_APP:-not asked} (0 green, 1 red, 2 could not tell)"
[[ $h -eq 2 ]] && exit 2
exit $h
