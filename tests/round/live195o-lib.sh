# Round 195o: helpers to drive LYNX like a user on an X screen (sourced by tests/round/live195o.sh).
# Every action is real input (xdotool); what LYNX shows is read from the screen (window names, pixels, tesseract).
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
: "${OUT:?}"; mkdir -p "$OUT/shots"
helpers=()
log() { echo "$(date -u +%T.%3N) $*" | tee -a "$OUT/steps.txt" >&2; }
row() { echo "${ROWPREFIX:-}$*" | tee -a "$OUT/rows.tsv" >&2; } # <name> <value> [note]: one measured row
now() { date +%s.%N; }
since() { python3 -c "import sys; print(f'{float(sys.argv[2]) - float(sys.argv[1]):.3f}')" "$1" "${2:-$(now)}"; }
ocr() { python3 -I "$here/live195o_ocr.py" "$@"; }
shot() { DISPLAY="$1" import -window root "$OUT/shots/$2.png" 2> /dev/null; echo "$OUT/shots/$2.png"; }
free_display() { # [first number]: the first display number from there that no X server holds (its lock file)
    local n; for n in $(seq "${1:-90}" 199); do [[ -e /tmp/.X$n-lock || -e /tmp/.X11-unix/X$n ]] || { echo ":$n"; return 0; }; done
    return 1
}
start_x() { # <display>: our own X server there (never someone else's: a taken display is an error) and openbox
    if [[ -e /tmp/.X${1#:}-lock || -e /tmp/.X11-unix/X${1#:} ]]; then log "FAIL display $1 is taken by another X server (use free_display)"; return 1; fi
    Xvfb "$1" -screen 0 1920x1080x24 -nolisten tcp -ac > "$OUT/xvfb${1#:}.log" 2>&1 & helpers+=($!) # (-ac: the guest may run as another user)
    sleep 2; DISPLAY="$1" openbox > "$OUT/openbox${1#:}.log" 2>&1 & helpers+=($!)
    sleep 1
    local size; size="$(DISPLAY="$1" xdotool getdisplaygeometry 2> /dev/null)"
    log "display $1: our Xvfb, ${size:-no answer}"
    [[ "$size" == "1920 1080" ]] || { log "FAIL display $1 is ${size:-not there}, not 1920 1080 (the checks' places assume it)"; return 1; }
}
windows() { # <display>: every visible window's id and name
    local w; for w in $(DISPLAY="$1" xdotool search --onlyvisible --name '' 2> /dev/null); do
        echo "$w $(DISPLAY="$1" xdotool getwindowname "$w" 2> /dev/null) $(DISPLAY="$1" xdotool getwindowgeometry "$w" 2> /dev/null | tr '\n' ' ')"
    done
}
wait_window() { # <display> <name regex> <seconds>: prints the window id
    local t=$((SECONDS + $3)) w
    while ((SECONDS < t)); do
        w="$(DISPLAY="$1" xdotool search --onlyvisible --name "$2" 2> /dev/null | tail -n 1)"
        [[ -n "$w" ]] && { echo "$w"; return 0; }
        sleep 0.1
    done
    return 1
}
main_window() { # <display>: the main LYNX window (the largest visible one)
    local best="" area=0 w g
    for w in $(DISPLAY="$1" xdotool search --onlyvisible --name 'LYNX' 2> /dev/null); do
        g="$(DISPLAY="$1" xdotool getwindowgeometry --shell "$w" 2> /dev/null)" || continue
        eval "$g"; if ((WIDTH * HEIGHT > area)); then area=$((WIDTH * HEIGHT)); best=$w; fi
    done
    [[ -n "$best" ]] && echo "$best"
}
title() { DISPLAY="$1" xdotool getwindowname "$(main_window "$1")" 2> /dev/null; }
wait_title() { # <display> <text> <seconds>
    local t=$((SECONDS + $3)); while ((SECONDS < t)); do [[ "$(title "$1")" == *"$2"* ]] && return 0; sleep 0.05; done; return 1
}
find_text() { # <display> <phrase> [x y w h]: "cx cy ..." of the phrase on screen, tried 4 times
    local i p; for i in 1 2 3 4; do
        p="$(shot "$1" "find-${1#:}")"
        ocr find "$p" "$2" "${@:3}" && return 0
        sleep 0.5
    done
    return 1
}
click_at() { DISPLAY="$1" xdotool mousemove "$2" "$3"; sleep 0.15; DISPLAY="$1" xdotool click 1; }
park() { DISPLAY="$1" xdotool mousemove 1910 1070; }
click_text() { # <display> <phrase> [box]
    local p; p="$(find_text "$@")" || { log "NOT FOUND on $1: '$2'"; return 1; }
    read -r cx cy _ <<< "$p"; click_at "$1" "$cx" "$cy"
}
menu() { # <display> <item> <item> ...: the main menu bar's first item, then submenus by hover, the last one clicked
    local d="$1"; shift
    DISPLAY="$d" xdotool windowactivate --sync "$(main_window "$d")" 2> /dev/null; sleep 0.3
    click_text "$d" "$1" 0 0 900 160 || return 1; sleep 0.8; shift
    while (($# > 1)); do
        local p; p="$(find_text "$d" "$1" 0 0 1400 1080)" || { log "menu: no '$1'"; DISPLAY="$d" xdotool key Escape Escape; return 1; }
        read -r cx cy _ <<< "$p"; DISPLAY="$d" xdotool mousemove "$cx" "$cy"; sleep 0.9; shift
    done
    click_text "$d" "$1" 0 0 1400 1080 || { DISPLAY="$d" xdotool key Escape Escape Escape; return 1; }
}
key() { local d="$1"; shift; DISPLAY="$d" xdotool key --delay 60 "$@"; }
type_text() { DISPLAY="$1" xdotool type --delay 40 "$2"; }
start_lynx() { # <display> <home> [args...]: prints the pid
    local d="$1" h="$2"; shift 2; mkdir -p "$h/.config" "$h/profile" "$h/tmp"
    local as=()
    if [[ -n "${LYNX_RUN_AS:-}" ]]; then # (round 195o: the guest as its own user, so that only its connection can be cut)
        $SUDO chown -R "$LYNX_RUN_AS" "$h"; local up="$h"; while up="$(dirname "$up")"; [[ "$up" != / ]]; do $SUDO chmod o+x "$up" 2> /dev/null; done; if [[ "$(id -u)" == 0 ]]; then as=(runuser -u "$LYNX_RUN_AS" --); else as=(sudo -n -u "$LYNX_RUN_AS"); fi
    fi
    "${as[@]}" env DISPLAY="$d" HOME="$h" XDG_CONFIG_HOME="$h/.config" LYNX_PROFILE_DIR="$h/profile" TMPDIR="$h/tmp" ${LYNX_ENV:-} \
        "$APP" "$@" > "$h.log" 2>&1 & # (beside its home: the guest's home belongs to its own user)
    echo $!
}
dismiss() { # <display>: what stands between a fresh profile and work, answered as a user would (welcome card, notices)
    local d="$1" i p
    for i in 1 2 3 4 5 6; do
        p="$(shot "$d" "dismiss-${d#:}")"
        if DISPLAY="$d" xdotool search --onlyvisible --name 'closed unexpectedly' > /dev/null 2>&1; then log "dismiss $d: closed-unexpectedly notice"; click_text "$d" "Don't send" || key "$d" Escape
        elif DISPLAY="$d" xdotool search --onlyvisible --name '^Missing files$' > /dev/null 2>&1; then log "dismiss $d: Missing files"; cp "$p" "$OUT/shots/missing-${d#:}-$i.png"; click_text "$d" "Close" || key "$d" Escape
        elif ocr find "$p" "Esc: keep the current" > /dev/null; then log "dismiss $d: start page"; key "$d" Escape
        elif at="$(ocr find "$p" "Skip: keep")"; then log "dismiss $d: welcome card"; read -r cx cy _ <<< "$at"; click_at "$d" "$cx" "$cy"
        else return 0
        fi
        sleep 1.5
    done
}
