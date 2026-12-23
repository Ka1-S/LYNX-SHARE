#!/usr/bin/env bash
# LYNX's own test plugins (tools/testplugin) for the plugin hosting gate (round 190xq, audit 0.1.35 L-hostingGate).
#
#   scripts/ci-test-plugins.sh windows <out folder>   (zig cc / c++ for x86_64-windows-gnu, and x86 for the 32-bit VST2)
#   scripts/ci-test-plugins.sh linux <out folder>     (cc / c++ of the system)
#
# env: ZIG (windows: the zig binary), VST3_SDK (JUCE's modules/juce_audio_processors/format_types/VST3_SDK)
# Writes, in <out folder>:
#   LYNX Test Crash.clap, LYNX Test Ext.clap                         (lynx_test_crash.c, lynx_test_ext.c)
#   LYNX Test Slow.clap (round 191p: slow to load, save and play a block, for --slowhost191ptest)
#   LYNX Test Crash.vst3, LYNX Test Sidechain.vst3, LYNX Test Synth.vst3, LYNX Test Param.vst3  (bundles)
#   LYNX Test Heavy.vst3 (round 191k-2: 512 samples of latency and real work per frame, for --pdcreplantest191k)
#   windows only: LYNX Test Synth.dll (VST2, 64-bit), LYNX Test Synth 32.dll (VST2, 32-bit: through LYNX-bridge32.exe)
set -euo pipefail
target="$1"; out="$2"
here="$(cd "$(dirname "$0")/.." && pwd)"
tp="$here/tools/testplugin"; clap="$here/third_party/clap/include"
: "${VST3_SDK:?VST3_SDK must name the VST3_SDK folder of JUCE}"
mkdir -p "$out"
case "$target" in
    windows)
        : "${ZIG:?ZIG must name the zig binary}"
        cc=("$ZIG" cc -shared -O2 -target x86_64-windows-gnu)
        cxx=("$ZIG" c++ -shared -O2 -std=c++17 -target x86_64-windows-gnu)
        # (the SDK's funknown.cpp makes GUIDs with CoCreateGuid: ole32; the editors draw with user32 / gdi32)
        arch=x86_64-win; ext=vst3; libs=(-lole32 -luser32 -lgdi32); clibs=(-luser32 -lgdi32) ;;
    linux)
        cc=(cc -shared -fPIC -O2); cxx=(c++ -shared -fPIC -O2 -std=c++17)
        arch=x86_64-linux; ext=so; libs=(); clibs=() ;;
    *) echo "usage: $0 windows|linux <out folder>" >&2; exit 2 ;;
esac
"${cc[@]}" -I"$clap" "$tp/lynx_test_crash.c" "${clibs[@]}" -o "$out/LYNX Test Crash.clap"
"${cc[@]}" -I"$clap" "$tp/lynx_test_ext.c" "${clibs[@]}" -o "$out/LYNX Test Ext.clap"
"${cc[@]}" -I"$clap" "$tp/lynx_test_slow.c" -o "$out/LYNX Test Slow.clap"
for p in crash sidechain synth param heavy; do
    name="LYNX Test ${p^}"
    bundle="$out/$name.vst3/Contents/$arch"
    mkdir -p "$bundle"
    "${cxx[@]}" -I"$VST3_SDK" "$tp/lynx_test_${p}_vst3.cpp" "$VST3_SDK/pluginterfaces/base/funknown.cpp" "${libs[@]}" -o "$bundle/$name.$ext"
done
if [[ "$target" == windows ]]; then
    "$ZIG" cc -shared -O2 -target x86_64-windows-gnu "$tp/lynx_test_vst2.c" -luser32 -o "$out/LYNX Test Synth.dll"
    "$ZIG" cc -shared -O2 -target x86-windows-gnu "$tp/lynx_test_vst2.c" -luser32 -o "$out/LYNX Test Synth 32.dll"
    # round 191d (NOTES-SWEEP C12): "Synth1like" (8 programs + Synth1's 32-bit heap pointer habit, issue #450) for the
    # hosting gate's program-change cases (programs between blocks, programs changed while the audio thread plays)
    "$ZIG" cc -shared -O2 -target x86_64-windows-gnu -DLYNX_TEST_VST2_SYNTH1LIKE "$tp/lynx_test_vst2.c" -luser32 -o "$out/LYNX Test Synth1like.dll"
fi
find "$out" \( -name '*.pdb' -o -name '*.lib' \) -delete
find "$out" -type f | sort
