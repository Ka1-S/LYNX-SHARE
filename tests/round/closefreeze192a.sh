#!/usr/bin/env bash
# Round 192a, issue #556: no way of closing a plugin's window freezes LYNX, and where one hangs all the same the unsaved project
# is kept (ci-round-linux.sh tests/round/closefreeze192a.sh; src/CloseFreeze192aCheck.inc). One process per case.
set -uo pipefail
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
V="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
P="$TMPDIR/plugins/LYNX Test ARA.vst3"; mkdir -p "$P/Contents/x86_64-linux"
c++ -shared -fPIC -O2 -std=c++17 -I"$V" -Ithird_party/ara tools/testplugin/lynx_test_ara_vst3.cpp \
    third_party/ara/ARA_Library/Dispatch/ARAPlugInDispatch.cpp "$V/pluginterfaces/base/funknown.cpp" -lpthread -o "$P/Contents/x86_64-linux/LYNX Test ARA.so" || exit 2
bad=0
while read -r name mode; do
    LYNX_TEST_MODE=1 LYNX_TEST_ARA_MODE="$mode" LYNX_PROFILE_DIR="$TMPDIR/profile-$name" timeout -s KILL 90 \
        "$APP" --closefreeze192atest "$OUT/$name.txt" "$P" "$name" > "$OUT/$name.log" 2>&1
    rc=$?; echo "== $name ($mode): exit $rc"; cat "$OUT/$name.txt"
    { [ $rc = 0 ] && grep -q "^closefreeze192a $name=OK" "$OUT/$name.txt"; } || bad=1
done <<'CASES'
button close
slot close
project close
quit close
size-refused close
asks-close close
asks-remove close
flood close
normal close
onsize close-onsize
served close-served
saved close-served
slow close-slow
cost close
CASES
exit $bad
