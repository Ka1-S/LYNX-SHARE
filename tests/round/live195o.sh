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
trap 'kill "${helpers[@]}" ${pids:-} 2> /dev/null; cp "$hh.log" "$OUT/host-lynx.log" 2> /dev/null; cp "$gh.log" "$OUT/guest-lynx.log" 2> /dev/null' EXIT
SUDO=""; [[ "$(id -u)" == 0 ]] || SUDO=sudo
unset LYNX_OFFLINE
pids=""
H="$(free_display 90)"; G="$H" # (the guest's own screen is picked after the host's is up)
hh="$WORK/host-home"; gh="$WORK/guest-home"
log "mode $mode, app $("$APP" --version 2> /dev/null | head -n 1)"

if [[ "$mode" == calib || "$mode" == host || "$mode" == stock || "$mode" == flood || "$mode" == backlog || "$mode" == firstquit || "$mode" == proxy || "$mode" == pair1 || "$mode" == openjoin ]]; then
    proj="$(python3 -I "$here/live195o_project.py" "$WORK/project" ${PLUGIN:+--plugin})"
    if [[ -n "${PLUGIN:-}" ]]; then mkdir -p "$hh/.vst3"; cp -r "$PLUGIN" "$hh/.vst3/"; fi
fi
start_x "$H" || exit 2
if [[ "$mode" == calib || "$mode" == backlog || "$mode" == proxy || "$mode" == pair1 ]]; then G="$(free_display $(( ${H#:} + 1 )))"; start_x "$G" || exit 2; fi

host_up() {
    if [[ -n "${PLUGIN:-}" ]]; then # a first start without a project: the background scan finds the plug-in in ~/.vst3
        local p; p="$(start_lynx "$H" "$hh")"; wait_window "$H" 'LYNX' 60 > /dev/null; sleep 8; dismiss "$H"; sleep 30; shot "$H" host-first >/dev/null
        DISPLAY="$H" xdotool windowactivate --sync "$(main_window "$H")" 2> /dev/null; local tq; tq="$(now)"; key "$H" alt+F4; sleep 2; shot "$H" host-first-quit > /dev/null
        alive() { [[ -e /proc/$1/stat ]] && [[ "$(awk '{ print $3 }' /proc/"$1"/stat 2> /dev/null)" != Z ]]; } # (a zombie has ended: in a container nobody reaps it)
        for i in $(seq 120); do alive "$p" || break; sleep 0.5; done
        if alive "$p"; then
            { echo "threads:"; cat /proc/"$p"/task/*/comm | sort | uniq -c; echo "children:"; ps --ppid "$p" -o pid,etime,cmd; echo "wchan:"; cat /proc/"$p"/task/*/wchan 2> /dev/null | tr '\0' '\n' | sort | uniq -c; } > "$OUT/first-quit-linger.txt" 2>&1
            # every thread's stack, twice 10 s apart (what it waits for, and whether that moves)
            for k in 1 2; do
                { echo "== stacks $k at $(date -u +%T)"; $SUDO gdb -p "$p" -batch -ex "set pagination off" -ex "thread apply all bt 30"; } >> "$OUT/first-quit-stacks.txt" 2>&1
                for c in $(ps --ppid "$p" -o pid= 2> /dev/null); do { echo "== child $c $(cat /proc/"$c"/cmdline | tr '\0' ' ')"; $SUDO gdb -p "$c" -batch -ex "thread apply all bt 20"; } >> "$OUT/first-quit-stacks.txt" 2>&1; done
                sleep 10
            done
            for i in $(seq 240); do alive "$p" || break; sleep 0.5; done
            if alive "$p"; then row first_quit "still running 180 s after the window was closed"; kill "$p"; sleep 3; else row first_quit_s "$(since "$tq")"; fi
        else row first_quit_s "$(since "$tq")"; fi
        { ls -laR "$hh/profile" | head -80; grep -rl "Test Synth" "$hh/profile" "$hh/.config"; } > "$OUT/host-profile.txt" 2>&1
        grep -o '<PLUGIN [^>]*Test Synth[^>]*>' "$hh/profile/LYNX/plugins.xml" >> "$OUT/host-profile.txt" 2>&1
        proj="$(PLUGINS_XML="$hh/profile/LYNX/plugins.xml" python3 -I "$here/live195o_project.py" "$WORK/project" --plugin)"
        grep -o '"id": "VST3[^"]*"' "$proj" >> "$OUT/host-profile.txt"
    fi
    hp="$(start_lynx "$H" "$hh" "$proj")"; pids+=" $hp"
    wait_window "$H" 'LYNX' 60 > /dev/null || log "FAIL host: no window"
    sleep 10; dismiss "$H"; shot "$H" host-start > /dev/null; windows "$H" > "$OUT/windows-host-start.txt"
    log "host title: $(title "$H")"
}
guest_up() {
    gp="$(start_lynx "$G" "$gh")"; pids+=" $gp"
    wait_window "$G" 'LYNX' 60 > /dev/null || log "FAIL guest: no window"
    sleep 10; dismiss "$G"; shot "$G" guest-start > /dev/null; windows "$G" > "$OUT/windows-guest-start.txt"
    log "guest title: $(title "$G")"
}
rack() { # <display>: the Channel rack open (F6, else View > Channel rack), as a user opens it
    local d="$1"
    DISPLAY="$d" xdotool windowactivate --sync "$(main_window "$d")" 2> /dev/null; sleep 0.3
    find_text "$d" "Channel rack" 0 140 1920 940 > /dev/null && return 0
    key "$d" F6; sleep 1.5
    find_text "$d" "Channel rack" 0 140 1920 940 > /dev/null && return 0
    log "rack $d: F6 showed no Channel rack, trying View"
    menu "$d" View "Channel rack"; sleep 1.5
    find_text "$d" "Channel rack" 0 140 1920 940 > /dev/null || { log "rack $d: no Channel rack"; return 1; }
}
host_start_session() {
    menu "$H" File "Online session" "Start live session" || { log "FAIL host: no Start live session"; return 1; }
    wait_window "$H" '^Start live session$' 10 > /dev/null || { log "FAIL host: no start dialog"; shot "$H" host-nostart > /dev/null; return 1; }
    shot "$H" host-startdialog > /dev/null
    key "$H" ctrl+a; type_text "$H" Hosty
    local bx="" by="" at
    # Guests may edit: Everything, by mouse: a click opens the list, a click on its second row picks it (the list's rows are
    # 21 px apart under the box in round 195o's pictures); then a click on Start, left of Cancel. Every step leaves a picture
    if [[ -z "${KEEP_DEFAULT_PERMS:-}" ]]; then
        if at="$(find_text "$H" "Only their own channels" 600 500 800 200)"; then
            read -r bx by _ <<< "$at"; click_at "$H" "$bx" "$by"; sleep 0.8; shot "$H" host-perm-open > /dev/null
            click_at "$H" "$bx" $((by + 43)); sleep 0.8; shot "$H" host-perm-picked > /dev/null
        else log "host: no permission box"; fi
    fi
    shot "$H" host-startdialog-named > /dev/null
    # (not Return: on the focused list Return opens it again, 0.1.35.1 too; see the report)
    local cx cy; if [[ -n "${by:-}" ]] && at="$(OCR_SCALE=3 find_text "$H" "Start" $((bx - 200)) $((by + 60)) 400 70)"; then read -r cx cy _ <<< "$at"
    elif [[ -n "${by:-}" ]]; then cx=$((bx + 90)); cy=$((by + 91)); log "host: Start not read, at its place under the box"
    else cx=""; fi
    if [[ -n "$cx" ]]; then log "host: Start at $cx,$cy"; click_at "$H" "$cx" "$cy"; else log "host: no permission box, Return"; key "$H" Return; fi
    sleep 0.5; shot "$H" host-after-start > /dev/null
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
    sleep 3; dismiss "$G"; shot "$G" guest-media > /dev/null; shot "$H" host-after-join > /dev/null
}

steps_of() { # <display> <who>: Playlist cells (one bar each) of Tracks 2-9 -> $OUT/cells-<who>.json
    # (bars 40 on: right of where the Channel rack opens; the grid starts 98 px right of the track names and a bar is 16 px wide
    # at the default zoom, from round 195o's pictures)
    local d="$1" who="$2" p
    park "$d"; sleep 0.5; p="$(shot "$d" "grid-$who")"
    if ! ocr all "$p" Track 0 160 700 900 > "$WORK/tracks-$who.txt" && ! OCR_SCALE=4 ocr all "$p" Track 400 160 300 900 > "$WORK/tracks-$who.txt"; then
        # (the names are 9 px: when tesseract reads none, the rows by their green dots right of the names; the names begin
        # 74 px left of the dots' left edge, round 195o's pictures)
        python3 -I "$here/live195o_steps.py" dots "$p" 560 700 200 1000 | awk '{ print $1 - 74, $2 - 6, 30, 12, "Track" }' > "$WORK/tracks-$who.txt"
        [[ -s "$WORK/tracks-$who.txt" ]] || { log "grid: no track rows on $who"; return 1; }
        log "grid $who: track names not read; rows from their dots"
    fi
    python3 -I - "$WORK/tracks-$who.txt" > "$OUT/cells-$who.json" <<'PY' || { log "grid: track names of $who make no grid"; cat "$WORK/tracks-$who.txt" >> "$OUT/steps.txt"; return 1; }
import json, sys
t = sorted((int(f[1]) + int(f[3]) // 2, int(f[0])) for f in (l.split() for l in open(sys.argv[1])) if len(f) >= 4)
xs = sorted(x for _, x in t); x0 = xs[len(xs) // 2]
ys = [y for y, x in t if abs(x - x0) < 8]
gaps = sorted(b - a for a, b in zip(ys, ys[1:]) if b - a > 15)
if len(ys) < 6 or not gaps: sys.exit(1)
pitch = gaps[len(gaps) // 2]; y1 = ys[0]  # (the first name read is Track 1: the list starts at the top)
print(json.dumps({f"T{r}": [[x0 + 98 + 16 * (k - 1) + 4, y1 + (r - 1) * pitch - pitch // 4, 8, pitch // 2] for k in range(1, 61)] for r in range(2, 10)}))
PY
    python3 -I "$here/live195o_steps.py" mark "$p" "$OUT/cells-$who.json" "$OUT/shots/cells-$who.png" 2> /dev/null
    log "grid $who: $(head -c 120 "$OUT/cells-$who.json")"
}
cell() { python3 -I -c 'import json,sys; x,y,w,h=json.load(open(sys.argv[1]))[sys.argv[2]][int(sys.argv[3])]; print(x+w//2, y+h//2, x, y, w, h)' "$OUT/cells-$1.json" "$2" "$3"; }


at() { python3 -c "import time,sys; d=float(sys.argv[1])+float(sys.argv[2])-time.time(); time.sleep(max(0,d))" "$base" "$1"; } # <seconds after base>
clicklog() { # <display> <who> <row> <step>
    local x y; read -r x y _ <<< "$(cell "$2" "$3" "$4")"; DISPLAY="$1" xdotool mousemove "$x" "$y"; sleep 0.1
    echo "$(now) click $3:$4" >> "$OUT/clicks-$2.tsv"; DISPLAY="$1" xdotool click 1; park "$1"
}
titles() { # <display> <until offset, unused> <out>: every change of the main window's title, until the run's stop file
    local last="" t; while [[ ! -e "$WORK/stop-host" || ! -e "$WORK/stop-guest" ]]; do # (both sides done)
        t="$(title "$1")"; [[ "$t" != "$last" ]] && { echo "$(now) $t" >> "$3"; last="$t"; }
        sleep 0.05
    done
}
hintwatch() { # <display> <who> <until offset>: the hint bar's changes
    local g; g="$(DISPLAY="$1" xdotool getwindowgeometry --shell "$(main_window "$1")")"; eval "$g"
    echo "{\"hint\": [[$((X + 4)), $((Y + HEIGHT - 26)), $((WIDTH / 2)), 22]]}" > "$WORK/hint-$2.json"
    timeout "$3" python3 -I "$here/live195o_steps.py" log "$WORK/hint-$2.json" "$WORK/never" "$OUT/hint-$2.tsv"
}
journals() { find "$1/profile" -path '*Live session*' -name '*.json' -exec cp {} "$OUT/" \; 2> /dev/null; }
pair_host() {
    host_up; steps_of "$H" host || log "FAIL host: step buttons"
    host_start_session || return 1
    printf '%s' "$code" > "$CODE_OUT"; log "host: code handed over, waiting for the guest"
    tjoin="$(now)"; wait_window "$H" '^Live session$' 3600 > /dev/null || { log "FAIL host: no knock in 60 min"; return 1; }
    shot "$H" host-knock > /dev/null; key "$H" Return; row host_let_in_at "$(now)"
    : > "$WORK/stop-host"; rm -f "$WORK/stop-host"
    python3 -I "$here/live195o_steps.py" log "$OUT/cells-host.json" "$WORK/stop-host" "$OUT/steps-host.tsv" & helpers+=($!) # (DISPLAY: the host's)
    # the guest says it is ready by switching Take's last step
    local s; s="$(python3 -I -c 'import json,sys; x,y,w,h=json.load(open(sys.argv[1]))["T9"][46]; print(x+w//4, y+h//3, w//2, h//3)' "$OUT/cells-host.json")"
    DISPLAY="$H" python3 -I "$here/live195o_watch.py" $s 900 > "$WORK/ready.txt" || { log "FAIL host: the guest never said ready"; return 1; }
    read -r base _ < "$WORK/ready.txt"; row host_ready_seen "$base"
    titles "$H" 300 "$OUT/titles-host.tsv" & helpers+=($!)
    for k in 1 2 3 4 5 6 7 8 9 10; do at $((5 + 3 * k)); clicklog "$H" host T2 $((39 + k)); done   # P1: the guest echoes on Track 3
    at 64; menu "$H" File "Online session" "Session chat" && wait_window "$H" '^Session chat$' 5 > /dev/null && sleep 1 && shot "$H" host-chat > /dev/null
    at 68; echo "$(now) chat sent" >> "$OUT/clicks-host.tsv"; type_text "$H" "hello from host"; key "$H" Return; sleep 1; shot "$H" host-chat-sent > /dev/null
    at 72; key "$H" alt+F4; sleep 0.5
    hintwatch "$H" host 20 & sleep 1                                                                       # P3: the guest's line
    at 96; shot "$H" host-chat-in > /dev/null; ocr text "$OUT/shots/host-chat-in.png" 0 960 1920 120 > "$OUT/host-chat-in.txt"
    at 100; clicklog "$H" host T5 44                                                                  # P4: undo per user
    at 115; DISPLAY="$H" python3 -I "$here/live195o_steps.py" state "$OUT/cells-host.json" > "$OUT/state-host-undo.txt"; shot "$H" host-undo > /dev/null
    at 135; clicklog "$H" host T7 44                                                                  # P5: while the guest is cut off
    at 150; shot "$H" host-guest-away > /dev/null
    at 290; journals "$hh"; shot "$H" host-before-end > /dev/null
    DISPLAY="$H" python3 -I "$here/live195o_steps.py" state "$OUT/cells-host.json" > "$OUT/state-host-end.txt"
    at 300; menu "$H" File "Online session" "End live session" && sleep 1 && key "$H" Return && echo "$(now) end" >> "$OUT/clicks-host.tsv"
    at 330; touch "$WORK/stop-host"; shot "$H" host-ended > /dev/null
}
pair_guest() {
    guest_up
    local t=$((SECONDS + 3600)); while [[ ! -s "$CODE_IN" ]] && ((SECONDS < t)); do sleep 2; done
    [[ -s "$CODE_IN" ]] || { log "FAIL guest: no code"; return 1; }
    guest_join "$(cat "$CODE_IN")" || return 1
    ( while :; do find "$gh/profile" -path '*Live sessions*' -type f -printf '%s %P\n' 2> /dev/null | sort > "$WORK/m.now"
        comm -13 "$WORK/m.seen" "$WORK/m.now" 2> /dev/null | sed "s/^/$(now) /" >> "$OUT/media-guest.tsv"; mv "$WORK/m.now" "$WORK/m.seen"; sleep 0.25; done ) & helpers+=($!)
    touch "$WORK/m.seen"
    guest_arrive; sleep 2
    steps_of "$G" guest || { log "FAIL guest: step buttons"; return 1; }
    python3 -I "$here/live195o_steps.py" log "$OUT/cells-guest.json" "$WORK/stop-guest" "$OUT/steps-guest.tsv" & helpers+=($!)
    sleep 1; base="$(now)"; clicklog "$G" guest T9 46; row guest_ready_clicked "$base"
    titles "$G" 300 "$OUT/titles-guest.tsv" & helpers+=($!)
    python3 -I "$here/live195o_steps.py" echo "$OUT/cells-guest.json" T2 T3 "$(python3 -c "print($base + 50)")" "$OUT/echo-guest.tsv"
    for k in 1 2 3 4 5; do at $((50 + 2 * k)); clicklog "$G" guest T4 $((40 + k)); done                     # P2: guest -> host
    hintwatch "$G" guest 15 &                                                                             # P3: the host's line
    at 78; shot "$G" guest-chat-in > /dev/null; ocr text "$OUT/shots/guest-chat-in.png" 0 960 1920 120 > "$OUT/guest-chat-in.txt"
    at 80; menu "$G" File "Online session" "Session chat" && wait_window "$G" '^Session chat$' 5 > /dev/null && sleep 1
    at 84; echo "$(now) chat sent" >> "$OUT/clicks-guest.tsv"; type_text "$G" "hello from guest"; key "$G" Return; sleep 1; shot "$G" guest-chat-sent > /dev/null
    at 88; key "$G" alt+F4
    at 103; clicklog "$G" guest T6 44                                                                  # P4: undo per user
    at 107; DISPLAY="$G" xdotool windowactivate --sync "$(main_window "$G")" 2> /dev/null; echo "$(now) ctrl+z" >> "$OUT/clicks-guest.tsv"; key "$G" ctrl+z
    at 115; DISPLAY="$G" python3 -I "$here/live195o_steps.py" state "$OUT/cells-guest.json" > "$OUT/state-guest-undo.txt"; shot "$G" guest-undo > /dev/null
    local ip; ip="$(getent ahostsv4 relay.lynx-share.com | awk 'NR == 1 { print $1 }')"
    local cut=() ports=() pt
    if [[ -n "${LYNX_RUN_AS:-}" ]]; then # (one machine: only the guest's user, and the ports its connections use now)
        cut=(OUTPUT -d "$ip" -m owner --uid-owner "$LYNX_RUN_AS" -j DROP)
        ports=(); for pt in $($SUDO ss -tnpeH dst "$ip" 2> /dev/null | awk -v u="uid:$(id -u "$LYNX_RUN_AS")" 'index($0, u) { n = split($4, a, ":"); print a[n] }'); do ports+=("$pt"); done
    else
        cut=(OUTPUT -d "$ip" -j DROP)
    fi
    at 120; $SUDO iptables -I "${cut[@]}" && echo "$(now) cut" >> "$OUT/clicks-guest.tsv"                                # P5
    if [[ -n "${LYNX_RUN_AS:-}" ]]; then for pt in "${ports[@]}"; do $SUDO iptables -I INPUT -s "$ip" -p tcp --dport "$pt" -j DROP; done; log "guest cut: ports ${ports[*]}"
    else $SUDO iptables -I INPUT -s "$ip" -j DROP; fi
    # (the cut lasts 50 s from when it really began, also when the schedule runs late)
    local cutat; cutat="$(now)"; base_cut() { python3 -c "import time,sys; d=float(sys.argv[1])+float(sys.argv[2])-time.time(); time.sleep(max(0,d))" "$cutat" "$1"; }
    base_cut 20; clicklog "$G" guest T8 44
    base_cut 40; shot "$G" guest-cut > /dev/null
    base_cut 50; $SUDO iptables -D "${cut[@]}"; echo "$(now) back" >> "$OUT/clicks-guest.tsv"
    if [[ -n "${LYNX_RUN_AS:-}" ]]; then for pt in "${ports[@]}"; do $SUDO iptables -D INPUT -s "$ip" -p tcp --dport "$pt" -j DROP; done
    else $SUDO iptables -D INPUT -s "$ip" -j DROP; fi
    # P6: a hiccup of 5 s, then the line again: no notice, no reconnect (coordinator, round 195o)
    at 215; $SUDO iptables -I "${cut[@]}" && echo "$(now) hiccup" >> "$OUT/clicks-guest.tsv"
    local hp; local -a hports=()
    if [[ -n "${LYNX_RUN_AS:-}" ]]; then for hp in $($SUDO ss -tnpeH dst "$ip" 2> /dev/null | awk -v u="uid:$(id -u "$LYNX_RUN_AS")" 'index($0, u) { n = split($4, a, ":"); print a[n] }'); do hports+=("$hp"); $SUDO iptables -I INPUT -s "$ip" -p tcp --dport "$hp" -j DROP; done
    else $SUDO iptables -I INPUT -s "$ip" -j DROP; fi
    sleep 5; $SUDO iptables -D "${cut[@]}"; echo "$(now) hiccup over" >> "$OUT/clicks-guest.tsv"
    if [[ -n "${LYNX_RUN_AS:-}" ]]; then for hp in "${hports[@]}"; do $SUDO iptables -D INPUT -s "$ip" -p tcp --dport "$hp" -j DROP; done
    else $SUDO iptables -D INPUT -s "$ip" -j DROP; fi
    # P7: undo per user ten times, 5 s apart: a clip on Track 6, 2 s later Ctrl+Z (when it reaches the host: steps-host.tsv)
    local k; for k in 0 1 2 3 4 5 6 7 8 9; do
        at $((230 + 5 * k)); clicklog "$G" guest T6 $((30 + k)); sleep 2
        DISPLAY="$G" xdotool windowactivate --sync "$(main_window "$G")" 2> /dev/null; echo "$(now) undo T6:$((30 + k))" >> "$OUT/clicks-guest.tsv"; key "$G" ctrl+z
    done
    at 290; journals "$gh"; shot "$G" guest-before-end > /dev/null
    DISPLAY="$G" python3 -I "$here/live195o_steps.py" state "$OUT/cells-guest.json" > "$OUT/state-guest-end.txt"
    at 330; touch "$WORK/stop-guest"; shot "$G" guest-ended > /dev/null; windows "$G" > "$OUT/windows-guest-end.txt"
}

proxy_up() { # tinyproxy on 127.0.0.1:18888; every direct connection to the relay refused but the proxy's
    ip="$(getent ahostsv4 relay.lynx-share.com | awk 'NR == 1 { print $1 }')"
    printf 'User tinyproxy\nGroup tinyproxy\nPort 18888\nListen 127.0.0.1\nTimeout 600\nLogFile "%s"\nLogLevel Connect\nMaxClients 50\nAllow 127.0.0.1\nConnectPort 443\n' "$OUT/tinyproxy.log" > "$WORK/tinyproxy.conf"
    touch "$OUT/tinyproxy.log"; chmod 666 "$OUT/tinyproxy.log"
    $SUDO tinyproxy -d -c "$WORK/tinyproxy.conf" > "$OUT/tinyproxy.out" 2>&1 & helpers+=($!)
    sleep 2
    # nothing reaches the relay but the proxy
    $SUDO iptables -I OUTPUT -d "$ip" -m owner ! --uid-owner tinyproxy -j REJECT && log "proxy: direct connections to the relay refused"
    curl -s -m 10 -o /dev/null -w 'direct: %{http_code}\n' https://relay.lynx-share.com/health >> "$OUT/proxy-check.txt" 2>&1
    https_proxy=http://127.0.0.1:18888 curl -s -m 20 -o /dev/null -w 'through the proxy: %{http_code}\n' https://relay.lynx-share.com/health >> "$OUT/proxy-check.txt" 2>&1
    cat "$OUT/proxy-check.txt" >> "$OUT/steps.txt"
}

case "$mode" in
openjoin) # opening a session and joining it, 0.1.35.1 against the head, on this one machine, rounds interleaved (A/A spread
          # within each build); PROXY=1: through tinyproxy. Variants: old (0.1.35.1), head, and in test mode head on its own
          # WebSocket against head on curl's (LYNX_WS_CURL=1), the same code otherwise (coordinator, round 195o)
    [[ -n "${PROXY:-}" ]] && { proxy_up; PX="https_proxy=http://127.0.0.1:18888 HTTPS_PROXY=http://127.0.0.1:18888"; } || PX=""
    : "${OLD_APP:?}"; rounds="${ROUNDS:-8}"; export KEEP_DEFAULT_PERMS=1
    read -r -a variants <<< "${VARIANTS:-old head headtm headcurl}"; n=0
    declare -A hd gd envs apps hpid
    for v in "${variants[@]}"; do
        hd[$v]="$(free_display 100)"; start_x "${hd[$v]}" || exit 2; gd[$v]="$(free_display 100)"; start_x "${gd[$v]}" || exit 2; n=$((n + 1))
        apps[$v]="$APP"; [[ "$v" == old ]] && apps[$v]="$OLD_APP"
        envs[$v]="$PX"; [[ "$v" == headtm ]] && envs[$v]="$PX LYNX_TEST_MODE=1"; [[ "$v" == headcurl ]] && envs[$v]="$PX LYNX_TEST_MODE=1 LYNX_WS_CURL=1"
        H="${hd[$v]}"; hh="$WORK/h-$v"; hpid[$v]="$(APP="${apps[$v]}" LYNX_ENV="${envs[$v]}" start_lynx "$H" "$hh" "$proj")"; pids+=" ${hpid[$v]}"
    done
    sleep 15; for v in "${variants[@]}"; do dismiss "${hd[$v]}"; done
    for r in $(seq "$rounds"); do
        for v in "${variants[@]}"; do
            H="${hd[$v]}"; G="${gd[$v]}"; hh="$WORK/h-$v"; gh="$WORK/g-$v-$r"; export ROWPREFIX="$v r$r "
            APP="${apps[$v]}"; export LYNX_ENV="${envs[$v]}"
            host_start_session || { log "FAIL $v r$r: no session"; continue; }
            gpid="$(start_lynx "$G" "$gh")"; wait_window "$G" 'LYNX' 60 > /dev/null; sleep 8; dismiss "$G"
            if guest_join "$code"; then
                host_let_in && if wait_title "$G" "[LIVE]" 60; then row join_live_s "$(since "$tjoin")"; else log "FAIL $v r$r: guest never [LIVE]"; fi
                local_t=$((SECONDS + 120)); nw=0
                while ((SECONDS < local_t)); do nw="$(find "$gh/profile" -path '*Live sessions*' -type f -name '*.wav' 2> /dev/null | wc -l)"; ((nw >= 4)) && break; sleep 0.1; done
                ((nw >= 4)) && row samples_all_s "$(since "$tjoin")" || log "FAIL $v r$r: $nw of 4 samples"
            fi
            menu "$H" File "Online session" "End live session" && sleep 0.8 && key "$H" Return
            wait_window "$G" '^Live session$' 15 > /dev/null && key "$G" Return
            sleep 1; kill "$gpid" 2> /dev/null; sleep 2; kill -9 "$gpid" 2> /dev/null
            wait_window "$H" '^Live session$' 2 > /dev/null && key "$H" Return # (an end notice on the host)
            sleep 2
        done
    done
    unset ROWPREFIX
    python3 -I - "$OUT/rows.tsv" <<'PY' | tee "$OUT/openjoin.md"
import statistics, sys, collections
v = collections.defaultdict(list)
for l in open(sys.argv[1]):
    f = l.split()
    if len(f) >= 4 and f[1].startswith("r") and f[2] in ("host_room_open_s", "knock_s", "join_live_s", "samples_all_s"):
        v[(f[0], f[2])].append(float(f[3]))
print("| build | step | n | median | min | max |\n|---|---|---|---|---|---|")
for (b, step), xs in sorted(v.items()):
    print(f"| {b} | {step} | {len(xs)} | {statistics.median(xs):.3f} | {min(xs):.3f} | {max(xs):.3f} |")
PY
    ;;
pair1) # host and guest on this machine, both over the real relay, the guest as its own user (round 195o: two GitHub
       # machines in one run started up to 70 min apart; on one machine the schedule holds and one clock measures both ends)
    id lynxguest > /dev/null 2>&1 || $SUDO useradd -m lynxguest
    export CODE_OUT="$WORK/code.txt" CODE_IN="$WORK/code.txt"
    ( export DISPLAY="$H"; pair_host || log "FAIL host: stopped early" ) & hostjob=$!
    ( export DISPLAY="$G" LYNX_RUN_AS=lynxguest; pair_guest || log "FAIL guest: stopped early" )
    wait "$hostjob"
    python3 -I "$here/live195o_report.py" "$OUT" "$OUT" > "$OUT/report.md" 2>&1; cat "$OUT/report.md"
    ;;
proxy) # host and guest on this machine reach the real relay only through an HTTP proxy (tinyproxy, CONNECT): the
       # session must open, the guest join and the samples arrive (192d, coordinator, round 195o)
    proxy_up
    export LYNX_ENV="https_proxy=http://127.0.0.1:18888 HTTPS_PROXY=http://127.0.0.1:18888 http_proxy=http://127.0.0.1:18888"
    host_up; guest_up
    if host_start_session && guest_join "$code" && host_let_in; then
        guest_arrive
        row proxy "session through the proxy: joined, $(grep -c 'CONNECT' "$OUT/tinyproxy.log") CONNECTs in the proxy's log"
    else
        log "FAIL proxy: no session through the proxy"
    fi
    $SUDO iptables -D OUTPUT -d "$ip" -m owner ! --uid-owner tinyproxy -j REJECT
    ;;
firstquit) # only: a first start with a plug-in to scan, its window closed while the scan runs (what keeps it alive)
    host_up
    ;;
backlog) # host and guest over a local copy of the real relay, the host's upload slowed to 100 KB/s: the media of the join
         # take longer than the relay's heartbeat (aiohttp: ping every 25 s, closed after 12.5 s without the pong), and the
         # link must stay up (coordinator, round 195o)
    root="$(cd "$here/../.." && pwd)"
    ( cd "$root/server/app" && LYNX_RELAY_PORT=18082 LYNX_RELAY_PUBLIC_URL=ws://127.0.0.1:18196 python3 lynx_relay.py > "$OUT/relay.log" 2>&1 ) & helpers+=($!)
    python3 -I "$here/live195o_throttle.py" 18196 18082 100000 "$OUT/throttle.log" & helpers+=($!)
    sleep 3; curl -s http://127.0.0.1:18082/health | head -c 300 > "$OUT/relay-health.txt"
    export LYNX_ENV="LYNX_RELAY_URL=http://127.0.0.1:18196"
    host_up; guest_up
    host_start_session && guest_join "$code" && host_let_in && {
        base="$(now)"
        titles "$G" 150 "$OUT/titles-guest.tsv" & tg=$!; titles "$H" 150 "$OUT/titles-host.tsv" & th=$!
        guest_arrive; wait "$tg" "$th"
        grep -c "Reconnecting\|Waiting for the host" "$OUT/titles-guest.tsv" "$OUT/titles-host.tsv" > "$OUT/reconnects.txt"
        rec="$(cat "$OUT"/titles-*.tsv | grep -c "Reconnecting\|Waiting for the host")"
        row backlog "upload 100 KB/s; samples on the guest after $(grep samples_all_s "$OUT/rows.tsv" | cut -d' ' -f2) s; link drops seen in the titles: $rec; relay heartbeat closes: $(grep -ci "heartbeat\|timeout\|closed by\|lost" "$OUT/relay.log")"
        ((rec == 0)) || log "FAIL backlog: the link dropped during the upload ($rec title changes)"
    }
    ;;
flood) # a relay that floods: LYNX must close the link and keep its memory (coordinator's must 3, round 195o)
    for kind in giant fragments pings; do
        log "flood: $kind"
        python3 -I "$here/live195o_floodrelay.py" 18195 "$kind" "$OUT/flood-$kind.log" & fp=$!; helpers+=($fp); sleep 1
        hh="$WORK/flood-$kind"; LYNX_ENV="LYNX_RELAY_URL=http://127.0.0.1:18195" host_up
        rss0="$(awk '/VmRSS/ { print $2 }' /proc/"$hp"/status)"
        menu "$H" File "Online session" "Start live session" && wait_window "$H" '^Start live session$' 10 > /dev/null && { key "$H" Return; t0="$(now)"; }
        peak="$rss0"; ended=""
        for i in $(seq 90); do
            r="$(awk '/VmRSS/ { print $2 }' /proc/"$hp"/status 2> /dev/null)"; [[ -n "$r" ]] || { ended="LYNX ended"; break; }
            ((r > peak)) && peak="$r"; echo "$(now) $r" >> "$OUT/flood-$kind-rss.tsv"
            if [[ -z "$ended" ]] && grep -q "client closed\|client sent close\|reset by peer\|Connection lost" "$OUT/flood-$kind.log" 2> /dev/null; then ended="link closed by LYNX after $(since "$t0") s"; fi
            sleep 0.5
        done
        shot "$H" "flood-$kind" > /dev/null
        row "flood_$kind" "rss start $((rss0 / 1024)) MiB, peak $((peak / 1024)) MiB (+$(((peak - rss0) / 1024)) MiB); ${ended:-the link stayed open}; relay: $(tail -n 1 "$OUT/flood-$kind.log" | cut -d' ' -f2-)"
        grep -q "upgraded" "$OUT/flood-$kind.log" || log "FAIL flood $kind: LYNX never opened the WebSocket (the row proves nothing)"
        (((peak - rss0) / 1024 < 200)) || log "FAIL flood $kind: memory grew by $(((peak - rss0) / 1024)) MiB"
        kill "$hp" "$fp" 2> /dev/null; sleep 2; kill -9 "$hp" 2> /dev/null
    done
    ;;
stock) # only: can a user on this system start a live session?
    host_up
    menu "$H" File "Online session" "Start live session" || log "FAIL stock: no Start live session in the File menu"
    if wait_window "$H" '^Start live session$' 10 > /dev/null; then
        key "$H" ctrl+a; type_text "$H" Hosty; t0="$(now)"; key "$H" Return; sleep 1
        for i in $(seq 300); do
            DISPLAY="$H" xdotool search --onlyvisible --name '^Invite code$' > /dev/null 2>&1 && { row stock_start "invite code after $(since "$t0") s"; break; }
            w="$(DISPLAY="$H" xdotool search --onlyvisible --name '^Start live session$' 2> /dev/null | tail -n 1)"
            if [[ -n "$w" ]]; then sleep 1; p="$(shot "$H" stock-answer)"; row stock_start "refused after $(since "$t0") s: $(ocr text "$p" 500 350 920 400 | cut -d' ' -f3- | tr '\n' ' ')"; log "FAIL stock: no session"; break; fi
            sleep 0.2
        done
    fi
    shot "$H" stock-end > /dev/null
    ;;
host) export DISPLAY="$H"; pair_host || log "FAIL host: stopped early" ;;
guest) export DISPLAY="$G"; pair_guest || log "FAIL guest: stopped early" ;;
calib)
    host_up; guest_up
    steps_of "$H" host || log "FAIL host: step buttons"
    host_start_session && guest_join "$code" && host_let_in && guest_arrive
    steps_of "$G" guest || log "FAIL guest: step buttons"
    if [[ -s "$OUT/cells-guest.json" && -s "$OUT/cells-host.json" ]]; then
        for k in 4 5 6; do # host -> guest: one click, the guest's button changes
            read -r hx hy _ <<< "$(cell host T2 $((39 + k)))"; read -r _ _ gx gy gw gh <<< "$(cell guest T2 $((39 + k)))"
            DISPLAY="$G" python3 -I "$here/live195o_watch.py" "$gx" "$gy" "$gw" "$gh" 15 > "$WORK/w.txt" & wp=$!
            sleep 0.3; t0="$(now)"; click_at "$H" "$hx" "$hy"; park "$H"; wait "$wp"
            read -r t1 _ < "$WORK/w.txt"; [[ "$t1" == timeout ]] && log "FAIL host->guest edit $k: no change" || row "edit_host_to_guest_s_$k" "$(since "$t0" "$t1")"
            sleep 1
        done
        read -r gx gy _ <<< "$(cell guest T4 44)"; read -r _ _ hx hy hw hh <<< "$(cell host T4 44)"
        DISPLAY="$H" python3 -I "$here/live195o_watch.py" "$hx" "$hy" "$hw" "$hh" 15 > "$WORK/w.txt" & wp=$!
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
cp "$hh.log" "$OUT/host-lynx.log" 2> /dev/null; cp "$gh.log" "$OUT/guest-lynx.log" 2> /dev/null
rc=0; grep -q FAIL "$OUT/steps.txt" && rc=1
echo "$rc" > "$OUT/exit"; exit "$rc"
