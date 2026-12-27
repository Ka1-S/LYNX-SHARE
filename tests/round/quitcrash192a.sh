#!/usr/bin/env bash
# Round 192a: how LYNX ends. --qa190rbtest makes fonts, processes and threads, writes its report and quits; Linux builds without
# JUCE fix 670 crash there now and then (a font closed at the end while another thread still uses the same library), after the
# report says OK. So the exit code of many starts is counted (ci-round-linux.sh tests/round/quitcrash192a.sh, with LYNX_CI_BASE for
# the same count on the old code). It fails when ONE start of the head ends with anything but 0, or without its OK: also a crash
# or an end before the report. The base (BASE_APP) and a third program (OTHER_APP) are counted and shown only.
#   env: COUNT (starts of each, 40)       tests/round/quitcrash192a.sh --selftest: that it can fail, with stand-in programs
set -uo pipefail
if [ "${1:-}" = --selftest ]; then
    dir="$(mktemp -d)"; bad=0
    make() { printf '#!/bin/bash\n%s\n' "$2" > "$dir/$1"; chmod +x "$dir/$1"; }
    make good 'printf "a=OK\r\n" > "$2"'
    make crash 'echo a=OK > "$2"; kill -SEGV $$'       # (after its report)
    make early 'kill -KILL $$'                         # (before it)
    make red 'echo "a=ERROR x" > "$2"'
    make code 'echo a=OK > "$2"; exit 3'
    make once 'n=$(cat "$0.n" 2> /dev/null || echo 0); echo $((n + 1)) > "$0.n"; echo a=OK > "$2"; [ $n != 2 ] || kill -SEGV $$'
    for c in "good good 0" "good crash 0" "good early 0" "crash good 1" "early good 1" "red good 1" "code good 1" "once good 1" "none good 1"; do
        set -- $c; mkdir -p "$dir/out"
        COUNT=5 OUT="$dir/out" TMPDIR="$dir" APP="$dir/$1" BASE_APP="$dir/$2" CORES=0 bash "$0" > "$dir/log" 2>&1; rc=$?
        [ $rc = $3 ] || { echo "FAIL head $1, base $2: exit $rc, wanted $3"; cat "$dir/log"; bad=1; }
    done
    rm -rf "$dir"; [ $bad = 0 ] && echo "quitcrash192a: OK" || echo "quitcrash192a: FAILED"
    exit $bad
fi
count="${COUNT:-40}"; cores="$TMPDIR/cores"; mkdir -p "$cores"
if [ "${CORES:-1}" = 1 ]; then
    command -v gdb > /dev/null || sudo apt-get install -y -q gdb > /dev/null || exit 2
    sudo sysctl -qw kernel.core_pattern="$cores/core.%p" kernel.core_uses_pid=0; ulimit -c unlimited
fi
export LYNX_PROFILE_DIR="$TMPDIR/profile"
one() { # <label> <app> <number>
    local report="$OUT/$1$3.txt" log="$OUT/$1$3.log" rc said
    find "$cores" -type f -delete
    timeout 300 "$2" --qa190rbtest "$report" > "$log" 2>&1; rc=$?
    said="$(tail -n 1 "$report" 2> /dev/null | tr -d '\r')" # (LYNX's reports end their lines as on Windows)
    echo "$1 $3: exit $rc, ${said:-no report}"
    if [ $rc = 0 ] && [[ "$said" == *=OK ]]; then rm -f "$log"; return; fi
    for c in "$cores"/core.*; do
        [[ -e "$c" && "$(file "$c")" == *qa190rbtest* ]] || continue # (its children crash on purpose)
        gdb -q -batch -ex 'set pagination off' -ex 'set debuginfod enabled off' -ex bt -ex 'thread apply all bt 40' "$2" "$c" > "$OUT/$1$3-$(basename "$c").txt" 2>&1
        grep -m 12 '^#' "$OUT/$1$3-$(basename "$c").txt" | cut -c1-200
    done
    tail -n 5 "$log" | cut -c1-200
}
for i in $(seq "$count"); do
    one head "$APP" "$i"
    [ -z "${BASE_APP:-}" ] || one base "$BASE_APP" "$i"
    [ -z "${OTHER_APP:-}" ] || one other "$OTHER_APP" "$i"
done 2>&1 | tee "$OUT/endings.txt"
# (counted from the file: only what was written down counts, and a start that is missing is no clean one)
echo; awk -v count="$count" '
    /^(head|base|other) [0-9]+: exit / {
        seen[$1]++
        if ($4 == "0," && $NF ~ /=OK$/) clean[$1]++; else if ($4 == "139," && $NF ~ /=OK$/) quit[$1]++; else early[$1]++
    }
    END {
        for (l in seen) printf "%s: %d starts, %d ended cleanly, %d crashed after the report, %d ended otherwise\n", l, seen[l], clean[l], quit[l], early[l]
        exit !(count > 0 && clean["head"] == count)
    }' "$OUT/endings.txt"; rc=$?
[ $rc = 0 ] && echo "quitcrash192a=OK" || echo "quitcrash192a=FAIL the head did not end cleanly every time"
exit $rc
