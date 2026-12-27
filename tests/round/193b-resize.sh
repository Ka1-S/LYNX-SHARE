#!/usr/bin/env bash
# Round 193b: which of LYNX's windows can be resized and maximised under a window manager. In Xfce and openbox none could: on Linux
# JUCE never told the window manager that a window may be resized (fix 731 in cmake/LynxPatchJuce.cmake).
#   193b-resize.sh <xfwm4 | openbox | cinnamon | gnome-shell | kwin>     one machine each: 193b-resize-<name>.sh
# In a container (Ubuntu 24.04), 0.1.35.1 and the head at 100 and 200 %: a channel's window, an effect's (Parametric EQ 2), Settings and
# the main window: what the window manager allows, a drag at the lower right corner, its key with a mouse button, the maximise button and
# back, a double click on the title bar and back; the main window also minimised and shown, and left alone and hovered (nothing moves).
# Then LYNX as a user starts it (maximised), closed, started again with the Mixer in a window of its own; two monitors (100 %); LYNX's own
# window check. "control" is a plain X11 window: where the steps don't move it, nothing is known. Exit 8: nothing is known.
# Red (head only): the main window, Settings or the effect doesn't follow; a channel's window is offered in xfwm4 or openbox, where its page
# would leave an empty strip; a window moves by itself; one that followed in 0.1.35.1 doesn't any more.
set -uo pipefail
wm="$1"; here="$(cd "$(dirname "$0")" && pwd)"
if [[ -z "${RESIZE_INSIDE:-}" ]]; then
    command -v docker > /dev/null || exit 8
    docker run --rm --user root --ipc host -e RESIZE_INSIDE=1 -e APP="$APP" -e BASE_APP="${BASE_APP:-}" -e OUT=/out -v "$OUT:/out" \
        -v "$(dirname "$(dirname "$APP")")":"$(dirname "$(dirname "$APP")")":ro -v "$here:/round:ro" ubuntu:24.04 bash /round/193b-resize.sh "$wm"
    rc=$?; sudo chmod -R a+rwX "$OUT" 2> /dev/null; exit "$rc"
fi
if [[ -z "${2:-}" ]]; then
    if [[ -z "${DEMO:-}" ]]; then
        export DEBIAN_FRONTEND=noninteractive; apt-get update -qq > /dev/null 2>&1
        if [[ "$wm" == cinnamon ]]; then # (Linux Mint's own)
            apt-get install -y -qq ca-certificates curl gnupg > /tmp/first.log 2>&1 || tail -n 5 /tmp/first.log
            curl -fsSL -o /tmp/key.deb http://packages.linuxmint.com/pool/main/l/linuxmint-keyring/linuxmint-keyring_2022.06.21_all.deb
            echo "b71be690c543112ea7b65f43e9bbce9a3f17dd5cc784074858f0824154942a99  /tmp/key.deb" | sha256sum -c > /dev/null && dpkg -i /tmp/key.deb > /tmp/key.log 2>&1 || { echo "no Mint keyring"; cat /tmp/key.log; exit 8; }
            echo 'deb http://packages.linuxmint.com zena main upstream import backport' > /etc/apt/sources.list.d/mint.list
            printf 'Package: *\nPin: origin packages.linuxmint.com\nPin-Priority: 700\n' > /etc/apt/preferences.d/mint; apt-get update -qq > /tmp/apt.log 2>&1
        fi
        case "$wm" in gnome-shell) set -- gnome-shell ;; cinnamon) set -- cinnamon muffin cinnamon-settings-daemon cinnamon-common cinnamon-desktop-data mint-themes ;; kwin) set -- kwin-x11 breeze ;; *) set -- "$wm" ;; esac
        apt-get install -y -qq --no-install-recommends "$@" ca-certificates curl xvfb xdotool wmctrl x11-utils x11-xserver-utils xserver-xorg-core xserver-xorg-video-dummy xsettingsd imagemagick dbus-x11 \
            python3-dbusmock libglib2.0-bin libgl1-mesa-dri libasound2t64 fonts-dejavu-core adwaita-icon-theme procps python3 > /tmp/apt.log 2>&1 || { tail -n 8 /tmp/apt.log; exit 8; }
        dpkg-query -W "$1" muffin mutter libmutter-14-0 2> /dev/null | tee "$OUT/versions.txt"
        rel=LYNX-0.1.35.1-beta-linux-x86_64; curl -fsSL -o /tmp/rel.tar.gz "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/$rel.tar.gz" || exit 8
        echo "715610607cf63927a3b53a6f2e145728bda3fd55f41f9114dfbf2352d16f49b0  /tmp/rel.tar.gz" | sha256sum -c > /dev/null || { echo "another 0.1.35.1 than the published one"; exit 8; }
        tar -xzf /tmp/rel.tar.gz -C /tmp; export DEMO="/tmp/$rel/Demo.lynx" REL_APP="/tmp/$rel/LYNX"; [[ -x "$REL_APP" ]] || { echo "no LYNX in the published archive"; exit 8; }
    fi
    mkdir -p /run/dbus; dbus-daemon --session --address=unix:path=/run/dbus/system_bus_socket --fork --nopidfile; export DBUS_SYSTEM_BUS_ADDRESS=unix:path=/run/dbus/system_bus_socket
    for t in logind upower accounts_service; do python3 -m dbusmock --system --template "$t" > "$OUT/mock-$t.log" 2>&1 & done; sleep 2
    : > "$OUT/table.txt"; n=600; jobs=()
    for r in ${RESIZE_RUNS:-windows:1 windows:2 start:1 start:2 two:1 check:1}; do
        jobs+=("$wm rel ${r%:*} ${r#*:} $((++n))"); [[ -z "${BASE_APP:-}" || "$r" != check:* ]] || jobs+=("$wm base ${r%:*} ${r#*:} $((++n))"); jobs+=("$wm head ${r%:*} ${r#*:} $((++n))")
    done
    printf '%s\n' "${jobs[@]}" | xargs -P "${RESIZE_AT_ONCE:-2}" -L 1 bash "$(dirname "$0")/193b-one.sh" 900 "$0"
    python3 -I - "$OUT" "$wm" <<'PY' | tee "$OUT/verdict.txt"
import pathlib, sys
out, wm = pathlib.Path(sys.argv[1]), sys.argv[2]; bad = 0; t = {}
for l in (out / "table.txt").read_text().splitlines():
    who, sc, window, step, a, b, *more = [p.strip() for p in l.split("|")]; t.setdefault((sc, window, step), {})[who] = (a, b, " ".join(more))
def fail(*w):
    global bad; bad = 1; print("FAIL", *w)
def size(s): x, y = s.split("x"); return int(x), int(y)
def followed(row, step):
    if row is None: return None
    a, b, _ = row
    if step == "allowed": return "RESIZE" in b
    if step in ("stays", "minimised and back"): return a == b
    return a != b and "0x0" not in (a, b)
strict = wm in ("xfwm4", "openbox")
for (sc, window, step), row in t.items():
    old, new = row.get("rel"), row.get("head"); show = lambda r: "-" if r is None else f"{r[0]} -> {r[1]}{' ' + r[2] if r[2] else ''}"
    print(f"{wm} | {sc}00 % | {window} | {step} | {show(old)} | {show(new)}")
    o, h = followed(old, step), followed(new, step); what = f"{sc}00 % {window}, {step}: {show(new)}"
    if window == "control": bad = bad or (0 if h or step == "restored" else 8); continue
    if new is None: fail(f"{sc}00 % {window}, {step}: did not run"); continue
    if o and not h: fail(what, "(0.1.35.1:", show(old) + ")")
    if step in ("stays", "minimised and back") and not h: fail(what)
    if step in ("allowed", "corner", "key and button"):
        if window == "channel" and strict and h: fail(what, "(its page leaves a strip)")
        if window != "channel" and not h: fail(what)
    if window in ("main", "started", "second monitor", "Mixer") and step in ("maximise button", "double click", "restored", "and back") and not h: fail(what)
    if step in ("restored", "and back") and new and t.get((sc, window, "maximise button" if step == "restored" else "double click"), {}).get("head", ("",))[0] != new[1]: fail(what, "(not the size before)")
need = {("1", w, "corner") for w in ("control", "channel", "effect", "settings", "main", "second monitor", "Mixer")} | {("2", w, "corner") for w in ("control", "channel", "effect", "settings", "main", "Mixer")} | {("1", "started", "maximise button"), ("2", "started", "maximise button")}
for k in sorted(need):
    if "head" not in t.get(k, {}): fail("did not run:", *k)
def own(who):
    f = out / f"check-1-{who}" / "check.txt"; return f.read_text(errors="replace").splitlines() if f.exists() else []
new, old = own("head"), own("base"); before = {l.split(" (")[0] for l in old if l.startswith("FAIL")}
for l in new:
    if "window manager" in l: print("   ", l)
    if l.startswith("FAIL") and (l.split(" (")[0] not in before or "window manager" in l): fail(l)
print(f"LYNX's own window check: {len(new)} lines, {sum(l.startswith('FAIL') for l in new)} red (the base {len(before)})")
if not any(l.startswith("round190xm=") for l in new): fail("LYNX's own window check did not come to its end")
if sum("window manager" in l for l in new) < 6: fail("LYNX's own window check did not come to the resize hint")
for f in sorted(out.glob("told-*.txt")): print(f.read_text(), end="")
if not t: bad = 8
print("RESULT", {0: "GREEN", 1: "RED"}.get(bad, "NOTHING IS KNOWN")); sys.exit(bad)
PY
    exit "${PIPESTATUS[0]}"
fi

who="$2" case="$3" sc="$4" n="$5"; app="$APP"; [[ "$who" != base ]] || app="$BASE_APP"; [[ "$who" != rel ]] || app="$REL_APP"
O="$OUT/$case-$sc-$who"; T="$(mktemp -d)"; mkdir -p "$O" "$T/.config" "$T/run"; chmod 700 "$T/run"; helpers=(); a=""
trap 'kill -9 ${a:+"$a"} "${helpers[@]}" 2> /dev/null; rm -rf "$T"' EXIT
export HOME="$T" XDG_CONFIG_HOME="$T/.config" XDG_RUNTIME_DIR="$T/run" LIBGL_ALWAYS_SOFTWARE=1 LYNX_OFFLINE=1 LYNX_NO_FL=1 DISPLAY=":$n"
if [[ "$case" == two ]]; then
    cat > "$T/x.conf" <<'XORG'
Section "Device"
    Identifier "d"
    Driver "dummy"
    VideoRam 256000
    Option "VirtualHeads" "2"
EndSection
Section "Monitor"
    Identifier "m"
    HorizSync 5.0-1000.0
    VertRefresh 5.0-200.0
    Modeline "1920x1200" 193.25 1920 2056 2256 2592 1200 1203 1209 1245
EndSection
Section "Screen"
    Identifier "s"
    Device "d"
    Monitor "m"
    DefaultDepth 24
    SubSection "Display"
        Depth 24
        Modes "1920x1200"
        Virtual 3840 1200
    EndSubSection
EndSection
XORG
    Xorg ":$n" -noreset -nolisten tcp -config "$T/x.conf" -logfile "$O/xorg.log" > "$O/x.log" 2>&1 & helpers+=($!); sleep 4
    xrandr --newmode l 193.25 1920 2056 2256 2592 1200 1203 1209 1245; for m in DUMMY0 DUMMY1; do xrandr --addmode "$m" l; done
    xrandr --output DUMMY0 --mode l --pos 0x0 --primary --output DUMMY1 --mode l --pos 1920x0; sleep 1
else
    Xvfb ":$n" -screen 0 "$((1920 * sc))x$((1200 * sc))x24" -nolisten tcp > "$O/x.log" 2>&1 & helpers+=($!); sleep 2
fi
printf 'Gdk/WindowScalingFactor %s\nGdk/UnscaledDPI 98304\nXft/DPI %s\n' "$sc" "$((98304 * sc))" > "$T/xs"; xsettingsd -c "$T/xs" > /dev/null 2>&1 & helpers+=($!)
# the maximise button's place from the frame's right edge, and the title bar's height, both at 100 %
mod=alt btn=3 off=0 bar=20
case "$wm" in
    gnome-shell) mod=super btn=2 off=52 bar=37; export XDG_CURRENT_DESKTOP=GNOME XDG_SESSION_TYPE=x11
        run="gsettings set org.gnome.desktop.interface scaling-factor $sc; gsettings set org.gnome.shell welcome-dialog-last-shown-version 99; gsettings set org.gnome.desktop.wm.preferences button-layout ':minimize,maximize,close'; exec gnome-shell --x11" ;;
    cinnamon) off=52 bar=37; export XDG_CURRENT_DESKTOP=X-Cinnamon XDG_SESSION_TYPE=x11
        run="gsettings set org.cinnamon.desktop.interface scaling-factor $sc; gsettings set org.cinnamon.desktop.wm.preferences theme Mint-Y; exec cinnamon --replace" ;;
    kwin) mod=super off=54 bar=40; run="exec kwin_x11" ;;
    xfwm4) off=39 bar=29; run="exec xfwm4" ;;
    openbox) off=27; run="exec openbox --sm-disable" ;;
esac
dbus-run-session -- bash -c "$run" > "$O/wm.log" 2>&1 & helpers+=($!)
for i in {1..45}; do sleep 1; xprop -root _NET_SUPPORTING_WM_CHECK 2> /dev/null | grep -q 0x && break; done; sleep 10; xdotool key Escape; sleep 1

geo() { # x y w h, the frame's left right top bottom
    local f; f="$(xprop -id "$1" _NET_FRAME_EXTENTS 2> /dev/null | sed 's/.*= *//; s/,//g')"; [[ "$f" =~ ^[0-9] ]] || f="0 0 0 0"
    echo "$(xwininfo -id "$1" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x+0, y+0, w+0, h+0}') $f"
}
size() { set -- $(geo "$1"); echo "$3x$4"; }
place() { set -- $(geo "$1"); echo "$3x$4 at $1,$2"; }
say() { echo "$who | $sc | $1 | $2 | $3 | $4 | ${5:-}" | tee -a "$O/rows.txt" >> "$OUT/table.txt"; }
drag() { # <x> <y> <dx> <dy> <button>
    xdotool mousemove "$1" "$2"; sleep 0.5; xdotool mousedown "$5"
    for k in 1 2 3 4 5 6 7 8; do xdotool mousemove $(($1 + $3 * k / 8)) $(($2 + $4 * k / 8)); sleep 0.08; done; sleep 0.3; xdotool mouseup "$5"; sleep 1.2
}
corner() { # <name> <window>
    local w="$2" a b at; a="$(size "$w")"
    for at in 0 3 7 -3; do set -- "$1" "$w" $(geo "$w"); drag $(($3 + $5 + $8 + at)) $(($4 + $6 + ${10} + at)) $((-160 * sc)) $((-120 * sc)) 1; b="$(size "$w")"; [[ "$a" == "$b" ]] || break; done; say "$1" corner "$a" "$b"
}
title() { # <window> <double>: a click on the maximise button, or two on the title bar
    local w="$1" two="${2:-}"; set -- $(geo "$w"); local x=$(($1 + $3 + $6 - off * $7 / bar)); [[ -z "$two" ]] || x=$(($1 + $3 / 3))
    xdotool mousemove "$x" $(($2 - $7 / 2)); sleep 0.8; if [[ -n "$two" ]]; then xdotool click --repeat 2 --delay 90 1; else xdotool click 1; fi; sleep 2
}
maximise() { # <name> <window>
    local a b; a="$(size "$2")"; title "$2"; b="$(size "$2")"; say "$1" "maximise button" "$a" "$b"
    [[ "$a" == "$b" ]] || { import -window root "$O/$1-max.png"; title "$2" x; say "$1" restored "$b" "$(size "$2")"; }
    a="$(size "$2")"; title "$2" x; b="$(size "$2")"; say "$1" "double click" "$a" "$b"; [[ "$a" == "$b" ]] || { title "$2" x; say "$1" "and back" "$b" "$(size "$2")"; }
}
measure() { # <name> <window>
    local name="$1" w="$2" a; xdotool windowactivate "$w"; sleep 1
    { echo "== $name: $(xdotool getwindowname "$w")"; xprop -id "$w" _NET_WM_ALLOWED_ACTIONS _MOTIF_WM_HINTS WM_NORMAL_HINTS _NET_FRAME_EXTENTS _NET_WM_WINDOW_TYPE; } >> "$O/hints.txt"
    say "$name" allowed "" "$(xprop -id "$w" _NET_WM_ALLOWED_ACTIONS | grep -oE 'RESIZE|MAXIMIZE_HORZ' | sort | tr '\n' ' ')"
    import -window root "$O/$name.png"; corner "$name" "$w"; import -window root "$O/$name-corner.png"
    a="$(size "$w")"; set -- $(geo "$w"); xdotool mousemove $(($1 + $3 * 3 / 4)) $(($2 + $4 * 3 / 4)) keydown "$mod"; drag $(($1 + $3 * 3 / 4)) $(($2 + $4 * 3 / 4)) $((-100 * sc)) $((-80 * sc)) "$btn"; xdotool keyup "$mod"
    say "$name" "key and button" "$a" "$(size "$w")" "$mod + button $btn"; maximise "$name" "$w"; import -window root "$O/$name-end.png"
}
stays() { # <name> <window>: 5 s left alone, then the mouse over it (JUCE makes a new picture then, issue #582)
    local a; a="$(place "$2")"; sleep 5; set -- "$1" "$2" $(geo "$2"); for k in 1 2 3 4 5; do xdotool mousemove $(($3 + $5 * k / 6)) $(($4 + $6 * k / 6)); sleep 0.4; done; sleep 1; say "$1" stays "$a" "$(place "$2")"
}
main() { local i id=""; for i in {1..60}; do sleep 1; id="$(xdotool search --onlyvisible --name 'LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 12; echo "$id"; }
all() { xdotool search --onlyvisible --name '.' 2> /dev/null | sort; }
newest() { comm -13 <(echo "$1") <(all) | while read -r w; do set -- $(geo "$w"); (($3 > 150 && $7 > 0)) && echo "$w"; done | tail -n 1; } # (a window with a title bar that was not there before)

if [[ "$case" == check ]]; then
    LYNX_PROFILE_DIR="$T/p" timeout 420 "$app" --round190xmtest "$O/check.txt" - win > "$O/check.log" 2>&1; exit 0
fi
if [[ "$case" == start ]]; then # as a user starts it
    LYNX_PROFILE_DIR="$T/p" "$app" > "$O/app1.log" 2>&1 & a=$!; id="$(main)"; import -window root "$O/start1.png"
    [[ -n "$id" ]] || { echo "$who $case $sc: no main window" >> "$OUT/told-$case-$sc-$who.txt"; exit 0; }
    say started "comes up" "$((1920 * sc))x$((1200 * sc))" "$(place "$id")" "$(xprop -id "$id" _NET_WM_STATE | grep -oE 'MAXIMIZED_HORZ')"
    x="$(size "$id")"; title "$id"; y="$(size "$id")"; say started "maximise button" "$x" "$y"; [[ "$x" == "$y" ]] || { import -window root "$O/start1-smaller.png"; title "$id" x; say started "restored" "$y" "$(size "$id")"; }
    stays started "$id"
    wmctrl -i -c "$id"; for i in {1..40}; do sleep 0.5; kill -0 "$a" 2> /dev/null || break; done; kill "$a" 2> /dev/null; sleep 1; kill -9 "$a" 2> /dev/null
    f="$(find "$T/p" "$T/.config" -name 'workspace*.txt' 2> /dev/null | head -n 1)"; cp "$f" "$O/workspace-before.txt" 2> /dev/null; sed -i -E 's/^panel mixer [01] [01] [01] /panel mixer 1 0 1 /' "$f" 2> /dev/null; cp "$f" "$O/workspace.txt" 2> /dev/null # (the Mixer shown, in a window of its own)
    LYNX_PROFILE_DIR="$T/p" "$app" > "$O/app2.log" 2>&1 & a=$!; id="$(main)"; import -window root "$O/start2.png"
    w="$(xdotool search --onlyvisible --name '^LYNX SHARE - Mixer' 2> /dev/null | tail -n 1)"; [[ -z "$w" ]] || { measure Mixer "$w"; stays Mixer "$w"; }; exit 0
fi
[[ "$case" == two ]] || { python3 -I "$(dirname "$0")/x11window.py" control 400 0 0 "$sc" & c=$!; helpers+=("$c"); sleep 3; w="$(xdotool search --onlyvisible --name '^control$' | tail -n 1)"; measure control "$w"; kill "$c"; sleep 1; }
LYNX_PROFILE_DIR="$T/p" LYNX_TEST_MODE=1 "$app" "$DEMO" > "$O/app.log" 2>&1 & a=$!; id="$(main)"; [[ -n "$id" ]] || { echo "$who $case $sc: no main window" >> "$OUT/told-$case-$sc-$who.txt"; exit 0; }
if [[ "$case" == two ]]; then # its middle on the second monitor
    xdotool windowmove "$id" 2060 60; sleep 2; measure "second monitor" "$id"; stays "second monitor" "$id"; say "second monitor" "where" "" "$(place "$id")"; exit 0
fi
at() { set -- $(geo "$id") "$1" "$2"; xdotool mousemove $(($1 + $9 * sc)) $(($2 + ${10} * sc)); sleep 0.5; xdotool click 1; sleep 2; } # (in the main window at 100 %)
own() { [[ -z "$2" ]] && { import -window root "$O/no-$1.png"; return; }; measure "$1" "$2"; stays "$1" "$2"; xdotool windowclose "$2"; sleep 1.5; }
xdotool windowactivate "$id"; sleep 1; b="$(all)"; at 713 284; own channel "$(newest "$b")"
xdotool windowactivate "$id"; sleep 1; xdotool key F9; sleep 2; at 1400 794; at 386 660; import -window root "$O/mixer.png"; b="$(all)"; at 1473 710; own effect "$(newest "$b")"
xdotool windowactivate "$id"; sleep 1; b="$(all)"; xdotool key F10; sleep 4; own settings "$(newest "$b")"
xdotool windowmove "$id" $((60 * sc)) $((60 * sc)); sleep 1; measure main "$id"; stays main "$id"
x="$(place "$id")"; xdotool windowminimize "$id"; sleep 4; wmctrl -i -a "$id"; sleep 2; say main "minimised and back" "$x" "$(place "$id")"; import -window root "$O/end.png"
kill -0 "$a" 2> /dev/null || echo "$who $case $sc: LYNX went away" >> "$OUT/told-$case-$sc-$who.txt"
exit 0
