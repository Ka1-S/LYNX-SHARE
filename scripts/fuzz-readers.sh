#!/usr/bin/env bash
# libFuzzer harnesses of LYNX's file readers (round 190yb, tests/fuzz): Clang with AddressSanitizer + UBSan + libFuzzer.
#
#   scripts/fuzz-readers.sh build                                   configure + build every harness into $BUILD
#   scripts/fuzz-readers.sh run <reader> <seed dir> <work dir> [s]  fuzz one reader for s seconds (default 1500)
#   scripts/fuzz-readers.sh repro <reader> <file...>                 run inputs once (a crash's reproducer, a regression)
#
# Readers: flp flpstate als containers flm dawproject otherprojects sf2 sfz audio wavscan jsfximage jsfxdraw (core), midi lynx juceaudio (JUCE).
# env: CC / CXX = Clang (default clang / clang++ on PATH), BUILD (build-fuzz), JOBS (3), JUCE = a JUCE source folder for
#      the JUCE harnesses (FETCHCONTENT_SOURCE_DIR_JUCE), CMAKE_ARGS = extra configure arguments, DICT = a -dict file.
#
# A run uses one worker process (-fork=1) that goes on after a crash, a timeout or an out-of-memory: every finding lands
# in <work>/crashes, the grown corpus in <work>/corpus, the log in <work>/fuzz.log. RSS is capped at 3 GB and one
# allocation at 2 GB (a bigger one is reported as a finding: a hostile size field). Leaks are not checked (the readers'
# caches live for the whole process).
set -euo pipefail
cd "$(dirname "$0")/.."
BUILD="${BUILD:-build-fuzz}"
cmd="${1:-}"
case "$cmd" in
build)
    if [[ ! -f "$BUILD/CMakeCache.txt" ]]; then
        juce=()
        [[ -n "${JUCE:-}" ]] && juce=(-DFETCHCONTENT_SOURCE_DIR_JUCE="$JUCE")
        CC="${CC:-clang}" CXX="${CXX:-clang++}" cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
            -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O1 -gline-tables-only -DNDEBUG" -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1 -gline-tables-only -DNDEBUG" \
            -DLYNX_SANITIZE=address,undefined,fuzzer-no-link -DLYNX_LTO=OFF -DLYNX_BUILD_FUZZERS=ON -DLYNX_BUILD_TESTS=OFF \
            -DLYNX_BUILD_TOOLS=OFF "${juce[@]}" ${CMAKE_ARGS:-}
    fi
    targets=(fuzz_flp fuzz_flpstate fuzz_als fuzz_containers fuzz_flm fuzz_dawproject fuzz_otherprojects fuzz_sf2 fuzz_sfz fuzz_audio fuzz_wavscan fuzz_jsfximage fuzz_jsfxdraw fuzz_seeds)
    grep -q '^LYNX_BUILD_APP:BOOL=ON' "$BUILD/CMakeCache.txt" && targets+=(fuzz_midi fuzz_lynx fuzz_juceaudio)
    cmake --build "$BUILD" -j "${JOBS:-3}" --target "${targets[@]}"
    ;;
run|repro)
    reader="${2:?reader}"
    bin="$BUILD/fuzz_$reader"
    [[ -x "$bin" ]] || { echo "no $bin: run '$0 build' first" >&2; exit 2; }
    export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0:abort_on_error=1:symbolize=1:allocator_may_return_null=0}"
    export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1:suppressions=$PWD/tests/fuzz/ubsan.supp}"
    if [[ "$cmd" == repro ]]; then
        shift 2
        "$bin" -rss_limit_mb=3072 -malloc_limit_mb=2048 -timeout=60 "$@"
        exit $?
    fi
    seeds="${3:?seed dir}" work="${4:?work dir}" seconds="${5:-1500}"
    mkdir -p "$work/corpus" "$work/crashes"
    dict=()
    [[ -n "${DICT:-}" ]] && dict=(-dict="$DICT")
    "$bin" -fork=1 -ignore_crashes=1 -ignore_ooms=1 -ignore_timeouts=1 -max_total_time="$seconds" \
        -rss_limit_mb=3072 -malloc_limit_mb=2048 -timeout=20 -max_len="${MAXLEN:-1048576}" -print_final_stats=1 \
        -artifact_prefix="$work/crashes/" "${dict[@]}" "$work/corpus" "$seeds" > "$work/fuzz.log" 2>&1 || true
    echo "$reader: $(ls "$work/crashes" | wc -l) findings, corpus $(ls "$work/corpus" | wc -l) inputs (log $work/fuzz.log)"
    ;;
*)
    sed -n '2,20p' "$0"
    exit 2
    ;;
esac
