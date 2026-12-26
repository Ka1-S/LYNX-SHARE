#!/usr/bin/env bash
# Round 192d: the slow input of fuzz_juceaudio (run 51955565647) with its time and stacks, and 20 minutes of fuzz_lynx after JUCE fix 690.
set -uo pipefail
export CC=clang-18 CXX=clang++-18
sudo apt-get install -y -q clang-18 libclang-rt-18-dev llvm-18 gdb > /dev/null || exit 2
sudo sysctl -w vm.mmap_rnd_bits=28 kernel.yama.ptrace_scope=0 > /dev/null || true
export BUILD="$PWD/build-fuzz192d"
JOBS=4 scripts/fuzz-readers.sh build > "$OUT/build.log" 2>&1 || { tail -n 30 "$OUT/build.log"; exit 2; }
base64 -d > "$OUT/slow" << 'B'
UklGRiQCAABXQVZFZm10IBAAAAADAAJBRKwAACBiBQAIACAAZGF0YQACAMZKuuR5fHoYL4SpfMd+eaUt8Hw7Ji6AlQPQEbNfFU9nZ1MAAGAYAAAAAAAABwAA
AAQAAADhWpLsBBkeIygMRllKXgdkckFhUys4TBHWHwUAAAIAAFBVrD4UF/I9M1bFPg5HZz5ytsw+5GygPmHNwT6x4b4+f5SlPndJzD5aInU+qnHHPg42CT4I
ybA+////////////////////Y0DevcHNKD6/1F6++OdLPdk4nb76zo69Avy8vh5oO76H3cu+l1WPvh2JyL5lKbS+6Eqzvk/lyL6wCI6+M6/LvvQsOL5LRzOv
y770LDi+S0e8vraph73jDZy+kklaPcDHW761GSw+taPXvb0giT4dWlw80/SvPi8iBj4wEcc+aINyPlf//7y+tqmHveMNnL6SSVo9wMdbvrUZLD61o9e9vSCJ
Ph1aXDzT9K8+LyIGPjARxz5og3I+V///////////d78+1UTBPhxvoT6YqMw+VfZpPkfExT6HUPg9fjWtPgbAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA
AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAFA70C2FPrTZ671EgSI+BpRkviiLMD0RaJ++8lmcvdtIvr4JgUG+RirMvg3Gkb7nzse+E8a1vl+asb5Z
icm+d4iLvvFL1L6C/zHDmuW6vrkedL1czZm+D491PQbwVb5eUzI+IlLKvYmqiz6eOaU8irGxPg==
B
export UBSAN_OPTIONS="print_stacktrace=1:suppressions=$PWD/tests/fuzz/ubsan.supp" ASAN_OPTIONS=detect_leaks=0
echo "== one run"; ( time timeout 300 "$BUILD/fuzz_juceaudio" -timeout=280 "$OUT/slow" ) 2>&1 | grep -E "Executed|real|ERROR"
echo "== stacks while it runs"
"$BUILD/fuzz_juceaudio" -timeout=280 -runs=2000 "$OUT/slow" > /dev/null 2>&1 & p=$!
for _ in 1 2 3; do sleep 3; sudo gdb -p "$p" -batch -ex bt 2> /dev/null | grep -E '^#' | cut -c1-170 | head -n 14; echo --; done
kill "$p" 2> /dev/null
MIN_FREE_GB=3 scripts/fuzz-release.sh --no-build --minutes 20 --out "$OUT/fuzz" lynx
