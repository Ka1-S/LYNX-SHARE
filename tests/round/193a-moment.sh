#!/usr/bin/env bash
# Round 193a (#568): a frame that ends by itself just after the watch-dog decided to stop it (a build with LYNX_JSFX_TEST_HOOKS=ON
# only). With LYNX_CI_BASE = this tree with the watch-dog as it was before, without its lock, the base one has to go wrong there.
set -u
run() { # <name> <app>
    mkdir -p "$OUT/moment-$1"
    timeout 600 "$2" --jsfxtest "$OUT/moment-$1" > "$OUT/moment-$1/log.txt" 2>&1
    echo "moment $1: exit $? $(cat "$OUT/moment-$1/report.txt" 2> /dev/null)" | tee -a "$OUT/summary.txt"
}
run head "$APP"
grep -q '^jsfx190pj=OK.*LYNX-JSFX-TEST-HOOKS' "$OUT/moment-head/report.txt"; rc=$?
if [[ -n "${BASE_APP:-}" ]]; then
    run base "$BASE_APP"
    grep -q 'a frame that ended by itself was stopped afterwards' "$OUT/moment-base/report.txt" || { echo "the base build does not go wrong as expected" | tee -a "$OUT/summary.txt"; rc=1; }
fi
exit $rc
