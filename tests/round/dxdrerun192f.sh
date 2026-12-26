#!/usr/bin/env bash
# Round 192f: the fuzzer's third group again with the Delay fix in, and the units nobody has read line by line, at 192, 352.8
# and 384 kHz under ASan + UBSan; one process each, so a fault in one doesn't hide the next (OUT).
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.." JOBS=4 LYNX_FUZZ_BUILD_ONLY=1
scripts/fxfuzz-asan.sh > "$OUT/build-fx.log" 2>&1 && scripts/genfuzz-asan.sh > "$OUT/build-gen.log" 2>&1 || { tail -n 30 "$OUT"/build-*.log; exit 2; }
export ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1
mkdir -p "$OUT/units"
grep -q "Kilohearts" tools/fxfuzz.cpp || exit 2
one() {
    f="$OUT/units/$(echo "$*" | tr -c 'A-Za-z0-9\n' _)"; tool=$1; shift
    timeout 2400 "build-asan/$tool" "$@" --rates 192000,352800,384000 > "$f.log" 2>&1; echo "$? $tool $*" > "$f.rc"
}
export -f one
{
    # every kind has a number; a number without one says "coverage: 0 of 0"
    for k in $(seq 0 200); do echo "fxfuzz --only $k --rounds 4"; done
    echo "fxfuzz --no-kinds --laws --rounds 3"
    for g in Harmor Harmless Sawer; do echo "genfuzz --only $g --rounds 6"; done
} | xargs -P 4 -I{} bash -c 'one $1' _ {}
echo "effects played: $(grep -lE '^coverage: 1 of 1' "$OUT"/units/fxfuzz*.log | wc -l)"
echo "--- exit codes other than 0 (124: 40 minutes were not enough)"; cat "$OUT"/units/*.rc | grep -v "^0 " | sort | uniq
echo "--- memory, undefined behaviour, numbers"
grep -lE "AddressSanitizer|runtime error|^(NONFINITE|NON-FINITE|STUCK)" "$OUT"/units/*.log | while read -r f; do
    echo "== $(basename "$f" .log): $(grep -m1 '^kind ' "$f")"
    grep -hoE "SUMMARY: AddressSanitizer.*|[^ ]+: runtime error: .*|^(NONFINITE|NON-FINITE|STUCK).*" "$f" | cut -c1-200 | sort | uniq -c | sort -rn | head -n 6
done
! grep -qlE "AddressSanitizer" "$OUT"/units/*.log
