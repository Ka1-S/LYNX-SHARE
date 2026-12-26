#!/usr/bin/env bash
# Round 192e: its own check and the plugin window's title (--round191utest) on this commit (have to pass) and on the base
# commit (kept as the red run), pictures in $OUT.
set -uo pipefail
# the real screen, for the playhead inside a range ($OUT/head-range-line-1..3.png)
command -v import > /dev/null || sudo apt-get install -y -q imagemagick > /dev/null 2>&1 || true
export LYNX_SCREEN_SHOT="import -window root {file}"
one() {
    LYNX_SCROLLCHECK_DUMP="$OUT/dump-$2" timeout 1200 "$1" --issues192etest "$OUT/$2.txt" "$OUT/$2"; echo "$2 exit $?"
    # (docked plugin windows are Windows' default; here they are asked for)
    LYNX_DOCKED_PLUGINS=1 timeout 1200 "$1" --round191utest "$OUT/$2-191u.txt"; echo "$2 191u exit $?"
}
one "$APP" head
[[ -z "${BASE_APP:-}" ]] || one "$BASE_APP" base
for r in head base; do for f in "$OUT/$r.txt" "$OUT/$r-191u.txt"; do echo "== $f"; grep -c '^ok' "$f"; grep '^FAIL' "$f"; done; done
for f in "$OUT/head.txt" "$OUT/head-191u.txt"; do [[ -s "$f" ]] && grep -q '^ok' "$f" && ! grep -q '^FAIL' "$f" || exit 1; done
