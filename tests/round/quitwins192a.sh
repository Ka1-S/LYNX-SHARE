#!/usr/bin/env bash
# Round 192a: a quit that waits for the save is not replaced by a project opened meanwhile (src/QuitWins192a.inc, part of LYNX --recoverytest;
# for tools/ci-round-linux.sh). With a base (LYNX_CI_BASE: a commit with the check and without the repair) that one must lose the quit.
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
one() { LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$TMPDIR/quitwins-$1" timeout -s KILL 900 xvfb-run -a "$2" --recoverytest "$OUT/$1.txt" > "$OUT/$1.log" 2>&1; echo "== $1: exit $?"; grep -E "during a save|: the quit|two quits|two projects|answered with Save|^FAIL" "$OUT/$1.txt"; }
lost="^FAIL (a quit, then a project, during a save|... then a project, during it)"; bad=0
one head "$APP"; [ "$(grep -cE "^ok   (a|two) .*: the (quit|newer one)" "$OUT/head.txt")" = 6 ] && grep -q "^ok   ... then a project, during it: the quit alone" "$OUT/head.txt" && ! grep -q "^FAIL" "$OUT/head.txt" || { echo "WRONG: head"; bad=1; }
if base_has "a quit, then a project, during a save"; then one base "$BASE_APP"; grep -qE "$lost" "$OUT/base.txt" || { echo "WRONG: the base kept the quit"; bad=1; }; fi
sides_end $bad
