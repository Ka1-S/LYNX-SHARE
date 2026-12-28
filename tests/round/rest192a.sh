#!/usr/bin/env bash
# Round 192a: the hosting checks no other GitHub job runs on Linux (tools/ci-round-linux.sh tests/round/rest192a.sh):
# --hostlifecycle on LYNX's own test plugins, --round191otest alone, --exportlivetest and --exportparitytest.
set -uo pipefail
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
export VST3_SDK="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
bash scripts/ci-test-plugins.sh linux "$TMPDIR/plugins" > /dev/null || exit 2
bad=0
for p in "LYNX Test Slow.clap" "LYNX Test Ext.clap" "LYNX Test Synth.vst3" "LYNX Test Param.vst3" "LYNX Test Sidechain.vst3" "LYNX Test Heavy.vst3"; do
    j="$OUT/lifecycle-${p// /-}.json"
    LYNX_PROFILE_DIR="$TMPDIR/profile-${p// /-}" LYNX_TEST_MODE=1 timeout 300 "$APP" --hostlifecycle "$TMPDIR/plugins/$p" "$j" > "$OUT/${p// /-}.log" 2>&1
    echo "== lifecycle $p"; cat "$j"; echo
    python3 scripts/lifecycle_verdict.py "$j" || bad=1
done
LYNX_PROFILE_DIR="$TMPDIR/profile-o" timeout 900 "$APP" --round191otest "$OUT/round191o.txt" > "$OUT/round191o.log" 2>&1
tail -n 1 "$OUT/round191o.txt"; grep -q '^round191o=OK' "$OUT/round191o.txt" || bad=1
LYNX_TEST_SYNTH_SEED=1 LYNX_PROFILE_DIR="$TMPDIR/profile-live" timeout 900 "$APP" --exportlivetest "$OUT/live.txt" --plugin "$TMPDIR/plugins/LYNX Test Synth.vst3" > "$OUT/live.log" 2>&1
tail -n 2 "$OUT/live.txt"; grep -q '^result=OK' "$OUT/live.txt" || bad=1
LYNX_PROFILE_DIR="$TMPDIR/profile-parity" timeout 1200 "$APP" --exportparitytest "$OUT/parity.txt" > "$OUT/parity.log" 2>&1
tail -n 2 "$OUT/parity.txt"; grep -q '^result=OK' "$OUT/parity.txt" || bad=1
exit $bad
