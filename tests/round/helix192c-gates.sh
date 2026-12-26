#!/usr/bin/env bash
# round 192c: the text-fit gate and the editor paint gate as tests.yml runs them, then Helix's window painted by both builds
set -uo pipefail
"$APP" --textfitgate "$OUT/textfit" "en pt-BR es fr de it ru pl tr id nl" --baseline "$PWD/tests/textfit-baseline.tsv" > /dev/null; fit=$?
echo "text fit exit $fit"; tail -n 30 "$OUT/textfit/report.txt"
scripts/editor-paint-gate.sh "$APP" "$OUT/paint" > "$OUT/paint-gate.txt" 2>&1; paint=$?
echo "editor paint exit $paint"; grep -i "fail\|helix" "$OUT/paint-gate.txt" "$OUT/paint/report.txt" | head -20
for i in 1 2 3; do
    for which in base head; do
        app="$APP"; [[ $which == base ]] && app="$BASE_APP"
        LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$TMPDIR/p-$which-$i" LYNX_EDITORSHOT_PAINTS=60 "$app" --editorshots "$TMPDIR/e-$which-$i" --only inst-helix > /dev/null 2>&1
        echo "$which $i: $(grep inst-helix "$TMPDIR/e-$which-$i/paint.tsv")"
    done
done
find "$OUT/paint" -name '*.png' -not -name '*helix*' -delete
exit $(( fit + paint ))
