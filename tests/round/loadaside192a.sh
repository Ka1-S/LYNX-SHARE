#!/usr/bin/env bash
# Round 192a2: a plugin loads in its own process while LYNX goes on (tools/ci-round-linux.sh tests/round/loadaside192a.sh)
set -uo pipefail
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
export VST3_SDK="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
bash scripts/ci-test-plugins.sh linux "$TMPDIR/plugins" > /dev/null || exit 2
LYNX_PROFILE_DIR="$TMPDIR/profile" LYNX_SANDBOX_LOG="$OUT/sandbox.log" timeout 900 "$APP" --loadaside192atest "$OUT/loadaside.txt" "$TMPDIR/plugins/LYNX Test Slow.clap" "${CASES:-}" > "$OUT/loadaside.log" 2>&1
rc=$?; echo "exit $rc"; cat "$OUT/loadaside.txt"
for i in $(seq 0 15); do left="$(pgrep -fc -- lynx-plugin-host)"; [ "$left" = 0 ] && break; sleep 1; done # (they end by themselves once LYNX is gone)
echo "processes left: $left after $i s"; pgrep -fa -- lynx-plugin-host | cut -c1-200
# the build before it, when one was asked (LYNX_CI_BASE): what was repaired since has to fail there
if [ -n "${BASE_APP:-}" ]; then
    LYNX_PROFILE_DIR="$TMPDIR/profile-base" timeout 600 "$BASE_APP" --loadaside192atest "$OUT/base.txt" "$TMPDIR/plugins/LYNX Test Slow.clap" add,history,realtime,shared > "$OUT/base.log" 2>&1
    echo "base: exit $?"; cat "$OUT/base.txt"
fi
# what the user sees meanwhile, to be looked at: the channel rack, the mixer's slots, the window (PNG files)
mkdir -p "$OUT/pictures"
LYNX_PROFILE_DIR="$TMPDIR/profile-pictures" timeout 300 "$APP" --loadaside192atest "$OUT/pictures/pictures.txt" "$TMPDIR/plugins/LYNX Test Slow.clap" pictures > "$OUT/pictures.log" 2>&1
shown=$?; echo "pictures: exit $shown"; cat "$OUT/pictures/pictures.txt"
# ... and LYNX's own window on the screen
command -v import > /dev/null || sudo apt-get install -y -q imagemagick > /dev/null 2>&1 || exit 2
LYNX_SCREEN_SHOT="import -window root {file}" LYNX_PROFILE_DIR="$TMPDIR/profile-screen" timeout 300 "$APP" --loadaside192atest "$OUT/pictures/screen.txt" "$TMPDIR/plugins/LYNX Test Slow.clap" screen > "$OUT/screen.log" 2>&1
screen=$?; echo "screen: exit $screen"; cat "$OUT/pictures/screen.txt"
[ $rc = 0 ] && [ $shown = 0 ] && [ $screen = 0 ] && grep -q '^ok .*screen wide: the hint' "$OUT/pictures/screen.txt" && grep -q '^result=OK' "$OUT/loadaside.txt" && [ "$left" = 0 ] && [ "$i" -le 8 ]
