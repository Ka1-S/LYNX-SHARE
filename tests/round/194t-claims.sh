#!/usr/bin/env bash
# Round 194t (0.1.36's real-use sweep): user-like checks, each a user's steps in LYNX's real window (xdotool through the X
# server, openbox; texts read off the screen with tesseract; sound recorded from the sound server as a listener hears it), on
# 0.1.35.1 (BASE_APP) and on this commit (APP). An issue's check has to show the old fault on 0.1.35.1 and pass here; a point
# 0.1.35 already claimed (Discord) has to pass on both. Table: $OUT/table.txt; pictures and reports: $OUT/<scenario>/<build>/.
#   SWEEP_SCENARIOS="505 558"   the scenarios (tests/round/sweep194t.py list); the group scripts 194t-group-*.sh set them
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2
root="$PWD"
# OCR; free plugins (DPF's VST3: Amplitude Imposer, Nekobi); a sound server with a null sink, ALSA through it, and parec
for i in 1 2 3; do
    sudo apt-get install -y -q python3-pil tesseract-ocr dpf-plugins-vst3 pulseaudio pulseaudio-utils libasound2-plugins > /dev/null 2>&1 && break
    sudo apt-get update -q > /dev/null 2>&1
done
command -v tesseract > /dev/null || { echo "194t: skipped, because tesseract did not install" > "$OUT/skipped.txt"; exit 8; }
/usr/bin/python3 -c "import PIL" 2> /dev/null || { echo "194t: skipped, because python3-pil did not install" > "$OUT/skipped.txt"; exit 8; }
export PATH="/usr/bin:$PATH" # (the system python, which has python3-pil)
ls -d /usr/lib/vst3/AmplitudeImposer.vst3 /usr/lib/vst3/Nekobi.vst3 2> /dev/null
export SWEEP_VST3=/usr/lib/vst3/AmplitudeImposer.vst3 SWEEP_SYNTH_VST3=/usr/lib/vst3/Nekobi.vst3
if command -v pulseaudio > /dev/null; then
    export PULSE_SERVER="unix:$TMPDIR/pulse194t.sock"
    pulseaudio -n --daemonize=yes --exit-idle-time=-1 --log-target="file:$OUT/pulse.log" \
        -L "module-null-sink sink_name=lynx194t" -L "module-native-protocol-unix auth-anonymous=1 socket=$TMPDIR/pulse194t.sock" \
        || echo "194t: pulseaudio did not start (playback scenarios will say so)"
    sleep 2; pactl set-default-sink lynx194t 2> /dev/null; pactl info 2> /dev/null | grep -E 'Default Sink|Server Name'
fi
# LYNX's own slow test plugin (one C file; round 191p), for the sandbox scenarios
mkdir -p "$TMPDIR/clap194t"
cc -shared -fPIC -O2 -Ithird_party/clap/include tools/testplugin/lynx_test_slow.c -o "$TMPDIR/clap194t/LYNX Test Slow.clap" \
    && export SWEEP_SLOW_CLAP="$TMPDIR/clap194t/LYNX Test Slow.clap"
# SWEEP_WM=xfwm4|kwin: the scenarios on a display of their own under that window manager instead of the check's openbox
# (coordinator 12-28: Alt+wheel never reached LYNX under openbox)
if [[ -n "${SWEEP_WM:-}" ]]; then
    case "$SWEEP_WM" in xfwm4) pkg=xfwm4;; kwin) pkg=kwin-x11;; *) echo "194t: unknown SWEEP_WM $SWEEP_WM" > "$OUT/skipped.txt"; exit 8;; esac
    for i in 1 2 3; do sudo apt-get install -y -q "$pkg" > /dev/null 2>&1 && break; sudo apt-get update -q > /dev/null 2>&1; done
    Xvfb :98 -screen 0 2560x1440x24 -nolisten tcp > "$OUT/xvfb98.log" 2>&1 &
    xvfb=$!; sleep 2
    if [[ $SWEEP_WM == xfwm4 ]]; then DISPLAY=:98 xfwm4 --compositor=off > "$OUT/wm.log" 2>&1 &
    else DISPLAY=:98 kwin_x11 --replace > "$OUT/wm.log" 2>&1 & fi
    wm=$!; sleep 4
    kill -0 "$wm" 2> /dev/null || { echo "194t: $SWEEP_WM did not start ($(tail -n 3 "$OUT/wm.log" | tr '\n' ' '))" > "$OUT/skipped.txt"; exit 8; }
    export DISPLAY=:98
    trap 'kill "$wm" "$xvfb" 2> /dev/null' EXIT
    echo "194t: scenarios under $SWEEP_WM on :98"
fi
scenarios="${SWEEP_SCENARIOS:-505 558 558range 561 561s150 573}"
printf '%-18s %-10s %-10s %s\n' scenario 0.1.35.1 head verdict > "$OUT/table.txt"
bad=0
run() { # <scenario name in the table> <build: base|head> <app>
    local sc="$1" who="$2" app="$3" scen="$1" extra=() rc
    [[ $sc == 569slow ]] && { scen=569; extra=(SWEEP_SLOW=1); }
    extra+=("SWEEP_CARRY=$TMPDIR/carry194t-$who" "SWEEP_SLOW_LOG=$TMPDIR/slowlog194t-$who.txt" "LYNX_TEST_SLOW_LOG=$TMPDIR/slowlog194t-$who.txt")
    echo "=== $sc on $who"
    env "${extra[@]}" bash tests/round/194t-run.sh "$scen" "$app" "$who"; rc=$?
    [[ $sc == "$scen" ]] || { rm -rf -- "${OUT:?}/$scen/$who-$sc"; mv "$OUT/$scen/$who" "$OUT/$scen/$who-$sc"; }
    return $rc
}
for sc in $scenarios; do
    b=n/a
    if [[ -n "${BASE_APP:-}" ]]; then run "$sc" base "$BASE_APP" && b=green || b=red; fi
    run "$sc" head "$APP" && h=green || h=red
    v=ok; [[ $h == green ]] || { v="RED ON HEAD"; bad=1; }; [[ $b == green ]] && v="$v; passes on 0.1.35.1 too"
    printf '%-18s %-10s %-10s %s\n' "$sc" "$b" "$h" "$v" | tee -a "$OUT/table.txt"
done
cat "$OUT/table.txt"
exit $bad
