#!/usr/bin/env bash
# Round 193d: LYNX quits for real with every kind of window open. Red: an exit code other than 0, a crash file, a window that
# outlives the UI, unsaved work that isn't asked about or not saved. LYNX_CI_BASE's app does the same (its red is only shown).
set -uo pipefail
bad=0
one() { # <app> <name> [VAR=value...]
    local app="$1" name="$2" d="$TMPDIR/quit-$2" rc; shift 2
    mkdir -p "$d/home/.config" "$d/profile" "$d/tmp"
    env HOME="$d/home" XDG_CONFIG_HOME="$d/home/.config" LYNX_PROFILE_DIR="$d/profile" TMPDIR="$d/tmp" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 \
        LYNX_QUIT_CHECK="$OUT/$name.txt" "$@" timeout -k 5 "${LYNX_QUIT_LIMIT:-120}" "$app" > "$OUT/$name.log" 2>&1; rc=$?
    local crash; crash="$(find "$d/profile" -name 'crash *.txt' | wc -l)"
    find "$d/profile" -name 'crash *.txt' -exec cp {} "$OUT/$name-crash.txt" \;
    local fine=ok; [[ $rc == 0 && $crash == 0 ]] && grep -q '^ok' "$OUT/$name.txt" && ! grep -q '^FAIL' "$OUT/$name.txt" && grep -q 'outlive' "$OUT/$name.txt" || fine=RED
    echo "$fine $name: exit $rc, crash files $crash"; grep '^FAIL' "$OUT/$name.txt" | cut -c1-400
    [[ $fine == ok ]]
}
runs() { # <app> <tag>
    local r red=0 k few="1 2" many="1 2 3 4 5 6"
    [[ -z "${LYNX_QUIT_ONCE:-}" ]] || { few=1; many=1; } # (under AddressSanitizer one quit shows it)
    one "$1" "$2-none" LYNX_QUIT_CHECK_ONLY=none-of-them || red=1
    for r in $many; do one "$1" "$2-all-$r" || red=1; done
    for r in $many; do one "$1" "$2-video-$r" LYNX_QUIT_CHECK_ONLY=video || red=1; done
    for k in "mapping curve" "missing files" "project files"; do for r in $few; do one "$1" "$2-${k// /-}-$r" LYNX_QUIT_CHECK_ONLY="$k" || red=1; done; done
    for r in $few; do one "$1" "$2-save-$r" LYNX_QUIT_CHECK_SAVE=1 || red=1; done
    return $red
}
runs "$APP" head || bad=1
if [[ -n "${BASE_APP:-}" ]]; then echo "== base"; runs "$BASE_APP" base && { echo "the base is green: the check says nothing"; bad=1; }; fi
exit $bad
