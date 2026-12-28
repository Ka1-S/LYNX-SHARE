#!/usr/bin/env bash
# Round 197a, research row 2: Help › Check this Linux system... as a user reaches it: the command palette (Ctrl+Shift+Y), the
# words typed, Enter; then the window's "Copy report" button clicked and the clipboard read. Each value of the report must be
# what this machine's shell reads (ulimit -r / -l, the governors, vm.swappiness). Red: no window, or a value that differs.
# The release 0.1.35.1 and the base have no such item: their red is expected and shown (this proves the check can be red).
set -uo pipefail
. tests/round/lib197a.sh
install197a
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
    grep -q '^\[.*\] Kernel: ' "$report" || { echo "FAIL head: no kernel row"; bad=1; }
done < <(apps197a)
echo "RESULT $([[ $bad == 0 ]] && echo GREEN || echo RED)"
exit "$bad"
