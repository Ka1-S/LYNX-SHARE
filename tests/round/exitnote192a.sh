#!/usr/bin/env bash
# Round 192a, issue #572 (tools/ci-round-linux.sh tests/round/exitnote192a.sh): exit() called by a library is named in the
# session file, with the last X error; a clean end and a forked child leave nothing.
set -uo pipefail
LYNX_PROFILE_DIR="$TMPDIR/profile" timeout 900 "$APP" --qa190rbtest "$OUT/qa190rb.txt" > "$OUT/qa190rb.log" 2>&1
echo "exit $?"; grep -E 'exit\(\)|Exit with|Display connection|Xlib ends|^qa190rb=' "$OUT/qa190rb.txt"
[ "$(grep -cE '^ok.*(exit\(\)|Xlib ends|Display connection|Exit with)' "$OUT/qa190rb.txt")" -ge 6 ] && grep -q '^qa190rb=OK' "$OUT/qa190rb.txt"
