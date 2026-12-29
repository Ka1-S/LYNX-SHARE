#!/usr/bin/env bash
# Round 192a: a test that hangs explains itself (Linux). Waits <seconds>; is the program then still running, the stacks of all its threads go to <file>, twice
# with 10 s between them (the same twice: it waits for something; others: it goes on, slowly), and it is ended, only it: its program file and its HOME are compared.
#
#   scripts/hung-stacks.sh <seconds> <program file> <its HOME> <file> &      (end it with `kill` when the test is through)
set -uo pipefail
[[ "$(uname -s)" == Linux ]] || exit 0
bin="$(readlink -f "$2")"; home="$3"; to="$4"
sleep "$1" & nap=$!; trap 'kill $nap 2> /dev/null; exit 0' TERM; wait $nap; trap - TERM
mine() { # the program's numbers: this file, started with that HOME (LYNX's plug-in processes run the same file: named in the list, not ended first)
    local p; for p in /proc/[0-9]*; do
        [[ "$(readlink "$p/exe" 2> /dev/null)" == "$bin" ]] && tr '\0' '\n' < "$p/environ" 2> /dev/null | grep -qxF "HOME=$home" && echo "${p#/proc/}"
    done
}
pids="$(mine)"; [[ -n "$pids" ]] || exit 0
echo "hung-stacks: still running after $1 s: $(echo $pids); its threads' stacks: $to"
command -v gdb > /dev/null || { sudo -n apt-get update -q; sudo -n apt-get install -y -q gdb; } > /dev/null 2>&1
for round in 1 2; do
    for p in $pids; do
        echo "==== look $round, $(date +%T), process $p: $(tr '\0' ' ' < "/proc/$p/cmdline" | cut -c1-200)"
        timeout 120 sudo -n gdb -batch -nx -p "$p" -ex "set pagination off" -ex "thread apply all bt 40" 2>&1 | grep -vE '^(\[New LWP|warning:|Download|\[Thread debugging)'
    done
    [[ $round == 1 ]] && sleep 10
done > "$to" 2>&1
echo "hung-stacks: $(grep -c '^Thread ' "$to") stacks taken"; grep -A14 -m1 'Thread 1 ' "$to" | cut -c1-200
for p in $pids; do [[ "$(readlink "/proc/$p/exe" 2> /dev/null)" == "$bin" ]] && kill -9 "$p" && echo "hung-stacks: ended $p"; done
exit 0
