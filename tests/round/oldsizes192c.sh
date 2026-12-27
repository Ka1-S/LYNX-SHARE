#!/usr/bin/env bash
# round 192c: window sizes set in the released 0.1.35.1 (its AppImage, under a window manager) come back after the update: the project it
# saved, opened with the profile it left, in 0.1.35.1 again and in this build; then saved by this build and opened once more; then the
# project alone. The sizes are set from the window manager's side (xdotool windowsize; for LYNX the same event as a drag): under openbox
# no LYNX window can be resized with the mouse (its hints say so, JUCE on Linux). The rule: a freely sizable window comes back exactly; one
# with a page of fixed proportion comes back exactly when the size has the page's proportion, else with the width it had
# and the height its page has at that width: no empty strip, and the page never smaller than it was
set -uo pipefail
rc=0
cd "$TMPDIR" || exit 2
if [[ -z "${OLD:-}" ]]; then # (OLD: a copy that is there already; SCREEN_READY: a display with a window manager)
    u=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta; f=LYNX-0.1.35.1-beta-x86_64.AppImage
    curl -fsSLO "$u/$f" || exit 2
    curl -fsSL "$u/SHA256SUMS.txt" -o sums && grep -F "$f" sums | grep -v zsync | sha256sum -c - || exit 2
    chmod +x "$f" && "./$f" --appimage-extract > /dev/null || exit 2
    OLD="$TMPDIR/squashfs-root/AppRun"
fi
x='' wm=''
if [[ -z "${SCREEN_READY:-}" ]]; then
    export DISPLAY=:131
    Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; openbox > /dev/null 2>&1 & wm=$!
    sleep 2
fi
python3 - > start.lynx <<'P'
import json
fx = ('apexLimiter', 'ember', 'reverb', 'compressor', 'pocketTremolo', 'hushDeEsser')
at = ((950, 618), (760, 442), (460, 316), (420, 346), (674, 347), (720, 614)) # (the sizes 0.1.35.1 opens them with)
print(json.dumps({'format': 'lynx-project', 'version': 1, 'savedBy': 'nothing yet', 'bpm': 130.0, 'beatsPerBar': 4, 'currentPattern': 0, 'mode': 'pattern',
    'channels': [{'name': 'Kick', 'instrument': 'kick', 'editorScale': 130, 'engineRev': 32, 'volume': 0.78, 'pan': 0.0, 'muted': False, 'mixer': 0, 'uid': '0000010000000001'}],
    'patterns': [{'name': '', 'notes': [], 'uid': '0000010000000004'}], 'playlist': [],
    'mixer': [{'name': 'Master', 'volume': 0.8, 'pan': 0.0, 'muted': False, 'solo': False}, {'name': 'Insert 1', 'volume': 0.8, 'pan': 0.0, 'muted': False, 'solo': False,
               'effects': [{'kind': k, 'on': True} for k in fx]}],
    'nextUid': '0000000000000018', 'arrangementUids': ['0000010000000009'],
    'windowPlaces': [['fx:1:%d' % i, 30 + 150 * i, 60 + 60 * i, w, h, True] for i, (w, h) in enumerate(at)] + [['ch:1099511627777', 500, 90, 638, 237, True]]}))
P
app=0
start() { # <binary> <project> <profile>
    LYNX_PROFILE_DIR="$3" LYNX_DOCKED_PLUGINS=0 "$1" "$2" > "$TMPDIR/app.log" 2>&1 & app=$!
    local i n=0
    for i in $(seq 120); do n=$(windows | grep -c 'Insert 1 (slot'); [[ $n -ge 6 ]] && break; sleep 1; done
    sleep 8; [[ $n -ge 6 ]] || { echo "only $n effect windows opened"; windows; tail -n 5 "$TMPDIR/app.log"; }
}
stop() { # (closed as a user does; a killed app would ask about a crash report at the next start)
    local m; m=$(windows | grep -F 'LYNX SHARE' | head -n 1 | sed 's/.*|//')
    xdotool windowactivate "$m" 2> /dev/null; sleep 1; xdotool key alt+F4
    for _ in $(seq 40); do kill -0 "$app" 2> /dev/null || break; sleep 0.5; done
    kill -0 "$app" 2> /dev/null && { echo "it did not close by itself"; windows; kill -9 "$app"; }
    wait "$app" 2> /dev/null; sleep 1
}
windows() { # "name|width x height|id" of every window that shows
    local w n g
    for w in $(xdotool search --onlyvisible --name '.' 2> /dev/null); do
        n=$(xdotool getwindowname "$w" 2> /dev/null); g=$(xdotool getwindowgeometry --shell "$w" 2> /dev/null) || continue
        printf '%s|%s x %s|%s\n' "$n" "$(sed -n 's/^WIDTH=//p' <<< "$g")" "$(sed -n 's/^HEIGHT=//p' <<< "$g")" "$w"
    done | sort -u
}
give() { # <name> <width> <height>
    local w; w=$(windows | grep -F "$1" | head -n 1 | sed 's/.*|//'); [[ -n "$w" ]] || { echo "no window named $1"; return 1; }
    xdotool windowsize "$w" "$2" "$3"; sleep 1
}
picture() { import -window root "$OUT/$1.png" 2> /dev/null; }
save() { local m; m=$(windows | grep -F 'LYNX SHARE' | head -n 1 | sed 's/.*|//'); xdotool windowactivate "$m" 2> /dev/null; sleep 1; xdotool key ctrl+s; sleep 5; }
sizes() { sed 's/|[0-9]*$//' | grep 'Insert 1 (slot\|Kick'; }

mkprofile() { mkdir -p "$TMPDIR/profile/LYNX"; date > "$TMPDIR/profile/LYNX/setup-done.txt"; printf 'choice=skip\npending=0\ntipsOff=1\n' > "$TMPDIR/profile/LYNX/onboarding.txt"; echo en > "$TMPDIR/profile/LYNX/language.txt"; } # (no first-start wizard)
mkprofile; cp start.lynx song.lynx
start "$OLD" "$TMPDIR/song.lynx" "$TMPDIR/profile"
windows | tee "$OUT/0-opened.txt"; sizes < "$OUT/0-opened.txt" > opened
# free: Reverb, Compressor; in the page's proportion: Apex Limiter, Hush; as a drag of the edge on Windows left it in 0.1.35.1 (the title
# bar not counted, a strip beside the page): Ember, Pocket Tremolo. Kick: an instrument's window keeps no pixels but the channel's Scaling
# (editorScale, per cent; a drag of its edge writes it), so the project has one, and 0.1.35.1 opens, saves and opens it
give 'Apex Limiter' 800 520; give 'Hush' 600 512; give 'Reverb' 650 480; give 'Compressor' 580 376; give 'Ember' 720 398; give 'Pocket Tremolo' 560 268
windows > "$OUT/1-drawn.txt"; sizes < "$OUT/1-drawn.txt" > drawn; cp drawn drawn-old; picture 1-drawn
echo "--- set in 0.1.35.1"; diff opened drawn
[[ $(diff opened drawn | grep -c '^>') -ge 6 ]] || { echo "FAIL fewer than six windows took their size: nothing to compare"; stop; kill $wm $x 2> /dev/null; exit 1; }
save; stop
python3 - <<'P' || rc=1
import json
s = json.load(open('song.lynx')); print('saved by', s.get('savedBy')); print(json.dumps(s.get('windowPlaces')))
print('Scaling', s['channels'][0].get('editorScale')); assert s['channels'][0].get('editorScale') == 130 and s.get('savedBy') == '0.1.35.1' and len(s.get('windowPlaces') or []) >= 7
P
cp song.lynx "$OUT/saved-by-0.1.35.1.lynx"; cp -r profile profile-0.1.35.1
grep -rlI 'fx:1:' profile-0.1.35.1 | sed 's/^/named in the profile too: /'

n=1
again() { # <what> <binary> <name>: the project and the profile as they are now, opened: the sizes by the rule above
    n=$((n + 1)); start "$2" "$TMPDIR/song.lynx" "$TMPDIR/profile"
    windows > "$OUT/$n-$3.txt"; sizes < "$OUT/$n-$3.txt" > now; picture "$n-$3"
    if [[ "$3" == released ]]; then
        diff drawn now > /dev/null && echo "ok   $1: every size as set" || { diff drawn now; echo "FAIL $1"; rc=1; }; return
    fi
    python3 - drawn now <<'P' && echo "ok   $1" || { echo "FAIL $1"; rc=1; }
import sys
def read(p): return {l.split('|')[0]: tuple(int(v) for v in l.rstrip().split('|')[1].split(' x ')) for l in open(p)}
a, b = read(sys.argv[1]), read(sys.argv[2]); bad = 0
for name in sorted(a):
    was, now = a[name], b.get(name)
    strip = name.startswith(('Ember', 'Pocket Tremolo'))
    good = now is not None and (now == was if not strip else now[0] == was[0])
    bad += not good
    print('     %s: %s -> %s%s%s' % (name, '%d x %d' % was, '%d x %d' % now if now else 'missing', ' (its strip gone)' if strip and now != was else '', '' if good else '  WRONG'))
sys.exit(bad > 0 or len(a) < 7)
P
}
again "0.1.35.1 itself" "$OLD" released; stop
cp "$OUT/saved-by-0.1.35.1.lynx" song.lynx; rm -rf "$TMPDIR/profile"; cp -r profile-0.1.35.1 profile
again "this build, project and profile of 0.1.35.1" "$APP" updated
# (one more size set, so that there is something to save)
give 'Reverb' 662 490; windows | sizes > now2; save; stop
python3 -c "import json; s = json.load(open('song.lynx')); print('saved by', s.get('savedBy')); print(json.dumps(s.get('windowPlaces')))"
python3 -c "import json, sys; sys.exit(dict((p[0], p[3:5]) for p in json.load(open('song.lynx'))['windowPlaces'])['fx:1:2'] != [662, 490])" || { echo "FAIL this build saved nothing"; rc=1; } # (its version number still is 0.1.35.1)
cp song.lynx "$OUT/saved-by-this-build.lynx"; grep -v 'Ember\|Pocket Tremolo' now2 > drawn; grep 'Ember\|Pocket Tremolo' drawn-old >> drawn
again "saved by this build and opened once more" "$APP" saved-again; diff now2 now || { echo "FAIL not the sizes this build had when it saved"; rc=1; }; stop
cp "$OUT/saved-by-0.1.35.1.lynx" song.lynx; rm -rf "$TMPDIR/profile"; mkprofile
sizes < "$OUT/1-drawn.txt" > drawn
again "this build, the project alone (a new profile)" "$APP" project-alone; stop
kill $wm $x 2> /dev/null
exit $rc
