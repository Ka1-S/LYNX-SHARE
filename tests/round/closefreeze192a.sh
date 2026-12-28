#!/usr/bin/env bash
# Round 192a, issue #556: no way of closing a plugin's window freezes LYNX, and where one hangs all the same the unsaved project
# is kept (ci-round-linux.sh tests/round/closefreeze192a.sh; src/CloseFreeze192aCheck.inc). One process per case. With a base
# (LYNX_CI_BASE: a commit with the check and without the repair) that one must freeze: the check can tell.
set -uo pipefail
. "$(dirname "$0")/sides192a.sh"; sides192a base
curl -fsSL -o "$TMPDIR/juce.tar.gz" https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.4.tar.gz
echo "0effe9823a6fd8a4f98e5c08be7d308350e417b2d15dcf34011e778fefbbf005  $TMPDIR/juce.tar.gz" | sha256sum -c - || exit 2
mkdir -p "$TMPDIR/juce" && tar -C "$TMPDIR/juce" --strip-components 1 -xzf "$TMPDIR/juce.tar.gz"
V="$TMPDIR/juce/modules/juce_audio_processors/format_types/VST3_SDK"
P="$TMPDIR/plugins/LYNX Test ARA.vst3"; mkdir -p "$P/Contents/x86_64-linux"
c++ -shared -fPIC -O2 -std=c++17 -I"$V" -Ithird_party/ara tools/testplugin/lynx_test_ara_vst3.cpp \
    third_party/ara/ARA_Library/Dispatch/ARAPlugInDispatch.cpp "$V/pluginterfaces/base/funknown.cpp" -lpthread -o "$P/Contents/x86_64-linux/LYNX Test ARA.so" || exit 2
bad=0
one() { # <head | base> <app> <case> <mode>: its report on the screen, 0 when it says OK
    LYNX_TEST_MODE=1 LYNX_TEST_ARA_MODE="$4" LYNX_PROFILE_DIR="$TMPDIR/profile-$1-$3" timeout -s KILL 90 \
        "$2" --closefreeze192atest "$OUT/$1-$3.txt" "$P" "$3" > "$OUT/$1-$3.log" 2>&1
    local rc=$?; echo "== $1 $3 ($4): exit $rc"; cat "$OUT/$1-$3.txt"
    [ $rc = 0 ] && grep -q "^closefreeze192a $3=OK" "$OUT/$1-$3.txt"
}
while read -r name mode; do one head "$APP" "$name" "$mode" || bad=1; done <<'CASES'
button close
slot close
project close
quit close
size-refused close
asks-close close
asks-remove close
flood close
after-fault close
normal close
onsize close-onsize
served close-served
saved close-served
slow close-slow
cost close
CASES
if [ -n "${BASE_APP:-}" ] && one base "$BASE_APP" button close; then # (a base with the repair of the freeze: only what came after it)
    one base "$BASE_APP" after-fault close; grep -q "^FAIL the close hangs only where it must" "$OUT/base-after-fault.txt" || { echo "WRONG: the base did not freeze after a fault"; bad=1; }
elif [ -n "${BASE_APP:-}" ]; then
    for name in button slot project quit; do # (it never comes back from the close)
        one base "$BASE_APP" $name close; grep -q "^FAIL the close hangs only where it must" "$OUT/base-$name.txt" || { echo "WRONG: the base did not freeze ($name)"; bad=1; }
    done
    one base "$BASE_APP" served close-served; grep -q "^FAIL the unsaved project is there after it" "$OUT/base-served.txt" || { echo "WRONG: the base kept the project"; bad=1; }
fi
exit $bad
