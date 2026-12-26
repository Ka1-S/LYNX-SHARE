#!/usr/bin/env bash
# Reads damaged plug-in states under UBSan and ASan (round 192d): every state LYNX writes for its native effects and
# instruments, and the smallest one of the other plug-ins' formats, with one word after the other replaced by the ends of an int,
# NaN, infinity and 1e30 (fuzz_seeds damaged), and again as every older version its reader takes in (olddamaged); and a Live set of every device LYNX reads with its values out of range (alsdamaged),
# and an FL Studio Mobile song of every module (flmdamaged).
# Unlike the fuzzer it does not stop at a finding: one run lists them all.
#
#   scripts/state-damage.sh <folder of fuzz_flpstate and fuzz_seeds> <work folder>
#
# Exit 0: no report. The last line says how many states of how many plug-ins were read.
set -uo pipefail
cd "$(dirname "$0")/.." || exit 2
bin="$(realpath "${1:?usage: state-damage.sh <fuzz build> <work folder>}")"; mkdir -p "${2:?work folder}/damaged"; work="$(realpath "$2")"
"$bin/fuzz_seeds" damaged "$work/damaged" > "$work/plugins.txt" || { grep "NOT READ" "$work/plugins.txt"; echo "state-damage: fuzz_seeds failed"; exit 2; }
export ASAN_OPTIONS="detect_leaks=0:symbolize=1" UBSAN_OPTIONS="halt_on_error=0:print_stacktrace=0:suppressions=$PWD/tests/fuzz/ubsan.supp"
export RUN_LOGS="$work/logs"; mkdir -p "$RUN_LOGS" # (a log per process: together in one, lines ran into each other)
# shellcheck disable=SC2016 # (the inner shell expands them)
find "$work/damaged" -type f -print0 | LC_ALL=C sort -z | \
    xargs -0 -n 2000 -P "$(nproc)" bash -c 'exec "$0" -timeout=60 "$@" > "$RUN_LOGS/$$.log" 2>&1' "$bin/fuzz_flpstate"; rc=$?
# (older states, Live sets and FL Mobile songs: fuzz_seeds reads the damaged ones itself)
"$bin/fuzz_seeds" alsdamaged "$work/damaged" src/core/Als*.cpp > "$work/live.txt" 2> "$RUN_LOGS/live.log" || { rc=1; tail -5 "$work/live.txt"; }
"$bin/fuzz_seeds" olddamaged "$work/damaged" > "$work/old.txt" 2> "$RUN_LOGS/old.log" || { rc=1; tail -5 "$work/old.txt"; }
"$bin/fuzz_seeds" flmdamaged "$work/damaged" > "$work/mobile.txt" 2> "$RUN_LOGS/mobile.log" || { rc=1; tail -5 "$work/mobile.txt"; }
cat "$RUN_LOGS"/*.log > "$work/run.log"
grep -aoE "[A-Za-z0-9_/.]+\.(cpp|h|c|inc):[0-9]+:[0-9]+: runtime error: .*" "$work/run.log" \
    | sed -E 's#^.*/(src|third_party)/#\1/#; s/: runtime error: /\t/' | awk -F'\t' '!seen[$1]++ { print $1 "\t" $2 }' | LC_ALL=C sort > "$work/reports.tsv"
grep -aE "ERROR: (Address|lib)|SUMMARY: " "$work/run.log" | sort | uniq -c | head -20
cat "$work/reports.tsv"
made=$(find "$work/damaged" -type f | wc -l); read_=$(grep -ac '^Executed .* in ' "$work/run.log")
echo "state-damage: $read_ of $made states read, $(grep "plug-ins, " "$work/plugins.txt"), $(grep "older states, " "$work/old.txt"), $(grep "devices, " "$work/live.txt"), $(grep "modules, " "$work/mobile.txt"), $(wc -l < "$work/reports.tsv") places reported, exit $rc"
[[ $rc == 0 && $made -gt 1000 && $read_ == "$made" && ! -s "$work/reports.tsv" ]]
