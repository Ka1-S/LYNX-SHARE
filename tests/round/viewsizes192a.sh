#!/usr/bin/env bash
# Round 192a, issue #567, for tools/ci-round-linux.sh: the size of a plugin's own view in every format and at every scale, with
# the base beside it when LYNX_CI_BASE names one (viewsizesab192a.sh: with JUCE fixes 661 and 662 switched off).
set -uo pipefail
sudo apt-get install -y -q lv2-dev > /dev/null || exit 2
export LV2_INCLUDE=/usr/include ONLY=sizes TMO=400 VST3_SDK="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
scripts/lv2-window-gate.sh "$APP" "$OUT/head"; rc=$?
[[ -z "${BASE_APP:-}" ]] || scripts/lv2-window-gate.sh "$BASE_APP" "$OUT/base" 85 || true
exit "$rc"
