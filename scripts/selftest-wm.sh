#!/usr/bin/env bash
# The second Linux self-test leg (round 190xd, audit W6 gap 6: every CI self-test ran on a bare Xvfb at 100 % with one
# screen and no window manager, while the field crashes came from window stacking, modal state and scaled screens):
#
#   scripts/selftest-wm.sh <LYNX binary> <output folder> [display number, default 97]
#
#   1. one 2560x1440 screen, openbox as the window manager, the interface at 200 % (xsettingsd's Gdk/WindowScalingFactor 2
#      when xsettingsd is installed, the way GNOME's 200 % reaches JUCE; LYNX_UI_SCALE=200 otherwise), GDK_SCALE=2 for
#      plugin UIs: the whole --selftest (it cycles the layouts: Pattern, Clip-launch, Simple, in every order);
#   2. the same screen with the interface at 125, 150 and 200 % from LYNX's own UI scale option (LYNX_UI_SCALE, no xsettingsd;
#      round 192b: only a computer without xsettingsd ran this before, so CI never did): the checks that send the mouse
#      through a window or read screen places (--issues191ctest, --round191mtest, --round190znBtest, --round192btest);
#   3. two screens side by side (1920x1080 + 1280x1024, Xinerama) with openbox at 100 %: --stab190xdtest (window order
#      under a modal component, the layout cycle and the quit after Clip-launch, a plugin window's attach) and the menu
#      sweep (--menuwindows190sktest: every File-menu window opens and closes).
#
# Runs the way CI runs the self-test: no LYNX_TEST_MODE, not offline, a fresh settings folder. Exit 0 only when every part says OK.
# env: XVFB=<Xvfb binary> OPENBOX=<openbox binary> (default: from PATH), APP_LD_LIBRARY_PATH (LYNX's libraries), TMO (s, 2400)
set -u
app="$(realpath "$1")"; out="$(mkdir -p "$2" && realpath "$2")"; dn="${3:-97}"
xvfb="${XVFB:-$(command -v Xvfb)}"; openbox="${OPENBOX:-$(command -v openbox)}"; tmo="${TMO:-2400}"
[ -x "$app" ] && [ -n "$xvfb" ] || { echo "selftest-wm: needs the LYNX binary and Xvfb" >&2; exit 2; }
[ -e "/tmp/.X11-unix/X$dn" ] || [ -e "/tmp/.X$dn-lock" ] && { echo "selftest-wm: display :$dn is taken" >&2; exit 2; }
pids=()
stop_x() { for p in "${pids[@]}"; do kill "$p" 2> /dev/null; done; for p in "${pids[@]}"; do wait "$p" 2> /dev/null; done; pids=(); sleep 1; }
trap stop_x EXIT
start_x() { # <log name> <Xvfb arguments...>
    local name="$1"; shift
    "$xvfb" ":$dn" -nolisten tcp "$@" > "$out/xvfb-$name.log" 2>&1 & pids+=($!)
    for _ in $(seq 50); do [ -e "/tmp/.X11-unix/X$dn" ] && break; sleep 0.2; done
    if [ -n "$openbox" ]; then DISPLAY=":$dn" "$openbox" --sm-disable > "$out/openbox-$name.log" 2>&1 & pids+=($!); sleep 2; fi
}
fresh() { # a fresh settings folder per part (a new one each run: nothing is deleted)
    local h; h="$(mktemp -d "$out/$1-home.XXXXXX")"; mkdir -p "$h/cfg" "$h/prof"
    echo "HOME=$h XDG_CONFIG_HOME=$h/cfg LYNX_PROFILE_DIR=$h/prof"
}
run() { # <part> <timeout> <LYNX arguments...>
    local part="$1" t="$2"; shift 2
    local home watch=""; home="$(fresh "$part")"
    # (round 192a: a part that runs into its time limit leaves its threads' stacks; the long one only, 150 s before that limit)
    [ "$t" -gt 600 ] && { "$(dirname "$0")/hung-stacks.sh" $((t - 150)) "$app" "$(sed 's/^HOME=//; s/ XDG_CONFIG_HOME=.*//' <<< "$home")" "$out/$part-stacks.txt" & watch=$!; }
    env -u LYNX_TEST_MODE -u LYNX_OFFLINE -u LYNX_NO_FL -u WAYLAND_DISPLAY DISPLAY=":$dn" $home LD_LIBRARY_PATH="${APP_LD_LIBRARY_PATH:-${LD_LIBRARY_PATH:-}}" \
        $extra timeout -k 10 "$t" "$app" "$@" > "$out/$part.out" 2>&1
    local rc=$?; echo "$part: exit $rc"
    [ -n "$watch" ] && { kill "$watch" 2> /dev/null; wait "$watch" 2> /dev/null; }
    "$(dirname "$0")/ended.sh" "$rc" "$part" || ok=0
}
ok=1

# 1. 200 %, one screen, openbox
start_x scale2 -screen 0 2560x1440x24 -dpi 192
extra="GDK_SCALE=2 GDK_DPI_SCALE=0.5"
if command -v xsettingsd > /dev/null; then
    printf 'Gdk/WindowScalingFactor 2\nXft/DPI 196608\n' > "$out/xsettingsd.conf"
    DISPLAY=":$dn" xsettingsd -c "$out/xsettingsd.conf" > "$out/xsettingsd.log" 2>&1 & pids+=($!); sleep 1
else
    extra="$extra LYNX_UI_SCALE=200"
fi
run selftest-200 "$tmo" --selftest "$out/selftest-200.txt" "$out/selftest-200-demo.lynx"
grep -q '^result=OK' "$out/selftest-200.txt" 2> /dev/null || { ok=0; grep -aE '=(ERROR|FAIL)' "$out/selftest-200.txt" 2> /dev/null | cut -c1-600 | head -20; }
grep -a '^basepictures192b: ' "$out/selftest-200.txt" 2> /dev/null || true # (round 192b: the instrument pages' base pictures, their counts)
stop_x

# 2. LYNX's own UI scale (a component's screen points are not the window system's there), one screen, openbox
start_x uiscale -screen 0 2560x1440x24 -dpi 96
for scale in 125 150 200; do
    extra="LYNX_UI_SCALE=$scale"
    for check in issues191c round191m round190znB round192b; do
        # (a build without the check would start the app normally on an unknown option: skipped)
        grep -qaF -- "--${check}test" "$app" || { echo "$check: not in this build (skipped)"; continue; }
        run "$check-ui$scale" 300 "--${check}test" "$out/$check-ui$scale.txt"
        grep -qE "^($check|result)=OK" "$out/$check-ui$scale.txt" 2> /dev/null || { ok=0; echo "$check at UI scale $scale:"; grep -E "^ *FAIL|^($check|result)=" "$out/$check-ui$scale.txt" 2> /dev/null | head -10; }
    done
done
stop_x

# 3. two screens, openbox, 100 %
start_x twoscreens +xinerama -screen 0 1920x1080x24 -screen 1 1280x1024x24
extra=""
# (round 190yh: a build without round 190xd's check would start the app normally on an unknown option: skip that part)
if grep -qaF -- '--stab190xdtest' "$app"; then
    run stab190xd 600 --stab190xdtest "$out/stab190xd-2screens.txt"
    grep -q '^stab190xd=OK' "$out/stab190xd-2screens.txt" 2> /dev/null || { ok=0; grep -E '^FAIL|^stab190xd=' "$out/stab190xd-2screens.txt" 2> /dev/null | head -20; }
else
    echo "stab190xd: not in this build (skipped)"
fi
run menusweep 900 --menuwindows190sktest "$out/menusweep-2screens.txt"
grep -q '^menuwindows190sk=OK' "$out/menusweep-2screens.txt" 2> /dev/null || { ok=0; grep -E '^FAIL|^menuwindows190sk=' "$out/menusweep-2screens.txt" 2> /dev/null | head -20; }
stop_x

[ $ok = 1 ] && echo "selftest-wm: OK" || echo "selftest-wm: FAILED (reports in $out)"
[ $ok = 1 ]
