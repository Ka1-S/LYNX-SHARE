#!/usr/bin/env bash
# Per-release fuzzing of LYNX's file readers (round 190yh, audit L-fuzz: "no fuzzing per release except effects /
# generators"). For every reader, one at a time:
#   1. replay: every input of the committed seeds (tests/fuzz/seeds/<reader>), of the ones fuzz_seeds makes and, with --corpora, of a grown corpus
#      (<corpora>/fuzz/<reader>/corpus and <corpora>/seeds/<reader>: the layout round 190yb left in
#      /home/kauan/lynx-scratch190yb) runs once through the harness. This is libFuzzer's merge, so an input that crashes
#      is reported and the replay goes on; the merged inputs become the run's starting corpus;
#   2. fuzz: scripts/fuzz-readers.sh run for --minutes (ASan + UBSan, one worker, RSS 3 GB, one allocation 2 GB).
# A crash, a sanitizer report, a leak or an input not done in 60 s when it runs alone FAILS the reader; other time-outs, slow units and out-of-memory inputs
# are listed as warnings (the readers' known linear corners, round 190yb findings.tsv F6). Exit 0 only when no reader
# failed.
#
#   scripts/fuzz-release.sh [--minutes N] [--corpora DIR] [--out DIR] [--no-build] [reader ...]
#     --minutes N   fuzzing time per reader (default 10; 0 = replay only)
#     --corpora DIR a grown corpus to replay as well (not in the repository: the big corpora stay on the machine)
#     --out DIR     work folder (default build-fuzz-release): <reader>/corpus, <reader>/crashes, <reader>/replay.log,
#                   <reader>/fuzz.log, summary.txt
#     --no-build    use the harnesses already in $BUILD (CI builds them in an earlier step)
#   readers: flp flpstate als containers flm dawproject otherprojects sf2 sfz audio wavscan jsfximage jsfxdraw midi lynx juceaudio (default: every
#   harness that was built)
# env: as scripts/fuzz-readers.sh (CC, CXX, BUILD, JOBS, JUCE); QUIETWAIT=<script> waits before each reader (e.g.
#      $LYNX_WORK/coord-scripts/quietwait.sh); MIN_FREE_GB (default 6) waits for that much free memory.
# The replay of a 190yb corpus takes 1-5 minutes per reader; a release runs it with --minutes 10 (about 3 hours in all).
set -uo pipefail
cd "$(dirname "$0")/.."
minutes=10; corpora=""; out="build-fuzz-release"; build=1; readers=()
while [[ $# -gt 0 ]]; do
    case "$1" in
        --minutes) minutes="$2"; shift 2 ;;
        --corpora) corpora="$2"; shift 2 ;;
        --out) out="$2"; shift 2 ;;
        --no-build) build=0; shift ;;
        -h|--help) sed -n '2,25p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        -*) echo "fuzz-release: unknown option $1" >&2; exit 2 ;;
        *) readers+=("$1"); shift ;;
    esac
done
[[ "$minutes" =~ ^[0-9]+$ ]] || { echo "fuzz-release: --minutes takes a whole number" >&2; exit 2; }
BUILD="${BUILD:-build-fuzz}"; export BUILD
if [[ $build == 1 ]]; then
    scripts/fuzz-readers.sh build || { echo "fuzz-release: the harnesses did not build" >&2; exit 2; }
fi
all=(flp flpstate als containers flm dawproject otherprojects sf2 sfz audio wavscan jsfximage jsfxdraw midi lynx juceaudio)
if [[ ${#readers[@]} -eq 0 ]]; then
    for r in "${all[@]}"; do [[ -x "$BUILD/fuzz_$r" ]] && readers+=("$r"); done
fi
[[ ${#readers[@]} -gt 0 ]] || { echo "fuzz-release: no harness in $BUILD" >&2; exit 2; }
mkdir -p "$out"
out="$(realpath "$out")"
summary="$out/summary.txt"
echo "fuzz-release $(date '+%F %T') commit $(git rev-parse --short=10 HEAD 2>/dev/null || echo '?') minutes $minutes${corpora:+ corpora $corpora}" > "$summary"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:abort_on_error=1:symbolize=1:allocator_may_return_null=0}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1:suppressions=$PWD/tests/fuzz/ubsan.supp}"
failed=0
for r in "${readers[@]}"; do
    bin="$BUILD/fuzz_$r"
    if [[ ! -x "$bin" ]]; then echo "$r: no harness ($bin)" | tee -a "$summary"; failed=1; continue; fi
    [[ -n "${QUIETWAIT:-}" ]] && "$QUIETWAIT"
    while [[ $(awk '/MemAvailable/ {print int($2/1048576)}' /proc/meminfo 2>/dev/null || echo 99) -lt ${MIN_FREE_GB:-6} ]]; do sleep 30; done
    w="$out/$r"
    mkdir -p "$w/corpus" "$w/crashes" "$w/replay-crashes"
    sources=()
    [[ -d "tests/fuzz/seeds/$r" ]] && sources+=("tests/fuzz/seeds/$r")
    # (round 192d: and the ones fuzz_seeds makes, a state of every plug-in, a Live set of every device, an FL Mobile song of every module: too many to commit. A fault
    # or a plug-in no reader takes in stops it, and that fails the reader)
    makes=0
    if [[ -x "$BUILD/fuzz_seeds" ]] && case "$r" in flpstate | als | flm | sf2) true ;; *) false ;; esac; then
        mkdir -p "$w/made"; rm -f -- "$w/made"/*
        args=(); [[ "$r" == als ]] && args=(src/core/Als*.cpp)
        "$BUILD/fuzz_seeds" "$r" "$w/made" "${args[@]}" > "$w/made.log" 2>&1 || makes=1
        sources+=("$w/made")
    fi
    if [[ -n "$corpora" ]]; then
        [[ -d "$corpora/fuzz/$r/corpus" ]] && sources+=("$corpora/fuzz/$r/corpus")
        [[ -d "$corpora/seeds/$r" ]] && sources+=("$corpora/seeds/$r")
    fi
    inputs=0
    for s in "${sources[@]}"; do inputs=$((inputs + $(find "$s" -type f | wc -l))); done
    # 1. replay (merge: each input once, in a child that is restarted after a crash)
    t0=$(date +%s)
    if [[ ${#sources[@]} -gt 0 ]]; then
        "$bin" -merge=1 -rss_limit_mb=3072 -malloc_limit_mb=2048 -timeout=60 -max_len="${MAXLEN:-1048576}" \
            -artifact_prefix="$w/replay-crashes/" "$w/corpus" "${sources[@]}" > "$w/replay.log" 2>&1
    fi
    t1=$(date +%s)
    # 2. fuzz from the merged corpus
    if [[ $minutes -gt 0 ]]; then
        seeddir="${sources[0]:-$w/corpus}" # (the merged corpus holds the rest)
        scripts/fuzz-readers.sh run "$r" "$seeddir" "$w" $((minutes * 60)) > /dev/null
    fi
    t2=$(date +%s)
    hard=0; soft=0; list=""
    for f in "$w/replay-crashes"/* "$w/crashes"/*; do
        [[ -f "$f" ]] || continue
        b="$(basename "$f")"
        case "$b" in
            crash-*|leak-*) hard=$((hard + 1)); list="$list $b" ;;
            # (round 192d: a WAV that JUCE never finished reading had been a warning only; one that ends when it runs alone was a busy machine)
            timeout-*)
                if timeout 150 "$bin" -timeout=60 -rss_limit_mb=3072 "$f" > "$w/again-$b.log" 2>&1; then soft=$((soft + 1))
                else hard=$((hard + 1)); list="$list $b (not done in 60 s alone)"; fi ;;
            *) soft=$((soft + 1)) ;;
        esac
    done
    # (a sanitizer report that did not leave an artifact still fails the reader)
    reports=$(cat "$w/replay.log" "$w/fuzz.log" 2>/dev/null | grep -cE '^(SUMMARY: (Address|Undefined|Memory)Sanitizer|==[0-9]+==ERROR: (Address|Leak)Sanitizer)' || true)
    [[ $makes == 0 ]] || { hard=$((hard + 1)); list="$list fuzz_seeds failed, see made.log"; }
    status=OK
    if [[ $hard -gt 0 || $reports -gt 0 ]]; then status=FAIL; failed=1; elif [[ $soft -gt 0 ]]; then status=WARN; fi
    echo "$r: $status replayed $inputs inputs in $((t1 - t0)) s, fuzzed $((t2 - t1)) s, corpus $(find "$w/corpus" -type f | wc -l), crashes $hard, sanitizer reports $reports, time-outs / slow / oom $soft${list:+ ($list )}" | tee -a "$summary"
done
[[ $failed == 0 ]] && echo "fuzz-release: PASS" | tee -a "$summary" || echo "fuzz-release: FAIL (findings in $out/<reader>/crashes and replay-crashes)" | tee -a "$summary"
[[ $failed == 0 ]]
