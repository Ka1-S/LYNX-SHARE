#!/usr/bin/env bash
# LV2 plugin windows, looked at on the screen (round 192a, issue #567: since 0.1.35 every LV2 plugin's window opened black on
# Linux, and no check noticed, because they all asked whether the window was open):
#
#   scripts/lv2-window-gate.sh <LYNX binary> <output folder> [display number, default 115]
#
# Builds LYNX's own LV2 test plugin (tools/testplugin/lynx_test_lv2ui.c, a view in one colour) and runs LYNX --lv2windowtest
# three times, with plugin windows of their own at 100 and 150 % UI scale and with docked ones: the pixels of that colour on
# the X screen decide, and that the windows come to rest. All with openbox:
# without a window manager nothing raises a window that is shown again, and a separate process's editor, hidden and opened a
# second time, lies complete behind LYNX's own window for the plugin.
# Then LYNX --viewsizetest at 100, 150 and 200 %: the same view as VST3, CLAP, VST2 and LV2 (tools/testplugin/lynx_test_view.h),
# in LYNX and in a separate process, sized by the plugin and by the window: all of it on the screen, and the windows at rest.
# Once more with views of one size, and with a VST3 view that has a least size and a fixed ratio, or is never content (KINDS=0 leaves these out),
# and LYNX's own resizable windows (detached Mixer and Piano roll, a tool window), which keep their least sizes.
# env: ONLY=windows | sizes (one half of it), VST3_SDK=<JUCE's folder of that name>, LV2_INCLUDE=<folder with lv2/core/lv2.h>
#      (default for both: the JUCE that build/ was configured with, else one under build/; for LV2 then the system's),
#      XVFB, OPENBOX, TMO (s, 400)
set -u
app="$(realpath "$1")"; out="$(mkdir -p "$2" && realpath "$2")"; dn="${3:-115}"
root="$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)"
xvfb="${XVFB:-$(command -v Xvfb)}"; openbox="${OPENBOX:-$(command -v openbox)}"
[ -x "$app" ] && [ -n "$xvfb" ] && [ -n "$openbox" ] || { echo "lv2-window-gate: needs the LYNX binary, Xvfb and openbox" >&2; exit 2; }
grep -qaF -- '--lv2windowtest' "$app" || { echo "lv2-window-gate: this LYNX has no --lv2windowtest" >&2; exit 2; } # (it would start as usual)
# (GitHub's jobs keep JUCE outside build/: -DFETCHCONTENT_SOURCE_DIR_JUCE)
juce="$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_JUCE:[A-Z]*=//p' "$root/build/CMakeCache.txt" 2> /dev/null | head -n 1)"
formats="${juce:-$root/build}"; [ -d "$formats" ] || formats="$root/build"
include="${LV2_INCLUDE:-}"
if [ -z "$include" ]; then
    header="$(find "$formats" -path '*LV2_SDK/lv2/lv2/core/lv2.h' 2> /dev/null | head -n 1)"
    include="${header%/lv2/core/lv2.h}"
fi
plugin="$out/lv2/lynx_test_lv2ui.lv2"; mkdir -p "$plugin"
export LV2_PATH="$out/lv2" # (a separate process looks an LV2 plugin up in the known folders)
cp "$root/tools/testplugin/lynx_test_lv2ui.lv2/manifest.ttl" "$plugin/" || exit 2
"${CC:-cc}" -shared -fPIC -O2 ${include:+-I"$include"} "$root/tools/testplugin/lynx_test_lv2ui.c" -o "$plugin/lynx_test_lv2ui.so" -ldl || { echo "lv2-window-gate: the test plugin does not build" >&2; exit 2; }
views="$out/views"; mkdir -p "$views/lv2/lynx_test_view.lv2" "$views/LYNX Test Crash.vst3/Contents/x86_64-linux"
sdk="${VST3_SDK:-$(find "$formats" -type d -name VST3_SDK 2> /dev/null | head -n 1)}"
if [ "${ONLY:-sizes}" = sizes ]; then
    v=(-shared -fPIC -O2 -DLYNX_TEST_VIEW); t="$root/tools/testplugin"
    cp "$t/lynx_test_lv2ui.lv2/manifest.ttl" "$views/lv2/lynx_test_view.lv2/" \
        && "${CC:-cc}" "${v[@]}" ${include:+-I"$include"} "$t/lynx_test_lv2ui.c" -o "$views/lv2/lynx_test_view.lv2/lynx_test_lv2ui.so" -ldl \
        && "${CC:-cc}" "${v[@]}" -I"$root/third_party/clap/include" "$t/lynx_test_child.c" -o "$views/LYNX Test Child.clap" -ldl \
        && "${CC:-cc}" "${v[@]}" "$t/lynx_test_sc_vst2.c" -o "$views/LYNX Test SC.so" -ldl \
        && "${CXX:-c++}" "${v[@]}" -std=c++17 -I"$sdk" "$t/lynx_test_crash_vst3.cpp" "$sdk/pluginterfaces/base/funknown.cpp" -o "$views/LYNX Test Crash.vst3/Contents/x86_64-linux/LYNX Test Crash.so" -ldl \
        || { echo "lv2-window-gate: the test plugins with a view do not build" >&2; exit 2; }
fi

pids=()
stop_x() { for p in "${pids[@]}"; do kill "$p" 2> /dev/null; done; for p in "${pids[@]}"; do wait "$p" 2> /dev/null; done; pids=(); }
trap stop_x EXIT
rc=0
run() { # <name> <display number> <LYNX_DOCKED_PLUGINS> <UI scale> <LYNX's arguments>
    local name="$1" d="$2" docked="$3" scale="$4" home; shift 4
    [ -e "/tmp/.X11-unix/X$d" ] || [ -e "/tmp/.X$d-lock" ] && { echo "lv2-window-gate: display :$d is taken" >&2; exit 2; }
    home="$(mktemp -d "$out/$name-home.XXXXXX")"; mkdir -p "$home/cfg" "$home/prof"
    "$xvfb" ":$d" -nolisten tcp -screen 0 1600x1000x24 > "$out/$name-xvfb.log" 2>&1 & pids+=($!)
    for _ in $(seq 50); do [ -e "/tmp/.X11-unix/X$d" ] && break; sleep 0.2; done
    DISPLAY=":$d" "$openbox" --sm-disable > "$out/$name-openbox.log" 2>&1 & pids+=($!); sleep 2
    env -u WAYLAND_DISPLAY DISPLAY=":$d" HOME="$home" XDG_CONFIG_HOME="$home/cfg" LYNX_PROFILE_DIR="$home/prof" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_DOCKED_PLUGINS="$docked" LYNX_UI_SCALE="$scale" \
        timeout -k 10 "${TMO:-400}" "$app" "$@" > "$out/$name.log" 2>&1
    local ended=$?; [ $ended = 0 ] || rc=1 # (a crash after a complete report too)
    echo "== $name: exit $ended"; cat "$out/$name.txt" 2> /dev/null || tail -n 20 "$out/$name.log"
    grep -q '^result=OK' "$out/$name.txt" 2> /dev/null && grep -q "^scale=$scale" "$out/$name.txt" || rc=1
    stop_x
}
windows() { run "$1" "$2" "$3" "$4" --lv2windowtest "$plugin" "$out/$1.txt" "$out/$1-pictures"; grep -q "^docking=$3" "$out/$1.txt" 2> /dev/null || rc=1; }
sizes() { LV2_PATH="$views/lv2" run "$1" "$2" 0 "$3" --viewsizetest "$out/$1.txt" "$views/LYNX Test Crash.vst3" "$views/LYNX Test Child.clap" "$views/LYNX Test SC.so" "$views/lv2/lynx_test_view.lv2"; }
if [ "${ONLY:-windows}" = windows ]; then
    windows lv2-windows "$dn" 0 100
    windows lv2-windows-docked $((dn + 1)) 1 100
    windows lv2-windows-150 $((dn + 2)) 0 150
fi
if [ "${ONLY:-sizes}" = sizes ]; then
    for scale in 100 150 200; do sizes "view-sizes-$scale" $((dn + 3)) "$scale"; done
    if [ "${KINDS:-1}" = 1 ]; then
        fixed="$views/fixed/lynx_test_view.lv2"; mkdir -p "$fixed"; cp "$views/lv2/lynx_test_view.lv2/"* "$fixed/"
        sed -i 's/lv2:optionalFeature ui:parent/lv2:optionalFeature ui:parent , ui:noUserResize/' "$fixed/manifest.ttl"
        LYNX_TEST_VIEW_KIND=fixed LV2_PATH="$views/fixed" run view-sizes-fixed $((dn + 3)) 0 100 --viewsizetest "$out/view-sizes-fixed.txt" \
            "$views/LYNX Test Crash.vst3" "$views/LYNX Test Child.clap" "$views/LYNX Test SC.so" "$fixed"
        for kind in limited restless; do
            for scale in 100 150; do
                LYNX_TEST_VIEW_KIND=$kind run "view-sizes-$kind-$scale" $((dn + 3)) 0 "$scale" --viewsizetest "$out/view-sizes-$kind-$scale.txt" "$views/LYNX Test Crash.vst3"
            done
        done
        LYNX_TEST_VIEW_KIND=windows run own-windows $((dn + 3)) 0 100 --viewsizetest "$out/own-windows.txt" none
    fi
fi
[ "$rc" = 0 ] && echo "lv2-window-gate: OK" || echo "lv2-window-gate: FAILED"
exit "$rc"
