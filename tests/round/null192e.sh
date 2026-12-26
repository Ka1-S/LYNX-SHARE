#!/usr/bin/env bash
# Round 192e: does everything without a time selection play as in the base app (LYNX_CI_BASE: 0.1.35.1 with the same dump line)?
# The device callback's own output (Song mode, a loop region, Pattern mode, two demo songs) and exports, whole song and pattern.
set -uo pipefail
[[ -n "${BASE_APP:-}" ]] || { echo "no base app"; exit 2; }
bad=0
demos=("$PWD/resources/demos/LYNX Demo - Late Bus.lynx" "$PWD/resources/demos/LYNX Demo - Sunrise.lynx")
for v in head base; do
    app="$APP"; [[ $v == base ]] && app="$BASE_APP"
    for b in 128 2048; do
        LYNX_PROFILE_DIR="$TMPDIR/p-$v-$b" LYNX_RENDERAHEAD_DUMP="$TMPDIR/$v-$b-" timeout 1500 "$app" --renderaheadtest "$OUT/$v-$b.txt" "${demos[@]}" --buffer "$b" --seconds 20 > "$OUT/$v-$b.log" 2>&1
        echo "$v $b:"; grep -aE '^(ok|FAIL|result)' "$OUT/$v-$b.txt"
    done
    n=0
    for f in "${demos[@]}" "$PWD/tests/fuzz/seeds/flp/demo.flp" "$PWD/tests/fuzz/seeds/lynx/demo.lynx"; do
        LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$TMPDIR/e-$v-$n" timeout 900 "$app" --export "$f" "$TMPDIR/$v-song$n.wav" > "$OUT/$v-export$n.log" 2>&1
        LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$TMPDIR/f-$v-$n" timeout 900 "$app" --export "$f" "$TMPDIR/$v-pattern$n.wav" --pattern > "$OUT/$v-pattern$n.log" 2>&1
        n=$((n + 1))
    done
done
# (scenarios 0-2: the showcase in Song mode, with a loop region, in Pattern mode; the demos come after them, in the head behind its own)
extra=$(($(ls "$TMPDIR"/head-128-*.f32 | wc -l) - $(ls "$TMPDIR"/base-128-*.f32 | wc -l)))
for b in 128 2048; do
    for i in 0 1 2; do python3 tests/round/null192e.py "$TMPDIR/base-$b-$i.f32" "$TMPDIR/head-$b-$i.f32" "callback, blocks of $b, scenario $i" || bad=1; done
    for i in 3 4; do python3 tests/round/null192e.py "$TMPDIR/base-$b-$i.f32" "$TMPDIR/head-$b-$((i + extra)).f32" "callback, blocks of $b, demo song $((i - 2))" || bad=1; done
done
for k in song pattern; do for n in 0 1 2 3; do python3 tests/round/null192e.py "$TMPDIR/base-$k$n.wav" "$TMPDIR/head-$k$n.wav" "export, $k $n" || bad=1; done; done
exit $bad
