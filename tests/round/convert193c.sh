#!/usr/bin/env bash
# Round 193c (issue #548): Convert audio files. Its checks with and without LYNX_TEST_MODE, and its window's pictures in every
# language at 100 and 150 % (looked at by eye).
set -uo pipefail
rc=0
for mode in without with; do
    [[ $mode == with ]] && export LYNX_TEST_MODE=1 || unset LYNX_TEST_MODE
    timeout 600 "$APP" --round193ctest "$OUT/checks-$mode.txt" > "$OUT/checks-$mode.log" 2>&1
    sed -i 's/\r$//' "$OUT/checks-$mode.txt"
    grep -v "^ok" "$OUT/checks-$mode.txt" | sed "s/^/$mode LYNX_TEST_MODE: /"
    grep -q '^round193c=OK$' "$OUT/checks-$mode.txt" || rc=1
done
timeout 900 "$APP" --round191utest "$OUT/menus.txt" > "$OUT/menus.log" 2>&1
grep "^FAIL\|=" "$OUT/menus.txt" | tail -n 4; grep -q '^round191u=OK' "$OUT/menus.txt" || rc=1
mkdir -p "$OUT/pictures"
for lang in en pt-BR es fr de it ru pl tr ja ko zh-Hans zh-Hant id nl; do
    timeout 120 "$APP" --round193cshot "$OUT/pictures/$lang" --lang $lang > /dev/null 2>&1
    timeout 120 "$APP" --round193cshot "$OUT/pictures/$lang" --lang $lang --shot-scale 1.5 --shot-suffix @150 > /dev/null 2>&1
done
[[ $(ls "$OUT/pictures" | wc -l) -eq 150 ]] || { echo "pictures: $(ls "$OUT/pictures" | wc -l) of 150"; rc=1; }
exit $rc
