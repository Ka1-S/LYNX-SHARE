#!/usr/bin/env bash
# Round 195o, part A: two real LYNX instances in a live session over the real relay, driven like a user (File menu, the
# invite code typed, keys and clicks by xdotool), measured from the screen. Modes:
#   calib    host (display :99) and guest (:98) on this one machine: pictures of every step, for the coordinates
#   host     this machine hosts; the invite code goes to $CODE_OUT, then it waits for the guest (two machines)
#   guest    this machine joins with the code it finds in $CODE_IN (two machines)
# Environment: APP (LYNX), OUT (results), WORK (scratch), PLUGIN (optional: LYNX Test Synth.vst3 folder, host only)
set -uo pipefail
mode="$1"; : "${APP:?}" "${OUT:?}"; WORK="${WORK:-$OUT/work}"; mkdir -p "$WORK" "$OUT"
. "$(dirname "$0")/live195o-lib.sh"
trap 'kill "${helpers[@]}" ${pids:-} 2> /dev/null' EXIT
unset LYNX_OFFLINE
pids=""
H=:99; G=:98; [[ "$mode" == calib ]] || G=:99
hh="$WORK/host-home"; gh="$WORK/guest-home"
log "mode $mode, app $("$APP" --version 2> /dev/null | head -n 1)"

if [[ "$mode" == calib || "$mode" == host ]]; then
    proj="$(python3 -I "$here/live195o_project.py" "$WORK/project" ${PLUGIN:+--plugin})"
    if [[ -n "${PLUGIN:-}" ]]; then mkdir -p "$hh/.vst3"; cp -r "$PLUGIN" "$hh/.vst3/"; fi
fi
start_x "$H"; [[ "$mode" == calib ]] && start_x "$G"

host_up() {
    if [[ -n "${PLUGIN:-}" ]]; then # a first start without a project: the background scan finds the plug-in in ~/.vst3
        local p; p="$(start_lynx "$H" "$hh")"; sleep 25; shot "$H" host-first >/dev/null; windows "$H" > "$OUT/windows-host-first.txt"
        kill "$p"; sleep 3; kill -9 "$p" 2> /dev/null
        ls -la "$hh/profile" "$hh/profile/LYNX" > "$OUT/host-profile.txt" 2>&1
    fi
    hp="$(start_lynx "$H" "$hh" "$proj")"; pids+=" $hp"
    wait_window "$H" 'LYNX' 60 > /dev/null || log "FAIL host: no window"
    sleep 10; shot "$H" host-start > /dev/null; windows "$H" > "$OUT/windows-host-start.txt"
    log "host title: $(title "$H")"
}
guest_up() {
    gp="$(start_lynx "$G" "$gh")"; pids+=" $gp"
    wait_window "$G" 'LYNX' 60 > /dev/null || log "FAIL guest: no window"
    sleep 10; shot "$G" guest-start > /dev/null; windows "$G" > "$OUT/windows-guest-start.txt"
    log "guest title: $(title "$G")"
}
host_start_session() {
    menu "$H" File "Online session" "Start live session" || { log "FAIL host: no Start live session"; return 1; }
    wait_window "$H" '^Start live session$' 10 > /dev/null || { log "FAIL host: no start dialog"; shot "$H" host-nostart > /dev/null; return 1; }
    shot "$H" host-startdialog > /dev/null
    key "$H" ctrl+a; type_text "$H" Hosty; shot "$H" host-startdialog-named > /dev/null; key "$H" Return
    local t0; t0="$(now)"
    wait_window "$H" '^Invite code$' 60 > /dev/null || { log "FAIL host: no invite code"; shot "$H" host-noinvite > /dev/null; return 1; }
    row host_room_open_s "$(since "$t0")"
    shot "$H" host-invite > /dev/null; key "$H" Return; sleep 0.7
    code="$(DISPLAY="$H" timeout 5 xclip -o -selection clipboard 2> /dev/null)"
    [[ "$code" == LYNX-* ]] || { log "FAIL host: clipboard has no code ('${code:0:6}')"; return 1; }
    log "host: invite code copied (${#code} characters)"
}
guest_join() { # <code>
    menu "$G" File "Online session" "Join live session" || { log "FAIL guest: no Join live session"; return 1; }
    wait_window "$G" '^Join live session$' 10 > /dev/null || { log "FAIL guest: no join dialog"; shot "$G" guest-nojoin > /dev/null; return 1; }
    shot "$G" guest-joindialog > /dev/null
    key "$G" ctrl+a; type_text "$G" Guesty; key "$G" Tab; key "$G" ctrl+a; type_text "$G" "$1"
    shot "$G" guest-joindialog-typed > /dev/null
    tjoin="$(now)"; key "$G" Return
}
host_let_in() {
    wait_window "$H" '^Live session$' 90 > /dev/null || { log "FAIL host: no knock"; shot "$H" host-noknock > /dev/null; return 1; }
    row knock_s "$(since "$tjoin")"; shot "$H" host-knock > /dev/null; key "$H" Return
}
guest_arrive() {
    if wait_title "$G" "[LIVE]" 120; then row join_live_s "$(since "$tjoin")"; else log "FAIL guest: never [LIVE] (title '$(title "$G")')"; fi
    shot "$G" guest-live > /dev/null
    local t=$((SECONDS + 240)) n=0
    while ((SECONDS < t)); do
        n="$(find "$gh/profile" -path '*Live sessions*' -type f -name '*.wav' 2> /dev/null | wc -l)"
        ((n >= 4)) && break; sleep 0.2
    done
    if ((n >= 4)); then row samples_all_s "$(since "$tjoin")"; else log "FAIL guest: $n of 4 samples after 240 s"; fi
    find "$gh/profile" -path '*Live sessions*' -type f -printf '%s %P\n' > "$OUT/guest-media.txt" 2> /dev/null
    sleep 3; shot "$G" guest-media > /dev/null; shot "$H" host-after-join > /dev/null
}

steps_of() { # <display> <who>: the step buttons of the four sampler rows -> $OUT/cells-<who>.json
    local d="$1" who="$2" p name json="{" sep=""
    p="$(shot "$d" "rack-$who")"
    for name in Kick Loop Noise Take; do
        local at; at="$(ocr find "$p" "$name")" || { log "steps: no '$name' on $who"; continue; }
        read -r cx cy x0 y0 w0 h0 <<< "$at"
        local cells; cells="$(python3 -I "$here/live195o_steps.py" find "$p" "$cy" $((x0 + w0 + 6)))" || { log "steps: no buttons on $name ($who)"; continue; }
        json+="$sep\"$name\": $cells"; sep=", "
    done
    echo "$json}" > "$OUT/cells-$who.json"
    python3 -I "$here/live195o_steps.py" mark "$p" "$OUT/cells-$who.json" "$OUT/shots/cells-$who.png" 2> /dev/null
    python3 -I -c 'import json,sys; c=json.load(open(sys.argv[1])); sys.exit(0 if len(c) == 4 else 1)' "$OUT/cells-$who.json"
}
cell() { python3 -I -c 'import json,sys; x,y,w,h=json.load(open(sys.argv[1]))[sys.argv[2]][int(sys.argv[3])]; print(x+w//2, y+h//2, x, y, w, h)' "$OUT/cells-$1.json" "$2" "$3"; }

case "$mode" in
calib)
    host_up; guest_up
    steps_of "$H" host || log "FAIL host: step buttons"
    host_start_session && guest_join "$code" && host_let_in && guest_arrive
    steps_of "$G" guest || log "FAIL guest: step buttons"
    if [[ -s "$OUT/cells-guest.json" && -s "$OUT/cells-host.json" ]]; then
        for k in 4 5 6; do # host -> guest: one click, the guest's button changes
            read -r hx hy _ <<< "$(cell host Kick $k)"; read -r _ _ gx gy gw gh <<< "$(cell guest Kick $k)"
            DISPLAY="$G" python3 -I "$here/live195o_watch.py" $((gx + gw / 4)) $((gy + gh / 3)) $((gw / 2)) $((gh / 3)) 15 > "$WORK/w.txt" & wp=$!
            sleep 0.3; t0="$(now)"; click_at "$H" "$hx" "$hy"; park "$H"; wait "$wp"
            read -r t1 _ < "$WORK/w.txt"; [[ "$t1" == timeout ]] && log "FAIL host->guest edit $k: no change" || row "edit_host_to_guest_s_$k" "$(since "$t0" "$t1")"
            sleep 1
        done
        read -r gx gy _ <<< "$(cell guest Noise 7)"; read -r _ _ hx hy hw hh <<< "$(cell host Noise 7)"
        DISPLAY="$H" python3 -I "$here/live195o_watch.py" $((hx + hw / 4)) $((hy + hh / 3)) $((hw / 2)) $((hh / 3)) 15 > "$WORK/w.txt" & wp=$!
        sleep 0.3; t0="$(now)"; click_at "$G" "$gx" "$gy"; park "$G"; wait "$wp"
        read -r t1 _ < "$WORK/w.txt"; [[ "$t1" == timeout ]] && log "FAIL guest->host edit: no change" || row edit_guest_to_host_s "$(since "$t0" "$t1")"
        sleep 1; shot "$G" guest-edits > /dev/null; shot "$H" host-edits > /dev/null
        DISPLAY="$G" python3 -I "$here/live195o_steps.py" state "$OUT/cells-guest.json" > "$OUT/state-guest-1.txt"
        DISPLAY="$H" python3 -I "$here/live195o_steps.py" state "$OUT/cells-host.json" > "$OUT/state-host-1.txt"
        key "$G" ctrl+z; sleep 3
        DISPLAY="$G" python3 -I "$here/live195o_steps.py" state "$OUT/cells-guest.json" > "$OUT/state-guest-2.txt"
        DISPLAY="$H" python3 -I "$here/live195o_steps.py" state "$OUT/cells-host.json" > "$OUT/state-host-2.txt"
        shot "$G" guest-undo > /dev/null; shot "$H" host-undo > /dev/null
    fi
    windows "$H" > "$OUT/windows-host-live.txt"; windows "$G" > "$OUT/windows-guest-live.txt"
    log "host title: $(title "$H") | guest title: $(title "$G")"
    menu "$H" File "Online session" "Session chat" && sleep 1.5 && shot "$H" host-chat > /dev/null && type_text "$H" "hello from host" && key "$H" Return
    sleep 3; shot "$G" guest-after-chat > /dev/null; shot "$H" host-after-chat > /dev/null
    ocr text "$OUT/shots/guest-after-chat.png" > "$OUT/guest-after-chat.txt"
    key "$H" Escape; sleep 0.5
    menu "$H" File "Online session" "End live session" && sleep 1 && shot "$H" host-end > /dev/null && key "$H" Return
    sleep 4; shot "$G" guest-ended > /dev/null
    ;;
esac
for p in $pids; do kill "$p" 2> /dev/null; done
sleep 2
cp "$hh/lynx.log" "$OUT/host-lynx.log" 2> /dev/null; cp "$gh/lynx.log" "$OUT/guest-lynx.log" 2> /dev/null
grep -c FAIL "$OUT/steps.txt" > /dev/null && exit 1 || exit 0
