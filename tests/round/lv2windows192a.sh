#!/usr/bin/env bash
# Round 192a, issue #567, for tools/ci-round-linux.sh: scripts/lv2-window-gate.sh with the built LYNX and, when a base was
# asked (LYNX_CI_BASE), with that one too, which must be red: the check can tell a black LV2 window.
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
sudo apt-get install -y -q lv2-dev > /dev/null || exit 2
export LV2_INCLUDE=/usr/include ONLY=windows
scripts/lv2-window-gate.sh "$APP" "$OUT/head"; rc=$?
if [[ -n "${BASE_APP:-}" ]]; then
    scripts/lv2-window-gate.sh "$BASE_APP" "$OUT/base" 85; base=$?
    [[ "$base" == 1 ]] || { echo "the base was not red (exit $base)"; rc=1; }
fi
exit "$rc"
