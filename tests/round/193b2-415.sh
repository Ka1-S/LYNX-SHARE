#!/usr/bin/env bash
# Issue #415 (round 193b2): the running app, every frame of the screen: the Playlist's "+" menu opened and closed four times, the
# main window pulled larger in eight steps, a tool window (Settings) opened, closed and opened again; with the release 0.1.35.1,
# the base and this commit, without a compositor (openbox) and with one (xfwm4's, KWin's).
set -uo pipefail
here="$PWD/tests/round"
{ sudo apt-get update -qq; sudo apt-get install -y -qq openbox xfwm4 xfconf kwin-x11 dbus-x11 x11-utils xdotool imagemagick; } > "$OUT/install.log" 2>&1
curl -fsSL -o "$TMPDIR/release.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz
mkdir -p "$TMPDIR/release"; tar -xzf "$TMPDIR/release.tar.gz" -C "$TMPDIR/release"
RELEASE_APP="$(find "$TMPDIR/release" -name LYNX -type f | head -n 1)"
n=230
watch() { rm -f "$TMPDIR/stop"; python3 -I "$here/screenwatch.py" "$1" "$2" "$3" "$4" "$TMPDIR/stop" "$OUT/$5.txt" "$TMPDIR/$5" & w=$!; sleep 0.6; }
watched() { touch "$TMPDIR/stop"; wait "$w"; for f in "$TMPDIR/$1"-*.ppm; do [[ -e "$f" ]] && convert "$f" "$OUT/$(basename "${f%.ppm}").png"; done; rm -f "$TMPDIR/$1"-*.ppm; }
where() { # <window> <letter>: its client area from the X server (the runner's xdotool counts the frame twice)
    xwininfo -id "$1" | awk -v p="$2" '/Absolute upper-left X/{print p "X=" $4} /Absolute upper-left Y/{print p "Y=" $4} /Width:/{print p "WIDTH=" $2} /Height:/{print p "HEIGHT=" $2}'
}
drive() { # <name> <program>: on $DISPLAY
    local name="$1" home="$TMPDIR/home-$1"; mkdir -p "$home/.config" "$home/profile"
    HOME="$home" XDG_CONFIG_HOME="$home/.config" LYNX_PROFILE_DIR="$home/profile" LYNX_OFFLINE=1 LYNX_NO_FL=1 LYNX_TEST_MODE=1 "$2" > "$OUT/$name-app.log" 2>&1 & local a=$!
    local id=""; for i in {1..40}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -n "$id" ]] && break; done; sleep 15
    [[ -n "$id" ]] || { echo "$name: no window"; kill "$a"; return 1; }
    xdotool windowsize "$id" 1200 700; sleep 1; xdotool windowmove "$id" 60 60; sleep 2
    eval "$(where "$id" g)"; echo "$name: window $gX,$gY $gWIDTH x $gHEIGHT"
    import -window root "$OUT/$name-start.png"
    watch $((gX + 380)) $((gY + 126)) 420 420 "$name-menu"
    for i in 1 2 3 4; do xdotool mousemove $((gX + 391)) $((gY + 134)); sleep 0.3; xdotool click 1; sleep 0.7; [[ $i == 1 ]] && import -window root "$OUT/$name-open.png"; xdotool key Escape; sleep 0.6; done
    watched "$name-menu"
    watch $((gX + 600)) $((gY + 400)) 640 420 "$name-grow"
    for s in 1 2 3 4 5 6 7 8; do xdotool windowsize "$id" $((1200 + 24 * s)) $((700 + 12 * s)); sleep 0.15; done; sleep 0.6
    watched "$name-grow"
    watch $((gX + 300)) $((gY + 150)) 600 400 "$name-settings"
    xdotool windowfocus "$id"; sleep 0.5
    for i in 1 2; do xdotool key ctrl+comma; sleep 3; import -window root "$OUT/$name-settings-$i.png"; xdotool key ctrl+w; sleep 1; xdotool windowfocus "$id"; sleep 0.3; done
    watched "$name-settings"
    # a tool window of its own pulled larger
    xdotool windowfocus "$id"; sleep 0.3; xdotool key ctrl+comma; sleep 3; local tool; tool="$(xdotool getactivewindow 2> /dev/null)"
    if [[ -n "$tool" && "$tool" != "$id" ]]; then
        eval "$(where "$tool" t)"
        watch $((tX + 200)) $((tY + 200)) 600 400 "$name-toolgrow"
        for s in 1 2 3 4 5 6; do xdotool windowsize "$tool" $((tWIDTH + 20 * s)) $((tHEIGHT + 10 * s)); sleep 0.2; done; sleep 0.6
        watched "$name-toolgrow"
    else echo "$name: no tool window"; fi
    kill "$a"; wait "$a" 2> /dev/null
}
on() { # <name> <command...>: that window manager on a screen of its own
    local wm="$1"; shift
    for who in release base head; do
        local bin="$APP"; [[ $who == base ]] && bin="${BASE_APP:-}"; [[ $who == release ]] && bin="$RELEASE_APP"
        [[ -n "$bin" ]] || continue
        n=$((n + 1)); Xvfb ":$n" -screen 0 1600x1000x24 +extension Composite -nolisten tcp > "$TMPDIR/xvfb$n.log" 2>&1 & local x=$!; sleep 2
        xsetroot -display ":$n" -solid '#ffffff' 2> /dev/null
        DISPLAY=":$n" dbus-run-session -- "$@" > "$OUT/wm-$wm-$who.log" 2>&1 & local m=$!; sleep 6
        DISPLAY=":$n" drive "$who-$wm" "$bin"
        kill "$m" "$x" 2> /dev/null; sleep 1
    done
}
on openbox openbox
on xfwm4 bash -c 'xfconf-query -c xfwm4 -p /general/use_compositing -n -t bool -s true; exec xfwm4 --compositor=on'
mkdir -p "$TMPDIR/kwin"; printf '[Compositing]\nEnabled=true\nBackend=XRender\nOpenGLIsUnsafe=false\n' > "$TMPDIR/kwin/kwinrc"
on kwin env XDG_CONFIG_HOME="$TMPDIR/kwin" QT_QPA_PLATFORM=xcb LIBGL_ALWAYS_SOFTWARE=1 kwin_x11
# a dark frame: what changed is one single colour, LYNX's window background (#15161a), over more than a label's size
python3 -I - "$OUT" <<'PY' | tee "$OUT/flashes.txt"
import pathlib, re, sys
out = pathlib.Path(sys.argv[1]); bad = 0; opened = {}
for f in sorted(out.glob("*-*-menu.txt")) + sorted(out.glob("*-*-grow.txt")) + sorted(out.glob("*-*-toolgrow.txt")) + sorted(out.glob("*-*-settings.txt")):
    lines = f.read_text().splitlines(); dark = []
    for l in lines[1:]:
        m = re.search(r"stood +([\d.]+) ms +changed (\d+)x(\d+) at \S+ (\d+) colours, ([\d.]+) % #(\w+)", l)
        if m and int(m[2]) >= 60 and int(m[3]) >= 60 and float(m[5]) >= 99 and m[6] == "15161a": dark.append(float(m[1]))
    print(f"{f.stem:28} {len(lines) - 1:3} pictures, dark {len(dark):2} times" + (f", {min(dark):.1f} to {max(dark):.1f} ms" if dark else ""))
    # (Settings: dark while it opens is #337's repair; at its closing it isn't meant)
    if f.stem.endswith(("menu", "grow")):
        if f.stem.startswith("head") and (dark or (len(lines) < 6 and "openbox" in f.stem)): bad = 1
        if f.stem in ("release-openbox-menu", "release-openbox-grow", "release-openbox-toolgrow") and not dark: bad = 1; print("the release shows no flash here: this proves nothing")
print("RESULT", "RED" if bad else "GREEN"); sys.exit(bad)
PY
bad="${PIPESTATUS[0]}"
# the app's own checks of both issues, on this screen (openbox) and on a bare one
for how in wm bare; do
    run=(); [[ $how == wm ]] || run=(xvfb-run -a -s "-screen 0 1600x900x24")
    for c in round190vmtest issues330sktest; do
        "${run[@]}" timeout 900 "$APP" "--$c" "$OUT/app-$how-$c.txt" > /dev/null 2>&1; e=$?; echo "$c $how exit $e"; grep '#415\|337\|^FAIL' "$OUT/app-$how-$c.txt"; [[ $e == 0 ]] || bad=1
    done
done
exit "$bad"
