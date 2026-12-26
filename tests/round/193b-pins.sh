#!/usr/bin/env bash
# Round 193b, part "pins": its check on this commit (has to pass) and on the base commit (kept as the red run), the pins'
# older checks and round 192e's; pictures in $OUT.
set -uo pipefail
one() { timeout 900 "$1" --round193bpinstest "$OUT/$2.txt" "$OUT/$2"; echo "$2 exit $?"; }
one "$APP" head
env -u LYNX_TEST_MODE timeout 900 "$APP" --round193bpinstest "$OUT/head-plain.txt"; echo "head-plain exit $?"
timeout 1200 "$APP" --issues192etest "$OUT/head-192e.txt"; echo "192e exit $?"
timeout 1200 "$APP" --round190xmtest "$OUT/head-190xm.txt"; echo "190xm exit $?"
timeout 1200 "$APP" --round190wctest "$OUT/head-190wc.txt"; echo "190wc exit $?"
# the text-fit gate as the Tests job runs it (on the baseline's screen)
xvfb-run -a -s "-screen 0 1600x900x24" timeout 1500 "$APP" --textfitgate "$OUT/textfit" "en pt-BR es fr de it ru pl tr id nl" --baseline "$PWD/tests/textfit-baseline.tsv"; fit=$?
echo "textfit exit $fit"; cat "$OUT/textfit/report.txt"
[[ -z "${BASE_APP:-}" ]] || one "$BASE_APP" base
for f in "$OUT"/*.txt; do echo "== $f"; grep -c '^ok' "$f"; grep '^FAIL' "$f"; tail -n 1 "$f" | cut -c1-300; done
bad=0; [[ "$fit" == 0 ]] || bad=1
for f in head head-plain head-192e head-190xm head-190wc; do [[ -s "$OUT/$f.txt" ]] && ! grep -q '^FAIL' "$OUT/$f.txt" || bad=1; done
exit $bad
