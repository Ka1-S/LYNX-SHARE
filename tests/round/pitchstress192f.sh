#!/usr/bin/env bash
# Round 192f (discussion #577): Pitch correction at 352.8 and 384 kHz in a sanitizer build, alone (its 15 minutes beside the
# others were not enough): time, memory, and that every asked render was played. (Part of dxdrest192f.sh until 43936077dc,
# where one rate alone made the tool print its usage and stop, and nobody asked for the exit code.)
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/genfuzz-asan.sh)"; ASAN="$FL -D_GLIBCXX_ASSERTIONS -iquote tools"
mkdir -p build-rate; rc=0
for f in $CORE tools/ratecheck.cpp; do
    extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
    echo "g++ $ASAN $extra -c $f -o build-rate/$(echo "$f" | tr / _).o"
done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build.log" 2>&1 || { tail -n 20 "$OUT/build.log"; exit 2; }
g++ -fsanitize=address,undefined build-rate/*.o $(find build-local -mindepth 2 -name '*.o') -lpthread -ldl -o build-rate/ratecheck || exit 2
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 UBSAN_OPTIONS=print_stacktrace=1
# (--stress plays only the rates above 192 kHz; the tool wants two)
printf '%s\n' "352800 1 20" "384000 2 20" "352800 3 60" "384000 4 60" | xargs -P 4 -I{} bash -c 'set -- {}; n=$3
    /usr/bin/time -v timeout 4500 build-rate/ratecheck fx --only "Pitch correction" --stress --rates 192000,$1 --seconds 2.6 --configs $n > "$OUT/pitch-$2.log" 2>&1; echo "$? Pitch correction, $1 Hz, $n settings" > "$OUT/pitch-$2.rc"'
for i in 1 2 3 4; do
    code=$(cut -d' ' -f1 "$OUT/pitch-$i.rc"); played=$(sed -n 's/^STRESS \([0-9]*\) renders$/\1/p' "$OUT/pitch-$i.log")
    echo "exit $(cat "$OUT/pitch-$i.rc"): ${played:-0} renders, $(grep -hE "Elapsed|Maximum resident" "$OUT/pitch-$i.log" | sed 's/.*: //' | paste -sd' ') (time, KB)"
    [[ $code == 0 && ${played:-0} -ge 10 ]] || { rc=1; tail -n 5 "$OUT/pitch-$i.log"; }
done
if grep -hE "AddressSanitizer|runtime error|Assertion|NONFINITE" "$OUT"/pitch-*.log | cut -c1-200 | grep .; then rc=1; fi
exit "$rc"
