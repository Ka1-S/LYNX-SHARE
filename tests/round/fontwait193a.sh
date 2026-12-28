#!/usr/bin/env bash
# Round 193a: an export right after opening a project whose LYNX Soundfont is still loading. Before, an export waited at
# most 60 s for a font and then played on without it: the notes of a slow first load were missing from the file.
#
# As a user does it, on each build (0.1.35.1, the rollup = BASE_APP, the repair = APP):
#   1. LYNX starts on a fresh profile; File › Open (Ctrl+O) in the built-in chooser, the project's path typed;
#   2. at once Export › WAV (Ctrl+R), Enter (Export...), the file's path typed, Enter: the render begins while the font
#      still loads (tests/round/slowopen193a.c: every sample file of the library opens LYNX_SLOWOPEN_MS late, 48 files);
#   3. the same export again (the font has loaded): the reference;
#   4. LYNX --render of the project on a fresh profile, slowed the same way.
# Every note of each file is read back against the reference (tests/round/fontwait193a.py). Green: the repair's files
# have every note. The old builds are expected red (a note missing); they are reported, not judged.
# Environment (scripts/ci-round-check.sh): APP, BASE_APP, OUT, DISPLAY, TMPDIR. OLD_APP: 0.1.35.1 (else downloaded).
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
ms="${LYNX_SLOWOPEN_MS:-2500}"
work="$(mktemp -d "$TMPDIR/fontwait193a.XXXXXX")"; mkdir -p "$OUT"
cc -shared -fPIC -O2 -o "$work/slowopen.so" "$here/tests/round/slowopen193a.c" -ldl || exit 2
python3 "$here/tests/round/fontwait193a.py" make "$work/set" || exit 2
if [[ -z "${OLD_APP:-}" ]]; then
    curl -sSfL -o "$work/old.tar.gz" "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz" \
        && mkdir -p "$work/old" && tar -C "$work/old" -xzf "$work/old.tar.gz" && OLD_APP="$(find "$work/old" -name LYNX -type f -perm -u+x | head -n 1)"
fi
shot() { import -window root "$OUT/$1.png" 2> /dev/null || xwd -root -silent > "$OUT/$1.xwd" 2> /dev/null || true; }
windows() { for w in $(xdotool search --onlyvisible --name '.' 2> /dev/null); do echo "    $w $(xdotool getwindowname "$w" 2> /dev/null)"; done; }
# waitwin <name pattern> <seconds> [count]: the newest visible window whose name matches, once there are `count` of them
waitwin() {
    local i list
    for ((i = 0; i < $2 * 5; ++i)); do
        list="$(xdotool search --onlyvisible --name "$1" 2> /dev/null)"
        if [[ -n "$list" && $(wc -l <<< "$list") -ge ${3:-1} ]]; then tail -n 1 <<< "$list"; return 0; fi
        sleep 0.2
    done
    return 1
}
# typepath <chooser window> <path>: a click in the built-in chooser's "file:" box (64 px above its lower edge, as JUCE lays
# it out), the old text selected and replaced, Enter
typepath() {
    local X Y WIDTH HEIGHT SCREEN WINDOW
    eval "$(xdotool getwindowgeometry --shell "$1")"
    xdotool mousemove --sync $((X + WIDTH / 2)) $((Y + HEIGHT - 64)) click 1; sleep 0.4
    xdotool key --clearmodifiers ctrl+a; xdotool type --delay 15 "$2"; sleep 0.4; xdotool key --clearmodifiers Return
    # (a full path's first Enter takes the chooser to the folder, with the file's name in the box: Enter again)
    sleep 1.5; if xdotool getwindowname "$1" > /dev/null 2>&1 && xdotool search --onlyvisible --name '.' 2> /dev/null | grep -qx "$1"; then
        xdotool windowactivate --sync "$1" 2> /dev/null; xdotool key --clearmodifiers Return; fi
}
# waitfile <file> <seconds>: the file is there and has kept its size for 3 s
waitfile() {
    local i last=-1 same=0 size
    for ((i = 0; i < $2; ++i)); do
        size=$(stat -c %s "$1" 2> /dev/null || echo -1)
        if [[ $size -gt 1000 && $size == "$last" ]]; then ((++same >= 3)) && return 0; else same=0; fi
        last=$size; sleep 1
    done
    return 1
}
# export_once <name> <main window> <file>: Ctrl+R, Enter, the path typed, Enter; waits for the file
export_once() {
    local name="$1" main="$2" file="$3" dialog chooser
    xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5
    xdotool key --clearmodifiers ctrl+r
    dialog=$(waitwin '^Export audio$' 20) || { echo "  $name: no Export audio window"; windows; shot "$name-noexport"; return 1; }
    sleep 1.5; shot "$name-dialog"
    xdotool windowactivate --sync "$dialog" 2> /dev/null; xdotool key --clearmodifiers Return
    chooser=$(waitwin '^Export audio$' 20 2) || { echo "  $name: no file chooser"; windows; shot "$name-nochooser"; return 1; }
    sleep 1.5; shot "$name-chooser"
    xdotool windowactivate --sync "$chooser" 2> /dev/null; typepath "$chooser" "$file"
    echo "  $name: export started $(date +%T)"
    if [[ $name == *-first ]]; then sleep 6; shot "$name-waiting"; echo "  $name: during the wait: $(windows | tr -s ' ' | tr '\n' ';')"; fi
    waitfile "$file" 420 || { echo "  $name: no file after 7 minutes"; windows; shot "$name-nofile"; return 1; }
    echo "  $name: file written $(date +%T)"; sleep 2; shot "$name-done"
    # (a notice after the export: closed with Escape, so the next Ctrl+R reaches the main window)
    for w in $(xdotool search --onlyvisible --name '.' 2> /dev/null); do
        [[ $w == "$main" ]] && continue
        case "$(xdotool getwindowname "$w" 2> /dev/null)" in LYNX\ SHARE*|"") ;; *) xdotool windowactivate --sync "$w" 2> /dev/null; xdotool key --clearmodifiers Escape; sleep 0.5 ;; esac
    done
}
bad=0
for v in old base head; do
    case $v in old) app="${OLD_APP:-}" ;; base) app="${BASE_APP:-}" ;; head) app="$APP" ;; esac
    [[ -x "$app" ]] || { echo "== $v: no app, skipped"; [[ $v == head ]] && bad=1; continue; }
    echo "== $v ($app)"
    p="$work/p-$v"; mkdir -p "$p/home/.config" "$p/prof" "$p/tmp"
    slow=(env LD_PRELOAD="$work/slowopen.so" LYNX_SLOWOPEN_MATCH=/slowlib/ LYNX_SLOWOPEN_MS="$ms" LYNX_FILE_DIALOG=builtin
          HOME="$p/home" XDG_CONFIG_HOME="$p/home/.config" LYNX_PROFILE_DIR="$p/prof" TMPDIR="$p/tmp")
    "${slow[@]}" "$app" > "$OUT/$v-app.log" 2>&1 & pid=$!
    main=$(waitwin '^LYNX SHARE' 120) || { echo "  no main window"; windows; shot "$v-nostart"; kill "$pid"; bad=1; continue; }
    sleep 8; shot "$v-start"; windows
    # (the first start's "Welcome to LYNX SHARE" card: closed with Escape, as a user may)
    xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers Escape; sleep 1.5; shot "$v-welcomed"
    xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5
    xdotool key --clearmodifiers ctrl+o
    open=$(waitwin '^Open project$' 20) || { echo "  no Open project window"; windows; shot "$v-noopen"; kill "$pid"; bad=1; continue; }
    sleep 1.5; xdotool windowactivate --sync "$open" 2> /dev/null; typepath "$open" "$work/set/song.lynx"
    opened=$(date +%s)
    waitwin 'song' 30 > /dev/null || { echo "  the project did not open"; windows; shot "$v-notopened"; }
    echo "  opened $(date +%T)"; sleep 1; shot "$v-opened"
    rm -f "$OUT/$v-first.wav" "$OUT/$v-again.wav"
    export_once "$v-first" "$main" "$OUT/$v-first.wav"
    echo "  first export ended $(( $(date +%s) - opened )) s after the open"
    export_once "$v-again" "$main" "$OUT/$v-again.wav"
    windows; kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null
    # ---- a second session, fresh profile (the font loads slowly again): Cancel during the wait, then a font that cannot load
    q2="$work/c-$v"; mkdir -p "$q2/home/.config" "$q2/prof" "$q2/tmp"
    env LD_PRELOAD="$work/slowopen.so" LYNX_SLOWOPEN_MATCH=/slowlib/ LYNX_SLOWOPEN_MS="$ms" LYNX_FILE_DIALOG=builtin \
        HOME="$q2/home" XDG_CONFIG_HOME="$q2/home/.config" LYNX_PROFILE_DIR="$q2/prof" TMPDIR="$q2/tmp" "$app" > "$OUT/$v-app2.log" 2>&1 & pid=$!
    cancelled="not run"; failed="not run"
    if main=$(waitwin '^LYNX SHARE' 120); then
        sleep 8; xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers Escape; sleep 1.5
        xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers ctrl+o
        if open=$(waitwin '^Open project$' 20); then
            sleep 1.5; xdotool windowactivate --sync "$open" 2> /dev/null; typepath "$open" "$work/set/broken.lynx"; waitwin 'broken' 30 > /dev/null; sleep 1
            # a font that cannot be loaded (a damaged SF2): File > Open, Ctrl+R, Export...
            ffile="$OUT/$v-broken.wav"; rm -f "$ffile"
            xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers ctrl+o
            if open=$(waitwin '^Open project$' 20); then
                sleep 1.5; xdotool windowactivate --sync "$open" 2> /dev/null; typepath "$open" "$work/set/broken.lynx"; waitwin 'broken' 30 > /dev/null; sleep 3
                xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers ctrl+r
                if dialog=$(waitwin '^Export audio$' 20); then
                    sleep 1.5; xdotool windowactivate --sync "$dialog" 2> /dev/null; xdotool key --clearmodifiers Return
                    chooser=$(waitwin '^Export audio$' 20 2) && { sleep 1.5; xdotool windowactivate --sync "$chooser" 2> /dev/null; typepath "$chooser" "$ffile"; }
                    sleep 15; shot "$v-broken-after"
                    failed="file $([[ -e "$ffile" ]] && echo WRITTEN || echo none); windows: $(windows | sed 's/^ *[0-9]* //' | tr '\n' ';')"
                    [[ ! -e "$ffile" ]] && windows | grep -q "could not be loaded\|Could not export\|Error" && failok=1 || failok=0
                    # the message box is modal: its OK (Return), or the Cancel row's Ctrl+O never reaches LYNX
                    for w in $(xdotool search --onlyvisible --name 'Could not export|could not be loaded|Error' 2> /dev/null); do
                        xdotool windowactivate --sync "$w" 2> /dev/null; sleep 0.3; xdotool key --clearmodifiers Return; sleep 1
                    done
                fi
            fi
            xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers ctrl+o
            if open=$(waitwin '^Open project$' 20); then sleep 1.5; xdotool windowactivate --sync "$open" 2> /dev/null; typepath "$open" "$work/set/song.lynx"; waitwin 'song' 30 > /dev/null; sleep 1; fi
            cfile="$OUT/$v-cancelled.wav"; rm -f "$cfile"
            xdotool windowactivate --sync "$main" 2> /dev/null; sleep 0.5; xdotool key --clearmodifiers ctrl+r
            if dialog=$(waitwin '^Export audio$' 20); then
                sleep 1.5; xdotool windowactivate --sync "$dialog" 2> /dev/null; xdotool key --clearmodifiers Return
                chooser=$(waitwin '^Export audio$' 20 2) && { sleep 1.5; xdotool windowactivate --sync "$chooser" 2> /dev/null; typepath "$chooser" "$cfile"; }
                sleep 6; shot "$v-cancel-waiting"
                if box=$(waitwin '^Exporting audio' 10); then
                    # the progress box's Cancel button (its key is Escape: JUCE's ThreadWithProgressWindow)
                    xdotool windowactivate --sync "$box" 2> /dev/null; xdotool key --clearmodifiers Escape; t0=$(date +%s)
                    for ((i = 0; i < 100; ++i)); do xdotool search --onlyvisible --name '^Exporting audio' > /dev/null 2>&1 || break; sleep 0.2; done
                    gone=$(( $(date +%s) - t0 )); sleep 5; shot "$v-cancel-after"
                    alive=$(kill -0 "$pid" 2> /dev/null && echo alive || echo GONE)
                    cancelled="box gone after ${gone} s, LYNX $alive, file $([[ -e "$cfile" ]] && echo WRITTEN || echo none)"
                    [[ $alive == alive && ! -e "$cfile" && $gone -le 5 ]] && cancelok=1 || cancelok=0
                else cancelled="no progress box"; cancelok=0; fi
                # (whatever is left open: closed)
                for w in $(xdotool search --onlyvisible --name '.' 2> /dev/null); do [[ $w == "$main" ]] || { xdotool windowactivate --sync "$w" 2> /dev/null; xdotool key --clearmodifiers Escape; sleep 0.5; }; done
            fi
        fi
    fi
    echo "  Cancel during the wait: $cancelled"
    echo "  a font that cannot load: $failed"
    kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null
    # --render, slowed the same way, on a fresh profile
    q="$work/r-$v"; mkdir -p "$q/home/.config" "$q/prof"
    s=$(date +%s)
    env LD_PRELOAD="$work/slowopen.so" LYNX_SLOWOPEN_MATCH=/slowlib/ LYNX_SLOWOPEN_MS="$ms" HOME="$q/home" XDG_CONFIG_HOME="$q/home/.config" \
        LYNX_PROFILE_DIR="$q/prof" DISPLAY= timeout 900 "$app" --render "$work/set/song.lynx" "$OUT/$v-render.wav" 13 > "$OUT/$v-render.log" 2>&1
    echo "  --render: exit $?, $(( $(date +%s) - s )) s; $(tr '\n' ' ' < "$OUT/$v-render.wav.txt" 2> /dev/null)"
    # --render of a song whose fonts that do not play cannot load (a muted channel's moved library, a channel without notes on
    # a damaged SF2): every note, as in 0.1.35.1; and of one whose playing channel's font cannot load: no file, exit 1
    env HOME="$q/home" XDG_CONFIG_HOME="$q/home/.config" LYNX_PROFILE_DIR="$q/prof" DISPLAY= timeout 300 "$app" --render "$work/set/unused.lynx" "$OUT/$v-unused.wav" 13 > "$OUT/$v-unused.log" 2>&1
    echo "  --render, unplayed fonts missing: exit $?; $(tr '\n' ' ' < "$OUT/$v-unused.wav.txt" 2> /dev/null)"
    env HOME="$q/home" XDG_CONFIG_HOME="$q/home/.config" LYNX_PROFILE_DIR="$q/prof" DISPLAY= timeout 300 "$app" --render "$work/set/broken.lynx" "$OUT/$v-brokenrender.wav" 13 > "$OUT/$v-brokenrender.log" 2>&1
    brc=$?; echo "  --render, the playing font damaged: exit $brc, file $([[ -e "$OUT/$v-brokenrender.wav" ]] && echo written || echo none); $(grep -a "could not load" "$OUT/$v-brokenrender.log" | head -1)"
    [[ $v == head && ( $brc == 0 || -e "$OUT/$v-brokenrender.wav" ) ]] && bad=1
    files=(); for f in first render unused; do [[ -f "$OUT/$v-$f.wav" ]] && files+=("$OUT/$v-$f.wav"); done
    if [[ -f "$OUT/$v-again.wav" && ${#files[@]} -gt 0 ]]; then
        python3 "$here/tests/round/fontwait193a.py" check "$OUT/$v-again.wav" "${files[@]}"; rc=$?
    else
        echo "  files missing: $(cd "$OUT" && ls "$v"-*.wav 2> /dev/null | tr '\n' ' ')"; rc=1
    fi
    [[ $v == head && ( $rc != 0 || ${#files[@]} != 3 || ${cancelok:-0} != 1 || ${failok:-0} != 1 ) ]] && bad=1
    echo "== $v: $([[ $rc == 0 && ${#files[@]} == 3 ]] && echo "every note" || echo "NOT every note")"
done
exit $bad
