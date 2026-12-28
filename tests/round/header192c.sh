#!/usr/bin/env bash
# round 192c: a narrow effect window keeps the mark of LYNX and A to B in its header, and Pocket Gate has no empty row under its card. With the mouse in the
# real program, under openbox. The build before it has to lack all of them
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; rc=0
sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q openbox xdotool imagemagick python3-pil > "$OUT/apt.txt" 2>&1 || { tail -5 "$OUT/apt.txt"; exit 2; }
under() { # <name> <program>
    local n=$((140 + RANDOM % 800)) x wm r
    export DISPLAY=":$n"; Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; openbox > /dev/null 2>&1 & wm=$!
    sleep 3; echo "== $1"; timeout 900 python3 "$here/header192c.py" "$2" "$OUT/$1" | tee "$OUT/$1.txt"; r=${PIPESTATUS[0]}
    kill "$wm" "$x" 2> /dev/null; wait 2> /dev/null
    return "$r"
}
for v in "now-old $APP" "before-old ${BASE_APP:-}"; do # a project of 0.1.35.1 with Pocket Gate's old height: as large as there (the pictures say how it looks)
    [[ -n "${v#* }" ]] || continue
    OLD=1 under "${v% *}" "${v#* }" && grep -q "^old: Pocket Gate remembered at 674 x 314 opens at 674 x 314$" "$OUT/${v% *}.txt" || { echo "FAIL ${v% *}"; rc=1; }
done
under now "$APP" || { echo "FAIL now"; rc=1; }
if [[ -n "${BASE_APP:-}" ]]; then
    under before "$BASE_APP"; [[ $? == 1 && "$(grep -c '^FAIL ' "$OUT/before.txt")" == 5 ]] || { echo "FAIL the build before is not red in all five: nothing proven"; rc=1; }
fi
exit $rc
