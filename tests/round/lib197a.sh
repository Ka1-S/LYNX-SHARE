# Round 197a: helpers of the real-input checks (syscheck197a.sh, pipewire197a.sh, scale197a.sh, yabridge197a.sh, nsm197a.sh).
# Sourced. Needs APP (and BASE_APP) from scripts/ci-round-check.sh, DISPLAY with a window manager, OUT, TMPDIR.
# Every check runs three programs: the release 0.1.35.1 (downloaded), the base (LYNX_CI_BASE) and the head.

install197a() { # <extra packages...>
    { sudo apt-get update -qq; sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq xdotool xclip imagemagick x11-utils "$@"; } > "$OUT/install.log" 2>&1 \
        || { echo "could not install: $* -- nothing is known (not green)"; tail -n 5 "$OUT/install.log"; exit 2; }
}

release197a() { # sets RELEASE_APP (0.1.35.1)
    RELEASE_APP=""
    if curl -fsSL -o "$TMPDIR/release.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz; then
        mkdir -p "$TMPDIR/release"; tar -xzf "$TMPDIR/release.tar.gz" -C "$TMPDIR/release"
        RELEASE_APP="$(find "$TMPDIR/release" -name LYNX -type f | head -n 1)"
    fi
    # (no 0.1.35.1 to compare with: the old side of every row is missing, so nothing is known)
    [[ -n "$RELEASE_APP" ]] || { echo "no release 0.1.35.1 to compare with -- nothing is known (not green)"; exit 2; }
}

apps197a() { # prints "who app" lines of the programs there are
    [[ -n "${RELEASE_APP:-}" ]] && echo "release $RELEASE_APP"
    [[ -n "${BASE_APP:-}" ]] && echo "base $BASE_APP"
    echo "head $APP"
}

where197a() { # <window> <prefix>: its client area (absolute) as <prefix>X, <prefix>Y, <prefix>W, <prefix>H
    xwininfo -id "$1" 2> /dev/null | awk -v p="$2" '/Absolute upper-left X/{print p "X=" $4} /Absolute upper-left Y/{print p "Y=" $4} /Width:/{print p "W=" $2} /Height:/{print p "H=" $2}'
}

window197a() { # <name regex> [seconds]: the newest visible window of that name, or nothing
    local id="" i
    for ((i = 0; i < ${2:-20}; ++i)); do
        id="$(xdotool search --onlyvisible --name "$1" 2> /dev/null | tail -n 1)"
        [[ -n "$id" ]] && break
        sleep 1
    done
    echo "$id"
}

start197a() { # <who> <app> [env assignments...] [-- args]: starts LYNX in a fresh profile; sets PID and MAIN (its window)
    local who="$1" app="$2"; shift 2
    local home="$TMPDIR/home-$who-$RANDOM"; mkdir -p "$home/.config" "$home/profile"
    HOME197A="$home"
    local envs=() args=()
    while [[ $# -gt 0 && "$1" != "--" ]]; do envs+=("$1"); shift; done
    [[ "${1:-}" == "--" ]] && { shift; args=("$@"); }
    env HOME="$home" XDG_CONFIG_HOME="$home/.config" LYNX_PROFILE_DIR="$home/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 "${envs[@]}" \
        "$app" "${args[@]}" > "$OUT/$who-app.log" 2>&1 &
    PID=$!
    MAIN="$(window197a '^LYNX SHARE' 60)"
    sleep 12 # (the start's own work: the first song tour, plugins, the device)
    [[ -n "$MAIN" ]] && { xdotool windowactivate --sync "$MAIN" 2> /dev/null; xdotool windowfocus --sync "$MAIN" 2> /dev/null; }
    [[ -n "$MAIN" ]]
}

stop197a() { # ends LYNX (as the window's close would, then for sure)
    [[ -n "${PID:-}" ]] || return 0
    kill "$PID" 2> /dev/null
    for _ in {1..20}; do kill -0 "$PID" 2> /dev/null || break; sleep 0.5; done
    kill -9 "$PID" 2> /dev/null; wait "$PID" 2> /dev/null; PID=""
}

palette197a() { # <words>: Ctrl+Shift+Y (the command palette), the words typed, Enter
    xdotool windowactivate --sync "$MAIN" 2> /dev/null; sleep 0.5
    xdotool key --clearmodifiers ctrl+shift+y; sleep 1.5
    xdotool type --delay 60 "$1"; sleep 2
    xdotool key Return; sleep 3
}

click197a() { # <x> <y>: a real click there
    xdotool mousemove "$1" "$2"; sleep 0.4; xdotool click 1; sleep 1
}

shot197a() { import -window root "$OUT/$1.png" 2> /dev/null; }
