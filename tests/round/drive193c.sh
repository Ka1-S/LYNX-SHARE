#!/usr/bin/env bash
# Round 193c (0.1.37): a drive with the project's sounds that never answers (a sample drive unplugged, a network drive gone). LYNX
# has to open, save (every path kept) and end all the same: no thread that may be reading a file is killed ("exception not
# rethrown", a crash after everything was saved), and none is waited for without a limit (LYNX never ends). The drive is played by
# quit193c.sh's library.
# The window's thread itself never waits for the drive either (sounds of a project being opened, a folder opened in the Browser,
# the workspace's picture, a save), and what was silent works again as soon as the drive is back.
# One line per case, "TABLE", for the numbers; LYNX_CI_BASE's build shows them without the repair.
set -uo pipefail
rc=0; bad() { echo "FAIL $*"; rc=1; }; ok() { echo "ok   $*"; }
[[ -n "${QUIT193C_LOCAL:-}" ]] || sudo apt-get install -y -qq ffmpeg openbox wmctrl xdotool > "$OUT/apt.log" 2>&1
quit="$(dirname "${BASH_SOURCE[0]}")/quit193c.sh"
W="$TMPDIR/drive193c"; P="$W/profile"; D="$W/dead drive"; rm -rf "${W:?}"; mkdir -p "$D/sounds" "$W/tmp"; export LC_ALL=C.UTF-8
sed -n "/^cat > .*drive.c/,/^C\$/p" "$quit" | sed '1d;$d' > "$W/drive.c"
eval "$(sed -n '/^clock() {/p;/^wins() {/p;/^session() {/,/^}/p;/^back() {/p;/^crashed() {/p;/^times() {/,/ done; } # (a backup/p;/^opened() {/p' "$quit")"
gcc -shared -fPIC -O1 -w -o "$W/drive.so" "$W/drive.c" -ldl -lpthread || exit 2
printf 'pcm.!default { type null }\nctl.!default { type null }\n' > "$W/sound.conf"
for ((i = 0; i < 20; ++i)); do mkdir -p "$D/kit $i"; ffmpeg -v error -nostdin -y -f lavfi -i "sine=frequency=$((220 + 20 * i)):duration=4" "$D/kit $i/tone $i.wav" || exit 2; done # (20 sounds in 20 folders)
cp "$D"/kit\ [0-5]/*.wav "$D/sounds/"; ffmpeg -v error -nostdin -y -f lavfi -i color=c=navy:s=640x360:d=1 -frames:v 1 "$D/picture.png" || exit 2
python3 - "resources/demos/LYNX Demo - Sunrise.lynx" "$W/song-0.lynx" "$D" "$W/theme.json" <<'P'
import json, sys
song = json.load (open (sys.argv[1], encoding="utf-8"))
for i in range (20):
    c = dict (song["channels"][0]); c.update (name=f"Tone {i}", instrument="audioClip", sample=f"{sys.argv[3]}/kit {i}/tone {i}.wav"); song["channels"].append (c)
    song["playlist"].append ([-1, 5 + i % 8, 3840 * i, 3840, 0, 1, len (song["channels"]) - 1])
json.dump (song, open (sys.argv[2], "w", encoding="utf-8"))
json.dump ({"name": "Round 193c", "accent": "#E5383B", "background": "#17181C", "workspace": "#17181C", "image": sys.argv[3] + "/picture.png", "imageOpacity": 1.0}, open (sys.argv[4], "w"))
P
windows() { wmctrl -lp 2> /dev/null | awk -v p="$1" '$3 == p {print $1}'; }
front() { local w; for w in $(windows "$1"); do wmctrl -i -a "$w"; done; sleep 1; }
shot() { ffmpeg -v error -nostdin -y -f x11grab -video_size "$(xdotool getdisplaygeometry | tr ' ' x)" -i "$DISPLAY" -frames:v 1 "$OUT/$1.png"; }
silent() { touch "$W/silent"; sleep 1; }                       # the drive stops answering now
cancel() { front "$1"; shot loading; xdotool key Escape; sleep 2; shot cancelled; }          # Cancel on the panel of a project being opened
at() { # <pid> <x> <y>: a click in LYNX's window (x < 0: from its right edge)
    local w WIDTH; w="$(windows "$1" | tail -n 1)"; eval "$(xdotool getwindowgeometry --shell "$w" | grep '^WIDTH')"; xdotool mousemove --window "$w" $(($2 < 0 ? WIDTH + $2 : $2)) "$3" click 1; sleep 3; }
picture() { front "$1"; at "$1" -17 90; shot picture; }                  # the Playlist closed: the workspace behind it shows
browse() { front "$1"; at "$1" 66 423; at "$1" 90 447; shot browse; }    # the Browser's own folder "sounds", and its first row
WELCOME=1 session seed "$APP" close --; find "$W/after-seed" \( -name "hang 20*" -o -name "crash 20*" \) -delete # (what a slow disk left there is not a case's)
[[ "$(cat "$OUT/seed-exit.txt")" == 0 && -s "$OUT/seed-windows.txt" ]] || { echo "FAIL LYNX did not start here: nothing is measured"; tail -n 5 "$OUT/seed.log"; exit 1; }
theme="$(grep -o 'settingsFile ("theme" + juce::String (fileExtension))' src/ui/ThemeSettings.cpp | head -n 1)"; ext="$(grep -rhoE 'fileExtension *= *"[^"]+"' src/ui/ThemeSettings.* | head -n 1 | cut -d'"' -f2)"
[[ -n "$theme" && -n "$ext" ]] || { echo "FAIL the theme file has another name by now"; exit 1; }
one() { # <case> <app> <env...>: the project opened, what BEFORE and SAVE say, and the close
    local n="$1" app="$2" song="$W/song.lynx" ms h c; shift 2; rm -f "${W:?}/silent"; cp "$W/song-0.lynx" "$W/song.lynx"; back seed
    [[ "$n" != *browse* ]] || printf '%s\n' "$D/sounds" > "$P/LYNX/browser-folders.txt"
    [[ "$n" != *picture* ]] || { cp "$W/theme.json" "$P/LYNX/theme$ext"; cp "resources/demos/LYNX Demo - Sunrise.lynx" "$W/song.lynx"; } # (no sounds: the picture alone)
    [[ "$n" != *collect* ]] || { sed -i '/alwaysCollect/d; /extrasUserSet/d' "$P/LYNX/ui-options.txt" 2> /dev/null; printf '\nalwaysCollect=1\nextrasUserSet=file.alwaysCollect' >> "$P/LYNX/ui-options.txt"; }
    [[ "$n" != project ]] || { mkdir -p "$D/project"; song="$D/project/song.lynx"; cp "$W/song.lynx" "$song"; }
    session "$n" "$app" close "XDG_CACHE_HOME=$W/cache-$n" "$@" -- "$song" > "$OUT/$n-line.txt" 2>&1
    ms="$(grep -oE 'exit [^,]+, -?[0-9]+ ms' "$OUT/$n-line.txt")"; h=$(find "$W/after-$n" -name 'hang 20*' | wc -l); c=$(find "$W/after-$n" -name 'crash 20*' | wc -l)
    echo "TABLE $n: opening $(opened "$n") ms, the window's thread waited $(grep -c '^main thread waits' "$OUT/$n-drive.txt") times, $ms after the close, $(grep '^ended' "$OUT/$n-drive.txt" | tail -n 1), $c crash notes, $h hang reports; waiting: $(grep '^a thread' "$OUT/$n-drive.txt" | sed 's/^a thread aside: //' | sort | uniq -c | sed -E 's/^ +//' | paste -sd, -)"
    rm -rf "${W:?}/cache-$n"
}
cases() { # <prefix> <app>
    SAVE=1 one "$1usual-again" "$2"                                                        # (what differs between two usual ends)
    one "$1slow" "$2" LYNX_DRIVE_SLOW=300                               # closed while loading from a slow drive: without the repair a usual end
    SAVE=1 one "$1usual" "$2"                                                              # (control) a drive that answers
    one "$1loading" "$2" LYNX_DRIVE_DEAD=1                                                  # closed while its sounds are being read
    BEFORE=cancel one "$1cancelled" "$2" LYNX_DRIVE_DEAD=1                                  # the same after Cancel
    SAVE=1 one "$1waveforms" "$2" "LYNX_DRIVE_DEAD_FOR=LYNX waveforms"                      # closed with only the waveforms waiting
    BEFORE=silent SAVE=1 one "$1later" "$2" "LYNX_DRIVE_DEAD_FROM=$W/silent"                # the drive goes while the project is open
    BEFORE=browse one "$1browse" "$2" LYNX_DRIVE_DEAD_FOR=none                              # (control) the Browser's folder on it
    BEFORE=browse2 SAVE=1 one "$1browse-dead" "$2" "LYNX_DRIVE_DEAD_FROM=$W/silent"
    BEFORE=returns one "$1browse-back" "$2" "LYNX_DRIVE_DEAD_FROM=$W/silent"                # ... which comes back
    one "$1browse-start" "$2" LYNX_DRIVE_DEAD=1                                             # the Browser's folder on it from the start
    BEFORE=silent SAVE=1 one "$1collect" "$2" "LYNX_DRIVE_DEAD_FROM=$W/silent"              # "Always collect and save"
    [[ -n "$1" ]] || BEFORE=rescue one project "$2" "LYNX_DRIVE_DEAD_FROM=$W/silent"        # the project itself is on it
    BEFORE=picture one "$1picture" "$2" LYNX_DRIVE_DEAD=1; }                          # the workspace's picture on it
browse2() { silent; browse "$1"; }
returns() { browse2 "$1"; cp "$OUT/browse.png" "$OUT/browse-silent.png"; rm -f "${W:?}/silent"; sleep 3; shot browse-back; }  # ... and the drive is back: the folder fills in
rescue() { # the project itself is on the drive: Ctrl+S twice, then Save as... somewhere else
    mkdir -p "$W/rescue"; silent; front "$1"; xdotool key --clearmodifiers ctrl+s; sleep 1; xdotool key --clearmodifiers ctrl+s; sleep 6; shot not-saved
    local w WIDTH HEIGHT; w="$(windows "$1" | tail -n 1)"; eval "$(xdotool getwindowgeometry --shell "$w" | grep -E '^(WIDTH|HEIGHT)')"
    xdotool key --clearmodifiers ctrl+shift+s; sleep 3; xdotool mousemove --window "$w" $((WIDTH / 2)) $((HEIGHT / 2 + 187)) click 1; sleep 1; xdotool type --delay 30 "$W/rescue/rescued.lynx"; shot save-as; xdotool key Return; sleep 2; xdotool key Return; sleep 4; shot rescued; cp "$W/rescue/rescued.lynx" "$OUT/project-saved.lynx"; }
paths() { python3 - "$W/song-0.lynx" "$OUT/$1-saved.lynx" <<'P'
import json, sys
a, b = (json.load (open (p, encoding="utf-8")) for p in sys.argv[1:3])
s = lambda j: [c.get ("sample") for c in j["channels"] if "dead drive" in (c.get ("sample") or "")]
print (len (s (b)), "of", len (s (a)), "paths kept, saved again:", a.get ("savedBy") != b.get ("savedBy")); sys.exit (not (len (s (a)) == 20 and s (a) == s (b) and a.get ("savedBy") != b.get ("savedBy")))
P
}
[[ -n "${ONLY:-}" ]] && { "$ONLY"; exit; } # (one case alone, for a try)
cases "" "$APP"
[[ -z "${BASE_APP:-}" ]] || cases base- "$BASE_APP"
# the quick end leaves the settings, the session files and the autosave folder as a usual end does (times taken out)
same() { # <case> <the usual end to compare it with>
    local a="$W/after-$2" b="$W/after-$1" p
    [[ -d "$a" && -d "$b" ]] || { bad "$1 and $2: nothing to compare"; return; }
    for p in "$1" "$2"; do times "$W/after-$p" "$W/plain-$p"; find "$W/plain-$p" \( -name startup.log -o -name "hang *.txt" \) -delete; done # (startup.log: this check's own trace of the steps; hang reports are judged per case, and the slowed old build writes one)
    grep -q "^ended the usual way" "$OUT/$2-drive.txt" || bad "$2 did not end the usual way: nothing to compare with"
    diff -r "$W/plain-$2" "$W/plain-$1" > "$OUT/$1-same.txt" && ok "$1 ($(grep -o 'ended .* at' "$OUT/$1-drive.txt" | tail -n 1)) leaves the same $(find "$W/plain-$1" -type f | wc -l) files as $2" || { bad "$1 leaves something else than $2:"; head -c 2000 "$OUT/$1-same.txt"; }
    diff "$OUT/$2-tmp.txt" "$OUT/$1-tmp.txt" > /dev/null && ok "$1: the temporary folder as after $2" || bad "$1: the temporary folder differs from $2"
}
same usual-again usual; same waveforms usual; same later usual
[[ -z "${BASE_APP:-}" ]] || { same usual base-usual; same loading base-slow; same cancelled base-slow; }
# a drive that answers: nothing slower, nothing ends differently. Old and new in turn; "early": closed as soon as LYNX is there
if [[ -n "${BASE_APP:-}" ]]; then
    for ((i = 1; i <= ${ENDS:-10}; ++i)); do
        for side in $( ((i % 2)) && echo "base- new-" || echo "new- base-" ); do a="$APP"; [[ "$side" == new- ]] || a="$BASE_APP"
            SAVE=1 SETTLE=3 one "${side}fit-$i" "$a" > "$OUT/${side}fit-$i-table.txt"; SETTLE=0 one "${side}early-$i" "$a" > "$OUT/${side}early-$i-table.txt"; done; done
    python3 - "$OUT" "$W" "${ENDS:-10}" <<'P' || rc=1
import glob, re, statistics as st, sys
out, w, n = sys.argv[1], sys.argv[2], int (sys.argv[3]); red = False
read = lambda p: open (p, encoding="utf-8", errors="replace").read()
def one (name):
    ended = re.findall (r"^ended (.*) at (\d+)$", read (f"{out}/{name}-drive.txt"), re.M)
    log = read (glob.glob (f"{w}/after-{name}/**/startup.log", recursive=True)[0]); load = re.findall (r"^total: (\d+) ms", read (glob.glob (f"{w}/after-{name}/**/load.log", recursive=True)[0]), re.M)
    at = lambda mark: float (re.findall (r"^ *([\d.]+) ms .*  quit: " + mark, log, re.M)[-1])
    return {"way": ended[-1][0], "exit": read (f"{out}/{name}-exit.txt").strip(), "close to end": int (ended[-1][1]) - int (read (f"{out}/{name}-closed.txt")), "steps of the end": at ("done") - at ("starts"), "loading": float (load[-1]) if load else float ("nan")}
for kind in ("fit", "early"):
    runs = {side: [one (f"{side}-{kind}-{i}") for i in range (1, n + 1)] for side in ("base", "new")}
    for side, r in runs.items(): print (f"TABLE healthy {kind} {side}: " + ", ".join (f"{sum (x['way'] == way and x['exit'] == '0' for x in r)} x {way}" for way in sorted ({x["way"] for x in r})))
    for key in ("close to end", "steps of the end", "loading"):
        a, b = ([x[key] for x in runs[s]] for s in ("base", "new")); slower = st.median (b) - st.median (a)
        fine = slower <= max (25.0, 0.1 * st.median (a)) # (one look at the clock is 10 ms)
        print (f"TABLE healthy {kind} {key}, ms: old {st.median (a):.0f} ({min (a):.0f} to {max (a):.0f}) | new {st.median (b):.0f} ({min (b):.0f} to {max (b):.0f})"); print (("ok   " if fine else "FAIL ") + f"healthy {kind}: {key} is {slower:+.0f} ms"); red |= not fine
    fine = {(x["way"], x["exit"]) for r in runs.values() for x in r} == {("the usual way", "0")}
    print (("ok   " if fine else "FAIL ") + f"healthy {kind}: every end is the usual one, old and new"); red |= not fine
sys.exit (red)
P
    for i in 1 5 10; do ((i > ${ENDS:-10})) || same "new-fit-$i" "base-fit-$i"; done
fi
for n in usual loading cancelled waveforms later browse browse-dead browse-back browse-start collect project picture; do
    grep -q '^\(main\|a thread\)' "$OUT/$n-drive.txt" || bad "$n: nobody looked at the drive, so this says nothing"
    ms="$(grep -oE -- '-?[0-9]+ ms after' "$OUT/$n-line.txt" | cut -d' ' -f1)"; left="$(crashed "$W/after-$n")$(find "$W/after-$n" -name 'crash 20*')"
    [[ "$(cat "$OUT/$n-exit.txt")" == 0 && -n "$ms" && "$ms" -lt 3000 ]] && ok "$n: LYNX ends, $ms ms after the close" || bad "$n: exit $(cat "$OUT/$n-exit.txt"), ${ms:-?} ms after the close"
    [[ -z "$left" ]] && ok "$n: no session, crash or hang file left" || bad "$n: left behind: $(tr '\n' ' ' <<< "$left")"
    looks=$(grep -c '^main thread waits' "$OUT/$n-drive.txt"); [[ "$looks" == 0 ]] && ok "$n: the window's thread did not wait for the drive" || bad "$n: the window's thread waited $looks times for the drive"
    [[ "$n" != usual && "$n" != waveforms && "$n" != later && "$n" != browse-dead && "$n" != collect && "$n" != project ]] || { said="$(paths "$n")" && ok "$n: $said" || bad "$n: $said"; }
done
rows() { ffmpeg -v error -nostdin -y -i "$OUT/$1.png" -vf crop=200:100:20:460 -f rawvideo - | md5sum; }
[[ "$(rows browse-silent)" != "$(rows browse-back)" ]] && ok "the folder fills in once the drive is back" || bad "the folder stays as it was once the drive is back"
[[ -n "${QUIT193C_LOCAL:-}" ]] || rm -rf "${W:?}"; exit $rc
