#!/usr/bin/env bash
# Round 196t (QUEUE-0.1.37 line 74): the readers nobody fuzzed, on GitHub through tools/ci-round-linux.sh (scripts/ci-round-check.sh
# runs this file from the tree's root; OUT comes back).
#   1. builds fuzz_wavscan (the small header scans, new), fuzz_audio and fuzz_juceaudio (with the new FLAC / Ogg / MP3 / WavPack /
#      AIFF-marker / cue seeds) with Clang 18 + ASan + UBSan + libFuzzer, as fuzz.yml does;
#   2. replays every committed seed of the three, then fuzzes each FUZZ_MINUTES (default 12) at the same time;
#   3. "would it have caught a known fault": fuzz_juceaudio again, built WITHOUT JUCE fix 692 (round 192d: a WAV cut off inside
#      its list of cue labels was never finished reading, and more), fuzzed from the new seeds only (no damaged seed of 192d's)
#      and, as the control, from the seeds the tree had before this round only, OLD_MINUTES (default 8) each.
# Red: a crash, a sanitizer report, a hang (-timeout) or a huge allocation in step 2. Step 3 only reports (in $OUT/summary.txt).
set -uo pipefail
here="$PWD"; work="${TMPDIR:-/tmp}/fuzz196t"; mkdir -p "$work" "$OUT"
minutes="${FUZZ_MINUTES:-12}"; old_minutes="${OLD_MINUTES:-8}"
log() { echo "$*" | tee -a "$OUT/summary.txt"; }
for i in 1 2 3 4 5 6; do sudo apt-get update -q > /dev/null && sudo apt-get install -y -q clang-18 libclang-rt-18-dev ninja-build ccache > /dev/null && break; [ $i = 6 ] && exit 2; sleep 30; done
# (both trees and their builds sit side by side under $work, so that ccache gives the second build every object but JUCE's
# patched audio formats)
export CCACHE_DIR="$work/ccache" CCACHE_BASEDIR="$work" CCACHE_NOHASHDIR=1 CCACHE_MAXSIZE=3G
# JUCE as the workflows fetch it (checksum verified)
curl -fsSL -o "$work/juce.tar.gz" "https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz" || exit 2
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $work/juce.tar.gz" | sha256sum -c - || exit 2

build() { # <tree> <build folder> <juce folder> <targets...>
    mkdir -p "$3" && tar xzf "$work/juce.tar.gz" -C "$3" --strip-components 1 || return 1
    CC=clang-18 CXX=clang++-18 cmake -S "$1" -B "$2" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
        -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O1 -gline-tables-only -DNDEBUG" -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O1 -gline-tables-only -DNDEBUG" \
        -DLYNX_SANITIZE=address,undefined,fuzzer-no-link -DLYNX_LTO=OFF -DLYNX_BUILD_FUZZERS=ON -DLYNX_BUILD_TESTS=OFF \
        -DLYNX_BUILD_TOOLS=OFF -DFETCHCONTENT_SOURCE_DIR_JUCE="$3" > "$2.configure.log" 2>&1 || { tail -30 "$2.configure.log"; return 1; }
    cmake --build "$2" -j 4 --target "${@:4}" > "$2.build.log" 2>&1 || { grep -E "error" "$2.build.log" | head -30; return 1; }
}
export ASAN_OPTIONS="detect_leaks=0:abort_on_error=1:symbolize=1:allocator_may_return_null=0"
export UBSAN_OPTIONS="halt_on_error=1:abort_on_error=1:print_stacktrace=1:suppressions=$here/tests/fuzz/ubsan.supp"
fuzz() { # <binary> <name> <seconds> <seed folders...>: replay, then fuzz; prints the findings' count
    local bin="$1" name="$2" seconds="$3" w="$OUT/$2"; shift 3
    mkdir -p "$w/corpus" "$w/crashes"
    "$bin" -rss_limit_mb=3072 -malloc_limit_mb=2048 -timeout=20 -runs=0 "$@" > "$w/replay.log" 2>&1 || echo "replay failed" >> "$w/replay.log"
    "$bin" -fork=1 -ignore_crashes=1 -ignore_ooms=1 -ignore_timeouts=1 -max_total_time="$seconds" -rss_limit_mb=3072 -malloc_limit_mb=2048 \
        -timeout=20 -max_len=65536 -print_final_stats=1 -artifact_prefix="$w/crashes/" "$w/corpus" "$@" > "$w/fuzz.log" 2>&1
    local n; n=$(find "$w/crashes" -type f | wc -l)
    grep -q "replay failed" "$w/replay.log" && n=$((n + 1))
    echo "$n"
}

log "196t fuzz: commit $(git rev-parse --short=10 HEAD 2>/dev/null || echo '?'), $minutes min per reader"
start=$(date +%s)
new="$work/new"; mkdir -p "$new"; git archive HEAD | tar -x -C "$new" || exit 2
build "$new" "$new/build" "$new/juce" fuzz_wavscan fuzz_audio fuzz_juceaudio || { log "build: FAILED"; exit 1; }
log "build: $(( $(date +%s) - start )) s"
rc=0; pids=(); names=(wavscan audio juceaudio)
for r in "${names[@]}"; do
    ( n=$(fuzz "$new/build/fuzz_$r" "$r" $((minutes * 60)) "$here/tests/fuzz/seeds/$r"); echo "$n" > "$work/$r.n" ) & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
for r in "${names[@]}"; do
    n=$(cat "$work/$r.n" 2>/dev/null || echo "?")
    log "$r: $n findings; replay: $(grep -ho 'INITED.*' "$OUT/$r/replay.log" | head -1); fuzzing: $(grep -o '#[0-9]*.*DONE.*' "$OUT/$r/fuzz.log" | tail -1)"
    [[ "$n" == 0 ]] || rc=1
done

# 3. the same fuzzing on JUCE without fix 692: from the new seeds only, and from the seeds before this round only
old="$work/old"; mkdir -p "$old"
git archive HEAD | tar -x -C "$old" || exit 2
python3 -I - "$old/cmake/LynxPatchJuce.cmake" << 'PY'
import sys, re
p = sys.argv[1]; lines = open(p, encoding="utf-8").read().split("\n"); out, skip, n = [], False, 0
for x in lines:
    if not skip and re.match(r'\s*lynx_juce_fix\("[^"]*\(fix 692\)"', x):
        skip, n = True, n + 1
    if not skip:
        out.append(x)
    elif x.rstrip().endswith('")'):
        skip = False
open(p, "w", encoding="utf-8").write("\n".join(out)); print("fix 692 calls taken out:", n)
PY
if build "$old" "$old/build" "$old/juce" fuzz_juceaudio; then
    new_seeds="$work/seeds-new"; before="$work/seeds-before"; mkdir -p "$new_seeds" "$before"
    for f in aiff-marks.aif aifc-marks.aifc wav-cues.wav rf64.wav sine.flac sine.ogg sine.mp3 sine.wv; do cp "$here/tests/fuzz/seeds/juceaudio/$f" "$new_seeds/"; done
    for f in float32.wav float64.wav looped.wav pcm16.wav pcm24.wav pcm8.wav ogg-mono.opus ogg-quad.opus ogg-stereo.opus laced.mka simple.webm video-first.webm; do
        cp "$here/tests/fuzz/seeds/juceaudio/$f" "$before/"
    done
    fuzz "$old/build/fuzz_juceaudio" juceaudio-no692-newseeds $((old_minutes * 60)) "$new_seeds" > /dev/null &
    fuzz "$old/build/fuzz_juceaudio" juceaudio-no692-oldseeds $((old_minutes * 60)) "$before" > /dev/null
    wait
    log "without fix 692, new seeds: $(find "$OUT/juceaudio-no692-newseeds/crashes" -type f | wc -l) findings ($(ls "$OUT/juceaudio-no692-newseeds/crashes" | sed 's/-.*//' | sort | uniq -c | tr '\n' ' '))"
    log "without fix 692, seeds before 196t: $(find "$OUT/juceaudio-no692-oldseeds/crashes" -type f | wc -l) findings ($(ls "$OUT/juceaudio-no692-oldseeds/crashes" | sed 's/-.*//' | sort | uniq -c | tr '\n' ' '))"
else
    log "without fix 692: the build FAILED (report only)"
fi
log "196t fuzz: $([[ $rc == 0 ]] && echo green || echo RED) after $(( $(date +%s) - start )) s"
exit $rc
