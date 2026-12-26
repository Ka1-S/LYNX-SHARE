#!/usr/bin/env bash
# fxfuzz or genfuzz over every built-in effect / instrument with LYNX's own defaults, split over processes (round 192d;
# release-checks.yml's "Native effects and instruments, fuzzed" job). No FL Studio and none of its files: the presets and
# songs of an FL installation (--dir, --fl) are fuzzed on a machine that has one.
#
#   scripts/release/native-fuzz.sh <fxfuzz|genfuzz> <logs folder> [shards, default 4] [tool options, e.g. --rounds 4]
#
# Needs build-asan/<tool> (LYNX_FUZZ_BUILD_ONLY=1 scripts/<tool>-asan.sh). A process passes when it ended with exit code 0,
# wrote its last line with 0 findings, and its log has no AddressSanitizer or UBSan report (with -fsanitize-recover the
# program goes on after one and still exits 0). The run passes when every process did and together they covered every kind
# or instrument; an instrument LYNX cannot build without FL Studio is named and counts as not covered.
# Last line: "native fuzz <tool>: passed, <done> of <all> covered".
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
tool="$1"; logs="$2"; n="${3:-4}"; shift; shift; [[ $# -gt 0 ]] && shift
case "$tool" in fxfuzz) clean='^fxfuzz: [0-9]+ slots, 0 with non-finite output$' ;; genfuzz) clean='^genfuzz: [0-9]+ channels, 0 problems$' ;;
    *) echo "native-fuzz: fxfuzz or genfuzz" >&2; exit 2 ;; esac
[[ "$n" =~ ^[1-9][0-9]*$ && -x "build-asan/$tool" ]] || { echo "native-fuzz: needs a number of shards and build-asan/$tool" >&2; exit 2; }
mkdir -p "$logs"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:halt_on_error=0}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1:suppressions=$PWD/tests/sanitizers/ubsan.supp}"
pids=(); t0=$(date +%s)
trap 'kill "${pids[@]}" 2> /dev/null' EXIT TERM INT
for ((k = 1; k <= n; ++k)); do
    "build-asan/$tool" --shard "$k/$n" "$@" > "$logs/$tool-$k.log" 2>&1 & pids+=($!)
done
bad=0; covered=0; all=0
for ((k = 1; k <= n; ++k)); do
    wait "${pids[k - 1]}"; rc=$?; log="$logs/$tool-$k.log"
    reports=$(grep -acE 'ERROR: AddressSanitizer|runtime error:' "$log")
    read -r c a < <(sed -nE 's/^coverage: ([0-9]+) of ([0-9]+) .*/\1 \2/p' "$log" | tail -1)
    covered=$((covered + ${c:-0})); [[ ${a:-0} -gt $all ]] && all=$a
    if [[ $rc == 0 && $reports == 0 ]] && grep -aqE "$clean" "$log"; then verdict=OK; else verdict=FAIL; bad=1; fi
    echo "$tool shard $k/$n: $verdict (exit $rc, $reports sanitizer reports, ${c:-no coverage line}): $(tail -n 1 "$log" | cut -c1-160)"
    [[ $verdict == OK ]] || { echo "  started last: $(grep -aE '^(kind|instrument) ' "$log" | tail -1)"; grep -aE 'ERROR: AddressSanitizer|runtime error:|^(NONFINITE|NON-FINITE|STUCK)' "$log" | sort | uniq -c | sort -rn | head -20; }
done
pids=()
grep -ahE '^  \(.*(not available|built no instrument)\)$' "$logs/$tool"-*.log
[[ $all -gt 0 && $covered == "$all" ]] || bad=1
echo "$tool: $(( $(date +%s) - t0 )) s"
[[ $bad == 0 ]] && echo "native fuzz $tool: passed, $covered of $all covered" || echo "native fuzz $tool: FAILED, $covered of $all covered"
exit $bad
