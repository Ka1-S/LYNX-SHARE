#!/usr/bin/env bash
# Round 193b (from 193d's view-sizes-200 red, Tests run 52355546077): scripts/lv2-window-gate.sh's view sizes at 200 % alone, 20
# times. A row red for its window's sizes names the window that changed most often and each size it had (ms since the step began):
# the editor and the frame sizing each other, or not.
set -u
juce="$TMPDIR/juce"; mkdir -p "$juce"
curl -fsSL -o "$TMPDIR/juce.tar.gz" "https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz" || exit 2
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c > /dev/null || { echo "another JUCE than 8.0.4"; exit 2; }
tar -xzf "$TMPDIR/juce.tar.gz" -C "$juce" --strip-components 1
command -v openbox > /dev/null || { sudo apt-get update -qq > /dev/null 2>&1; sudo apt-get install -y -qq openbox xvfb > /dev/null 2>&1; }
export VST3_SDK="$juce/modules/juce_audio_processors/format_types/VST3_SDK"
lv2="$(find "$juce/modules" -path '*LV2_SDK/lv2/lv2/core/lv2.h' | head -n 1)"; export LV2_INCLUDE="${lv2%/lv2/core/lv2.h}"
red=0
for k in $(seq 1 "${TIMES:-20}"); do
    SIZES_SCALES=200 ONLY=sizes KINDS=0 bash scripts/lv2-window-gate.sh "$APP" "$OUT/r$k" $((150 + k)) > "$OUT/r$k.txt" 2>&1
    grep -h '^FAIL' "$OUT/r$k/view-sizes-200.txt" 2> /dev/null | sed "s/^/round $k: /"
    grep -q '^FAIL' "$OUT/r$k/view-sizes-200.txt" 2> /dev/null && red=$((red + 1))
    grep -q '^result=' "$OUT/r$k/view-sizes-200.txt" 2> /dev/null || echo "round $k: no report ($(tail -n 2 "$OUT/r$k.txt" | tr '\n' ' '))"
done
# (the most sizes of one window per row, over all rounds)
cat "$OUT"/r*/view-sizes-200.txt 2> /dev/null | grep -oE '^(ok|FAIL) +[^:]+: .*at most [0-9]+' | sed -E 's/: view .*at most / /' | sort | uniq -c | sort -k2 | tee "$OUT/most.txt"
echo "red rounds: $red of ${TIMES:-20}"; exit $((red > 0))
