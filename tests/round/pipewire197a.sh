#!/usr/bin/env bash
# Round 197a, research row 11: LYNX's PipeWire streams named after the project, on a real PipeWire daemon (a null sink as the
# driver). A project is opened the way a file manager does it (the file on the command line), then a second one is handed to
# the running LYNX the same way. pw-dump reads the streams: node.name must stay "LYNX", node.description must be
# "LYNX SHARE – <project>" (input: "... (input)"), media.name "<project>". Without a project (a plain start) the names are
# 0.1.35.1's ("LYNX", "LYNX output"). The release and the base keep "LYNX" with a project too (their red is shown, expected).
# Then Help › Check this Linux system... (palette) must show the graph's quantum and what LYNX's stream runs.
set -uo pipefail
. tests/round/lib197a.sh
install197a pipewire pipewire-bin wireplumber dbus-x11
release197a
export XDG_RUNTIME_DIR="$TMPDIR/xdg-run"; mkdir -p "$XDG_RUNTIME_DIR"; chmod 700 "$XDG_RUNTIME_DIR"
eval "$(dbus-launch --sh-syntax)" # (WirePlumber, which links LYNX's stream to the sink, needs a session bus)
pipewire > "$OUT/pipewire.log" 2>&1 & pw=$!
sleep 2; wireplumber > "$OUT/wireplumber.log" 2>&1 & wp=$!
sleep 3
pw-cli create-node adapter '{ factory.name=support.null-audio-sink node.name=lynx-test-sink media.class=Audio/Sink object.linger=true audio.position=[FL FR] node.driver=true }' > "$OUT/sink.log" 2>&1
sleep 2; wpctl status > "$OUT/wpctl.txt" 2>&1
trap 'kill $wp $pw ${DBUS_SESSION_BUS_PID:-} 2> /dev/null' EXIT
names() { # <tag>: LYNX's stream nodes as "name|description|media.name|class"
    pw-dump 2> /dev/null | python3 -I -c '
import json, sys
for o in json.load(sys.stdin):
    p = (o.get("info") or {}).get("props") or {}
    if o.get("type", "").endswith(":Node") and p.get("application.name") == "LYNX":
        print("|".join(str(p.get(k, "")) for k in ("node.name", "node.description", "media.name", "media.class")))' | sort | tee "$OUT/$1.txt"
}
mkdir -p "$TMPDIR/projects"
cp "resources/demos/LYNX Demo - Sunrise.lynx" "$TMPDIR/projects/My song.lynx"
cp "resources/demos/LYNX Demo - Late Bus.lynx" "$TMPDIR/projects/Second take.lynx"
dash=$'\xe2\x80\x93'
bad=0
while read -r who app; do
    # 1. a plain start: no project name
    start197a "$who-plain" "$app" LYNX_TEST_MODE=1 || { echo "$who: no main window"; bad=1; continue; }
    sleep 3; names "$who-plain" > /dev/null
    stop197a
    # 2. a project opened from the file manager, then another one handed to the running LYNX
    start197a "$who" "$app" LYNX_TEST_MODE=1 LYNX_WINDOWS=1 -- "$TMPDIR/projects/My song.lynx" || { echo "$who: no main window"; bad=1; continue; }
    sleep 3; names "$who-first" > /dev/null
    env HOME="$HOME197A" XDG_CONFIG_HOME="$HOME197A/.config" LYNX_PROFILE_DIR="$HOME197A/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 LYNX_WINDOWS=1 \
        timeout 60 "$app" "$TMPDIR/projects/Second take.lynx" > "$OUT/$who-handoff.log" 2>&1
    sleep 3
    # (the running window may ask "Save changes to My song?" first: Discard, as a user switching songs would)
    ask="$(window197a '^Confirm$' 3)"; [[ -n "$ask" ]] && { echo "$who: Save changes? -> Discard"; xdotool windowactivate --sync "$ask"; xdotool key n; }
    sleep 6; names "$who-second" > /dev/null
    report="$OUT/$who-report.txt"; : > "$report"
    if [[ "$who" == head ]]; then
        palette197a "Check this Linux system"
        win="$(window197a '^Linux system check$' 8)"
        if [[ -n "$win" ]]; then
            sleep 5; eval "$(where197a "$win" w)"
            click197a $((wX + wW - 16 - 100 - 8 - 65)) $((wY + wH - 16 - 15))
            xclip -o -selection clipboard > "$report" 2> /dev/null
        fi
        shot197a "$who-check"
    fi
    stop197a
    for f in plain first second; do echo "$who $f:"; sed 's/^/   /' "$OUT/$who-$f.txt"; done
    if [[ "$who" == head ]]; then
        grep -qx "LYNX|LYNX|LYNX output|Stream/Output/Audio" "$OUT/head-plain.txt" || { echo "FAIL head: a plain start's names are not 0.1.35.1's"; bad=1; }
        grep -qx "LYNX|LYNX SHARE $dash My song|My song|Stream/Output/Audio" "$OUT/head-first.txt" || { echo "FAIL head: the opened project's name is not on the stream"; bad=1; }
        grep -qx "LYNX|LYNX SHARE $dash Second take|Second take|Stream/Output/Audio" "$OUT/head-second.txt" || { echo "FAIL head: the stream did not follow the second project"; bad=1; }
        echo "head report:"; cat "$report"
        grep -q '^\[[a-z]*\] *PipeWire: quantum [0-9]* ([0-9]*-[0-9]*).*runs [0-9]' "$report" || { echo "FAIL head: the system check shows no PipeWire graph / running quantum"; bad=1; }
    else
        grep -q "LYNX SHARE $dash" "$OUT/$who-first.txt" && echo "$who: names the stream after the project?" || echo "$who: keeps 'LYNX' with a project (expected)"
    fi
done < <(apps197a)
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
