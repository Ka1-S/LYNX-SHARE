#!/usr/bin/env bash
# Round 192a: pictures (tools/ci-round-linux.sh tests/round/shots192a.sh): the Plugin manager's "Separate process" column with
#   its hints and menu, the notice of a plugin that came back by itself, and the Processing menu of a remembered plugin's channel or slot.
#   English and pt-BR, 100 and 150 %, in $OUT/<language>-<scale>
set -uo pipefail
bad=0
for lang in en pt-BR; do
    for scale in 1 1.5; do
        dir="$OUT/$lang-$scale"; mkdir -p "$dir"
        export LYNX_SHOT_SCALE="$scale" LYNX_PROFILE_DIR="$TMPDIR/profile-$lang-$scale"
        # (Dexed is a plugin of the sample list, remembered in this profile)
        mkdir -p "$LYNX_PROFILE_DIR/LYNX"; printf 'Dexed\n' > "$LYNX_PROFILE_DIR/LYNX/crashed-plugins.txt"
        timeout 300 "$APP" --stabilityshot "$dir" --lang "$lang" > "$dir/log.txt" 2>&1 || bad=1
        for f in plugin-manager plugin-manager-menu plugin-manager-hint-dexed plugin-manager-hint-vital plugin-manager-hint-tdr-nova notice-brought-back processing-menu; do
            ls "$dir/$f"*.png > /dev/null 2>&1 || { echo "FAIL no picture $lang $scale $f"; bad=1; }
        done
    done
done
# (the manager's columns in the other languages)
for lang in de es fr id it ja ko nl pl ru tr zh-Hans zh-Hant; do
    dir="$OUT/$lang-1"; mkdir -p "$dir"
    LYNX_SHOT_SCALE=1 LYNX_PROFILE_DIR="$TMPDIR/profile-$lang-1" timeout 300 "$APP" --stabilityshot "$dir" --lang "$lang" > "$dir/log.txt" 2>&1 || bad=1
done
exit $bad
