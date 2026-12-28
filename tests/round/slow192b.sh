#!/usr/bin/env bash
# Round 192b, no file work on the message thread, as a check for tools/ci-round-linux.sh: the menus with a slow Plugin database
# and templates folder, the small settings files with slow syncs, a tempo change without a sample file read. With
# LYNX_CI_BASE the same on the base build (expected to fail); only the head's results count.
set -uo pipefail
bad=0
cc -O1 -shared -fPIC -o "$TMPDIR/slowdisk.so" tests/slowdisk/slowdisk.c -ldl || exit 2
one() { # <name> <app> <switch> <last line> <environment...>
    local name="$1" app="$2" switch="$3" good="$4"; shift 4
    mkdir -p "$OUT/$name" "$TMPDIR/$name/cfg" "$TMPDIR/$name/prof"
    env "$@" HOME="$TMPDIR/$name" XDG_CONFIG_HOME="$TMPDIR/$name/cfg" LYNX_PROFILE_DIR="$TMPDIR/$name/prof" LYNX_SLOWDISK_LOG=1 \
        timeout -k 5 1200 "$app" "$switch" "$OUT/$name/report.txt" > "$OUT/$name/out.txt" 2>&1
    echo "$name rc=$? fails=$(grep -ac '^ *FAIL' "$OUT/$name/report.txt") $(tail -n 1 "$OUT/$name/report.txt" | cut -c1-300)"
    grep -a '^ *FAIL' "$OUT/$name/report.txt" | cut -c1-220
    grep -aq "$good" "$OUT/$name/report.txt"
}
all() { # <head or base> <app>
    local b=0 size
    one "$1-slowdisk" "$2" --slowdisk192b '^slowdisk192b=OK' LD_PRELOAD="$TMPDIR/slowdisk.so" LYNX_SLOWDISK="Plugin database:Templates:session-192b" LYNX_SLOWDISK_MS=20 || b=1
    one "$1-slowwrites" "$2" --slowwrites192b '^slowwrites192b=OK' LD_PRELOAD="$TMPDIR/slowdisk.so" LYNX_SLOWSYNC_MS=500 || b=1
    # (the last setting was asked for while LYNX quit)
    size="$(find "$TMPDIR/$1-slowwrites" -name ui-text-size.txt -exec cat {} + 2> /dev/null)"
    echo "$1: the text size on the disk after LYNX ended: '$size' (wanted 125)"
    [[ "$size" == 125* ]] || b=1
    one "$1-tempo" "$2" --round190untest '=OK' LYNX_X=1 || b=1
    return $b
}
all head "$APP" || bad=1
[[ -z "${BASE_APP:-}" ]] || all base "$BASE_APP" || true
exit $bad
