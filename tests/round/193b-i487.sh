#!/usr/bin/env bash
# Round 193b, issue #487 again: LYNX's own windows come back where the user put them on real desktops (GNOME Shell and Cinnamon with
# X11) and under Muffin, Mutter, KWin, xfwm4, openbox and none, in a container. For each: LYNX's own window check (Delay, a
# channel's window, a stand-in plugin, a real VST3, places that had sunk off the screen), then the running app: Kick's window moved,
# closed and opened four times (Cinnamon: 170 times more, 0.1.35.1 jumped by a title bar at 4 of 178), again after the title bar
# changed its height, and (GNOME) after the scale changed; meanwhile
# every picture of the screen's top left corner is kept. Red: a head's window that does not come back; a place another than the
# 0.1.35.1's where that was right; a check red in the head only. 0.1.35.1 has to sink in GNOME Shell (else this proves nothing).
# One run of 0.1.35.1 goes through xtrace (gnome-shell 200 %): what LYNX and the window manager ask of the window.
# i3 and sway (Wayland, LYNX through Xwayland, as in Hyprland), told to tile every window: they never grant a place. LYNX's own
# window check through xtrace there; red: a window of the head asks for a place or size more often after it was shown than the
# 0.1.35.1's do (4 more are allowed: a correction is made once, never in a loop), or the check doesn't end.
# Exit 8: no container, or GNOME Shell did not start: nothing is known.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
if [[ -z "${I487_INSIDE:-}" ]]; then
    command -v docker > /dev/null || exit 8
    docker run --rm --user root --ipc host -e I487_INSIDE=1 -e APP="$APP" -e OUT=/out -e I487_RUNS="${I487_RUNS:-}" \
        -v "$OUT:/out" -v "$(dirname "$(dirname "$APP")")":"$(dirname "$(dirname "$APP")")":ro -v "$here:/round:ro" ubuntu:24.04 bash /round/193b-i487.sh
    rc=$?; sudo chmod -R a+rwX "$OUT" 2> /dev/null; exit "$rc"
fi
plugin=/usr/lib/vst3/DragonflyRoomReverb.vst3
if [[ -z "${I487_ONE:-}" ]]; then
    export DEBIAN_FRONTEND=noninteractive; apt-get update -qq > /dev/null 2>&1; apt-get install -y -qq ca-certificates curl gnupg > /tmp/first.log 2>&1 || tail -n 5 /tmp/first.log
    curl -fsSL -o /tmp/key.deb http://packages.linuxmint.com/pool/main/l/linuxmint-keyring/linuxmint-keyring_2022.06.21_all.deb
    echo "b71be690c543112ea7b65f43e9bbce9a3f17dd5cc784074858f0824154942a99  /tmp/key.deb" | sha256sum -c > /dev/null && dpkg -i /tmp/key.deb > /tmp/key.log 2>&1 || { echo "no Mint keyring"; cat /tmp/key.log; exit 8; }
    echo 'deb http://packages.linuxmint.com zena main upstream import backport' > /etc/apt/sources.list.d/mint.list
    printf 'Package: *\nPin: origin packages.linuxmint.com\nPin-Priority: 700\n' > /etc/apt/preferences.d/mint; apt-get update -qq > /tmp/apt.log 2>&1
    apt-get install -y -qq --no-install-recommends gnome-shell cinnamon muffin cinnamon-settings-daemon cinnamon-desktop-data cinnamon-common mint-themes mutter kwin-x11 breeze xfwm4 openbox xvfb xdotool \
        dragonfly-reverb-vst3 python3-dbusmock i3-wm sway xwayland xtrace wmctrl x11-utils xsettingsd imagemagick dbus-x11 libglib2.0-bin libgl1-mesa-dri libasound2t64 fonts-dejavu-core adwaita-icon-theme procps python3 >> /tmp/apt.log 2>&1 || { tail -n 5 /tmp/apt.log; exit 8; }
    dpkg-query -W gnome-shell cinnamon muffin mutter kwin-x11 xfwm4 openbox i3-wm sway dragonfly-reverb-vst3 2> /dev/null; ls -d "$plugin" || ls /usr/lib/vst3
    rel=LYNX-0.1.35.1-beta-linux-x86_64; mkdir -p /tmp/rel
    curl -fsSL -o /tmp/rel.tar.gz "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/$rel.tar.gz" || exit 8
    echo "715610607cf63927a3b53a6f2e145728bda3fd55f41f9114dfbf2352d16f49b0  /tmp/rel.tar.gz" | sha256sum -c > /dev/null || { echo "another 0.1.35.1 than the published one"; exit 8; }
    tar -xzf /tmp/rel.tar.gz -C /tmp/rel; export REL_APP="/tmp/rel/$rel/LYNX"; [[ -x "$REL_APP" ]] || { echo "no LYNX in the published archive"; exit 8; }
    # the desktops want a system bus with a login manager on it
    mkdir -p /run/dbus; dbus-daemon --session --address=unix:path=/run/dbus/system_bus_socket --fork --nopidfile; export DBUS_SYSTEM_BUS_ADDRESS=unix:path=/run/dbus/system_bus_socket
    for t in logind upower accounts_service; do python3 -m dbusmock --system --template "$t" > "$OUT/mock-$t.log" 2>&1 & done; sleep 3
    : > "$OUT/places.txt"; : > "$OUT/checks.txt"; : > "$OUT/tiling.txt"; n=300; jobs=()
    asked="${I487_RUNS:-gnome-shell:1 gnome-shell:2 cinnamon:2 cinnamon:1 muffin:2 mutter:2 kwin:1 kwin:2 xfwm4:1 xfwm4:2 openbox:1 openbox:2 none:1 i3:1 sway:1}"
    # (what is compared with: the published 0.1.35.1, not only the commit before; round 193b, a step back had slipped through)
    for r in $asked; do
        jobs+=("rel ${r%:*} ${r#*:} $((++n))"); jobs+=("head ${r%:*} ${r#*:} $((++n))")
    done
    [[ " $asked " != *" gnome-shell:2 "* ]] || jobs+=("trace gnome-shell 2 $((++n))")
    printf '%s\n' "${jobs[@]}" | I487_ONE=1 xargs -P 2 -L 1 bash "$(dirname "$0")/193b-one.sh" 1500 "$0" # (two at a time: a runner has four processors)
    python3 -I - "$OUT" rel "$asked" <<'PY' | tee "$OUT/verdict.txt"
import pathlib, re, sys
out = pathlib.Path(sys.argv[1]); rel = bool(sys.argv[2]); asked = [a.split(":") for a in sys.argv[3].split()]; bad = 0; got = {}
for l in (out / "places.txt").read_text().splitlines():
    who, wm, sc, step, *at = l.split(); got.setdefault((who, wm, sc), {})[step] = tuple(map(int, at))
def fail(*w):
    global bad; bad = 1; print("FAIL", *w)
steps = lambda g, kind: [(s, g[s]) for s in g if s.startswith(kind + "-reopened")]
def report(who, wm, sc):
    f = out / f"{who}-{wm}-{sc}" / "check.txt"
    return f.read_text(errors="replace").splitlines() if f.exists() else []
line = lambda l: re.sub(r" \(.*", "", l) if "(#487" not in l else l[:l.index("(#487") + 5]
for (who, wm, sc), g in sorted(got.items()):
    if who == "trace": continue
    for kind in ("user", "quick1", "quick2", "often", "titlebar", "rescaled"):
        moved, back = g.get(kind + "-moved"), steps(g, kind)
        if kind == "often" and who == "head" and wm == "cinnamon" and not moved: fail(wm, sc + "00 %: the many reopenings did not run")
        if not moved:
            if who == "head" and (kind.startswith("quick") or kind == "rescaled" and wm == "gnome-shell" and sc == "1"): fail(wm, sc + "00 %", kind, "did not run")
            continue
        off = [at[1] - moved[1] for _, at in back]; side = [at[0] - moved[0] for _, at in back]
        if kind == "often": print(f"{who} {wm} {sc}00 %: {len(back)} more reopenings, {sum(map(bool, off))} of them at another place"); off, side = [v for v in off if v], [v for v in side if v]
        else: print(f"{who} {wm} {sc}00 % {kind}: moved to {moved[0]},{moved[1]}; back {off} lower, {side} to the right")
        # (openbox's frame is 1 px at each side: at 200 % half a point, and the window's place is in points)
        if who == "head" and wm != "none" and (len(back) < (150 if kind == "often" else 2) or any(off) or any(abs(v) > (wm == "openbox" and sc == "2") for v in side)): fail(wm, sc + "00 %", kind, "does not come back")
    if who != "head": continue
    if "user-moved" not in g: fail(wm, sc + "00 %: Kick's window was never open")
    if "gone" in g: fail(wm, sc + "00 %: LYNX or the window manager went away")
    old = got.get(("rel", wm, sc), {})
    # (Cinnamon, Muffin, Mutter, GNOME Shell and KWin 5: 0.1.35.1 itself isn't right there)
    if wm in ("xfwm4", "openbox", "none"):
        near = 3 if (wm, sc) == ("openbox", "2") else 0 # (its half point; 0.1.35.1 is 3 px beside the place asked for)
        for s, at in old.items():
            if s.startswith("user") and (s not in g or any(abs(a - b) > near for a, b in zip(g[s], at))): fail(wm, sc + "00 %", s, g.get(s), "0.1.35.1", at)
    new, was = report("head", wm, sc), report("rel", wm, sc); reds = [l for l in new if l.startswith("FAIL")]; before = {line(l) for l in was if l.startswith("FAIL")}
    if not any(l.startswith("round190xm=") for l in new): fail(wm, sc + "00 %: the window check did not end"); continue
    for l in reds:
        if line(l) not in before: fail(wm, sc + "00 %, check, red only in the head:", l[:260])
        elif "mapped " in l and "(0 maps)" not in l: fail(wm, sc + "00 %, check:", l[:260]) # (0.1.35.1's line has the rule before: no excuse)
    print(f"head {wm} {sc}00 %: window check {sum(l.startswith('ok') for l in new)} ok, {len(reds)} red (0.1.35.1 {len(before)}); hosted plugin {'opened' if any('hosted plugin' in l and l.startswith('ok') for l in new) else 'NOT opened'}")
    # the first window beside a main window without a title bar may be put right once: how late, and never invisible
    late = sorted({int(x) for l in new for x in re.findall(r"put right after (\d+) ms", l)}); print("  put right after it was shown:", late or "never")
    corner = lambda who: (out / f"{who}-{wm}-{sc}" / "corner.txt")
    for w in ("rel", "head"):
        if corner(w).exists(): print(f"  corner, {w}: {len(list((out / f'{w}-{wm}-{sc}').glob('corner*.ppm')))} different pictures")
# "mapped where it stays", from the numbers in every report: the drawn title bar's corner (the client less the frame drawn there, as the
# head's report has it) against the place the window was mapped at. The rule before compared the window manager's own window, in
# Muffin with an invisible border around it: told beside it
rose = False
for wm, sc in asked:
    drawn = re.search(r"got (\d+),(\d+)", "\n".join(report("head", wm, sc)))
    if wm not in ("cinnamon", "muffin") or not drawn: continue
    top, left = map(int, drawn.groups()); said = {}
    for who in ("rel", "head"):
        off = []; before = []
        for l in report(who, wm, sc):
            m = re.search(r"(opening \d): mapped where it stays.*?mapped (-?\d+) (-?\d+) (\d+) (\d+), then (-?\d+) (-?\d+) (\d+) (\d+); the client now (-?\d+) (-?\d+)", l)
            if m: v = list(map(int, m.groups()[1:])); off.append((v[8] - left - v[0], v[9] - top - v[1])); before.append(v[:4] == v[4:8])
            elif "plugin window: mapped once, where" in l: before.append(l.startswith("ok") if who == "rel" else bool(re.search(r"(\d+ \d+ \d+ \d+) then \1;", l)))
        said[who] = before; print(f"{who} {wm} {sc}00 %: title bar's corner less the place mapped at, openings 1 to 4: {off or 'nothing'} px")
        if who == "head" and (len(off) != 4 or any(o != (0, 0) for o in off[1:]) or off[0][0] or abs(off[0][1]) >= top): fail(wm, sc + "00 %: a window is not mapped where it stays:", off)
        if who == "rel" and sc == "2" and len(off) == 4 and any(o[1] < 0 for o in off[1:]): rose = True
    print(f"  (for information, the rule before, the window manager's own window: head {said['head'].count(False)} red of {len(said['head'])}, 0.1.35.1 {said['rel'].count(False)} of {len(said['rel'])}{', as in 0.1.35.1' if said['head'] == said['rel'] else ', NOT as in 0.1.35.1'})")
if any(wm in ("cinnamon", "muffin") and sc == "2" for wm, sc in asked) and not rose: fail("0.1.35.1 does not climb at 200 %: \"mapped where it stays\" proves nothing")
for wm, sc in asked:
    if wm not in ("i3", "sway") and ("head", wm, sc) not in got: fail(wm, sc + "00 %: did not run")
if not any(k[0] == "head" for k in got): bad = 8; print("nothing ran: nothing is known")
asks = {}
for l in (out / "tiling.txt").read_text().splitlines():
    who, wm, most, windows, end = l.split(); asks[(who, wm)] = (int(most), int(windows), end)
    print(f"{who} {wm}, every window tiled: at most {most} requests for a place or size by one window after it was shown, {windows} windows, the check {end}")
for wm in sorted({k[1] for k in asks}):
    new, old = asks.get(("head", wm)), asks.get(("rel", wm), (2, 0, ""))
    if new is None or new[2] != "ended" or new[1] < 5: fail(wm, "tiled: the head's check did not run to its end")
    elif new[0] > old[0] + 4: fail(wm, "tiled: a window asks", new[0], "times, 0.1.35.1's", old[0])
for wm in ("i3", "sway"):
    if [wm, "1"] in asked and ("head", wm) not in asks: fail(wm, "did not run: nothing is known about it")
if rel:
    for sc in ("1", "2"):
        g = got.get(("rel", "gnome-shell", sc), {})
        if g and not any(at[1] > g["user-moved"][1] for _, at in steps(g, "user")): fail("0.1.35.1 does not sink in GNOME Shell at", sc + "00 %: this proves nothing")
print("RESULT", "GREEN" if bad == 0 else "RED"); sys.exit(bad)
PY
    exit "${PIPESTATUS[0]}"
fi

who="$1" wm="$2" sc="$3" n="$4"; app="$APP"; [[ "$who" == head ]] || app="$REL_APP"
O="$OUT/$who-$wm-$sc"; T="$(mktemp -d)"; mkdir -p "$O" "$T/.config" "$T/run"; chmod 700 "$T/run"; helpers=(); a=""
trap 'kill "${helpers[@]}" ${a:+"$a"} 2> /dev/null; sleep 1; kill -9 "${helpers[@]}" ${a:+"$a"} 2> /dev/null; rm -rf "$T"' EXIT
export HOME="$T" XDG_CONFIG_HOME="$T/.config" XDG_RUNTIME_DIR="$T/run" LIBGL_ALWAYS_SOFTWARE=1 LYNX_OFFLINE=1 LYNX_NO_FL=1
Xvfb ":$n" -screen 0 "$((1920 * sc))x$((1200 * sc))x24" -nolisten tcp > "$O/xvfb.log" 2>&1 & helpers+=($!); sleep 2; export DISPLAY=":$n"
scale() { printf 'Gdk/WindowScalingFactor %s\nGdk/UnscaledDPI 98304\nXft/DPI %s\n' "$1" "$((98304 * $1))" > "$T/xs"; }
scale "$sc"; xsettingsd -c "$T/xs" > /dev/null 2>&1 & xs=$!; helpers+=("$xs")
G="gsettings set org.gnome.desktop.interface scaling-factor $sc" C="gsettings set org.cinnamon.desktop.interface scaling-factor $sc; gsettings set org.cinnamon.desktop.wm.preferences theme Mint-Y"
case "$wm" in
    gnome-shell) export XDG_CURRENT_DESKTOP=GNOME XDG_SESSION_TYPE=x11; run="$G; gsettings set org.gnome.shell welcome-dialog-last-shown-version 99; exec gnome-shell --x11" ;;
    cinnamon) export XDG_CURRENT_DESKTOP=X-Cinnamon XDG_SESSION_TYPE=x11; run="$C; exec cinnamon --replace" ;;
    muffin) run="$C; exec muffin --x11" ;;
    mutter) run="$G; exec mutter --x11" ;;
    kwin) run="exec kwin_x11" ;;
    i3) printf '%s\n' '# i3 config file (v4)' 'font pango:DejaVu Sans 10' 'for_window [class=".*"] floating disable' > "$T/i3"; run="exec i3 -c $T/i3" ;;
    sway) printf '%s\n' 'xwayland force' 'output * resolution 1920x1200' 'for_window [class=".*"] floating disable' "exec sh -c 'echo \$DISPLAY > $T/xwayland'" > "$T/sway"
        run="export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1; unset DISPLAY; exec sway -c $T/sway" ;;
    none) run="exec sleep 900" ;;
    *) run="exec $wm" ;;
esac
dbus-run-session -- bash -c "echo \$DBUS_SESSION_BUS_ADDRESS > $T/bus; $run" > "$O/wm.log" 2>&1 & helpers+=($!)
if [[ "$wm" == sway ]]; then for i in {1..30}; do sleep 1; [[ ! -s "$T/xwayland" ]] || break; done; [[ -s "$T/xwayland" ]] || { echo "$who sway did not start: $(tail -n 2 "$O/wm.log")" | tee -a "$OUT/checks.txt"; exit 0; }; DISPLAY="$(cat "$T/xwayland")"; export DISPLAY; fi
for i in {1..45}; do sleep 1; [[ "$wm" == none ]] || xprop -root _NET_SUPPORTING_WM_CHECK 2> /dev/null | grep -q 0x || continue; break; done; sleep 10
# JUCE takes the desktop's scale only where the root window has a work area; a session has it, KWin alone or no window manager may not
if ! xprop -root _NET_WORKAREA | grep -q '=.*[0-9]'; then
    echo "$who $wm $sc: no _NET_WORKAREA, set here" | tee -a "$OUT/checks.txt"; xprop -root -f _NET_WORKAREA 32c -set _NET_WORKAREA "0, 0, $((1920 * sc)), $((1200 * sc))"
fi
manager() { local w; w="$(xprop -root _NET_SUPPORTING_WM_CHECK 2> /dev/null | awk '{print $NF}')"; xprop -id "$w" _NET_WM_NAME 2> /dev/null | cut -d= -f2; }
echo "$who $wm $sc: window manager$(manager)" | tee -a "$OUT/checks.txt"
xdotool key Escape; sleep 2; import -window root "$O/desk.png" # (GNOME Shell starts in its overview)

if [[ "$who" == trace ]]; then # what is asked of the windows, in order: only the lines about places, frames and maps
    LYNX_PROFILE_DIR="$T/p" timeout 300 xtrace -n -D ":$((n + 200))" -d ":$n" -o "$T/x.log" -- "$app" --round190xmtest "$O/check.txt" - win > "$O/check.log" 2>&1
    grep -aE "ConfigureWindow|ConfigureNotify|MapWindow|MapNotify|ReparentNotify|FRAME_EXTENTS|WM_NORMAL_HINTS|TranslateCoord" "$T/x.log" | cut -c1-330 > "$O/x.txt"; gzip -f "$O/x.txt"
    grep -a "Delay window, opening" "$O/check.txt" | cut -c1-230 | tee -a "$OUT/checks.txt"; exit 0
fi
if [[ "$wm" == i3 || "$wm" == sway ]]; then # does LYNX chase a window manager that never grants a place?
    LYNX_PROFILE_DIR="$T/p" LYNX_CHECK_PLUGIN="$plugin" timeout 400 xtrace -n -D ":$((n + 200))" -d "$DISPLAY" -o "$T/x.log" -- "$app" --round190xmtest "$O/check.txt" - win > "$O/check.log" 2>&1
    grep -aE "Request.*(ConfigureWindow|MapWindow|UnmapWindow|DestroyWindow)|Event.*ConfigureNotify" "$T/x.log" | cut -c1-330 > "$O/x.txt"
    python3 -I - "$O/x.txt" <<'PY' > "$O/asks.txt"
import collections, re, sys
now = {}; top = collections.Counter()
for l in open(sys.argv[1], errors="replace"):
    m = re.search(r"Request\(\d+\): (\w+) window=(0x\w+)", l)
    if not m: continue
    what, w = m.groups()
    if what == "MapWindow": now[w] = 0
    elif what in ("UnmapWindow", "DestroyWindow"): now.pop(w, None)
    elif what == "ConfigureWindow" and w in now and re.search(r"[{ ,](x|y|width|height)=", l): now[w] += 1; top[w] = max(top[w], now[w])
    if what == "MapWindow": top[w] += 0
for w, n in top.most_common(): print(n, w)
PY
    end=ended; grep -q '^round190xm=' "$O/check.txt" || end=hung
    echo "$who $wm $(head -n 1 "$O/asks.txt" | awk '{print $1 + 0}') $(wc -l < "$O/asks.txt") $end" >> "$OUT/tiling.txt"
    echo "$who $wm $sc round190xm, tiled: $(grep -c '^ok' "$O/check.txt") ok, $(grep -c '^FAIL' "$O/check.txt") red (places aren't LYNX's to choose there)" >> "$OUT/checks.txt"
    import -window root "$O/tiled.png"; gzip -f "$O/x.txt"; exit 0
fi
LYNX_PROFILE_DIR="$T/p" LYNX_CHECK_PLUGIN="$plugin" timeout 260 "$app" --round190xmtest "$O/check.txt" - win > "$O/check.log" 2>&1
echo "$who $wm $sc round190xm exit $?: $(grep -c '^ok' "$O/check.txt") ok; $(grep '^FAIL' "$O/check.txt" | cut -c1-230 | head -n 12)" >> "$OUT/checks.txt"

LYNX_PROFILE_DIR="$T/p2" LYNX_TEST_MODE=1 "$app" > "$O/app.log" 2>&1 & a=$!
id=""; for i in {1..50}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 12
where() { xwininfo -id "$1" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x + 0, y + 0, w + 0, h + 0}'; }
kick() { xdotool search --onlyvisible --name '^Kick' 2> /dev/null | tail -n 1; }
note() { echo "$who $wm $sc $1 $(where "$(kick)")" >> "$OUT/places.txt"; }
open() { # Kick's button in the Channel rack
    local f i; for f in "$sc" 1 2; do
        set -- $(where "$id"); xdotool mousemove $(($1 + 1425 * f / 2)) $(($2 + 328 * f / 2)); sleep 0.6; xdotool click 1
        for i in {1..15}; do sleep 0.2; [[ -z "$(kick)" ]] || { sleep "${1:-1.2}"; return 0; }; done
    done; return 1
}
series() { # <kind> <times>
    open || { echo "$who $wm $sc $1: Kick's window did not open" >> "$OUT/checks.txt"; import -window root "$O/$1-none.png"; return; }
    note "$1-opened"; xdotool windowmove "$(kick)" $((900 * sc)) $((560 * sc)); sleep 1; note "$1-moved"; local i
    for ((i = 1; i <= $2; ++i)); do wmctrl -i -c "$(kick)"; sleep 1; open && note "$1-reopened$i"; done; import -window root "$O/$1.png"; wmctrl -i -c "$(kick)"; sleep 1
}
quick() { # <kind> <x> <y>: the user moves it at once and closes it, all within a second of its opening: that place is kept
    open 0.1 || return; xdotool windowmove "$(kick)" $(($2 * sc)) $(($3 * sc)); sleep 0.4; note "$1-moved"; wmctrl -i -c "$(kick)"; sleep 1
    local i; for i in 1 2; do open && note "$1-reopened$i"; wmctrl -i -c "$(kick)"; sleep 1; done
}
xdotool windowactivate "$id"; sleep 1; import -window root "$O/start.png"
python3 -I /round/screenwatch.py 0 0 $((160 * sc)) $((160 * sc)) "$T/stop" "$O/corner.txt" "$O/corner" & watch=$!; helpers+=("$watch"); sleep 0.5
series user 4; quick quick1 700 480; quick quick2 860 620; [[ "$who $wm" != "head cinnamon" ]] || series often 170; touch "$T/stop"; for i in {1..20}; do sleep 0.5; kill -0 "$watch" 2> /dev/null || break; done
export DBUS_SESSION_BUS_ADDRESS="$(cat "$T/bus")"
case "$wm" in
    gnome-shell | mutter) gsettings set org.gnome.desktop.wm.preferences titlebar-uses-system-font false; gsettings set org.gnome.desktop.wm.preferences titlebar-font 'DejaVu Sans Bold 26'; sleep 2; series titlebar 3 ;;
    cinnamon | muffin) gsettings set org.cinnamon.desktop.wm.preferences titlebar-font 'DejaVu Sans Bold 26'; sleep 2; series titlebar 3 ;;
esac
if [[ "$wm" == gnome-shell && "$sc" == 1 ]]; then scale 2; kill -HUP "$xs"; gsettings set org.gnome.desktop.interface scaling-factor 2; sleep 4
    # (at 200 % the main window of a 1920 x 1200 screen has no room for the Channel rack: as large as on a screen of twice the size; its rack stays on this one)
    xdotool windowmove "$id" 0 80 windowsize "$id" 3378 2112; sleep 4; import -window root "$O/rescaled-start.png"; series rescaled 3; fi
kill -0 "$a" 2> /dev/null && { [[ "$wm" == none ]] || timeout 5 wmctrl -m > /dev/null 2>&1; } || echo "$who $wm $sc gone 0 0 0 0" >> "$OUT/places.txt"
exit 0
