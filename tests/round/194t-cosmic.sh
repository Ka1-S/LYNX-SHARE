#!/usr/bin/env bash
# Round 194t (0.1.36's real-use sweep), group "cosmic": the reporter of #244, #562 and #569 uses COSMIC. System76's compositor (in
# a container, as round 193b2's check) in a window of this X server, LYNX SHARE on its Xwayland; the mouse and the keys go to the
# compositor's window (xdotool on the outer X server), so they reach LYNX as a seat's input. Scenarios: tests/round/sweep194t.py,
# on 0.1.35.1 (BASE_APP, has to show the old fault) and this commit (APP, has to pass). Table: $OUT/table.txt.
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
all="$OUT"; result=0; root="$(cd "$(dirname "$0")/../.." && pwd)"
for i in 1 2 3; do sudo apt-get install -y -q tesseract-ocr dpf-plugins-vst3 > /dev/null 2>&1 && break; sudo apt-get update -q > /dev/null 2>&1; done
export SWEEP_VST3=/usr/lib/vst3/AmplitudeImposer.vst3
command -v tesseract > /dev/null || { echo "cosmic: skipped, because tesseract did not install" > "$OUT/skipped.txt"; exit 8; }
printf '%-8s %-6s %-10s %-10s %s\n' desktop scen 0.1.35.1 head verdict > "$OUT/table.txt"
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
        for sc in ${SWEEP_SCENARIOS:-244 562 569}; do
            b=n/a
            for who in base head; do
                bin="$APP"; [[ $who == head ]] || bin="${BASE_APP:-}"
                [[ -n "$bin" ]] || continue
                echo "=== $1 $sc on $who"
                DISPLAY="$inner" INPUT_DISPLAY=:197 SHOT_DISPLAY=:197 SWEEP_WINDOW="10 10 1560 940" OUT="$OUT" \
                    bash "$root/tests/round/194t-run.sh" "$sc" "$bin" "$who"; e=$?
                [[ $e == 0 ]] && r=green || r=red
                [[ $who == base ]] && b=$r || h=$r
            done
            v=ok; [[ $h == green ]] || { v="RED ON HEAD"; bad=1; }; [[ $b == green ]] && v="$v; passes on 0.1.35.1 too"
            printf '%-8s %-6s %-10s %-10s %s\n' "$1" "$sc" "$b" "$h" "$v" | tee -a "$all/table.txt"
        done
    fi
    DISPLAY=:197 import -window root "$OUT/compositor.png"
    docker logs "lynxcosmic$1" > "$OUT/container.log" 2>&1; docker stop -t 3 "lynxcosmic$1" > /dev/null 2>&1; kill "$x" 2> /dev/null; wait "$x" 2> /dev/null
    [[ $bad == 0 ]] || result=$bad
}
try pop ubuntu:24.04
try release archlinux:latest
cat "$all/table.txt"
exit "$result"
