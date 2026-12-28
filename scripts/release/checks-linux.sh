#!/usr/bin/env bash
# The release checklist's Linux steps that need no FL Studio, no commercial plugin and no quiet machine (round 192d;
# release-checks.yml runs one group per machine; it runs on any Linux machine with the packages of that workflow).
#
#   scripts/release/checks-linux.sh <group> <work folder, outside $HOME: the UI monkey's sandbox needs that>
#
#   selftest      the self-test in test mode
#   sweeps        every native instrument and effect without FL Studio (--nofl191p), the menu sweep, the hover sweep, the
#                 freeze null of "LYNX Demo - Late Bus"
#   monkey        the UI monkey's free run (SEED, MINUTES)
#   windows-100, windows-150   every window against the previous release (PREV_APP) at that scale; no instruction counts:
#                 PREV_APP is the published package (link-time optimisation), APP is not built like it
#   sleepcheck    the natives' sleep in silence against no sleep, bit for bit (SLEEPCHECK)
#
# env: APP (the LYNX to check), PREV_APP, SLEEPCHECK, SEED, MINUTES, GATE_OUT (the records, default <work>/gate-results).
# Every step is recorded by gate_step.py; a red step does not stop the next one. Exit 1 when one is red.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2; repo="$PWD"
group="${1:-}"; mkdir -p "${2:?usage: checks-linux.sh <group> <work folder>}"; work="$(realpath "$2")"
export GATE_OUT="${GATE_OUT:-$work/gate-results}"
export LYNX_NO_FL=1 LYNX_OFFLINE=1
unset WAYLAND_DISPLAY
bad=0; helpers=()
trap '[[ ${#helpers[@]} -gt 0 ]] && kill "${helpers[@]}" 2> /dev/null' EXIT
step() { python3 scripts/release/gate_step.py "$@" || bad=1; }
[[ "$group" == sleepcheck ]] || APP="$(realpath "${APP:?APP: the LYNX to check}")"
# a home, settings and profile folder of their own for the next step
fresh() { mkdir -p "$work/$1/home" "$work/$1/profile" "$work/$1/tmp"; own=(env HOME="$work/$1/home" XDG_CONFIG_HOME="$work/$1/home/.config" LYNX_PROFILE_DIR="$work/$1/profile" TMPDIR="$work/$1/tmp"); }
display() { # Xvfb with a window manager on :97
    Xvfb :97 -screen 0 1920x1080x24 -nolisten tcp > "$work/xvfb.log" 2>&1 & helpers+=($!)
    sleep 2; DISPLAY=:97 openbox > "$work/openbox.log" 2>&1 & wm=$!; helpers+=("$wm")
    sleep 2; export DISPLAY=:97
    kill -0 "${helpers[@]}" 2> /dev/null || { echo "checks-linux: no X display or window manager"; cat "$work/xvfb.log" "$work/openbox.log"; exit 1; }
    # Ubuntu 24.04 keeps user namespaces from programs without a profile; the monkey's sandbox needs one (a throw-away runner)
    [[ -n "${GITHUB_ACTIONS:-}" ]] && sudo sysctl -w kernel.apparmor_restrict_unprivileged_userns=0 > /dev/null
}

case "$group" in
    selftest)
        display; fresh selftest
        # (not offline: the downloader checks run LYNX as a stand-in downloader and a server on this machine)
        step linux-selftest-testmode --limit 5400 --pass '^result=OK' --read "$work/selftest.txt" -- \
            "${own[@]}" LYNX_TEST_MODE=1 LYNX_OFFLINE=0 "$APP" --selftest "$work/selftest.txt" "$work/selftest-demo.lynx"
        grep -aE '=(FAIL|ERROR)' "$work/selftest.txt" | cut -c1-400 ;;
    sweeps)
        display; fresh nofl
        step linux-natives-no-fl --limit 2400 --pass '^result\tOK' --read "$work/nofl191p.tsv" -- \
            "${own[@]}" LYNX_TEST_MODE=1 "$APP" --nofl191p "$work/nofl191p.tsv"
        fresh menus
        step linux-menu-sweep --limit 2400 --pass '^menuwindows190sk=OK' --read "$work/menusweep.txt" -- \
            "${own[@]}" "$APP" --menuwindows190sktest "$work/menusweep.txt"
        step linux-hover-sweep --limit 5400 --pass '^hover sweep: passed' --note '^hover sweep: [0-9]' -- \
            scripts/hover-sweep.sh "$APP" "$work/hover" :97
        fresh freeze
        step linux-freeze-latebus --limit 2400 --pass '^Freeze null gate: passed' --note '^(PASS|FAIL) ' -- \
            "${own[@]}" PROJECTS=latebus:-87 FL_ROOT="$work/no-fl" scripts/freeze-null-gate.sh "$APP" "$work/freeze" ;;
    monkey)
        display; seed="${SEED:?SEED: a new number each release}"
        step linux-monkey-free --limit $(( ${MINUTES:-15} * 60 + 900 )) --pass '^free monkey: passed' --note '^free monkey: ' -- bash -c '
            scripts/ui-monkey.sh "$1/run" --app "$2" --display :97 --layout pattern --seed "$3" --minutes "$4" & run=$!
            # without its window manager the rest of the run would prove nothing (openbox died once, unseen until the end): say when, and stop
            there() { local state; state="$(ps -o stat= -p "$5")" && [[ "$state" != Z* ]]; }
            on=1; while [[ $on = 1 ]]; do
                kill -0 "$run" 2> /dev/null || on=0
                if ! there "$@"; then
                    echo "free monkey: FAILED, seed $3, the window manager ended at $(date -u +%T) UTC, $SECONDS s into the run; the last actions before:"
                    tail -n 5 "$1/run/actions.jsonl"; tail -n 3 "$1/openbox.log"
                    trap "" TERM; kill -TERM 0; exit 1 # (the monkey and LYNX are in this group)
                fi
                [[ $on = 0 ]] || sleep 1
            done
            wait "$run"; rc=$?
            python3 - "$1/run/result.json" "$3" "$rc" << "PY"
import json, sys
r = json.load(open(sys.argv[1]))
good = sys.argv[3] == "0" and r.get("status") == "timeout" and not r.get("sanitizer_reports") and not r.get("ui_stalls")
print("free monkey: %s, seed %s, status %s, %s actions" % ("passed" if good else "FAILED", sys.argv[2], r.get("status"), r.get("actions")))
sys.exit(0 if good else 1)
PY' monkey "$work" "$APP" "$seed" "${MINUTES:-15}" "$wm" ;;
    windows-100 | windows-150)
        display; scale="${group#windows-}"
        step "linux-windows-$scale" --limit 7800 --pass '^window gate: passed' --forbid '^window-gate: .* run [0-9]+: exit [1-9]' --note '^windows: baseline' -- \
            env SCALES="$scale" RUNS=2 NO_INSTRUCTIONS=1 scripts/window-gate.sh "$APP" "${PREV_APP:?PREV_APP: the previous release}" "$work/windows" ;;
    sleepcheck)
        tool="$(realpath "${SLEEPCHECK:?SLEEPCHECK: the sleepcheck program}")"; pids=()
        # (three at a time: they compare bits, not speed)
        for part in "48000 --settings 24 --rate 48000" "44100 --settings 24 --rate 44100" "instruments --inst"; do
            read -r name options <<< "$part"
            # shellcheck disable=SC2086 # options is a list
            python3 scripts/release/gate_step.py "linux-sleepcheck-$name" --limit 7200 --pass '^DONE same [1-9][0-9]* differ 0$' -- "$tool" $options > "$work/sleepcheck-$name.out" 2>&1 & pids+=($!)
        done
        for p in "${pids[@]}"; do wait "$p" || bad=1; done
        tail -n 2 "$work"/sleepcheck-*.out ;;
    *) sed -n '2,20p' "$repo/scripts/release/checks-linux.sh" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
exit $bad
