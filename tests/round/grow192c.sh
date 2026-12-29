#!/usr/bin/env bash
# round 192c: an instrument's window drawn with the mouse keeps that size to the pixel: after another tab and back, after saving and starting LYNX again and through ten
# openings, under openbox and KWin, and once more with every core busy. The build before it has to lose the size.
# RESIZE_BIT: openbox obeys JUCE's missing "may be resized" (JUCE fix 731); it is set from outside until instrument windows have it
set -uo pipefail
[[ -n "${BASE_APP:-}" ]] || { echo "grow192c: no base build (BASE_APP): nothing is proven"; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"; rc=0
sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q python3-pil openbox xdotool imagemagick dbus-x11 kwin-x11 breeze > "$OUT/apt.txt" 2>&1 || { tail -5 "$OUT/apt.txt"; exit 2; }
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
# a project as 0.1.35.1 saved it: Sytrus on a channel that had been a Kick, a Kick once drawn larger. As large as in the build before
for old in "sytrus 491x182" "kick 731x282" "threeosc 1312x842" "boobass 720x430"; do
    read -r kind size <<< "$old"
    KIND=$kind OLD_PLACE=$size under openbox "now-old-$kind" "$APP" 0 0 || { echo "FAIL now-old-$kind"; rc=1; }
    [[ -n "${BASE_APP:-}" ]] || continue
    KIND=$kind OLD_PLACE=$size under openbox "before-old-$kind" "$BASE_APP" 0 0 || { echo "FAIL before-old-$kind"; rc=1; }
    [[ "$(grep "^saved by" "$OUT/now-old-$kind.txt")" == "$(grep "^saved by" "$OUT/before-old-$kind.txt")" ]] || { echo "FAIL $kind of an older project opens at another size than in the build before"; rc=1; }
done
# the LYNX extra turned off with the mouse, by its box and by the FL-exact button: the place comes back, the drawn size does not, as in FL Studio
for way in click exact; do SWITCH_OFF=$way under openbox "now-switch-$way" "$APP" 1 0 || { echo "FAIL now-switch-$way"; rc=1; }; done
for wm in openbox kwin; do
    under "$wm" "now-$wm" "$APP" 10 0 || { echo "FAIL now-$wm"; rc=1; }
    under "$wm" "now-$wm-busy" "$APP" 10 "$(($(nproc) * 2))" || { echo "FAIL now-$wm-busy"; rc=1; }
    if [[ -n "${BASE_APP:-}" ]]; then
        under "$wm" "before-$wm" "$BASE_APP" 3 0; [[ $? == 1 ]] && grep -q DIFFERENT "$OUT/before-$wm.txt" || { echo "FAIL the build before does not lose the size: nothing proven"; rc=1; }
    fi
done
exit $rc
