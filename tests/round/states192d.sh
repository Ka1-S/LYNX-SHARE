#!/usr/bin/env bash
# Round 192d, for tools/ci-round-linux.sh: (1) scripts/state-damage.sh over the state readers, (2) valid states read and sound
# as in the commit before the round (statenull192d.cpp; the seeds of fuzz_seeds too, one state or more of every plug-in), (3) FUZZ=<seconds> of fuzz_flpstate that goes on after a finding.
set -uo pipefail
base=1dab5aa10e6af80ff6b13df7e3c604a301c6a7cc; bad=0; here="$PWD"; tmp="$(mktemp -d /tmp/states.XXXX)"
export CC=clang-18 CXX=clang++-18
command -v clang++-18 > /dev/null || sudo apt-get install -y -q clang-18 libclang-rt-18-dev > /dev/null || exit 2
sudo sysctl -w vm.mmap_rnd_bits=28 > /dev/null || true
BUILD="$tmp/fuzz" JOBS=4 CMAKE_ARGS=-DLYNX_BUILD_APP=OFF scripts/fuzz-readers.sh build > "$OUT/fuzz-build.log" 2>&1 || { tail -30 "$OUT/fuzz-build.log"; exit 2; }
scripts/state-damage.sh "$tmp/fuzz" "$tmp/damage" || bad=1
cp "$tmp/damage/reports.tsv" "$tmp/damage/plugins.txt" "$OUT/"; tail -c 200000 "$tmp/damage/run.log" > "$OUT/damage-run-end.log"
mkdir -p "$OUT/seeds" && "$tmp/fuzz/fuzz_seeds" flpstate "$OUT/seeds" # (names on stderr: effects without a state)

git fetch -q --depth 1 origin "$base" && git worktree add -q --detach "$tmp/base" FETCH_HEAD || exit 2
git worktree add -q --detach "$tmp/head" HEAD || exit 2
for t in base head; do
    cp "$here/tests/round/statenull192d.cpp" "$tmp/$t/tools/sleepcheck.cpp"
    # (the released code's compiler and flags)
    { CC=gcc CXX=g++ cmake -S "$tmp/$t" -B "$tmp/$t/build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DLYNX_LTO=OFF -DLYNX_BUILD_APP=OFF -DLYNX_BUILD_TESTS=OFF \
        && cmake --build "$tmp/$t/build" --target sleepcheck -- -j 4; } > "$OUT/null-build-$t.log" 2>&1 || { tail -20 "$OUT/null-build-$t.log"; exit 2; }
    find "$OUT/seeds" -type f -print0 | LC_ALL=C sort -z | xargs -0 "$tmp/$t/build/sleepcheck" > "$OUT/null-$t.txt" || { echo "null test: $t failed"; bad=1; }
    tail -n 1 "$OUT/null-$t.txt"
done
if cmp -s "$OUT/null-base.txt" "$OUT/null-head.txt"; then echo "null test: identical"; else echo "null test: DIFFERENT"; bad=1; diff "$OUT/null-base.txt" "$OUT/null-head.txt" | head -20; fi

if [[ "${FUZZ:-300}" -gt 0 ]]; then
    MINUTES=$(( ${FUZZ:-300} / 60 )); BUILD="$tmp/fuzz" MIN_FREE_GB=3 scripts/fuzz-release.sh --no-build --minutes "$MINUTES" --out "$OUT/fuzz" flpstate || bad=1
    grep -haoE "(src|third_party)/[A-Za-z0-9_/.]+:[0-9]+:[0-9]+: runtime error: .*" "$OUT/fuzz/flpstate/fuzz.log" | sort | uniq -c | sort -rn | head -30
fi
exit $bad
