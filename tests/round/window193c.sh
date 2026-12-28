#!/usr/bin/env bash
# Round 193c (0.1.37): LYNX's window and a drive that is silent, or merely slow (a disk that has to spin up, a network drive). The
# window goes on: Browser folder, click on a sound, opening a project, the workspace's picture, "Always collect and save", and the
# project itself on that drive. Silent is not missing: nothing is called missing or left out unsaid, and it all fills in afterwards.
# drive193c.sh is the check for the END of LYNX on such a drive (branch extra/193c-dead-drive); this one is the window's
# (extra/193c-window-thread): a red line belongs to the branch whose check it is in. All cases run, whatever fails.
# Old and new side by side: "SIDE" lines, with LYNX_CI_BASE's build.
set -uo pipefail
gone() { find "$@" -delete 2> /dev/null; true; }
arm() { touch "$W/silent"; sleep 1; }
rows() { # <pid> <picture>: the six sounds' rows below the folder, cut out of the picture
    local w X Y WIDTH HEIGHT SCREEN WINDOW; w="$(windows "$1" | tail -n 1)"; eval "$(xdotool getwindowgeometry --shell "$w")"
    ffmpeg -v error -nostdin -y -i "$OUT/$2.png" -vf "crop=230:150:$((X + 12)):$((Y + 436))" "$OUT/$2-rows.png"; ffmpeg -v error -nostdin -i "$OUT/$2-rows.png" -f rawvideo - | md5sum | cut -c1-32 > "$OUT/$2-rows.txt"; }
look_in() { front "$1"; at "$1" 66 423; shot "$CASE-first"; sleep 3; at "$1" 90 447; shot "$CASE"; rows "$1" "$CASE"; } # the folder, then its first sound
b_folder() { look_in "$1"; }
b_silent() { arm; look_in "$1"; }
b_back() { arm; look_in "$1"; gone "$W/silent"; sleep 4; shot "$CASE"; rows "$1" "$CASE"; }
b_save() { arm; front "$1"; xdotool key --clearmodifiers ctrl+s; sleep "${WAIT:-3}"; shot "$CASE"; cp "${SONG:-$W/song.lynx}" "$OUT/$CASE-saved.lynx"; }
b_wait() { sleep 4; shot "$CASE"; wins > "$OUT/$CASE-later.txt"; }
b_picture() { sleep 4; picture "$1"; mv "$OUT/picture.png" "$OUT/$CASE.png"; }
b_twice() { # the project's own drive goes, or dies in the middle of the write: Ctrl+S twice, then Save as... to another place
    local w WIDTH HEIGHT; [[ -n "${DIES:-}" ]] || arm; mkdir -p "$W/rescue"; gone "$W/rescue/rescued.lynx"
    front "$1"; xdotool key --clearmodifiers ctrl+s; sleep 1; xdotool key --clearmodifiers ctrl+s; sleep 6; shot "$CASE-told"
    w="$(windows "$1" | tail -n 1)"; eval "$(xdotool getwindowgeometry --shell "$w" | grep -E '^(WIDTH|HEIGHT)')"
    xdotool key --clearmodifiers ctrl+shift+s; sleep 3; xdotool mousemove --window "$w" $((WIDTH / 2)) $((HEIGHT / 2 + 187)) click 1; sleep 1
    xdotool type --delay 30 "$W/rescue/rescued.lynx"; shot "$CASE-as"; xdotool key Return; sleep 2; xdotool key Return; sleep 4; shot "$CASE"
    cp "$W/rescue/rescued.lynx" "$OUT/$CASE-saved.lynx"; cp "$SONG" "$OUT/$CASE-original.lynx"
    [[ -z "${BACK:-}" ]] || { gone "$W/silent"; sleep 4; shot "$CASE-back"; cp "$SONG" "$OUT/$CASE-original.lynx"; }; }
p_folder() { printf '%s\n' "$D/sounds" > "$P/LYNX/browser-folders.txt"; }
# (the project in a folder of its own: the sounds on the drive are outside it, so there is something to collect; in $W itself they
# were inside the project's folder and nothing was copied, in either build)
p_collect() { sed -i '/alwaysCollect/d; /extrasUserSet/d' "$P/LYNX/ui-options.txt" 2> /dev/null; printf '\nalwaysCollect=1\nextrasUserSet=file.alwaysCollect' >> "$P/LYNX/ui-options.txt"; gone "$W/collect"; mkdir -p "$W/collect"; cp "$W/song.lynx" "$W/collect/song.lynx"; }
p_project() { mkdir -p "$D/project"; cp "$W/song-0.lynx" "$D/project/song.lynx"; }
p_picture() { cp "$W/theme.json" "$P/LYNX/theme$ext"; cp "resources/demos/LYNX Demo - Sunrise.lynx" "$W/song.lynx"; }
run() { # <case> <env...>
    CASE="$side$1"; local n="$CASE"; shift; one "$n" "$app" "$@" > "$OUT/$n-table.txt"
    [[ "$n" != *collect* ]] || find "$W/collect/Samples/Imported" -name '*.wav' 2> /dev/null | wc -l > "$OUT/$n-copied.txt"
    find "$W/after-$n" -name 'hang 20*' | wc -l > "$OUT/$n-hangs.txt"
    find "$W/after-$n" -name 'hang 20*' -exec cp {} "$OUT/" \; 2> /dev/null; } # (kept: what each report says hung)
all() { # the cases of one build
    local ms from="LYNX_DRIVE_DEAD_FROM=$W/silent" wake="LYNX_DRIVE_WAKE_FROM=$W/silent" project="$D/project/song.lynx"
    PREP=p_folder BEFORE=b_folder run folder-healthy LYNX_DRIVE_DEAD_FOR=none
    BEFORE=b_wait run open-healthy LYNX_DRIVE_DEAD_FOR=none
    PREP=p_picture BEFORE=b_picture run theme-healthy LYNX_DRIVE_DEAD_FOR=none
    SONG="$W/collect/song.lynx" PREP=p_collect BEFORE=b_save run collect-healthy LYNX_DRIVE_DEAD_FOR=none
    PREP=p_folder BEFORE=b_silent SAVE=1 run folder-silent "$from"
    PREP=p_folder BEFORE=b_back run folder-back "$from"
    BEFORE=b_wait run open-silent LYNX_DRIVE_DEAD=1
    PREP=p_picture BEFORE=b_picture run theme-silent LYNX_DRIVE_DEAD=1
    SONG="$W/collect/song.lynx" PREP=p_collect BEFORE=b_save WAIT=9 run collect-silent "$from"
    PREP=p_project SONG="$project" BEFORE=b_twice run project-silent "$from"
    PREP=p_project SONG="$project" BEFORE=b_twice DIES=1 run project-flush "$from" LYNX_DRIVE_DIES_AT=flush
    PREP=p_project SONG="$project" BEFORE=b_twice DIES=1 run project-rename "$from" LYNX_DRIVE_DIES_AT=rename
    PREP=p_project SONG="$project" BEFORE=b_twice DIES=1 BACK=1 run project-back "$from" LYNX_DRIVE_DIES_AT=flush
    for ms in 300 1000 3000; do # (its first answer takes so long)
        PREP=p_folder BEFORE=b_silent run "folder-$ms" "$wake" "LYNX_DRIVE_WAKE=$ms"
        BEFORE=b_wait SAVE=1 run "open-$ms" "LYNX_DRIVE_WAKE=$ms"
        PREP=p_picture BEFORE=b_picture run "theme-$ms" "LYNX_DRIVE_WAKE=$ms"
        SONG="$W/collect/song.lynx" PREP=p_collect BEFORE=b_save WAIT=9 run "collect-$ms" "$wake" "LYNX_DRIVE_WAKE=$ms"
        PREP=p_project SONG="$project" BEFORE=b_save WAIT=6 run "project-$ms" "$wake" "LYNX_DRIVE_WAKE=$ms"; done; }
whole() { python3 - "$W/song-0.lynx" "$1" "$2" <<'P'
import json, sys
try: old, now = open (sys.argv[1], "rb").read(), open (sys.argv[2], "rb").read()
except OSError as e: print ("no file:", e.strerror); sys.exit (1)
try: j = json.loads (now)
except Exception as e: print ("HALF WRITTEN:", len (now), "bytes,", e); sys.exit (1)
n = sum ("tone " in (c.get ("sample") or "") for c in j["channels"]); state = "old" if now == old else "new"
print (f"the {state} file, whole, {n} of 20 sounds in it"); sys.exit (n != 20 or sys.argv[3] not in (state, "either"))
P
}
is() { local text; text="$("${@:2}")" && ok "$1: $text" || bad "$1: $text"; }
copied() { local n; n="$(cat "$OUT/$1-copied.txt")"; echo "$n of 20 sounds copied"; [[ "$n" == "$2" ]]; }
like() { [[ -s "$OUT/$1-rows.txt" ]] && cmp -s "$OUT/$1-rows.txt" "$OUT/$2-rows.txt" && echo "its rows are those of $2" || { echo "its rows are not those of $2"; return 1; }; }
seen() { python3 - "$OUT/$1.png" <<'P'
import sys
from PIL import Image
im = Image.open (sys.argv[1]).convert ("RGB"); n = sum (k for k, (r, g, b) in im.getcolors (1 << 24) if b > 100 and r < 30 and g < 30) # (the picture is navy)
print (n, "pixels of the picture on the screen"); sys.exit (n < 20000)
P
}
side_line() { # <case> <old- or nothing>
    local n="$2$1" more=""; [[ -s "$OUT/$n-table.txt" ]] || return 0
    [[ ! -s "$OUT/$n-saved.lynx" ]] || more+=" | saved: $(whole "$OUT/$n-saved.lynx" either)"
    [[ ! -s "$OUT/$n-original.lynx" ]] || more+=" | on the drive: $(whole "$OUT/$n-original.lynx" either)"
    [[ ! -s "$OUT/$n-copied.txt" ]] || more+=" | copied: $(cat "$OUT/$n-copied.txt")"
    echo "SIDE $1 | $([[ -n "$2" ]] && echo old || echo new) | the window waited $(grep -c '^main thread waits' "$OUT/$n-drive.txt") times, stood still for $(awk '/^window stood still/ {s += $5} END {print s + 0}' "$OUT/$n-drive.txt") ms | $(grep -oE 'exit [^,]+, -?[0-9]+ ms' "$OUT/$n-line.txt") after the close | hang reports $(cat "$OUT/$n-hangs.txt")$more"; }
names() { local f; for f in "$OUT"/*-table.txt; do f="${f##*/}"; [[ "$f" == old-* ]] || echo "${f%-table.txt}"; done; }
window193c() {
    local side app n s; gone "$OUT" -mindepth 1 -name '*-saved.lynx'
    side="" app="$APP"; all
    [[ -z "${BASE_APP:-}" ]] || { side=old- app="$BASE_APP"; all; }
    echo "=== old | new"; for n in $(names); do side_line "$n" old-; side_line "$n" ""; done
    echo "=== the new build"
    for n in $(names); do
        grep -q '^\(main\|a thread\)' "$OUT/$n-drive.txt" || bad "$n: nobody looked at the drive, so this says nothing"
        [[ "$(grep -c '^main thread waits' "$OUT/$n-drive.txt")" == 0 ]] && ok "$n: the window did not wait" || bad "$n: the window waited for the drive"
        s="$(grep -oE -- '-?[0-9]+ ms after' "$OUT/$n-line.txt" | cut -d' ' -f1)"
        [[ "$(cat "$OUT/$n-exit.txt")" == 0 && -n "$s" && "$s" -lt 3000 ]] && ok "$n: LYNX ends, $s ms after the close" || bad "$n: exit $(cat "$OUT/$n-exit.txt"), ${s:-?} ms after the close"
        [[ "$(cat "$OUT/$n-hangs.txt")" == 0 ]] || bad "$n: a hang report"; done
    for n in 300 1000 3000; do
        is "folder-$n, the Browser's folder" like "folder-$n" folder-healthy
        grep -qi missing "$OUT/open-$n-later.txt" && bad "open-$n: a window about missing files" || ok "open-$n: no window about missing files"
        is "open-$n, saved" whole "$OUT/open-$n-saved.lynx" new; is "theme-$n" seen "theme-$n"
        is "collect-$n" copied "collect-$n" 20; is "collect-$n, saved" whole "$OUT/collect-$n-saved.lynx" new
        is "project-$n, saved" whole "$OUT/project-$n-saved.lynx" new; done
    is "folder-back, the Browser's folder" like folder-back folder-healthy; is theme-healthy seen theme-healthy
    cmp -s "$OUT/folder-silent-rows.txt" "$OUT/folder-healthy-rows.txt" && bad "folder-silent shows the rows of a drive that answers: the comparison says nothing" || ok "(control) a silent folder's rows are others"
    is collect-healthy copied collect-healthy 20; is collect-silent copied collect-silent 0; is "collect-silent, saved" whole "$OUT/collect-silent-saved.lynx" new
    is "folder-silent, saved while the folder waits" whole "$OUT/folder-silent-saved.lynx" new
    for n in silent flush rename back; do is "project-$n, saved somewhere else" whole "$OUT/project-$n-saved.lynx" new; done
    for n in silent flush rename; do is "project-$n, on the drive" whole "$OUT/project-$n-original.lynx" old; done
    is "project-back, on the drive" whole "$OUT/project-back-original.lynx" new
    for n in flush rename; do grep -q "^the drive died at the $n" "$OUT/project-$n-drive.txt" && ok "project-$n: the drive did die there" || bad "project-$n: the drive did not die there, so this says nothing"; done
    exit $rc; }
# CASES: the "run" lines of only some cases, for a try
[[ -z "${CASES:-}" ]] || eval "all() { local from=\"LYNX_DRIVE_DEAD_FROM=\$W/silent\" wake=\"LYNX_DRIVE_WAKE_FROM=\$W/silent\" project=\"\$D/project/song.lynx\"; $CASES; }"
export -f $(declare -F | awk '{print $3}'); ONLY=window193c exec bash "$(dirname "${BASH_SOURCE[0]}")/drive193c.sh"
