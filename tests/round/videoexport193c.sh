#!/usr/bin/env bash
# Round 193c (issue #579): the project's video with the mix as its sound. The app's check with ffmpeg on the machine (flash
# against click in the finished files), with and without LYNX_TEST_MODE, and the Export window in every language.
set -uo pipefail
rc=0
command -v ffmpeg > /dev/null || sudo apt-get install -y -qq ffmpeg > "$OUT/apt.log" 2>&1
ffmpeg -version | head -n 1
for mode in without with; do
    [[ $mode == with ]] && export LYNX_TEST_MODE=1 || unset LYNX_TEST_MODE
    timeout 900 "$APP" --round193cvtest "$OUT/video-$mode.txt" "$OUT/video-$mode" > "$OUT/video-$mode.log" 2>&1
    sed -i 's/\r$//' "$OUT/video-$mode.txt"
    sed "s/^/$mode LYNX_TEST_MODE: /" "$OUT/video-$mode.txt"
    grep -q '^round193cv=OK$' "$OUT/video-$mode.txt" || rc=1
    grep -q '^note C was left out' "$OUT/video-$mode.txt" && rc=1 # (this machine has ffmpeg)
done
mkdir -p "$OUT/pictures"
for lang in en pt-BR es fr de it ru pl tr ja ko zh-Hans zh-Hant id nl; do
    timeout 300 "$APP" --round193cvtest "$OUT/$lang.txt" "$OUT/tmp-$lang" --lang $lang > /dev/null 2>&1
    tail -n 1 "$OUT/$lang.txt" | tr -d '\r' | sed "s/^/$lang /"
    grep -q '^round193cv=OK' "$OUT/$lang.txt" || rc=1
    for size in 100 150; do mv "$OUT/tmp-$lang/window$size-export-video.png" "$OUT/pictures/$lang-$size.png" || rc=1; done
done
exit $rc
