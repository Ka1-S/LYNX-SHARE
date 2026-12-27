#!/usr/bin/env bash
# Round 193b2, issue #244 on COSMIC itself: System76's compositor (in a container) in a window of this X
# server, LYNX SHARE on its Xwayland; the mouse and the keys go to the compositor's window. Its version is in $OUT/version.txt.
# Exit 8: the compositor did not start here, nothing is known.
set -uo pipefail
command -v docker > /dev/null || exit 8
# release: 1.12.0 of 20 November (Arch Linux). pop: what Pop!_OS ships since 23 December, with "focus on release" (4e0995f of
# 9 December), which no release has yet: there the clicked window gets the keyboard back when the button comes up
pop=https://apt.pop-os.org/release/pool/noble/cosmic-comp/2b5c481f8bd4ad8d6b9cce6a8c2e6837204a544d/cosmic-comp_0.1~1798052684~24.04~2b5c481_amd64.deb
popsum=020d4cfec201f5a08689a292bdc8ca1348e5f4773ff179c6ff513a1909a9a621
start=('export XDG_RUNTIME_DIR=/run/lynx DISPLAY=:197 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe COSMIC_BACKEND=winit RUST_LOG=info RUST_BACKTRACE=1 HOME=/root'
    'mkdir -p /run/lynx; chmod 700 /run/lynx'
    'before="$(ls /tmp/.X11-unix)"'
    '( for i in $(seq 1 300); do sleep 1; for s in $(ls /tmp/.X11-unix); do case " "$before" " in *"$s"*) ;; *) DISPLAY=":${s#X}" xhost + > /out/xhost.txt 2>&1 && echo ":${s#X}" > /out/inner-display.txt && exit; esac; done; done ) &'
    'dbus-run-session -- cosmic-comp > /out/comp.log 2>&1')
printf '%s\n' 'pacman -Sy --noconfirm --needed archlinux-keyring > /dev/null 2>&1' \
    'pacman -Su --noconfirm --needed cosmic-comp xorg-xwayland mesa mesa-utils libxcursor libxi libxkbcommon-x11 xorg-xhost > /tmp/pacman.log 2>&1 || tail -n 5 /tmp/pacman.log' \
    'pacman -Q cosmic-comp xorg-xwayland mesa' "${start[@]}" > "$TMPDIR/release.sh"
printf '%s\n' 'export DEBIAN_FRONTEND=noninteractive; apt-get update -qq > /dev/null 2>&1' \
    'apt-get install -y -qq ca-certificates curl dbus xwayland x11-xserver-utils libgl1-mesa-dri libegl1 libegl-mesa0 libgles2 libxcursor1 libxi6 libxkbcommon-x11-0 libx11-xcb1 xkb-data > /tmp/apt.log 2>&1 || tail -n 5 /tmp/apt.log' \
    "curl -fsSL -o /tmp/comp.deb '$pop' && echo '$popsum  /tmp/comp.deb' | sha256sum -c && apt-get install -y -qq --no-install-recommends /tmp/comp.deb > /tmp/comp-apt.log 2>&1 || tail -n 5 /tmp/comp-apt.log" \
    'dpkg-query -W cosmic-comp xwayland libgl1-mesa-dri' "${start[@]}" > "$TMPDIR/pop.sh"
all="$OUT"; result=0
try() { # <name> <image>: the compositor in that image, LYNX on it
    OUT="$all/$1"; mkdir -p "$OUT"; chmod 777 "$OUT"; local inner="" win="" x bad=8
    Xvfb :197 -screen 0 1600x1000x24 +extension GLX -nolisten tcp > "$TMPDIR/xvfb197-$1.log" 2>&1 & x=$!; sleep 2
    local run=(docker run -d --rm --name "lynxcosmic$1" --network host --ipc host --user root -v /tmp/.X11-unix:/tmp/.X11-unix -v "$OUT:/out" -v "$TMPDIR/$1.sh:/inside.sh:ro")
    "${run[@]}" --device /dev/dri "$2" bash /inside.sh > "$OUT/docker.txt" 2>&1 || { docker rm -f "lynxcosmic$1" > /dev/null 2>&1; "${run[@]}" "$2" bash /inside.sh >> "$OUT/docker.txt" 2>&1; }
    for i in {1..120}; do
        sleep 3
        inner="$(cat "$OUT/inner-display.txt" 2> /dev/null)"
        [[ -n "$inner" ]] && DISPLAY="$inner" timeout 5 xdotool getdisplaygeometry > "$OUT/inner.txt" 2>&1 && break
        docker ps -q --filter "name=lynxcosmic$1" | grep -q . || break
    done
    docker logs "lynxcosmic$1" > "$OUT/version.txt" 2>&1
    # (no window manager on the outer screen: the compositor's window goes to 0, 0 and gets the keyboard)
    win="$(DISPLAY=:197 xdotool search --onlyvisible --name '.*' 2> /dev/null | tail -n 1)"
    [[ -z "$win" ]] || DISPLAY=:197 xdotool windowmove "$win" 0 0 windowfocus "$win"
    sleep 3
    sudo chmod -R a+rwX "$OUT" 2> /dev/null
    echo "=== $1: inner display ${inner:-none}, $(cat "$OUT/inner.txt" 2> /dev/null); the compositor's window: $(DISPLAY=:197 xdotool getwindowgeometry "${win:-0}" 2>&1 | tr '\n' ' ')"
    tail -n 5 "$OUT/version.txt"; tail -n 8 "$OUT/comp.log" 2> /dev/null | cut -c1-300
    if [[ -n "$inner" ]] && DISPLAY="$inner" timeout 5 xdotool getdisplaygeometry > /dev/null 2>&1; then
        bad=0
        for who in base head; do
            bin="$APP"; [[ $who == head ]] || bin="${BASE_APP:-}"
            [[ -n "$bin" ]] || continue
            DISPLAY="$inner" LYNX_CHECK_INPUT_DISPLAY=:197 timeout 300 "$bin" --round193b2wintest "$OUT/$who.txt" "$OUT/$who" focus plain; e=$?
            echo "== $1 $who exit $e"; cat "$OUT/$who.txt"
            [[ $who == base || $e == 0 ]] || bad=1
        done
    fi
    DISPLAY=:197 import -window root "$OUT/compositor.png"
    docker logs "lynxcosmic$1" > "$OUT/container.log" 2>&1; docker stop -t 3 "lynxcosmic$1" > /dev/null 2>&1; kill "$x" 2> /dev/null; wait "$x" 2> /dev/null
    [[ $bad == 0 ]] || result=$bad
}
try pop ubuntu:24.04
try release archlinux:latest
exit "$result"
