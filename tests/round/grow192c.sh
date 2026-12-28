#!/usr/bin/env bash
# round 192c: an instrument's window drawn with the mouse keeps that size to the pixel: after another tab and back, after saving and starting LYNX again and through ten
# openings, under openbox and KWin, and once more with every core busy. The build before it has to lose the size.
# RESIZE_BIT: openbox obeys JUCE's missing "may be resized" (JUCE fix 731); it is set from outside until instrument windows have it
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; rc=0
sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q openbox xdotool imagemagick dbus-x11 kwin-x11 breeze > "$OUT/apt.txt" 2>&1 || { tail -5 "$OUT/apt.txt"; exit 2; }
under() { # <window manager> <name> <program> <rounds> <busy cores>
    local n=$((140 + RANDOM % 800)) x wm busy=() r
    export DISPLAY=":$n"; Xvfb "$DISPLAY" -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
    sleep 2
    case "$1" in
        openbox) openbox > /dev/null 2>&1 & ;;
        kwin) mkdir -p "$TMPDIR/run$n"; chmod 700 "$TMPDIR/run$n"; XDG_RUNTIME_DIR="$TMPDIR/run$n" LIBGL_ALWAYS_SOFTWARE=1 dbus-run-session -- kwin_x11 > "$OUT/$2-kwin.txt" 2>&1 & ;;
    esac
    wm=$!; sleep 8
    for ((i = 0; i < $5; ++i)); do (while :; do :; done) & busy+=($!); done
    echo "== $2"; RESIZE_BIT="$([[ "$1" == openbox ]] && echo 1)" timeout 900 python3 "$here/grow192c.py" "$3" "$OUT/$2" "$4" | tee "$OUT/$2.txt"; r=${PIPESTATUS[0]}
    kill "${busy[@]}" "$wm" "$x" 2> /dev/null; wait 2> /dev/null
    return "$r"
}
for wm in openbox kwin; do
    under "$wm" "now-$wm" "$APP" 10 0 || { echo "FAIL now-$wm"; rc=1; }
    under "$wm" "now-$wm-busy" "$APP" 10 "$(($(nproc) * 2))" || { echo "FAIL now-$wm-busy"; rc=1; }
    if [[ -n "${BASE_APP:-}" ]]; then
        under "$wm" "before-$wm" "$BASE_APP" 3 0; [[ $? == 1 ]] && grep -q DIFFERENT "$OUT/before-$wm.txt" || { echo "FAIL the build before does not lose the size: nothing proven"; rc=1; }
    fi
done
exit $rc
