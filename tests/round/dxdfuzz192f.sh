#!/usr/bin/env bash
# Round 192f (discussion #577): every built-in effect and instrument at 352.8 and 384 kHz under ASan + UBSan.
# Called by tools/ci-round-linux.sh (OUT).
set -uo pipefail
export HOME="${GITHUB_WORKSPACE:-$PWD}/.." JOBS=4 LYNX_FUZZ_BUILD_ONLY=1
scripts/fxfuzz-asan.sh > "$OUT/build-fx.log" 2>&1 && scripts/genfuzz-asan.sh > "$OUT/build-gen.log" 2>&1 || { tail -n 30 "$OUT"/build-*.log; exit 2; }
cp build-asan/fxfuzz build-asan/genfuzz "$OUT/"; gzip -1 "$OUT/fxfuzz" "$OUT/genfuzz"
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=0 UBSAN_OPTIONS=print_stacktrace=1
for tool in fxfuzz genfuzz; do
    pids=()
    for k in 1 2 3 4; do
        build-asan/$tool --rates 352800,384000 --rounds 4 --shard $k/4 > "$OUT/$tool-$k.log" 2>&1 & pids+=($!)
    done
    k=0; for p in "${pids[@]}"; do k=$((k + 1)); wait "$p"; echo "$tool shard $k: exit $?"; done
done
grep -hE "^(coverage|fxfuzz|genfuzz|NONFINITE|NON-FINITE|STUCK)" "$OUT"/*fuzz-?.log
echo "--- memory and undefined behaviour"
grep -hE "ERROR: AddressSanitizer|runtime error" "$OUT"/*fuzz-?.log | sort | uniq -c | sort -rn | head -n 60
! grep -qE "ERROR: AddressSanitizer|^(NONFINITE|NON-FINITE|STUCK)" "$OUT"/*fuzz-?.log
