#!/usr/bin/env bash
# Round 193b, issue #581: a channel's own window under real window managers (Linux Mint 22's Muffin, Ubuntu 24.04's Mutter, KWin,
# xfwm4, openbox, none) at 100, 200 and 300 %, in a container: opened, its two tabs, Scaling, a size asked from outside,
# maximised, tiled, on the other half of the screen, closed and opened again. After every step each LYNX window's real size and the
# size limits it tells are read from the X server. Red: a head's window lower than its page, a limit above 32767, or a size
# another than the base's at 100 %. A plain window with LYNX's new largest size has to be maximised and tiled like one without any. With LYNX_CI_BASE the base's collapse at 200 % has to show (else this proves nothing).
# Exit 8: no container, or Muffin did not start: nothing is known.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
if [[ -z "${I581_INSIDE:-}" ]]; then
    command -v docker > /dev/null || exit 8
    docker run --rm --user root --ipc host -e I581_INSIDE=1 -e APP="$APP" -e BASE_APP="${BASE_APP:-}" -e OUT=/out -e I581_RUNS="${I581_RUNS:-}" \
        -v "$OUT:/out" -v "$(dirname "$(dirname "$APP")")":"$(dirname "$(dirname "$APP")")":ro -v "$here:/round:ro" ubuntu:24.04 bash /round/193b-i581.sh
    rc=$?; sudo chmod -R a+rwX "$OUT" 2> /dev/null; exit "$rc"
fi
if ! command -v muffin > /dev/null; then
    export DEBIAN_FRONTEND=noninteractive; apt-get update -qq > /dev/null 2>&1; apt-get install -y -qq ca-certificates curl gnupg > /tmp/first.log 2>&1 || tail -n 5 /tmp/first.log
    curl -fsSL -o /tmp/key.deb http://packages.linuxmint.com/pool/main/l/linuxmint-keyring/linuxmint-keyring_2022.06.21_all.deb
    echo "b71be690c543112ea7b65f43e9bbce9a3f17dd5cc784074858f0824154942a99  /tmp/key.deb" | sha256sum -c > /dev/null && dpkg -i /tmp/key.deb > /tmp/key.log 2>&1 || { echo "no Mint keyring"; cat /tmp/key.log; exit 8; }
    echo 'deb http://packages.linuxmint.com zena main upstream import backport' > /etc/apt/sources.list.d/mint.list
    printf 'Package: *\nPin: origin packages.linuxmint.com\nPin-Priority: 700\n' > /etc/apt/preferences.d/mint; apt-get update -qq > /tmp/apt.log 2>&1
    apt-get install -y -qq --no-install-recommends muffin cinnamon-settings-daemon cinnamon-desktop-data cinnamon-common mint-themes mutter kwin-x11 breeze xfwm4 openbox xvfb xdotool \
        wmctrl x11-utils x11-xserver-utils xsettingsd imagemagick dbus-x11 libglib2.0-bin libgl1-mesa-dri libasound2t64 fonts-dejavu-core python3-minimal >> /tmp/apt.log 2>&1 || { tail -n 5 /tmp/apt.log; exit 8; }
fi
dpkg-query -W muffin mutter kwin-x11 xfwm4 openbox 2> /dev/null
export LIBGL_ALWAYS_SOFTWARE=1; n=${I581_DISPLAY:-60}
shot() { [[ "$wm-$sc" != muffin-* && "$1" != open && "$1" != start ]] || import -window root "$O/$1.png"; }
kick() { xdotool search --onlyvisible --name '^Kick' 2> /dev/null | tail -n 1; }
where() { xwininfo -id "$1" | awk '/Absolute upper-left X/{print "wx="$4} /Absolute upper-left Y/{print "wy="$4} /Width:/{print "ww="$2} /Height:/{print "wh="$2}'; }
step() { # <name>: the window's size and the largest limit any of LYNX's windows tells
    local w most; w="$(kick)"; ww=0; wh=0; [[ -z "$w" ]] || eval "$(where "$w")"
    most="$(for i in $(xwininfo -root -tree 2> /dev/null | awk '/"LYNX"\)/{print $1}'); do xprop -id "$i" WM_NORMAL_HINTS 2> /dev/null; done | awk '/maximum size|minimum size/{for (i = 5; i <= NF; ++i) if ($i + 0 > m) m = $i + 0} END{printf "%.0f", m}')"
    echo "$who $wm $sc $1 $ww $wh $most" | tee -a "$OUT/sizes.txt"; shot "$1"
}
at() { eval "$(where "$(kick)")"; xdotool mousemove $((wx + $1 * ui)) $((wy + $2 * ui)); }  # (points of the page at its first size)
press() { at "$1" "$2"; sleep 0.3; xdotool click 1; sleep 1; }
scaling() { press 10 23; at 52 527; sleep 0.8; at 400 527; sleep 0.3; at 565 "$1"; sleep 0.4; shot "$2-menu"; xdotool click 1; sleep 1.2; }
rack() { eval "$(where "$1")"; xdotool mousemove $((wx + 1425 * $2 / 2)) $((wy + 328 * $2 / 2)); sleep 0.7; xdotool click 1; } # <main window> <scale>: Kick's button in the Channel rack
open() {
    local id="$1" f; for f in $sc 1; do
        rack "$id" "$f"
        for i in {1..12}; do sleep 0.3; [[ -z "$(kick)" ]] || { ui=$f; sleep 1.5; return 0; }; done
    done; return 1
}
plain() { # a window without LYNX, with its new largest size and with none: maximised, tiled
    local kind id size; for kind in "new 32767 32703" "none 0 0"; do
        set -- $kind; python3 -I "$here/x11window.py" "plain-$1" 12 "$2" "$3" & sleep 1.5; id="$(xdotool search --name "^plain-$1\$" | tail -n 1)"
        for step in maximised tiled; do
            wmctrl -i -a "$id"; sleep 0.4
            if [[ $step == tiled ]]; then wmctrl -i -r "$id" -b remove,maximized_vert,maximized_horz; sleep 0.6; xdotool key super+Left; else wmctrl -i -r "$id" -b add,maximized_vert,maximized_horz; fi
            sleep 1; eval "$(where "$id")"; echo "plain-$1 $wm $sc $step $ww $wh 0" | tee -a "$OUT/sizes.txt"
        done; wait $!
    done
}
one() { # <who> <app> <window manager> <scale>
    who="$1" wm="$3" sc="$4" ui="$4"; local app="$2" id="" helpers=() a T; n=$((n + 1)); O="$OUT/$who-$wm-$sc"; T="$(mktemp -d)"; mkdir -p "$O" "$T/.config" "$T/profile"
    Xvfb ":$n" -screen 0 "$((1920 * sc))x$((1200 * sc))x24" -nolisten tcp > "$O/xvfb.log" 2>&1 & helpers+=($!); sleep 2; export DISPLAY=":$n"
    printf 'Gdk/WindowScalingFactor %s\nGdk/UnscaledDPI 98304\nXft/DPI %s\n' "$sc" "$((98304 * sc))" > "$T/xs"; xsettingsd -c "$T/xs" > /dev/null 2>&1 & helpers+=($!)
    case "$wm" in
        muffin) dbus-run-session -- bash -c "gsettings set org.cinnamon.desktop.interface scaling-factor $sc; gsettings set org.cinnamon.desktop.wm.preferences theme Mint-Y; exec muffin --x11" ;;
        mutter) dbus-run-session -- bash -c "gsettings set org.gnome.desktop.interface scaling-factor $sc; exec mutter --x11" ;;
        kwin) dbus-run-session -- kwin_x11 ;;
        xfwm4) dbus-run-session -- xfwm4 ;;
        openbox) openbox ;;
        none) sleep 600 ;;
    esac > "$O/wm.log" 2>&1 & helpers+=($!)
    sleep 6; [[ "$wm" == none ]] || xprop -root _NET_SUPPORTING_WM_CHECK | grep -q 0x || { echo "$wm did not start"; tail -n 3 "$O/wm.log"; }
    # JUCE takes the desktop's scale only where the root window has a work area; a session has it, KWin alone or no window manager may not
    if ! xprop -root _NET_WORKAREA | grep -q '=.*[0-9]'; then
        echo "$who $wm $sc: no _NET_WORKAREA, set here"; xprop -root -f _NET_WORKAREA 32c -set _NET_WORKAREA "0, 0, $((1920 * sc)), $((1200 * sc))"
    fi
    HOME="$T" XDG_CONFIG_HOME="$T/.config" LYNX_PROFILE_DIR="$T/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 "$app" > "$O/app.log" 2>&1 & a=$!
    for i in {1..50}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 12
    shot start; open "$id"; step open
    if [[ -n "$(kick)" ]]; then
        eval "$(where "$(kick)")"
        if ((wh > 50)); then
            press 87 22; step misc; press 42 22; step plug
            scaling 552 scale150; step scale150
        fi
        xdotool windowsize "$(kick)" $((600 * ui)) $((222 * ui)); sleep 1; step asked
        wmctrl -i -r "$(kick)" -b add,maximized_vert,maximized_horz; sleep 1; step maximised
        wmctrl -i -r "$(kick)" -b remove,maximized_vert,maximized_horz; sleep 1; step restored
        wmctrl -i -a "$(kick)"; sleep 0.5; xdotool key super+Left; sleep 1; step tiled; xdotool key super+Right; sleep 1.5; xdotool key super+Down; sleep 1 # (KWin joins two of these within a second)
        xdotool windowmove "$(kick)" $((1100 * sc)) $((300 * sc)); sleep 1; step moved
        wmctrl -i -c "$(kick)"; sleep 1.5
        if [[ "$wm" == none && -n "$(kick)" ]]; then rack "$id" "$ui"; sleep 1.5; fi # (nothing there closes a window: Kick's button does)
        [[ -z "$(kick)" ]] || echo "$who $wm $sc: did not close"
        open "$id"; step reopened
    fi
    # (openbox died with signal 11 in a monkey run of 0.1.36: a window manager that goes away here is red)
    [[ "$wm" == none ]] || timeout 5 wmctrl -m > /dev/null 2>&1 || { echo "$who $wm $sc: the window manager is gone"; echo "$who $wm $sc wm-gone 0 0 0" >> "$OUT/sizes.txt"; tail -n 3 "$O/wm.log"; }
    if [[ "$who" == head && "$wm" != none ]]; then plain; fi
    kill -0 "$a" 2> /dev/null || { echo "$who $wm $sc: LYNX is gone"; echo "$who $wm $sc gone 0 0 0" >> "$OUT/sizes.txt"; }
    kill "$a"; wait "$a"
    if [[ "$sc" == 2 ]]; then # LYNX's own check of the windows (#487, #499, #581) under this window manager
        HOME="$T" XDG_CONFIG_HOME="$T/.config" LYNX_PROFILE_DIR="$T/profile2" LYNX_OFFLINE=1 LYNX_NO_FL=1 timeout 200 "$app" --round190xmtest "$O/round190xm.txt" - win > "$O/round190xm.log" 2>&1
        echo "$who $wm $sc round190xm exit $?: $(grep -c '^ok' "$O/round190xm.txt") ok; $(grep '^FAIL' "$O/round190xm.txt" | cut -c1-230 | head -n 8)" | tee -a "$OUT/checks.txt"
    fi
    kill "${helpers[@]}" 2> /dev/null; sleep 1; kill -9 "$a" "${helpers[@]}" 2> /dev/null; wait 2> /dev/null; rm -rf "$T"
}
: > "$OUT/sizes.txt"; : > "$OUT/checks.txt"
for r in ${I581_RUNS:-muffin:1 muffin:2 muffin:3 mutter:1 mutter:2 mutter:3 kwin:1 kwin:2 xfwm4:1 xfwm4:2 openbox:1 openbox:2 none:1 none:2 none:3}; do
    [[ -z "${BASE_APP:-}" ]] || one base "$BASE_APP" "${r%:*}" "${r#*:}"; one head "$APP" "${r%:*}" "${r#*:}"
done
python3 -I - "$OUT/sizes.txt" "${BASE_APP:+base}" <<'PY' | tee "$OUT/verdict.txt"
import sys
rows = [l.split() for l in open(sys.argv[1])]; got = {(r[0], r[1], r[2], r[3]): (int(r[4]), int(r[5]), int(r[6])) for r in rows}; bad = 0
for (who, wm, sc, step), (w, h, most) in got.items():
    why = []
    if who == "head":
        if h < 100: why.append("no page")
        if most > 32767 or most == 0: why.append(f"a limit of {most}")
        old = got.get(("base", wm, sc, step))
        if sc == "1" and old and old[:2] != (w, h): why.append(f"the base has {old[0]} x {old[1]}")
    if why: bad = 1; print("FAIL", who, wm, sc + "00 %", step, f"{w} x {h}:", ", ".join(why))
for (who, wm, sc, step), (w, h, _) in got.items():
    free = got.get(("plain-none", wm, sc, step))
    if who == "plain-new" and free and (w, h) != free[:2]: bad = 1; print("FAIL a plain window,", wm, sc + "00 %", step, f"{w} x {h}, without a largest size {free[0]} x {free[1]}")
import pathlib
def reds(folder): # LYNX's own window check there: its red lines, without the numbers
    f = pathlib.Path(sys.argv[1]).parent / folder / "round190xm.txt"
    lines = f.read_text(errors="replace").splitlines() if f.exists() else []
    if not any(l.startswith("round190xm=") for l in lines): return None # (it died on the way)
    return [l.split(" (")[0].strip() if "#581" not in l else l.strip() for l in lines if l.startswith("FAIL")]
for wm, sc in sorted({k[1:3] for k in got if k[0] == "head" and k[2] == "2" and k[1] != "none"}):
    new, old = reds(f"head-{wm}-{sc}"), reds(f"base-{wm}-{sc}")
    if new is None: bad = 1; print("FAIL no whole report of LYNX's own window check,", wm); continue
    for l in new:
        if "#581" in l or l not in (old or []): bad = 1; print("FAIL", wm, "200 %, new:", l)
    print(f"LYNX's own window check, {wm} 200 %: {len(new)} red (the base {len(old) if old is not None else '-'})")
if not any(k[0] == "head" and k[1] == "muffin" for k in got): bad = 8; print("Muffin did not run: nothing is known")
if sys.argv[2]:
    fell = sorted({f"{k[1]} {k[2]}00 %" for k, v in got.items() if k[0] == "base" and k[3] == "open" and v[1] < 50 and v[0] > 0})
    print("the base's window is a bare title bar with:", ", ".join(fell) or "none")
    if "muffin 200 %" not in fell: bad = bad or 1; print("FAIL the base shows no fault with Muffin at 200 %: this proves nothing")
print("RESULT", "GREEN" if bad == 0 else "RED"); sys.exit(bad)
PY
exit "${PIPESTATUS[0]}"
