#!/usr/bin/env bash
# round 192c: on Linux an instrument's window keeps the size its edge was drawn to, closed and opened again with its project. The size
# comes from outside (xdotool windowsize, for LYNX the same event as a drag of the edge); nobody calls the constrainer's resizeEnd,
# as on a user's desktop. Three programs: the released 0.1.35.1 (kept it), this commit's base (loses it: red), this build.
# The project's Scaling must stay as it is, and a window that nobody drew opens as large as before
set -uo pipefail
rc=0
cd "$TMPDIR" || exit 2
command -v xdotool > /dev/null || { echo "FAIL no xdotool on this machine"; exit 2; }
u=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta; f=LYNX-0.1.35.1-beta-x86_64.AppImage
curl -fsSLO "$u/$f" || exit 2
curl -fsSL "$u/SHA256SUMS.txt" -o sums && grep -F "$f" sums | grep -v zsync | sha256sum -c - || exit 2
chmod +x "$f" && "./$f" --appimage-extract > /dev/null || exit 2
export DISPLAY=:133
Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
sleep 2; openbox > /dev/null 2>&1 & wm=$!
sleep 2
cat > start.py <<'P'
import json
ch = [{'name': n, 'instrument': 'kick', 'engineRev': 32, 'volume': 0.78, 'pan': 0.0, 'muted': False, 'mixer': 0, 'uid': '000001000000000%d' % (i + 1)} for i, n in enumerate(('DrawnKick', 'LeftKick'))]
print(json.dumps({'format': 'lynx-project', 'version': 1, 'savedBy': 'nothing yet', 'bpm': 130.0, 'beatsPerBar': 4, 'currentPattern': 0, 'mode': 'pattern', 'channels': ch,
    'patterns': [{'name': '', 'notes': [], 'uid': '0000010000000004'}], 'playlist': [], 'mixer': [{'name': 'Master', 'volume': 0.8, 'pan': 0.0, 'muted': False, 'solo': False}],
    'nextUid': '0000000000000018', 'arrangementUids': ['0000010000000009'],
    'windowPlaces': [['ch:1099511627777', 300, 150, 491, 182, True], ['ch:1099511627778', 300, 600, 491, 182, True]]}))
P
windows() { # "name|width|height|id" of every window that shows
    local w n g
    for w in $(xdotool search --onlyvisible --name '.' 2> /dev/null); do
        n=$(xdotool getwindowname "$w" 2> /dev/null); g=$(xdotool getwindowgeometry --shell "$w" 2> /dev/null) || continue
        printf '%s|%s|%s|%s\n' "$n" "$(sed -n 's/^WIDTH=//p' <<< "$g")" "$(sed -n 's/^HEIGHT=//p' <<< "$g")" "$w"
    done | sort -u
}
of() { windows | grep -F "$1" | head -n 1 | cut -d'|' -f"$2"; }
app=0
start() { # <binary>
    LYNX_PROFILE_DIR="$TMPDIR/profile" LYNX_DOCKED_PLUGINS=0 "$1" "$TMPDIR/song.lynx" > "$TMPDIR/app.log" 2>&1 & app=$!
    for _ in $(seq 120); do [[ -n "$(of DrawnKick 4)" && -n "$(of LeftKick 4)" ]] && break; sleep 1; done
    sleep 6; [[ -n "$(of DrawnKick 4)" && -n "$(of LeftKick 4)" ]] || { echo "the two windows did not open"; windows; tail -n 5 "$TMPDIR/app.log"; }
}
save_and_quit() {
    local m; m=$(of 'LYNX SHARE' 4); xdotool windowactivate "$m" 2> /dev/null; sleep 1; xdotool key ctrl+s; sleep 5
    xdotool windowactivate "$m" 2> /dev/null; sleep 1; xdotool key alt+F4
    for _ in $(seq 40); do kill -0 "$app" 2> /dev/null || break; sleep 0.5; done
    kill -0 "$app" 2> /dev/null && { echo "it did not close by itself"; windows; kill -9 "$app"; }
    wait "$app" 2> /dev/null; sleep 1
}
near() { (( $1 - $2 <= 3 && $2 - $1 <= 3 )); }
round() { # <name> <binary> <width> <height>: the size drawn to, and what is there after saving, quitting and opening the project
    rm -rf "$TMPDIR/profile"; mkdir -p "$TMPDIR/profile/LYNX"; date > "$TMPDIR/profile/LYNX/setup-done.txt"
    printf 'choice=skip\npending=0\ntipsOff=1\n' > "$TMPDIR/profile/LYNX/onboarding.txt"; echo en > "$TMPDIR/profile/LYNX/language.txt"
    python3 start.py > song.lynx
    start "$2"; w0=$(of DrawnKick 2); h0=$(of DrawnKick 3); l0=$(of LeftKick 2)
    xdotool windowsize "$(of DrawnKick 4)" "$3" "$4"; sleep 2; w1=$(of DrawnKick 2); h1=$(of DrawnKick 3)
    import -window root "$OUT/$1-drawn.png" 2> /dev/null
    save_and_quit; cp song.lynx "$OUT/$1.lynx"
    saved=$(python3 -c "import json; s = json.load(open('song.lynx')); print(s.get('savedBy'), [c.get('editorScale', 0) for c in s['channels']] == [0, 0])")
    start "$2"; w2=$(of DrawnKick 2); h2=$(of DrawnKick 3); l2=$(of LeftKick 2)
    import -window root "$OUT/$1-again.png" 2> /dev/null; save_and_quit
    echo "$1: opened $w0 x $h0, drawn $w1 x $h1, opened again $w2 x $h2; the other window $l0, then $l2 wide; saved by, Scaling untouched: $saved"
    [[ "$w1" == "$3" && "$h1" == "$4" ]] || { echo "FAIL $1: the window did not take the size: nothing proven"; rc=1; }
    [[ "$saved" == *True && "$saved" != nothing* ]] || { echo "FAIL $1: not saved, or the project's Scaling changed"; rc=1; }
    near "$l0" "$l2" || { echo "FAIL $1: the window nobody drew has another size"; rc=1; }
}
# (736 x 273 is the page of 491 x 182 half as large again)
round released "$TMPDIR/squashfs-root/AppRun" 736 273; near "$w2" 736 && near "$h2" 273 && echo "ok   0.1.35.1 keeps it" || { echo "FAIL 0.1.35.1 did not keep it"; rc=1; }
if [[ -n "${BASE_APP:-}" ]]; then
    round base "$BASE_APP" 736 273; near "$w2" 736 && { echo "FAIL the base keeps it: this check shows nothing"; rc=1; } || echo "ok   red without the repair: $w2 x $h2"
else echo "FAIL no base build to compare with"; rc=1; fi
round head "$APP" 736 273; near "$w2" 736 && near "$h2" 273 && echo "ok   this build keeps it" || { echo "FAIL this build does not keep it"; rc=1; }
# a project that 0.1.35.1 saved with a drawn window, opened with this build
cp "$OUT/released.lynx" song.lynx; start "$APP"; w2=$(of DrawnKick 2); h2=$(of DrawnKick 3); l2=$(of LeftKick 2); save_and_quit
near "$w2" 736 && near "$h2" 273 && near "$l2" 491 && echo "ok   0.1.35.1's project opens with its drawn window: $w2 x $h2, the other $l2 wide" || { echo "FAIL 0.1.35.1's project: $w2 x $h2, the other $l2 wide"; rc=1; }
round title-bar "$APP" 491 219; near "$w2" "$w0" && near "$h2" "$h0" && echo "ok   a title bar's height more is not kept" || { echo "FAIL a title bar's height more was kept"; rc=1; }
round strip "$APP" 736 400; near "$w2" 736 && near "$h2" 273 && echo "ok   drawn with an empty strip: the page as large, the strip gone" || { echo "FAIL drawn with an empty strip"; rc=1; }
kill "$wm" "$x" 2> /dev/null
exit $rc
