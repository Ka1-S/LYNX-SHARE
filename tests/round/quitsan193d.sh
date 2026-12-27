#!/usr/bin/env bash
# quit193d.sh with an app built with AddressSanitizer (scripts/build-sanitize.sh): one quit of each kind.
set -uo pipefail
ulimit -s unlimited 2>/dev/null || ulimit -s "$(ulimit -H -s)"
export LYNX_QUIT_ONCE=1 LYNX_QUIT_LIMIT=400 ASAN_OPTIONS="detect_leaks=0:halt_on_error=1:abort_on_error=0:exitcode=99:suppressions=$PWD/tests/sanitizers/asan.supp"
tests/round/quit193d.sh; rc=$?
for f in "$OUT"/*.log; do grep -q 'ERROR: AddressSanitizer' "$f" && { echo "== $(basename "$f")"; grep -A14 'ERROR: AddressSanitizer' "$f" | cut -c1-200; }; done
exit $rc
