#!/usr/bin/env bash
# Round 192f (discussion #577): every built-in effect and instrument at 352.8 and 384 kHz, each in a process of its own, built with
# ASan, UBSan and the standard library's index checks (ASan alone doesn't see an array overrun inside one object).
# Called by tools/ci-round-linux.sh (OUT).
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.."
LYNX_DECODERS_ONLY=1 scripts/build-local.sh > "$OUT/decoders.log" 2>&1 || { tail -n 20 "$OUT/decoders.log"; exit 2; }
CORE=$(bash -c 'source <(grep -E "^CORE=" scripts/build-local.sh); echo $CORE')
eval "$(grep -E '^FL=' scripts/genfuzz-asan.sh)"
FL="$FL -D_GLIBCXX_ASSERTIONS -iquote tools"
mkdir -p build-rate
for f in $CORE tools/ratecheck.cpp; do
    extra=""; [[ $f == src/core/Slayer.cpp ]] && extra="-fno-inline"
    echo "g++ $FL $extra -c $f -o build-rate/$(echo "$f" | tr / _).o"
done | xargs -P 4 -I{} sh -c '{}' > "$OUT/build.log" 2>&1 || { tail -n 20 "$OUT/build.log"; exit 2; }
g++ -fsanitize=address,undefined build-rate/*.o $(find build-local -mindepth 2 -name '*.o') -lpthread -ldl -o build-rate/ratecheck || exit 2
cp build-rate/ratecheck "$OUT/ratecheck-asan"; gzip -1 "$OUT/ratecheck-asan"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 UBSAN_OPTIONS=print_stacktrace=1 PATH="$PWD/build-rate:$PATH"
mkdir -p "$OUT/units"
one() {
    IFS=$'\t' read -r what name <<< "$1"; f="$OUT/units/$what-$(echo "$name" | tr -c 'A-Za-z0-9\n' _)"
    timeout 900 ratecheck "$what" --only "$name" --stress --rates 192000,352800,384000 --seconds 2.6 --configs 20 > "$f.log" 2>&1; echo "$? $1" > "$f.rc"
}
export -f one
ratecheck list > "$OUT/list.txt"
xargs -a "$OUT/list.txt" -d '\n' -P 4 -I{} bash -c 'one "$1"' _ {}
echo "--- exit codes other than 0 (124 = 15 minutes were not enough)"; cat "$OUT"/units/*.rc | grep -v "^0 "
echo "--- findings"
grep -lE "AddressSanitizer|runtime error|Assertion|NONFINITE" "$OUT"/units/*.log | while read -r f; do
    echo "== $(basename "$f" .log)"; grep -hoE "ERROR: AddressSanitizer: [a-zA-Z-]+|[^ ]+: runtime error: .*|Assertion .*|NONFINITE" "$f" | cut -c1-200 | sort | uniq -c | sort -rn | head -n 6
done
! cat "$OUT"/units/*.rc | grep -qvE "^(0|124) "
