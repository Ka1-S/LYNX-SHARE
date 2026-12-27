#!/usr/bin/env bash
# Round 192a (#567): no plug-in's window grows without end, whatever its view asks for, in the real LYNX by mouse and keys (for
# tools/ci-round-linux.sh; the rows: tests/round/viewcap192a.py). Builds: 0.1.35.1 as published, LYNX_CI_BASE, this tree.
set -uo pipefail
{ sudo apt-get update -q; sudo apt-get install -y -q wmctrl python3-pil lv2-dev; } > /dev/null 2>&1
command -v wmctrl > /dev/null || { echo "no wmctrl"; exit 2; }
work="$TMPDIR/viewcap"; views="$work/seed"; mkdir -p "$work/rel" "$views/.lv2/lynx_test_view.lv2" "$views/.clap" "$views/.vst" "$views/.vst3/LYNX Test Crash.vst3/Contents/x86_64-linux"
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
sdk="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
v=(-shared -fPIC -O2 -DLYNX_TEST_VIEW); t=tools/testplugin
cp "$t/lynx_test_lv2ui.lv2/manifest.ttl" "$views/.lv2/lynx_test_view.lv2/" \
    && cc "${v[@]}" -I/usr/include "$t/lynx_test_lv2ui.c" -o "$views/.lv2/lynx_test_view.lv2/lynx_test_lv2ui.so" -ldl \
    && cc "${v[@]}" -Ithird_party/clap/include "$t/lynx_test_child.c" -o "$views/.clap/LYNX Test Child.clap" -ldl \
    && cc "${v[@]}" "$t/lynx_test_sc_vst2.c" -o "$views/.vst/LYNX Test SC.so" -ldl \
    && c++ "${v[@]}" -std=c++17 -I"$sdk" "$t/lynx_test_crash_vst3.cpp" "$sdk/pluginterfaces/base/funknown.cpp" -o "$views/.vst3/LYNX Test Crash.vst3/Contents/x86_64-linux/LYNX Test Crash.so" -ldl \
    || { echo "the test plug-ins do not build"; exit 2; }
curl -fsSL -o "$work/rel.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz || { echo "no 0.1.35.1 to compare with"; exit 2; }
tar -C "$work/rel" -xzf "$work/rel.tar.gz"
REL_APP="$(find "$work/rel" -name LYNX -type f -perm -u+x | head -n 1)"; export REL_APP
WORK="$work" python3 tests/round/viewcap192a.py
