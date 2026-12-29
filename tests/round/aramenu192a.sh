#!/usr/bin/env bash
# Round 192a (#556): the two ARA menus say that ARA plugins run inside LYNX SHARE's own process, whatever the separate process option
# is (for tools/ci-round-linux.sh). LYNX_CI_BASE: red with the commit that has the check alone, else its pictures only. The pictures are in $OUT.
set -uo pipefail
bad=0
for b in base head; do
    app="$APP"; [[ $b == base ]] && app="${BASE_APP:-}"; [[ -n "$app" ]] || continue
    mkdir -p "$OUT/$b" "$TMPDIR/ara-$b"
    LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$TMPDIR/ara-$b" timeout 600 xvfb-run -a -s "-screen 0 1920x1080x24" "$app" --issuesshot190oq "$OUT/$b/menu" > "$OUT/$b/out.txt" 2>&1
    echo "$b: exit $?"
    lines="$(grep -rhE "#556 " "$OUT/$b" --include=*.txt | tr -d '\r' | sed -E 's/^ +//; s/ +$//' | sort -u)"; echo "$lines"
    good="$(grep -cE "^ok .*#556 " <<< "$lines")"
    if [[ $b == base && $good == 2 ]]; then echo "NO RED SIDE HERE: the base has this change already"
    elif [[ $b == base ]]; then [[ $good == 0 ]] || { echo "FAIL the check is not red without the change"; bad=1; }; [[ -n "$lines" ]] || echo "base: a build without this check (its pictures show the menus without the line)"
    else [[ $good == 2 ]] || { echo "FAIL $good of 2"; bad=1; }; fi
done
exit $bad
