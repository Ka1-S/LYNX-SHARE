#!/usr/bin/env bash
# Round 197a, research row 2: Help › Check this Linux system... as a user reaches it: the command palette (Ctrl+Shift+Y), the
# words typed, Enter; then the window's "Copy report" button clicked and the clipboard read. Each value of the report must be
# what this machine's shell reads (ulimit -r / -l, the governors, vm.swappiness). Red: no window, or a value that differs.
# The release 0.1.35.1 and the base have no such item: their red is expected and shown (this proves the check can be red).
set -uo pipefail
. tests/round/lib197a.sh
install197a pipewire # (libpipewire for the slow-daemon row: without it LYNX never connects)
release197a
hard_rt="$(ulimit -Hr)"; soft_ml="$(ulimit -Sl)"
gov="$(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor 2> /dev/null | sort -u | paste -sd, | sed 's/,/, /g')"
swp="$(cat /proc/sys/vm/swappiness 2> /dev/null)"
echo "shell: rtprio hard $hard_rt, memlock soft ${soft_ml} KiB, governors '${gov:--}', swappiness $swp"
bad=0
while read -r who app; do
    if ! start197a "$who" "$app" LYNX_TEST_MODE=1; then echo "$who: no main window"; bad=1; continue; fi
    palette197a "Check this Linux system"
    win="$(window197a '^Linux system check$' 8)"
    shot197a "$who-check"
    report="$OUT/$who-report.txt"; : > "$report"
    if [[ -n "$win" ]]; then
        sleep 4 # ("Checking..." until the facts are read)
        eval "$(where197a "$win" w)"
        echo "$who: window $wX,$wY ${wW}x$wH"
        click197a $((wX + wW - 16 - 100 - 8 - 65)) $((wY + wH - 16 - 15)) # Copy report
        xclip -o -selection clipboard > "$report" 2> /dev/null
        shot197a "$who-copied"
    fi
    stop197a
    echo "--- $who report:"; cat "$report"
    if [[ "$who" != head ]]; then
        [[ -z "$win" ]] && echo "$who: no system check window (expected: it has none)" || echo "$who: has a window?"
        continue
    fi
    [[ -n "$win" ]] || { echo "FAIL head: no system check window"; bad=1; continue; }
    grep -q '^LYNX SHARE .*Linux system check' "$report" || { echo "FAIL head: the report did not reach the clipboard"; bad=1; continue; }
    want_rt="rtprio $([[ "$hard_rt" == unlimited ]] && echo unlimited || echo "$hard_rt")"
    grep -q "Real-time limit: $want_rt" "$report" || { echo "FAIL head: real-time limit is not '$want_rt'"; bad=1; }
    if [[ "$soft_ml" == unlimited ]]; then want_ml=unlimited
    elif ((soft_ml >= 1048576)); then want_ml="$((soft_ml / 1048576)) GiB"
    elif ((soft_ml >= 1024)); then want_ml="$((soft_ml / 1024)) MiB"
    else want_ml="$soft_ml KiB"; fi
    grep -q "Locked-memory limit: $want_ml" "$report" || { echo "FAIL head: locked memory is not '$want_ml'"; bad=1; }
    grep -q "CPU frequency governor: ${gov:--}" "$report" || { echo "FAIL head: governor is not '${gov:--}'"; bad=1; }
    [[ -z "$swp" ]] || grep -q "Swappiness: vm.swappiness $swp" "$report" || { echo "FAIL head: swappiness is not $swp"; bad=1; }
    grep -q '^\[[a-z]*\] *Kernel: ' "$report" || { echo "FAIL head: no kernel row"; bad=1; }
done < <(apps197a)
# Quit right after a check started, while PipeWire's settings are still being read from a daemon that never answers (the reader
# waits up to 3 s): the exit must be clean (exit code 0, no crash note at the next start). 192d / coordinator: a reader still
# inside libpipewire while the process ends could crash at quit. The head says how long its quit waited.
rt="$TMPDIR/slow-run"; mkdir -p "$rt"; chmod 700 "$rt"
python3 -I tests/round/slowpw197a.py "$rt/pipewire-0" > "$OUT/slowpw.log" 2>&1 & slow=$!
sleep 1
while read -r who app; do
    [[ "$who" == release ]] && continue
    start197a "$who-slowquit" "$app" LYNX_TEST_MODE=1 XDG_RUNTIME_DIR="$rt" || { echo "$who slowquit: no main window"; [[ $who == head ]] && bad=1; continue; }
    # (the palette by hand: Enter, and the quit half a second later, while the reader waits for the daemon)
    xdotool windowactivate --sync "$MAIN" 2> /dev/null; sleep 0.5
    xdotool key --clearmodifiers ctrl+shift+y; sleep 1.5; xdotool type --delay 60 "Check this Linux system"; sleep 2
    xdotool key Return; sleep 0.5
    xdotool windowactivate --sync "$MAIN" 2> /dev/null; xdotool key --clearmodifiers alt+F4
    rc=x; for i in {1..40}; do kill -0 "$PID" 2> /dev/null || break; sleep 0.5; done
    if kill -0 "$PID" 2> /dev/null; then rc=hung; kill -9 "$PID"; wait "$PID" 2> /dev/null; else wait "$PID"; rc=$?; fi
    PID=""
    waited="$(grep -a 'the quit waited' "$OUT/$who-slowquit-app.log" | tail -n 1)"
    # (a session's marker file stays in the profile's sessions folder unless LYNX ended cleanly)
    crash="$(find "$HOME197A/profile" -path '*/sessions/*' -type f 2> /dev/null | head -n 3 | paste -sd' ')"
    echo "$who slowquit: exit $rc; ${waited:-no wait line}; session markers left: ${crash:-none}"
    if [[ "$who" == head ]]; then
        [[ "$rc" == 0 ]] || { echo "FAIL head slowquit: the quit was not clean (exit $rc)"; bad=1; }
        [[ -z "$crash" ]] || { echo "FAIL head slowquit: an unclean session was left: $crash"; bad=1; }
        [[ -n "$waited" ]] || { echo "FAIL head slowquit: the quit did not meet a check still reading (the row proved nothing)"; bad=1; }
    fi
done < <(apps197a)
# A reader that hangs past the quit's 3.5 s wait (LYNX_TEST_SYSCHECK_HANG_MS, test mode only: as one stuck inside libpipewire):
# the quit must end through the clean early exit within about 4 s of Alt+F4 (6 s allowed), exit 0, no session marker left.
for who in head; do
    start197a "$who-hangquit" "$APP" LYNX_TEST_MODE=1 XDG_RUNTIME_DIR="$rt" LYNX_TEST_SYSCHECK_HANG_MS=20000 || { echo "$who hangquit: no main window"; bad=1; continue; }
    xdotool windowactivate --sync "$MAIN" 2> /dev/null; sleep 0.5
    xdotool key --clearmodifiers ctrl+shift+y; sleep 1.5; xdotool type --delay 60 "Check this Linux system"; sleep 2
    xdotool key Return; sleep 0.5
    xdotool windowactivate --sync "$MAIN" 2> /dev/null; t0=$(date +%s%N); xdotool key --clearmodifiers alt+F4
    rc=x; for i in {1..60}; do kill -0 "$PID" 2> /dev/null || break; sleep 0.25; done
    ms=$(( ($(date +%s%N) - t0) / 1000000 ))
    if kill -0 "$PID" 2> /dev/null; then rc=hung; kill -9 "$PID"; wait "$PID" 2> /dev/null; else wait "$PID"; rc=$?; fi
    PID=""
    waited="$(grep -a 'the quit waited' "$OUT/$who-hangquit-app.log" | tail -n 1)"
    left="$(find "$HOME197A/profile" -path '*/sessions/*' -type f 2> /dev/null | head -n 3 | paste -sd' ')"
    echo "$who hangquit: exit $rc after $ms ms; ${waited:-no wait line}; session markers left: ${left:-none}"
    [[ "$rc" == 0 ]] || { echo "FAIL $who hangquit: exit $rc"; bad=1; }
    ((ms <= 6000)) || { echo "FAIL $who hangquit: the quit took $ms ms"; bad=1; }
    [[ "$waited" == *"still reading"* ]] || { echo "FAIL $who hangquit: the quit did not meet a reader still at work (the row proved nothing)"; bad=1; }
    [[ -z "$left" ]] || { echo "FAIL $who hangquit: an unclean session was left: $left"; bad=1; }
done
kill "$slow" 2> /dev/null
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
