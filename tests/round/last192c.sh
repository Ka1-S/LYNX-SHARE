#!/usr/bin/env bash
# round 192c, not for the tree: the base is this build with the window code of a3b4ae3c63. An edge drawn slowly is kept beside where
# it was let go there (more than 4.3 pixels), and one drawn slowly after the zoom changed isn't kept: red in these two alone.
# Then tests/round/drawn192c.sh for this build beside 0.1.35.1 (its own base row was run in 52119119235)
set -uo pipefail
rc=0
Xvfb :141 -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
sleep 2; DISPLAY=:141 openbox > /dev/null 2>&1 & wm=$!
sleep 2
DISPLAY=:141 LYNX_UI_SCALE=100 LYNX_DOCKED_PLUGINS=0 LYNX_PROFILE_DIR="$TMPDIR/last" timeout 900 "$BASE_APP" --round192cfittest "$OUT/base.txt" "$OUT/base" > /dev/null 2>&1; echo "base: exit $?"
kill "$wm" "$x" 2> /dev/null; wait "$wm" "$x" 2> /dev/null
grep -E "^FAIL|WRONG|drawn slowly" "$OUT/base.txt"
python3 - "$OUT/base.txt" <<'P' || rc=1
import re, sys
t = open(sys.argv[1], encoding='utf-8', errors='replace').read()
fails = [l for l in t.splitlines() if l.startswith('FAIL')]
drawn = [l for l in fails if 'made larger by hand' in l]
off = [float(v) for l in drawn for v in re.findall(r'([0-9.]+) px off', l)]
wrong = [l for l in t.splitlines() if 'WRONG' in l]
print('largest distance from the drawn edge without the repair:', max(off, default=0), 'px')
good = len(fails) == 2 and len(drawn) == 1 and max(off, default=0) > 4.3 and len(wrong) == 1 and 'Kick, drawn slowly' in wrong[0]
print('ok   red without the repair, in these two alone' if good else 'FAIL the base is not red in these two alone')
sys.exit(not good)
P
env -u BASE_APP bash tests/round/drawn192c.sh | tee "$OUT/drawn.txt"
[[ "$(grep '^FAIL' "$OUT/drawn.txt")" == "FAIL no base build to compare with" ]] && echo "ok   the drawn size, but for the base left out on purpose" || { echo "FAIL drawn192c"; rc=1; }
exit $rc
