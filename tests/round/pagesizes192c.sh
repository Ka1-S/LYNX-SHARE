#!/usr/bin/env bash
# round 192c: no page of an effect or instrument is drawn smaller than in the last release (its AppImage) on the same screen at the same
# scale, every window opened one after the other as the window gate does (scripts/page_sizes.py). Linux, under a window manager
set -uo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"; rc=0; n=0
cd "$TMPDIR" || exit 2
if [[ -z "${OLD:-}" ]]; then
    v=${OLD_VERSION:-0.1.35.1-beta}; u=https://github.com/Ka1-S/LYNX-SHARE/releases/download/v$v; f=LYNX-$v-x86_64.AppImage
    curl -fsSLO "$u/$f" && curl -fsSL "$u/SHA256SUMS.txt" -o sums && grep -F "$f" sums | grep -v zsync | sha256sum -c - || exit 2
    chmod +x "$f" && "./$f" --appimage-extract > /dev/null || exit 2
    OLD="$TMPDIR/squashfs-root/AppRun"
fi
for screen in "1920x1080 100" "1920x1080 150" "1366x768 100" "1024x768 100"; do
    read -r size scale <<< "$screen"; n=$((n + 1)); d=":$((140 + n))"; name="linux-$size-$scale"
    Xvfb "$d" -screen 0 "${size}x24" -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2; DISPLAY="$d" openbox > /dev/null 2>&1 & wm=$!
    sleep 2
    for side in head base; do
        app=$APP; [[ $side == base ]] && app=$OLD
        DISPLAY="$d" LYNX_UI_SCALE=$scale LYNX_TEST_MODE=1 LYNX_OFFLINE=1 LYNX_PROFILE_DIR="$TMPDIR/$name-$side" \
            timeout 1500 "$app" --windowgate190xq "$OUT/$name-$side.tsv" "$OUT/$name-$side" > /dev/null 2>&1 || { echo "FAIL $name $side: exit $?"; rc=1; }
        find "$OUT/$name-$side" -name '*.png' ! -name 'effect_*' ! -name 'instrument_*' -delete 2> /dev/null
    done
    python3 "$root/scripts/page_sizes.py" "$OUT/$name-head.tsv" "$OUT/$name-base.tsv" --label "Linux, $size at $scale %" --out "$OUT/$name.tsv" || rc=1
    kill "$wm" "$x" 2> /dev/null; wait "$wm" "$x" 2> /dev/null
done
exit $rc
