# Round 192a: sourced by viewcap192a.sh and closeslow192a.sh: LYNX's test plug-ins with a window in the four formats, and 0.1.35.1 as
# published; sets work and REL_APP
{ sudo apt-get update -q; sudo apt-get install -y -q python3-pil lv2-dev gdb dmsetup; } > /dev/null 2>&1
work="$TMPDIR/testviews"; views="$work/seed"; mkdir -p "$work/rel" "$views/.lv2/lynx_test_view.lv2" "$views/.clap" "$views/.vst" "$views/.vst3/LYNX Test Crash.vst3/Contents/x86_64-linux"
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
sdk="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
cc -shared -fPIC -O2 tests/round/slowfsync192a.c -o "$work/slowfsync.so" -ldl || exit 2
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
