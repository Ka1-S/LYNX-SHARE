#!/usr/bin/env bash
# Round 193b2, issue #244 on COSMIC itself: System76's compositor (Arch Linux's package, in a container) in a window of this X
# server, LYNX SHARE on its Xwayland; the mouse and the keys go to the compositor's window. Its version is in $OUT/version.txt.
# Exit 8: the compositor did not start here, nothing is known.
set -uo pipefail
command -v docker > /dev/null || exit 8
Xvfb :197 -screen 0 1600x1000x24 +extension GLX -nolisten tcp > "$TMPDIR/xvfb197.log" 2>&1 & x=$!; sleep 2
mkdir -p "$TMPDIR/run"; chmod 700 "$TMPDIR/run"
printf '%s\n' 'pacman -Sy --noconfirm --needed archlinux-keyring > /dev/null 2>&1' \
    'pacman -Su --noconfirm --needed cosmic-comp xorg-xwayland mesa mesa-utils libxcursor libxi libxkbcommon-x11 xorg-xhost > /tmp/pacman.log 2>&1 || tail -n 5 /tmp/pacman.log' \
    'pacman -Q cosmic-comp xorg-xwayland mesa' \
    'export XDG_RUNTIME_DIR=/run/lynx DISPLAY=:197 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe COSMIC_BACKEND=winit RUST_LOG=info RUST_BACKTRACE=1 HOME=/root' \
    'mkdir -p /run/lynx; chmod 700 /run/lynx' \
    'before="$(ls /tmp/.X11-unix)"' \
    '( for i in $(seq 1 300); do sleep 1; for s in $(ls /tmp/.X11-unix); do case " "$before" " in *"$s"*) ;; *) DISPLAY=":${s#X}" xhost + > /out/xhost.txt 2>&1 && echo ":${s#X}" > /out/inner-display.txt && exit; esac; done; done ) &' \
    'dbus-run-session -- cosmic-comp > /out/comp.log 2>&1' > "$TMPDIR/inside.sh"
docker run -d --rm --name lynxcosmic --network host --ipc host --user root -v /tmp/.X11-unix:/tmp/.X11-unix -v "$OUT:/out" -v "$TMPDIR/inside.sh:/inside.sh:ro" \
    --device /dev/dri 2> /dev/null archlinux:latest bash /inside.sh > "$OUT/docker.txt" 2>&1 \
    || docker run -d --rm --name lynxcosmic --network host --ipc host --user root -v /tmp/.X11-unix:/tmp/.X11-unix -v "$OUT:/out" -v "$TMPDIR/inside.sh:/inside.sh:ro" \
        archlinux:latest bash /inside.sh >> "$OUT/docker.txt" 2>&1
inner=""
for i in {1..120}; do
    sleep 3
    inner="$(cat "$OUT/inner-display.txt" 2> /dev/null)"
    [[ -n "$inner" ]] && DISPLAY="$inner" timeout 5 xdotool getdisplaygeometry > "$OUT/inner.txt" 2>&1 && break
    docker ps -q --filter name=lynxcosmic | grep -q . || break
done
docker logs lynxcosmic > "$OUT/version.txt" 2>&1
# (no window manager on the outer screen: the compositor's window goes to 0, 0 and gets the keyboard)
win="$(DISPLAY=:197 xdotool search --onlyvisible --name '.*' 2> /dev/null | tail -n 1)"
[[ -z "$win" ]] || DISPLAY=:197 xdotool windowmove "$win" 0 0 windowsize "$win" 1600 1000 windowfocus "$win"
sleep 3
sudo chmod -R a+rwX "$OUT" 2> /dev/null
DISPLAY=:197 import -window root "$OUT/compositor.png"
echo "inner display: ${inner:-none}, $(cat "$OUT/inner.txt" 2> /dev/null); the compositor's window: $(DISPLAY=:197 xdotool getwindowgeometry "${win:-0}" 2>&1 | tr '\n' ' ')"; tail -n 5 "$OUT/version.txt"; tail -n 15 "$OUT/comp.log" 2> /dev/null | cut -c1-300
bad=8
if [[ -n "$inner" ]] && DISPLAY="$inner" timeout 5 xdotool getdisplaygeometry > /dev/null 2>&1; then
    bad=0
    for who in head ${BASE_APP:+base}; do
        bin="$APP"; [[ $who == head ]] || bin="$BASE_APP"
        DISPLAY="$inner" LYNX_CHECK_INPUT_DISPLAY=:197 timeout 300 "$bin" --round193b2wintest "$OUT/$who.txt" "$OUT/$who" focus plain; e=$?
        echo "== $who exit $e"; cat "$OUT/$who.txt"
        [[ $who == base || $e == 0 ]] || bad=1
    done
fi
docker logs lynxcosmic > "$OUT/container.log" 2>&1; docker stop -t 3 lynxcosmic > /dev/null 2>&1; kill "$x" 2> /dev/null
exit $bad
