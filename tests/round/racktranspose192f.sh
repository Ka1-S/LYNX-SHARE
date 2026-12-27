#!/usr/bin/env bash
# Round 192f: Electric's and Collision's transposition in a rack, on the repaired core (green) and on the core before (red);
# and every other .als test green. Needs LYNX_CI_TARGETS=lynx_tests and LYNX_CI_BASE=<the tests without the repair>.
set -uo pipefail
rc=0
LYNX_TEST=alsrack192f_ "$TOOLS/lynx_tests" > "$OUT/head.txt" 2>&1; h=$?; echo "== repaired: exit $h"; cat "$OUT/head.txt"
LYNX_TEST=alsrack192f_ "$BASE_TOOLS/lynx_tests" > "$OUT/base.txt" 2>&1; b=$?; echo "== before: exit $b"; cat "$OUT/base.txt"
[[ $h == 0 && $b != 0 ]] || rc=1
# straight on the channel, and in a rack without a transposition: the same bits in both builds
grep "  unmoved " "$OUT/head.txt" > "$OUT/unmoved-head.txt"; grep "  unmoved " "$OUT/base.txt" > "$OUT/unmoved-base.txt"
if [[ $(wc -l < "$OUT/unmoved-head.txt") == 12 ]] && cmp "$OUT/unmoved-head.txt" "$OUT/unmoved-base.txt"; then echo "== unmoved: 12 lines, the same in both"; else echo "== unmoved: DIFFERENT"; rc=1; fi
for t in als Als engine190 rack Rack vfx formats; do LYNX_TEST=$t "$TOOLS/lynx_tests" > "$OUT/other-$t.txt" 2>&1; x=$?; echo "== $t: exit $x, $(tail -n 1 "$OUT/other-$t.txt")"; grep FAILED "$OUT/other-$t.txt"; [[ $x == 0 ]] || rc=1; done
exit $rc
