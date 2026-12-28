#!/usr/bin/env bash
# Round 192a: the watch that keeps the project while a plugin's window does not close (core/CloseWatch.h), under ThreadSanitizer
# and AddressSanitizer, with calls that come back around the moment of its copy; and the proof that this test finds a watch
# that reads the live project (ci-round-linux.sh tests/round/closewatch192a.sh). Needs no app.
set -uo pipefail
bad=0; tmp="$(mktemp -d /tmp/closewatch.XXXX)"
export CC=clang-18 CXX=clang++-18
command -v clang++-18 > /dev/null || sudo apt-get install -y -q clang-18 libclang-rt-18-dev > /dev/null || exit 2
sudo sysctl -w vm.mmap_rnd_bits=28 > /dev/null || true
git worktree add -q --detach "$tmp/src" HEAD || exit 2
cp tests/round/closewatch192a.cpp "$tmp/src/tools/sleepcheck.cpp"
for san in thread address,undefined; do
    b="$tmp/${san%%,*}"
    { cmake -S "$tmp/src" -B "$b" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DLYNX_SANITIZE="$san" -DLYNX_LTO=OFF -DLYNX_BUILD_APP=OFF -DLYNX_BUILD_TESTS=OFF \
        && cmake --build "$b" --target sleepcheck -- -j 4; } > "$OUT/build-${san%%,*}.log" 2>&1 || { tail -30 "$OUT/build-${san%%,*}.log"; exit 2; }
    export TSAN_OPTIONS="halt_on_error=0 exitcode=66" ASAN_OPTIONS="detect_leaks=0 exitcode=66" UBSAN_OPTIONS="halt_on_error=1 exitcode=66"
    timeout 900 "$b/sleepcheck" 1500 > "$OUT/watch-${san%%,*}.txt" 2>&1; rc=$?
    echo "== $san: exit $rc"; grep -aE "^rounds|^project|came back|come back|SUMMARY" "$OUT/watch-${san%%,*}.txt" | sort | uniq -c | head -8
    [ $rc = 0 ] || bad=1
    timeout 900 "$b/sleepcheck" 300 live > "$OUT/live-${san%%,*}.txt" 2>&1; rc=$?
    echo "== $san, a watch that reads the live project: exit $rc (must not be 0)"; grep -aE "^rounds|SUMMARY" "$OUT/live-${san%%,*}.txt" | cut -c1-160 | sort | uniq -c | sort -rn | head -4
    [ $rc != 0 ] || bad=1
done
exit $bad
