#!/usr/bin/env bash
# Round 193c (#404), throw-away branch, macOS: the video step (tests.yml "Video window and video export") again and again, with
# all that is left when LYNX dies: its own crash file, the debugger's stacks, the system's log.
#   tests/round/macvideo193c.sh <LYNX binary> <output folder>
# Exit 0: every run was green and ended with 0. Every run's exit code is checked: 0 or 1 matching its report, else "DIED".
set -uo pipefail
bin="$1"; mkdir -p "$2"; out="$(cd "$2" && pwd)"; bad=0
sums="$out/summary.txt"; : > "$sums"; deaths=0; runs=0

left_behind() { # <run's folder> <start>: what the dead process left
    find "$1/profile" -type f \( -name 'crash*' -o -name 'hang*' -o -name '*.log' \) -size -200k -print -exec cat {} \; 2> /dev/null | head -n 260
    echo "--- system log since $2"
    log show --style compact --start "$2" --predicate '(process == "kernel" AND (eventMessage CONTAINS "LYNX" OR eventMessage CONTAINS "memorystatus" OR eventMessage CONTAINS "jetsam")) OR process == "ReportCrash" OR (process == "runningboardd" AND eventMessage CONTAINS "LYNX")' 2> /dev/null | tail -n 40
    find "$HOME/Library/Logs/DiagnosticReports" /Library/Logs/DiagnosticReports -name '*LYNX*' -newer "$1/started" -print -exec head -c 6000 {} \; 2> /dev/null
}

one() { # <name> <parts> [arguments of LYNX instead of the video step]
    local name="$1" parts="$2"; shift 2
    runs=$((runs + 1)); local d="$out/$name" rc=0 start; mkdir -p "$d/profile"; touch "$d/started"; start="$(date '+%Y-%m-%d %H:%M:%S')"
    local args=(--round193cvtest "$d/report.txt" "$d/films"); [[ $# -gt 0 ]] && args=("$@" "$d/report.txt")
    LYNX_VIDEO_PARTS="$parts" LYNX_PROFILE_DIR="$d/profile" LYNX_TEST_MODE=1 perl -e 'alarm shift; exec @ARGV' 400 \
        /usr/bin/time -l "$bin" "${args[@]}" > "$d/run.out" 2>&1 || rc=$?
    local fails; fails="$(grep -c '^FAIL' "$d/report.txt" 2> /dev/null)"
    echo "$name: exit $rc, FAIL lines ${fails:-no report}, $(grep -E '^round[0-9a-z]+=' "$d/report.txt" 2> /dev/null | cut -c1-60 | tr '\n' ' ')peak $(awk '/peak memory/ {printf "%d MB", $1 / 1048576}' "$d/run.out")" | tee -a "$sums"
    grep '^FAIL' "$d/report.txt" 2> /dev/null | cut -c1-240 | tee -a "$sums"
    # the exit-code check: LYNX ends with 0 (green report) or 1 (red report) and nothing else; any other code, a signal, a
    # missing report or a 1 without a red line is a death, and what it left comes first
    local died=""
    [[ $rc -eq 0 || $rc -eq 1 ]] || died="exit $rc"
    [[ -n "$fails" ]] || died="${died:+$died, }no report"
    [[ $rc -eq 1 && "${fails:-0}" -eq 0 ]] && died="${died:+$died, }exit 1 without a red line"
    [[ $rc -eq 0 && "${fails:-0}" -gt 0 ]] && died="${died:+$died, }exit 0 with red lines"
    grep -qiE 'terminated abnormally|Killed: [0-9]|Segmentation fault|Abort trap|signal [0-9]+' "$d/run.out" && died="${died:+$died, }$(grep -oiE 'terminated abnormally|Killed: [0-9]+|Segmentation fault|Abort trap|signal [0-9]+' "$d/run.out" | head -n 1)"
    if [[ -n "$died" ]]; then
        deaths=$((deaths + 1)); echo "DIED $name: $died" | tee -a "$sums" "$out/deaths.txt"
        echo "::error::LYNX died in run $name ($died)"
    fi
    if [[ $rc -ne 0 || -n "$died" ]]; then
        bad=1; echo "::group::$name: what it left"; left_behind "$d" "$start" 2>&1 | tee "$d/left.txt"; tail -n 5 "$d/run.out"; echo "::endgroup::"
    fi
    find "$d/films" -name '*.wav' -size +1M -delete 2> /dev/null
}

vm_stat | head -n 4
one full1 DGHK; echo "::group::the report"; cat "$out/full1/report.txt"; echo "::endgroup::"
for i in 2 3 4 5; do one "full$i" DGHK; done
# without a film: no window, no player (C only makes the films with ffmpeg); a check that knows no video; then part by part
one none -
one nofilm - --round190zgctest
one onlyD D; one onlyG G; one onlyH H; one onlyK K
# and with the debugger, which stops at the crash itself
for parts in DGHK H; do
    d="$out/lldb-$parts"; mkdir -p "$d/profile"
    LYNX_VIDEO_PARTS="$parts" LYNX_PROFILE_DIR="$d/profile" LYNX_TEST_MODE=1 perl -e 'alarm shift; exec @ARGV' 500 \
        lldb --batch -o run -k 'thread backtrace all' -k 'register read' -k 'image list -o -f LYNX' -- "$bin" --round193cvtest "$d/report.txt" "$d/films" > "$d/lldb.txt" 2>&1 < /dev/null
    runs=$((runs + 1)); st="$(grep -oE 'exited with status = [0-9]+' "$d/lldb.txt" | tail -n 1 | grep -oE '[0-9]+$')"
    if [[ "$st" != 0 && "$st" != 1 ]]; then
        deaths=$((deaths + 1)); bad=1
        echo "DIED lldb-$parts: ${st:+exit $st}$(grep -m 1 -oE 'stop reason = .*' "$d/lldb.txt")" | tee -a "$sums" "$out/deaths.txt"
        echo "::error::LYNX died under the debugger ($parts)"
    else echo "lldb-$parts: exit $st" | tee -a "$sums"; fi
    echo "::group::debugger, $parts"; tail -n 260 "$d/lldb.txt" | cut -c1-260; echo "::endgroup::"
    find "$d/films" -name '*.wav' -size +1M -delete 2> /dev/null
done
echo; echo "== summary"; cat "$sums"
echo "== exit codes: $deaths death(s) in $runs runs"
exit $bad
