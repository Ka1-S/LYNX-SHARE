#!/usr/bin/env bash
# Round 193b, issue #582: with the Cinnamon extension "Cinnamon Maximus" a channel's window goes up a little at each click on
# Plugin, Envelope or Misc, "sometimes on its own". The extension writes _MOTIF_WM_HINTS (border, no title bar) once a window is
# there: maximised ones by default, every window of the programs in its list. In a container, Linux Mint's Cinnamon and Muffin:
#   off       without the extension
#   default   with it as installed, LYNX maximised
#   listed    with it and "lynx" in its list: LYNX's channel window loses its title bar too
#   all       with it and "Undecorate All Windows" (what the reporter has on)
#   devil     devilspie2 with a script that undecorates every window (what they had before): just after the window is on the screen
#   helper    Muffin alone, the same property written by xprop, then the title bar given back
#   early     as helper, but written the moment a window exists, before it is on the screen where that is caught (told)
#   two       openbox and two screens side by side, the window on the second one
#   theme-x   Muffin alone, another window theme (does what Muffin announces fit what it draws?)
# Each: Synth's window opened, moved, 10 clicks on each of the three buttons, 60 s left alone, 30 s of playing and 15 s after it,
# moved by the user, 3 more clicks,
# closed and opened 3 times. Three programs: rel (the published 0.1.35.1), base (#487's repair alone, 56ca802065; what it does is
# only told) and head. Red: a head's window whose top left corner, title bar included, is
# more than 1 px from where it was put. 0.1.35.1 has to go up in "listed", "all",
# "devil" or "helper", and the head's window there has to be without its title bar (else this proves nothing). "wire-…" is a case once more through xtrace: every size or place LYNX
# asks for while nobody clicks is listed ("sometimes on its own"); its places are told, not judged (xtrace slows LYNX). Exit 8: no container or no Cinnamon: nothing is known.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
if [[ -z "${I582_INSIDE:-}" ]]; then
    command -v docker > /dev/null || exit 8
    docker run --rm --user root --ipc host -e I582_INSIDE=1 -e APP="$APP" -e BASE_APP="${BASE_APP:-}" -e OUT=/out -e I582_RUNS="${I582_RUNS:-}" \
        -v "$OUT:/out" -v "$(dirname "$(dirname "$APP")")":"$(dirname "$(dirname "$APP")")":ro -v "$here:/round:ro" ubuntu:24.04 bash /round/193b-i582.sh
    rc=$?; sudo chmod -R a+rwX "$OUT" 2> /dev/null; exit "$rc"
fi
uuid=cinnamon-maximus@fmete; ext=/tmp/$uuid
if [[ -z "${I582_ONE:-}" ]]; then
    export DEBIAN_FRONTEND=noninteractive; apt-get update -qq > /dev/null 2>&1; apt-get install -y -qq ca-certificates curl gnupg > /tmp/first.log 2>&1 || tail -n 5 /tmp/first.log
    curl -fsSL -o /tmp/key.deb http://packages.linuxmint.com/pool/main/l/linuxmint-keyring/linuxmint-keyring_2022.06.21_all.deb
    echo "b71be690c543112ea7b65f43e9bbce9a3f17dd5cc784074858f0824154942a99  /tmp/key.deb" | sha256sum -c > /dev/null && dpkg -i /tmp/key.deb > /tmp/key.log 2>&1 || { echo "no Mint keyring"; cat /tmp/key.log; exit 8; }
    echo 'deb http://packages.linuxmint.com zena main upstream import backport' > /etc/apt/sources.list.d/mint.list
    printf 'Package: *\nPin: origin packages.linuxmint.com\nPin-Priority: 700\n' > /etc/apt/preferences.d/mint; apt-get update -qq > /tmp/apt.log 2>&1
    apt-get install -y -qq --no-install-recommends cinnamon muffin cinnamon-settings-daemon cinnamon-desktop-data cinnamon-common mint-themes xvfb xdotool python3-dbusmock wmctrl xtrace openbox devilspie2 x11-utils xsettingsd \
        imagemagick dbus-x11 libglib2.0-bin libgl1-mesa-dri libasound2t64 fonts-dejavu-core adwaita-icon-theme procps python3 >> /tmp/apt.log 2>&1 || { tail -n 5 /tmp/apt.log; exit 8; }
    dpkg-query -W cinnamon muffin devilspie2 2> /dev/null
    # the extension as published (Cinnamon Spices, commit of 12 January 2026), checked before use, not kept in LYNX's tree
    mkdir -p "$ext"; from="https://raw.githubusercontent.com/linuxmint/cinnamon-spices-extensions/f92dda7690b105c617fe588a4028cc52caeeda25/$uuid/files/$uuid"
    for f in extension.js metadata.json settings-schema.json; do curl -fsSL -o "$ext/$f" "$from/$f" || exit 8; done
    (cd "$ext" && sha256sum -c - > /dev/null) << 'SUMS' || { echo "the extension is another one than the one read"; exit 8; }
f7ef2d8d95215bbb3d4e70eeaa5e8579a052eeb78642e9499554b2ba5fa897f9  extension.js
7b93887c5c9d487c7fb69624a25c226db350d8fec4d6d851e2f05e20405f8549  metadata.json
1154c9ebac0c1b5e1f58aa3c38b0d5fb1b68a474676d9ec6bc6cbe04cc1df993  settings-schema.json
SUMS
    rel=LYNX-0.1.35.1-beta-linux-x86_64; mkdir -p /tmp/rel
    curl -fsSL -o /tmp/rel.tar.gz "https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/$rel.tar.gz" || exit 8
    echo "715610607cf63927a3b53a6f2e145728bda3fd55f41f9114dfbf2352d16f49b0  /tmp/rel.tar.gz" | sha256sum -c > /dev/null || { echo "another 0.1.35.1 than the published one"; exit 8; }
    tar -xzf /tmp/rel.tar.gz -C /tmp/rel; export REL_APP="/tmp/rel/$rel/LYNX"; [[ -x "$REL_APP" ]] || { echo "no LYNX in the published archive"; exit 8; }
    mkdir -p /run/dbus; dbus-daemon --session --address=unix:path=/run/dbus/system_bus_socket --fork --nopidfile; export DBUS_SYSTEM_BUS_ADDRESS=unix:path=/run/dbus/system_bus_socket
    for t in logind upower accounts_service; do python3 -m dbusmock --system --template "$t" > "$OUT/mock-$t.log" 2>&1 & done; sleep 3
    : > "$OUT/places.txt"; n=500; jobs=()
    # (0.1.35.1 has no usable channel window at 200 %, issue #581: the head only)
    for r in ${I582_RUNS:-wire-listed:1 wire-off:1 off:1 default:1 listed:1 all:1 devil:1 helper:1 theme-x:1 two:1 early:1 off:2 listed:2 all:2 devil:2 helper:2 early:2}; do
        [[ "${r#*:}" == 2 ]] || jobs+=("rel ${r%:*} ${r#*:} $((++n))")
        [[ -z "${BASE_APP:-}" ]] || jobs+=("base ${r%:*} ${r#*:} $((++n))"); jobs+=("head ${r%:*} ${r#*:} $((++n))")
    done
    printf '%s\n' "${jobs[@]}" | I582_ONE=1 xargs -P 2 -L 1 timeout 900 bash "$0"
    python3 -I - "$OUT" <<'PY' | tee "$OUT/verdict.txt"
import pathlib, sys
out = pathlib.Path(sys.argv[1]); bad = 0; got = {}
for l in (out / "places.txt").read_text().splitlines():
    who, case, sc, step, x, y, w, h, *rest = l.split(); got.setdefault((who, case, sc), []).append((step, int(x), int(y), int(w), int(h), " ".join(rest)))
def fail(*w):
    global bad; bad = 1; print("FAIL", *w)
rose = False; bare = ("listed", "all", "devil", "helper")
for (who, case, sc), rows in sorted(got.items()):
    at = None; line = []
    for step, x, y, w, h, frame in rows:
        side = frame.split(" ")[0].split(",") # (left, right, top, bottom: the corner is the title bar's)
        if len(side) == 4 and all(v.isdigit() for v in side): x -= int(side[0]); y -= int(side[2])
        if step in ("moved", "user", "placed"): at = (x, y); line.append(f"{step} {x},{y} {w}x{h} [{frame}]"); continue
        if step in ("bare", "back", "early"): line.append(f"<{step}: {frame}>")
        if at is None: line.append(f"{step} {x},{y} {w}x{h} [{frame}]"); continue
        dx, dy = x - at[0], y - at[1]; line.append(f"{step} {dx:+d},{dy:+d}")
        if step == "gone" or max(abs(dx), abs(dy)) > 1:
            if who == "head" and not case.startswith("wire-"): fail(case, sc + "00 %", step, "LYNX went away" if step == "gone" else f"{dx:+d},{dy:+d} px from where it was")
            elif who == "rel" and dy < 0 and case in bare: rose = True
        if who != "head": at = (x, y) # (what each step adds)
    print(who, case, sc + "00 %:", "; ".join(line))
    names = [r[0] for r in rows]
    # (without its title bar: the frame above the page is gone at the clicks and after each opening)
    kept = [r[0] for r in rows if r[5].split(" ")[0].count(",") == 3 and int(r[5].split(",")[2]) > 0 and r[0].startswith(("misc-", "reopened"))]
    if who == "head" and case in ("listed", "all", "devil") and kept: fail(case, sc + "00 %: the title bar was still there at", ", ".join(kept))
    if who == "head" and ("idle" not in names or "reopened3" not in names): fail(case, sc + "00 %: not every step was reached")
    if len({r[3:5] for r in rows if r[0].startswith(("plugin", "envelope", "misc"))}) < 2: fail(who, case, sc + "00 %: the clicks changed no size, they missed the buttons")
if not any(k[0] == "head" for k in got): bad = 8; print("nothing ran: nothing is known")
if not rose and any(k[1] in bare for k in got if k[0] == "rel"): fail("0.1.35.1 does not go up without its title bar: this proves nothing")
e = out / "early.txt"; rows = e.read_text().splitlines() if e.exists() else []
print(f"early: {len(rows)} windows, {sum(l.endswith('not yet') for l in rows)} of them not yet on the screen when the title bar was taken away")
if any(k[1] == "early" for k in got) and not any(l.endswith("not yet") and l.startswith("head") for l in rows): fail("no window of the head was caught before it was on the screen")
u = out / "unasked.txt"; print(u.read_text() if u.exists() else "no record of what LYNX asks for by itself")
if not u.exists() and any(k[1].startswith("wire-") for k in got): bad = bad or 1
print("RESULT", "GREEN" if bad == 0 else "RED"); sys.exit(bad)
PY
    exit "${PIPESTATUS[0]}"
fi

who="$1" case="$2" sc="$3" n="$4" wire=""; app="$APP"; [[ "$who" != base ]] || app="$BASE_APP"; [[ "$who" != rel ]] || app="$REL_APP"
O="$OUT/$who-$case-$sc"; [[ "$case" != wire-* ]] || { wire="$O"; case="${case#wire-}"; }; T="$(mktemp -d)"; mkdir -p "$O" "$T/.config" "$T/run"; chmod 700 "$T/run"; helpers=(); a=""
trap 'kill "${helpers[@]}" ${a:+"$a"} 2> /dev/null; sleep 1; kill -9 "${helpers[@]}" ${a:+"$a"} 2> /dev/null; rm -rf "$T"' EXIT
export HOME="$T" XDG_CONFIG_HOME="$T/.config" XDG_RUNTIME_DIR="$T/run" LIBGL_ALWAYS_SOFTWARE=1 LYNX_OFFLINE=1 LYNX_NO_FL=1
screens=(-screen 0 "$((1920 * sc))x$((1200 * sc))x24"); ox=0; [[ "$case" != two ]] || { screens=(+xinerama -screen 0 1920x1200x24 -screen 1 1920x1200x24); ox=1920; }
Xvfb ":$n" "${screens[@]}" -nolisten tcp > "$O/xvfb.log" 2>&1 & helpers+=($!); sleep 2; export DISPLAY=":$n"
printf 'Gdk/WindowScalingFactor %s\nGdk/UnscaledDPI 98304\nXft/DPI %s\n' "$sc" "$((98304 * sc))" > "$T/xs"; xsettingsd -c "$T/xs" > /dev/null 2>&1 & helpers+=($!)
theme=Mint-Y; [[ "$case" != theme-x ]] || theme=Mint-X
run="gsettings set org.cinnamon.desktop.interface scaling-factor $sc; gsettings set org.cinnamon.desktop.wm.preferences theme $theme"
case "$case" in
    default | listed | all)
        to="$T/.local/share/cinnamon/extensions/$uuid"; mkdir -p "$to"; cp "$ext"/* "$to/"
        [[ "$case" == default ]] || python3 -I - "$to/settings-schema.json" "$case" <<'PY'
import json, sys
s = json.load(open(sys.argv[1]))
if sys.argv[2] == "all": s["undecorateAll"]["default"] = True
else: s["useAutoUndecorList"]["default"] = True; s["autoUndecorAppsList"]["default"] = "lynx"
json.dump(s, open(sys.argv[1], "w"))
PY
        run="$run; gsettings set org.cinnamon enabled-extensions \"['$uuid']\"" ;;
esac
case "$case" in two) run="exec openbox --sm-disable" ;; helper | early | theme-x) run="$run; exec muffin --x11" ;; *) export XDG_CURRENT_DESKTOP=X-Cinnamon XDG_SESSION_TYPE=x11; run="$run; exec cinnamon --replace" ;; esac
dbus-run-session -- bash -c "$run" > "$O/wm.log" 2>&1 & helpers+=($!)
for i in {1..45}; do sleep 1; xprop -root _NET_SUPPORTING_WM_CHECK 2> /dev/null | grep -q 0x && break; done; sleep 12; import -window root "$O/desk.png"
if [[ "$case" == devil ]]; then mkdir -p "$T/devil"; echo 'undecorate_window()' > "$T/devil/all.lua"; devilspie2 --debug --folder "$T/devil" > "$O/devilspie2.log" 2>&1 & helpers+=($!); sleep 2; fi
through=(); [[ -z "$wire" ]] || through=(xtrace -n -D ":$((n + 200))" -d ":$n" -o "$T/x.log" --)
LYNX_PROFILE_DIR="$T/p" LYNX_TEST_MODE=1 "${through[@]}" "$app" > "$O/app.log" 2>&1 & a=$!
phase() { [[ -z "$wire" ]] || echo "$1 $(wc -l < "$T/x.log")" >> "$O/phases.txt"; } # (where in the log each phase begins)
quiet() { local i; for ((i = 0; i < $2; i += 5)); do phase "$1-$i"; sleep 5; done; } # <phase> <seconds>: nobody touches anything
id=""; for i in {1..50}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 12
where() { xwininfo -id "$1" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x + 0, y + 0, w + 0, h + 0}'; }
synth() { xdotool search --onlyvisible --name 'settings - Synth$|^Synth' 2> /dev/null | tail -n 1; }
hints() { xprop -id "$1" _NET_FRAME_EXTENTS _MOTIF_WM_HINTS 2> /dev/null | sed 's/.*[=:] *//; s/, /,/g' | tr '\n' ' '; }
note() { local w; w="$(synth)"; echo "$who ${wire:+wire-}$case $sc $1 $(where "$w") $(hints "$w")" >> "$OUT/places.txt"; }
open() { # Synth's button in the Channel rack
    local f; for f in "$sc" 1; do
        set -- $(where "$id"); xdotool mousemove $(($1 + 1425 * f / 2)) $(($2 + 568 * f / 2)); sleep 0.6; xdotool click 1
        for i in {1..15}; do sleep 0.2; [[ -z "$(synth)" ]] || { ui=$f; sleep 2; return 0; }; done
    done; return 1
}
press() { set -- $(where "$(synth)") "$1"; xdotool mousemove $(($1 + $5 * ui)) $(($2 + 22 * ui)); sleep 0.25; xdotool click 1; sleep 0.5; } # <x in points>
xdotool windowactivate "$id"; sleep 1
for x in 820 892 964 1036; do set -- $(where "$id"); xdotool mousemove $(($1 + x * sc)) $(($2 + 284 * sc)) click 1; sleep 0.3; done # (Synth's steps, so that its meters move)
if ! open; then echo "$who ${wire:+wire-}$case $sc none 0 0 0 0" >> "$OUT/places.txt"; import -window root "$O/none.png"; exit 0; fi
if [[ "$case" == default ]]; then wmctrl -i -r "$id" -b add,maximized_vert,maximized_horz; sleep 3; hints "$id" > "$O/main.txt"; wmctrl -i -a "$(synth)"; sleep 1; fi
note opened; import -window root "$O/opened.png"; xdotool windowmove "$(synth)" $((ox + 700 * sc)) $((480 * sc)); sleep 1.5; note moved
if [[ "$case" == helper ]]; then xprop -id "$(synth)" -f _MOTIF_WM_HINTS 32c -set _MOTIF_WM_HINTS "0x2, 0x0, 0x2, 0x0, 0x0"; sleep 1.5; note bare; fi
if [[ "$case" == early ]]; then
    wmctrl -i -c "$(synth)"; sleep 1.5
    python3 -I "$(dirname "$0")/x11undecorate.py" "$OUT/early.txt" "$who $case $sc" 2> "$O/undecorate.log" & helpers+=($!)
    sleep 1; open; note early
fi
series() { # <times> <name>: the three buttons, one after the other each time, so that the page and its size really change
    local i; for ((i = 1; i <= $1; ++i)); do press 87; note "envelope$2$i"; press 132; note "misc$2$i"; press 42; note "plugin$2$i"; done
}
series 10 -; import -window root "$O/clicked.png"; xdotool windowmove "$(synth)" $((ox + 700 * sc)) $((480 * sc)); sleep 1.5; note placed # (0.1.35.1 is at the top edge by now)
quiet idle 60; note idle
xdotool windowactivate --sync "$id" key space; quiet playing 30; note playing; import -window root "$O/playing.png"
xdotool windowactivate --sync "$id" key space; quiet stopped 15; note stopped; phase clicks; wmctrl -i -a "$(synth)"; sleep 1
if [[ "$case" == helper ]]; then xprop -id "$(synth)" -f _MOTIF_WM_HINTS 32c -set _MOTIF_WM_HINTS "0x2, 0x0, 0x1, 0x0, 0x0"; sleep 1.5; note back; series 3 -back-; fi
xdotool windowmove "$(synth)" $((ox + 420 * sc)) $((380 * sc)); sleep 1.5; note user; series 3 -user-
for k in 1 2 3; do wmctrl -i -c "$(synth)"; sleep 1; open && note "reopened$k"; done; import -window root "$O/end.png"
if [[ -n "$wire" ]]; then # what LYNX asked of its windows, by phase; the whole of it for reading
    printf 'synth %s main %s\n' "$(printf '0x%x' "$(synth)")" "$(printf '0x%x' "$id")" > "$O/ids.txt"
    awk 'FNR == NR { from[++k] = $2; name[k] = $1; next } { while (p < k && FNR > from[p + 1]) ++p; if (/Request.*(ConfigureWindow|MapWindow|UnmapWindow|WM_NORMAL_HINTS|_MOTIF_WM_HINTS|_NET_WM_STATE)|Event.*(ConfigureNotify|_NET_FRAME_EXTENTS)/) print (p ? name[p] : "before"), $0 }' "$O/phases.txt" "$T/x.log" > "$O/windows.txt"
    grep -E '^(idle|playing|stopped)-[0-9]+ .*Request' "$O/windows.txt" > "$O/unasked.txt"; head -c 60000000 "$T/x.log" | gzip > "$O/x.txt.gz"
    echo "$who $case: $(grep -c ConfigureWindow "$O/unasked.txt") sizes or places asked for without a click ($(grep -c . "$O/unasked.txt") requests about windows)" >> "$OUT/unasked.txt"
fi
[[ "$case" != devil ]] || pgrep -x devilspie2 > /dev/null || echo "$who $case $sc: devilspie2 is gone" | tee -a "$O/devilspie2.log"
kill -0 "$a" 2> /dev/null || echo "$who ${wire:+wire-}$case $sc gone 0 0 0 0" >> "$OUT/places.txt"
exit 0
