#!/usr/bin/env bash
# Round 193b, issue #582: with the Cinnamon extension "Cinnamon Maximus" a channel's window goes up a little at each click on
# Plugin, Envelope or Misc, "sometimes on its own". The extension writes _MOTIF_WM_HINTS (border, no title bar) once a window is
# there: maximised ones by default, every window of the programs in its list. In a container, Linux Mint's Cinnamon and Muffin:
#   off       without the extension
#   default   with it as installed, LYNX maximised
#   listed    with it and "lynx" in its list: LYNX's channel window loses its title bar too
#   all       with it and "Undecorate All Windows" (what the reporter has on; it works only with "Use Ignoring List" on)
#   devil     devilspie2 with a script that undecorates every window (what they had before): just after the window is on the screen
#   helper    Muffin alone, the same property written by xprop, then the title bar given back
#   early     as helper, but written the moment a window exists, before it is on the screen where that is caught (told)
#   two       openbox and two screens side by side, the window on the second one
#   rest      a window that rests for 5 s and more and is shown again: minimised, LYNX's main window minimised, another workspace, and
#             the desktop's scale changed to 200 % and back, twice; restbare: the same without its title bar; restbig: a screen with room for
#             the window at 200 % too, where it comes back exactly
#   start     LYNX started four times with one profile: where its main window comes up (told, not judged); startbare: with devilspie2
#   check     LYNX's own window check: a channel's window and a real VST3's, in LYNX's process and in one of its own, put to rest
#   mixed     openbox and two monitors at 100 and 200 % (Xorg's dummy driver): moved to the other one and back, resting each time
#             (these three: the place, and the whole window's picture against the one before; no clicks before them)
#   cross     the same two monitors: Synth's window, Settings and LYNX's main window on the one of 200 % and back, four times, each time the mouse over
#             them: a window keeps its size in points, and its corner; Synth's and Settings once more in a size given from outside (the user's);
#             Settings made as small as it goes on the monitor of 200 %
#   kept      LYNX's main window and Settings sized on a monitor of 200 % that is the first one, LYNX ended and started there again
#   fixed     as cross, with the window of a VST3 that has one size only (Dragonfly Room Reverb)
#   drawn     Cinnamon as it is: Synth's window (drawnsawer: Sawer's) made larger at its corner with the mouse (nothing in LYNX is told that the drag has ended), its Envelope tab and back, closed
#             and opened again; the project saved, LYNX started again; and the project 0.1.35.1 saved, opened in the others
#   theme-x   Muffin alone, another window theme (does what Muffin announces fit what it draws?)
# Each: Synth's window opened, moved, 10 clicks on each of the three buttons, 60 s left alone, the mouse moved over it, 30 s of playing and 15 s after it,
# moved by the user, 3 more clicks,
# closed and opened 3 times. Three programs: rel (the published 0.1.35.1), base (#487's repair alone, 56ca802065; what it does is
# only told) and head. Red: a head's window whose top left corner, title bar included, is
# more than 1 px from where it was put. 0.1.35.1 has to go up in "listed", "all",
# "devil" or "helper", and the head's window there has to be without its title bar (else this proves nothing). "wire-…" is a case once more through xtrace: every size or place LYNX
# asks for while nobody clicks is listed ("sometimes on its own"); its places are told, not judged (xtrace slows LYNX), but one request for a
# place or size of Synth's window without a click is red for the head. Exit 8: no container or no Cinnamon: nothing is known.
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
    apt-get install -y -qq --no-install-recommends cinnamon muffin cinnamon-settings-daemon cinnamon-desktop-data cinnamon-common mint-themes xvfb xdotool python3-dbusmock wmctrl xtrace openbox dragonfly-reverb-vst3 devilspie2 xserver-xorg-core xserver-xorg-video-dummy x11-xserver-utils x11-utils xsettingsd \
        imagemagick dbus-x11 libglib2.0-bin libgl1-mesa-dri libasound2t64 fonts-dejavu-core adwaita-icon-theme procps python3 >> /tmp/apt.log 2>&1 || { tail -n 5 /tmp/apt.log; exit 8; }
    # (what Ubuntu's own setting per monitor would say, in eighths; read only where no scale for all is set: the case "mixed")
    printf '%s\n' '#!/bin/sh' "echo \"{'DUMMY0': 8, 'DUMMY1': 16}\"" > /usr/bin/dconf; chmod +x /usr/bin/dconf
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
    : > "$OUT/places.txt"; : > "$OUT/pictures.txt"; : > "$OUT/mains.txt"; n=500; jobs=()
    asked="${I582_RUNS:-devil:1 all:1 devil:2 all:2 start:1 startbare:1 check:1 rest:1 restbig:1 restbare:1 mixed:1 cross:1 fixed:1 drawn:1 drawnsawer:1 wire-listed:1 wire-devil:1 wire-off:1 kept:1 off:1 default:1 listed:1 helper:1 theme-x:1 two:1 early:1 off:2 listed:2 helper:2 early:2}"
    for r in $asked; do
        # (at 200 % 0.1.35.1's channel windows show a quarter of their page, issue #581: its places are told all the same)
        jobs+=("rel ${r%:*} ${r#*:} $((++n))")
        [[ -z "${BASE_APP:-}" ]] || jobs+=("base ${r%:*} ${r#*:} $((++n))"); jobs+=("head ${r%:*} ${r#*:} $((++n))")
    done
    printf '%s\n' "${jobs[@]}" | I582_ONE=1 xargs -P 2 -L 1 bash "$(dirname "$0")/193b-one.sh" 1100 "$0"
    python3 -I - "$OUT" "$asked" <<'PY' | tee "$OUT/verdict.txt"
import pathlib, sys
out = pathlib.Path(sys.argv[1]); bad = 0; got = {}
for l in (out / "places.txt").read_text().splitlines():
    who, case, sc, step, x, y, w, h, *rest = l.split(); got.setdefault((who, case, sc), []).append((step, int(x), int(y), int(w), int(h), " ".join(rest)))
def fail(*w):
    global bad; bad = 1; print("FAIL", *w)
scaled = {}; grown = {}; drawn = {}; rests = {"rest": "workspace", "restbig": "workspace", "restbare": "workspace", "mixed": "back-again", "cross": "main-back4-hovered", "kept": "settings-back-moved", "fixed": "back4-moved", "drawn": "restarted-moved", "drawnsawer": "restarted-moved"} # (the step each has to reach)
rose = False; bare = ("listed", "all", "devil", "helper")
for (who, case, sc), rows in sorted(got.items()):
    at = page = None; line = []; up = 0
    for step, x, y, w, h, frame in rows:
        side = frame.split(" ")[0].split(",") # (left, right, top, bottom: the corner is the title bar's)
        here = (x, y)
        if len(side) == 4 and all(v.isdigit() for v in side): x -= int(side[0]); y -= int(side[2])
        if step in ("moved", "user", "placed") or step.endswith("-moved"): at = (x, y); page = here; line.append(f"{step} {x},{y} {w}x{h} [{frame}]"); continue
        if step.startswith("scaled"): scaled[(who, case, step)] = (x, y, w, h); line.append(f"{step} {x},{y} {w}x{h}"); continue
        if step in ("bare", "back", "early"): line.append(f"<{step}: {frame}>")
        if at is None: line.append(f"{step} {x},{y} {w}x{h} [{frame}]"); continue
        # (its title bar taken away before it is on the screen: the page may stay where it was, or take the corner)
        if step == "early" and page and max(abs(x - page[0]), abs(y - page[1])) <= 1: at = (x, y)
        dx, dy = x - at[0], y - at[1]; line.append(f"{step} {dx:+d},{dy:+d}")
        if step == "gone" or max(abs(dx), abs(dy)) > 1:
            # (known, and worse in 0.1.35.1, which also climbs at each click: under devilspie2 a window opened again is one title bar higher)
            if who == "head" and case == "devil" and step.startswith("reopened") and dx == 0 and 0 <= up - dy <= 37 * int(sc): print("KNOWN", case, sc + "00 %", step, f"{dy - up:+d} px at this opening, {dy:+d} px in all")
            elif who == "head" and not case.startswith("wire-"): fail(case, sc + "00 %", step, "LYNX went away" if step == "gone" else f"{dx:+d},{dy:+d} px from where it was")
            elif who == "rel" and dy < 0 and case in bare: rose = True
        up = dy # (how far the step before was from where it was put)
        if who != "head": at = (x, y) # (what each step adds)
    print(who, case, sc + "00 %:", "; ".join(line))
    names = [r[0] for r in rows]
    # (without its title bar: the frame above the page is gone at the clicks and after each opening)
    kept = [r[0] for r in rows if r[5].split(" ")[0].count(",") == 3 and int(r[5].split(",")[2]) > 0 and r[0].startswith(("misc-", "reopened"))]
    if who == "head" and case in ("listed", "all", "devil") and kept: fail(case, sc + "00 %: the title bar was still there at", ", ".join(kept))
    if case in rests:
        if who == "head" and rests[case] not in names: fail(case, "not every step was reached")
        continue
    grown[(who, case, sc)] = [r[2 + 2] for r in rows if r[0].startswith("settings")]
    if who == "head" and ("idle" not in names or "reopened3" not in names): fail(case, sc + "00 %: not every step was reached")
    if len({r[3:5] for r in rows if r[0].startswith(("plugin", "envelope", "misc"))}) < 2: (print if (who, sc) == ("rel", "2") else fail)(who, case, sc + "00 %: the clicks changed no size, they missed the buttons")
for (who, case, sc), rows in sorted(got.items()): # (the heights of the window at each opening)
    high = [r[4] for r in rows if r[0].startswith("reopened")]; own = grown.get((who, case, sc), [])
    if high or own: print(who, case, sc + "00 %: heights when opened again:", "/".join(map(str, high)), "; Settings opened:", "/".join(map(str, own)))
    size = {r[0].removesuffix("-moved"): r[4] for r in rows if r[0].startswith(("userset", "tall"))}
    if size: print(who, case, sc + "00 %: Settings' height:", "; ".join(f"{k} {v}" for k, v in size.items()))
    if who == "head" and own:
        by = 37 * int(sc)
        for step, was, more in (("userset-after", "userset-before", by), ("userset-again", "userset-after", 0), ("tall-again", "tall-set", 0)):
            if step not in size or was not in size or abs(size[step] - size[was] - more) > int(sc): fail(case, sc + "00 %: Settings", step, f"{size.get(step)} px high, {size.get(was, 0) + more} wanted")
    if who == "head":
        for name, h in (("Synth's window", high), ("Settings", own)):
            if len(h) > 1 and h[-1] - h[0] > 1: fail(case, sc + "00 %:", name, "grows each time it is opened:", "/".join(map(str, h)))
for (who, case, step), at in sorted(scaled.items()): # (the desktop's scale changed: the size in points stays; where the window goes is the window manager's, no worse than 0.1.35.1)
    old = scaled.get(("rel", case, step)); n = 2 if step.startswith("scaled2") else 1; size = (720 * n, 556 * n); x, y, w, h = at
    print(f"{who} {case} {step}: {w}x{h} at {x},{y}")
    if who != "head": continue
    right = max(abs(w - size[0]), abs(h - size[1])) <= 2
    if case == "restbig" and not (right and max(abs(x - 700), abs(y - 480)) <= 1): fail(case, step, f"{w}x{h} at {x},{y}, {size[0]}x{size[1]} at 700,480 wanted")
    elif case == "rest" and not (right and old and max(abs(x - old[0]), abs(y - old[1])) <= 1):
        # (known: at 200 % the window has no room there, 960x600 points; it is made to fit, and stays so when the desktop goes back. Whole on
        # the screen, at most 13 points lower, and the second time as the first)
        once = scaled.get((who, case, step.removesuffix("-again")))
        known = abs(w - size[0]) <= 2 and 0 <= size[1] - h <= 13 * n and x >= 0 and y >= 0 and x + w <= 1920 and y + 37 * n + h <= 1200 and max(abs(a - b) for a, b in zip(at, once)) <= 1
        (print if known else fail)(*(() if not known else ("KNOWN",)), case, step, f"{w}x{h} at {x},{y}; 0.1.35.1", old)
    elif case == "restbare" and not right: fail(case, step, f"{w}x{h}, {size[0]}x{size[1]} wanted")
for case in ("rest", "restbig", "restbare"):
    if ("head", case, "1") in got and ("head", case, "scaled1-again") not in scaled: fail(case, "the desktop's scale was not changed twice")
for (who, case, sc), rows in sorted(got.items()): # (a monitor of another scale: the size in points stays)
    if case == "kept": # (LYNX started on the monitor of 200 % with the size kept from the time before)
        sizes = {step: (w, h) for step, _, _, w, h, _ in rows}; print(f"{who} kept:", "; ".join(f"{s.removesuffix('-moved')} {w}x{h}" for s, (w, h) in sizes.items()))
        for what in ("settings", "main") if who == "head" else ():
            (a, b) = sizes.get(f"{what}-set-moved", (0, 0))
            for step in (f"{what}-start2-moved", f"{what}-start3-moved") + (("settings-away-moved", "settings-back-moved") if what == "settings" else ()):
                (w, h) = sizes.get(step, (0, 0)); by = 0.5 if step == "settings-away-moved" else 1
                if not a or max(abs(w - a * by), abs(h - b * by)) > 4: fail("kept", step, f"{w}x{h}, {a * by:.0f}x{b * by:.0f} wanted")
        continue
    if case.startswith("drawn"): # (the window's size to the pixel against the size drawn; the page keeps its proportion, a strip beside it may go)
        sizes = {step.removesuffix("-moved"): (x, y, w, h) for step, x, y, w, h, _ in rows}; drawn[(who, case)] = sizes
        page = lambda s: min(sizes[s][2] / sizes["opened"][2], sizes[s][3] / sizes["opened"][3]) if s in sizes and "opened" in sizes else 0.0
        if page("drawn") < 1.15: (fail if who == "head" else print)(who, case, "the mouse did not make the window larger, this proves nothing")
        if "tabaway" in sizes and sizes["tabaway"][2:] == sizes["drawn"][2:]: (fail if who == "head" else print)(who, case, "the click on Envelope changed no page, it missed")
        for s in ("tabback", "again1", "again2", "restarted"):
            if who != "head": continue
            if s not in sizes: fail(case, s, "did not run"); continue
            if sizes[s][2:] != sizes["drawn"][2:]: fail(case, s, f"is {sizes[s][2]}x{sizes[s][3]}, drawn by hand {sizes['drawn'][2]}x{sizes['drawn'][3]} (the page at {page(s):.3f}, drawn {page('drawn'):.3f})")
            if max(abs(a - b) for a, b in zip(sizes[s][:2], sizes["drawn"][:2])) > 1: fail(case, s, "is at", sizes[s][:2], "it was at", sizes["drawn"][:2])
        continue
    if case == "fixed": # (its size is its own: the same each time over there, and each time back, a pixel or two aside)
        sizes = {step.removesuffix("-moved"): (w, h) for step, _, _, w, h, _ in rows}; print(f"{who} fixed:", "; ".join(f"{s} {w}x{h}" for s, (w, h) in sizes.items()))
        if who == "head" and (len(sizes) < 9 or any(abs(a - b) > 2 for k in (1, 2, 3, 4) for was, now in (("placed", f"back{k}"), ("there1", f"there{k}")) for a, b in zip(sizes[was], sizes[now]))): fail("fixed: the plug-in's window changed its size")
    if case != "cross": continue
    first = {}
    for step, x, y, w, h, _ in rows:
        if step.startswith("settingsleast-before"): least = (w, h); continue
        if step.startswith("settingsleast-chosen") and not (w < least[0] or h < least[1]): (fail if who == "head" else print)("cross", step, f"{w}x{h} is no smaller than {least}: this proves nothing")
        name, _, where = step.partition("-"); there = where.startswith(("there", "chosen")) # (chosen: made that small there, by hand)
        first.setdefault(name, (w / 2, h / 2) if there else (w, h)); (a, b) = first[name]; by = 2 if there else 1
        print(f"{who} cross: {name} {where or 'opened'}: {w}x{h}")
        # (the main window: as many pixels as before, as in 0.1.35.1)
        if who == "head" and name != "main" and where and max(abs(w - a * by), abs(h - b * by)) > 2 * by: fail("cross", step, f"{w}x{h}, {a * by}x{b * by} wanted")
        if who == "head" and name == "main" and max(abs(w - a), abs(h - b)) > 2: fail("cross", step, f"{w}x{h}, {a}x{b} wanted")
p = out / "pictures.txt"
def lower(was, now): (w, h), (v, g) = (map(int, s.split("x")) for s in (was, now)); return w == v and 0 < h - g <= 37 # (the strip, see same())
for l in p.read_text().splitlines() if p.exists() else []:
    who, case, sc, step, off, total, was, now = l.split(); part = float(off) / float(total) if off != "none" and (was == now or lower(was, now)) else 1.0
    print(f"{who} {case}: the picture after {step} differs in {part:.2%} of its pixels ({was}, {now})")
    if who == "head" and part > 0.01: fail(case, step, f"the window's picture differs in {part:.1%}")
first = {}
for l in (out / "mains.txt").read_text().splitlines(): # (LYNX's main window: it stays too, scale changes aside)
    who, case, step, x, y, w, h = l.split(); x, y = int(x), int(y); a = first.setdefault((who, case), (x, y))
    print(f"{who} {case}: the main window, {step}: {x},{y} {w}x{h}")
    if who == "head" and not step.startswith("scaled") and max(abs(x - a[0]), abs(y - a[1])) > 1: fail(case, step, f"the main window went from {a} to {(x, y)}")
def own(who): # LYNX's own window check
    f = out / f"{who}-check-1" / "check.txt"; return f.read_text(errors="replace").splitlines() if f.exists() else None
new, old = own("head"), own("rel")
if new is not None or (out / "head-check-1").exists():
    red = [l for l in new or [] if l.startswith("FAIL")]; before = {l.split(" (")[0] for l in old or [] if l.startswith("FAIL")}
    for l in new or []:
        if "after a rest" in l or "it did rest" in l or "a new size arrives" in l or l.startswith("FAIL"): print("   ", l)
    print(f"LYNX's own window check: {len(red)} red of {len(new or [])} (0.1.35.1 {len(before)}, the base {sum(l.startswith("FAIL") for l in own("base") or [])})")
    if not any(l.startswith("round190xm=") for l in new or []): fail("LYNX's own window check did not come to its end")
    if not new or sum("after a rest" in l for l in new) < 12: fail("LYNX's own window check: not every window was put to rest (channel, plugin in LYNX, plugin in its own process)")
    for l in red:
        if "#582" in l or l.split(" (")[0] not in before or "mapped " in l: fail(l) # (0.1.35.1's "mapped" lines have the rule before: no excuse)
at = {}
for l in (out / "starts.txt").read_text().splitlines() if (out / "starts.txt").exists() else []: # (only told: the main window at start-up)
    who, case, step, x, y, *rest = l.split(); at.setdefault((who, case), []).append(f"{step} {x},{y}")
for k, v in sorted(at.items()): print(*k, "main window's corner:", "; ".join(v))
def strays(who, case): # how far from where the user put it, the starts after that
    p = [(s.split(" ")[0], *map(int, s.split(" ")[1].split(","))) for s in at.get((who, case), [])]; put = next((q for q in p if q[0] == "moved"), None)
    return None if not put else max(max(abs(x - put[1]), abs(y - put[2])) for _, x, y in p[p.index(put):])
for case in ("start", "startbare"):
    a, b = strays("head", case), strays("rel", case)
    if a is None and b is None: continue
    print(f"{case}: the main window strays at most {b} px in 0.1.35.1, {strays('base', case)} px in the base, {a} px in the head")
    if a is None or b is not None and a > b + 1: fail(case, "the main window strays further than in 0.1.35.1")
def pageof(sizes, s): return min(sizes[s][2] / sizes["opened"][2], sizes[s][3] / sizes["opened"][3]) if s in sizes and "opened" in sizes else 0.0
for case in sorted({c for _, c in drawn}):
    # 0.1.35.1's project, opened in the head: it notes no page, its size is taken without an empty strip beside the page, so the
    # page is compared, with the page 0.1.35.1 had when it saved it
    old, new = drawn.get(("rel", case)), drawn.get(("head", case))
    if new is not None and old is not None:
        if "fromold" not in new: fail(case, "fromold did not run")
        else: print(f"{case}: fromold: the page at {pageof(new, 'fromold'):.3f} in the head, 0.1.35.1 saved it at {pageof(old, 'restarted'):.3f} (drawn {pageof(old, 'drawn'):.3f})")
        if "fromold" in new and abs(pageof(new, "fromold") - pageof(old, "restarted")) > 0.01: fail(case, "fromold: the page is not the one 0.1.35.1 saved")
for case in sorted({c for _, c in drawn}): # (each step: the window's size and place, 0.1.35.1, the base, the head)
    print(f"{case}: step | " + " | ".join(w for w in ("rel", "base", "head") if (w, case) in drawn))
    for s in ("opened", "placed", "drawn", "tabaway", "tabback", "again1", "again2", "restarted", "fromold"):
        print(f"{case}: {s} | " + " | ".join((lambda v: f"{v[2]}x{v[3]} at {v[0]},{v[1]}" if v else "-")(drawn[(w, case)].get(s)) for w in ("rel", "base", "head") if (w, case) in drawn))
t = out / "told.txt"; print(t.read_text() if t.exists() else "", end="")
for case, sc in (a.split(":") for a in sys.argv[2].split()):
    if case not in ("check", "start", "startbare") and ("head", case, sc) not in got: fail(case, sc + "00 %: did not run")
    if case not in ("check", "start", "startbare") and ("rel", case, sc) not in got: print("NOT RUN", case, sc + "00 % with 0.1.35.1: nothing to compare with")
if not got and not new and not at: bad = 8; print("nothing ran: nothing is known")
if not rose and any(k[1] in bare for k in got if k[0] == "rel"): fail("0.1.35.1 does not go up without its title bar: this proves nothing")
e = out / "early.txt"; rows = e.read_text().splitlines() if e.exists() else []
print(f"early: {len(rows)} windows, {sum(l.endswith('not yet') for l in rows)} of them not yet on the screen when the title bar was taken away")
if any(k[1] == "early" for k in got) and not any(l.endswith("not yet") and l.startswith("head") for l in rows): fail("no window of the head was caught before it was on the screen")
u = out / "unasked.txt"; print(u.read_text() if u.exists() else "no record of what LYNX asks for by itself")
if u.exists():
    asked = False
    for l in u.read_text().splitlines():
        if l.startswith("rel") and not l.endswith("window: 0"): asked = True
        if l.startswith("head") and ": 0 sizes" not in l: # (nor for the main window)
            fail("asked for without a click:", l)
    if not asked and any(k[0] == "rel" and k[1].startswith("wire-") for k in got): fail("0.1.35.1 asks for nothing without a click: this proves nothing")
if not u.exists() and any(k[1].startswith("wire-") for k in got): bad = bad or 1
print("RESULT", "GREEN" if bad == 0 else "RED"); sys.exit(bad)
PY
    exit "${PIPESTATUS[0]}"
fi

who="$1" case="$2" sc="$3" n="$4" wire=""; app="$APP"; [[ "$who" != base ]] || app="$BASE_APP"; [[ "$who" != rel ]] || app="$REL_APP"
O="$OUT/$who-$case-$sc"; [[ "$case" != wire-* ]] || { wire="$O"; case="${case#wire-}"; }; T="$(mktemp -d)"; mkdir -p "$O" "$T/.config" "$T/run"; chmod 700 "$T/run"; helpers=(); a=""
trap 'kill "${helpers[@]}" ${a:+"$a"} 2> /dev/null; sleep 1; kill -9 "${helpers[@]}" ${a:+"$a"} 2> /dev/null; rm -rf "$T"' EXIT
export HOME="$T" XDG_CONFIG_HOME="$T/.config" XDG_RUNTIME_DIR="$T/run" LIBGL_ALWAYS_SOFTWARE=1 LYNX_OFFLINE=1 LYNX_NO_FL=1
big=1; [[ "$case" != restbig ]] || big=2 # (the screen has room for the window at 200 % too)
screens=(-screen 0 "$((1920 * sc * big))x$((1200 * sc * big))x24"); ox=0; [[ "$case" != two ]] || ox=1920
export DISPLAY=":$n"
if [[ "$case" == mixed || "$case" == cross || "$case" == two || "$case" == kept || "$case" == fixed ]]; then # (Xvfb has one monitor, whatever it is told)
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
    [[ "$case" != kept ]] || sed -i 's/Virtual 3840 1200/Virtual 5120 1600/' "$T/x.conf"
    Xorg ":$n" -noreset -nolisten tcp -config "$T/x.conf" -logfile "$O/xorg.log" > "$O/xvfb.log" 2>&1 & helpers+=($!); sleep 4
    xrandr --newmode l 193.25 1920 2056 2256 2592 1200 1203 1209 1245; for m in DUMMY0 DUMMY1; do xrandr --addmode "$m" l; done
    xrandr --output DUMMY0 --mode l --pos 0x0 --primary --output DUMMY1 --mode l --pos 1920x0
    if [[ "$case" == kept ]]; then # (both larger, the one of 200 % the first one)
        xrandr --newmode k 174.25 2560 2760 3032 3504 1600 1603 1609 1658; for m in DUMMY0 DUMMY1; do xrandr --addmode "$m" k; done
        xrandr --output DUMMY0 --mode k --pos 0x0 --output DUMMY1 --mode k --pos 2560x0 --primary
    fi
    sleep 1; xrandr | grep -E '^DUMMY[01] ' > "$O/monitors.txt"
else
    Xvfb ":$n" "${screens[@]}" -nolisten tcp > "$O/xvfb.log" 2>&1 & helpers+=($!); sleep 2
fi
printf 'Gdk/WindowScalingFactor %s\nGdk/UnscaledDPI 98304\nXft/DPI %s\n' "$sc" "$((98304 * sc))" > "$T/xs"
if [[ "$case" != mixed && "$case" != cross && "$case" != kept && "$case" != fixed ]]; then xsettingsd -c "$T/xs" > /dev/null 2>&1 & xs=$!; helpers+=("$xs"); fi
theme=Mint-Y; [[ "$case" != theme-x ]] || theme=Mint-X
run="gsettings set org.cinnamon.desktop.interface scaling-factor $sc; gsettings set org.cinnamon.desktop.wm.preferences theme $theme; gsettings set org.cinnamon.desktop.wm.preferences num-workspaces 2"
case "$case" in
    default | listed | all)
        to="$T/.local/share/cinnamon/extensions/$uuid"; mkdir -p "$to"; cp "$ext"/* "$to/"
        [[ "$case" == default ]] || python3 -I - "$to/settings-schema.json" "$case" <<'PY'
import json, sys
s = json.load(open(sys.argv[1]))
if sys.argv[2] == "all": s["undecorateAll"]["default"] = s["useIgnoreList"]["default"] = True # (the first alone throws in its onWindowAdded: no list, no test)
else: s["useAutoUndecorList"]["default"] = True; s["autoUndecorAppsList"]["default"] = "lynx"
json.dump(s, open(sys.argv[1], "w"))
PY
        run="$run; gsettings set org.cinnamon enabled-extensions \"['$uuid']\"" ;;
esac
case "$case" in two | mixed | cross | kept | fixed) run="exec openbox --sm-disable" ;; helper | early | theme-x) run="$run; exec muffin --x11" ;; *) export XDG_CURRENT_DESKTOP=X-Cinnamon XDG_SESSION_TYPE=x11; run="$run; exec cinnamon --replace" ;; esac
dbus-run-session -- bash -c "echo \$DBUS_SESSION_BUS_ADDRESS > $T/bus; $run" > "$O/wm.log" 2>&1 & helpers+=($!)
for i in {1..45}; do sleep 1; xprop -root _NET_SUPPORTING_WM_CHECK 2> /dev/null | grep -q 0x && break; done; sleep 12; import -window root "$O/desk.png"
if [[ "$case" == devil || "$case" == startbare ]]; then mkdir -p "$T/devil"; echo 'undecorate_window()' > "$T/devil/all.lua"; devilspie2 --debug --folder "$T/devil" > "$O/devilspie2.log" 2>&1 & helpers+=($!); sleep 2; fi
if [[ "$case" == start || "$case" == startbare ]]; then # LYNX's main window, four starts one after the other with one profile
    for k in 1 2 3 4; do
        LYNX_PROFILE_DIR="$T/p" "$app" > "$O/app$k.log" 2>&1 & a=$!; id=""
        for i in {1..250}; do sleep 0.2; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done
        at() { xwininfo -id "$id" | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Relative upper-left Y/{r=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x, y - r, w, h, "page", y}'; }
        echo "$who $case start$k-shown $(at)" >> "$OUT/starts.txt"; sleep 8; echo "$who $case start$k-8s $(at)" >> "$OUT/starts.txt"
        [[ "$k" != 1 ]] || { wmctrl -i -r "$id" -b remove,maximized_vert,maximized_horz; sleep 2; xdotool windowmove "$id" 60 200; sleep 1; echo "$who $case moved $(at)" >> "$OUT/starts.txt"; }
        xdotool mousemove 700 500; sleep 1; xdotool mousemove 900 700; sleep 5; xdotool mousemove 500 400; sleep 2; echo "$who $case start$k-rested $(at)" >> "$OUT/starts.txt"
        import -window root -resize 50% "$O/start$k.jpg"; wmctrl -i -c "$id"; for i in {1..60}; do sleep 0.5; kill -0 "$a" 2> /dev/null || break; done
        kill -0 "$a" 2> /dev/null && { echo "$who $case start$k did not end" >> "$OUT/told.txt"; import -window root -resize 50% "$O/stuck$k.jpg"; kill "$a"; sleep 2; }
    done; exit 0
fi
if [[ "$case" == kept ]]; then # Settings and the main window sized by hand on the monitor of 200 %, LYNX ended and started there again, twice
    at() { xwininfo -id "$1" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x + 0, y + 0, w + 0, h + 0}'; }
    mark() { echo "$who $case $sc $1-moved $(at "$2")" >> "$OUT/places.txt"; }
    for k in 1 2 3; do
        LYNX_PROFILE_DIR="$T/p" LYNX_TEST_MODE=1 "$app" > "$O/app$k.log" 2>&1 & a=$!; id=""
        for i in {1..50}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 10
        if [[ "$k" == 1 ]]; then wmctrl -i -r "$id" -b remove,maximized_vert,maximized_horz; sleep 1; xdotool windowmove "$id" 2700 100; sleep 3; xdotool windowsize "$id" 2100 1300; sleep 2; mark main-set "$id"; else mark "main-start$k" "$id"; fi
        xdotool windowactivate "$id"; sleep 1; before="$(xdotool search --onlyvisible --name . 2> /dev/null | sort)"; xdotool key F10; sleep 5
        w="$(comm -13 <(echo "$before") <(xdotool search --onlyvisible --name . 2> /dev/null | sort) | tail -n 1)"; [[ -n "$w" ]] || { echo "$who $case start$k: no Settings" >> "$OUT/told.txt"; break; }
        if [[ "$k" == 1 ]]; then xdotool windowmove "$w" 2800 80; sleep 4; xdotool windowsize "$w" 1720 1400; sleep 3; mark settings-set "$w"; else mark "settings-start$k" "$w"; fi
        import -window root -resize 50% "$O/start$k.jpg"
        [[ "$k" != 3 ]] || { xdotool windowmove "$w" 500 200; sleep 5; mark settings-away "$w"; xdotool windowmove "$w" 2800 80; sleep 5; mark settings-back "$w"; }
        xdotool windowclose "$w"; sleep 1; wmctrl -i -c "$id"; for i in {1..60}; do sleep 0.5; kill -0 "$a" 2> /dev/null || break; done
        kill -0 "$a" 2> /dev/null && { echo "$who $case start$k did not end" >> "$OUT/told.txt"; kill "$a"; sleep 2; }
    done; exit 0
fi
if [[ "$case" == drawn* ]]; then # drawn: Synth; drawnsawer: Sawer, from a project LYNX made itself (a hand-made one gives Sawer a bare page)
    at() { xwininfo -id "$1" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x + 0, y + 0, w + 0, h + 0}'; }
    win() { local c; w=""; for c in $(xdotool search --onlyvisible --name 'settings - Synth|^Synth' 2> /dev/null); do xprop -id "$c" WM_STATE 2> /dev/null | grep -q 'window state' && w="$c"; done; [[ -n "$w" ]]; } # (LYNX's, not Muffin's own around it)
    mark() { echo "$who $case $sc $1-moved $(at "$w") $(xprop -id "$w" _NET_FRAME_EXTENTS | sed 's/.*= //; s/, /,/g')" >> "$OUT/places.txt"; import -window "$w" "$O/w-$1.png"; import -window root -resize 50% "$O/$1.jpg"; }
    begin() { LYNX_PROFILE_DIR="$T/p$2" LYNX_TEST_MODE=1 "$app" "$1" > "$O/app$2$3.log" 2>&1 & a=$!; id=""; for i in {1..60}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 14; }
    button() { local x y; xdotool windowactivate "$id"; sleep 1; read -r x y _ <<< "$(at "$id")"; xdotool mousemove $((x + 712)) $((y + 163)); sleep 0.6; xdotool click 1; for i in {1..20}; do sleep 0.3; win && { sleep 3; return 0; }; done; echo "$who $case: no window after a click on the button ($1)" >> "$OUT/told.txt"; import -window root "$O/none-$1.png"; return 1; }
    shut() { wmctrl -i -c "$w"; sleep 2; ! win || echo "$who $case: the window did not close" >> "$OUT/told.txt"; }
    quit() { wmctrl -i -c "$id"; for i in {1..60}; do sleep 0.5; kill -0 "$a" 2> /dev/null || return 0; done; echo "$who $case: LYNX did not end" >> "$OUT/told.txt"; import -window root "$O/stuck.png"; kill "$a"; sleep 2; }
    kept() { python3 -I - "$1" "$who $case: $2" >> "$OUT/told.txt" <<'PY'
import json, sys
c = json.load(open(sys.argv[1]))["channels"][0]; print(sys.argv[2], {k: v for k, v in c.items() if any(s in k.lower() for s in ("scal", "window", "size", "place", "editor"))})
PY
    }
    inst="${case#drawn}"; [[ -z "$inst" ]] || { LYNX_PROFILE_DIR="$T/pm" timeout 300 "$app" --instrumentshot "$T/made" "$inst" lynx > "$O/made.log" 2>&1; [[ -s "$T/made/$inst-lynx.lynx" ]] || { echo "$who $case: $inst's project was not made" >> "$OUT/told.txt"; exit 0; }; }
    python3 -I - "$T/p.lynx" "$T/made/$inst-lynx.lynx" <<'PY'
import json, os, sys
track = {"volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0, "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [], "mode": "song",
    "mixer": [{"name": "Master", **track}, {"name": "Insert 1", **track}], "channels": [{"name": "Synth", "instrument": "synth", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 1}]}, open(sys.argv[1], "w"))
if os.path.isfile(sys.argv[2]): # (its own channel, named Synth: the window is found by that name)
    p = json.load(open(sys.argv[1])); c = json.load(open(sys.argv[2]))["channels"][0]; c["name"] = "Synth"; c["mixer"] = 1; p["channels"] = [c]; json.dump(p, open(sys.argv[1], "w"))
PY
    begin "$T/p.lynx" 1 a; button first || exit 0; mark opened; read -r _ _ ow oh <<< "$(at "$w")"; xdotool windowmove "$w" 420 300; sleep 2; mark placed
    for o in 0 3 7 -3; do # the corner by the mouse, 240 x 185 px outwards (the page's proportion)
        read -r x y ww hh <<< "$(at "$w")"; xdotool mousemove $((x + ww + o)) $((y + hh + o)); sleep 0.5; xdotool mousedown 1
        for k in 1 2 3 4 5 6 7 8; do xdotool mousemove $((x + ww + o + 30 * k)) $((y + hh + o + 23 * k)); sleep 0.08; done; sleep 0.3; xdotool mouseup 1; sleep 2; [[ "$(at "$w" | cut -d' ' -f3-)" == "$ww $hh" ]] || break
    done; mark drawn
    # another page and back with the window's tabs: Envelope where the drawn page has it now, Plugin where it is at any scale from 0.66 to 2.1
    read -r x y ww hh <<< "$(at "$w")"; f="$(awk -v a="$ww" -v b="$ow" -v c="$hh" -v d="$oh" 'BEGIN {print (a / b < c / d ? a / b : c / d)}')"
    xdotool mousemove $((x + $(awk -v f="$f" 'BEGIN {printf "%d", 87 * f}'))) $((y + $(awk -v f="$f" 'BEGIN {printf "%d", 22 * f}'))); sleep 0.3; xdotool click 1; sleep 2; mark tabaway
    read -r x y _ _ <<< "$(at "$w")"; xdotool mousemove $((x + 42)) $((y + 22)); sleep 0.3; xdotool click 1; sleep 2; mark tabback; shut
    for k in 1 2; do button "again$k" && { mark "again$k"; [[ "$k" == 2 ]] || shut; }; done
    xdotool windowactivate "$id"; sleep 1; xdotool key ctrl+s; sleep 3; cp "$T/p.lynx" "$O/saved.part"; mv "$O/saved.part" "$O/saved.lynx"; kept "$T/p.lynx" "saved with"; quit
    begin "$T/p.lynx" 1 b; win || button restarted && mark restarted; quit
    [[ "$who" != rel ]] || exit 0; f="$OUT/rel-$case-$sc/saved.lynx"; for i in {1..60}; do [[ -e "$f" ]] && break; sleep 5; done # (0.1.35.1's, made beside this)
    [[ -e "$f" ]] || { echo "$who $case: no project of 0.1.35.1" >> "$OUT/told.txt"; exit 0; }
    cp "$f" "$T/old.lynx"; kept "$T/old.lynx" "0.1.35.1 saved with"; begin "$T/old.lynx" 2 c; win || button fromold && mark fromold; quit; exit 0
fi
if [[ "$case" == check ]]; then # LYNX's own window check, with a real VST3 in LYNX's process and in one of its own; a picture every 3 s
    plugin=/usr/lib/vst3/DragonflyRoomReverb.vst3; [[ -e "$plugin" ]] || { echo "$who: no $plugin" >> "$OUT/told.txt"; exit 0; }
    LYNX_PROFILE_DIR="$T/p" LYNX_CHECK_PLUGIN="$plugin" timeout 420 "$app" --round190xmtest "$O/check.txt" - win > "$O/check.log" 2>&1 & a=$!
    for i in {100..240}; do sleep 3; kill -0 "$a" 2> /dev/null || break; import -window root -resize 50% "$O/$i.jpg"; done; exit 0
fi
project=()
if [[ "$case" == fixed ]]; then # the VST3 into LYNX's list, and a project with it
    timeout 60 "$app" --scan-one VST3 /usr/lib/vst3/DragonflyRoomReverb.vst3 "$T/one.xml" > "$O/scan.log" 2>&1; project=("$T/p.lynx")
    python3 -I - "$T/one.xml" "$T/p" "$T/p.lynx" <<'PY' || { echo "$who $case: the plug-in was not found" >> "$OUT/told.txt"; exit 0; }
import json, pathlib, re, sys
t = pathlib.Path(sys.argv[1]).read_text(); p = re.findall(r"<PLUGIN\b[^>]*/?>", t)[0]; p = p if p.endswith("/>") else p[:-1] + "/>"
a = dict(re.findall(r'(\w+)="([^"]*)"', p)); h = 0
for c in a["file"]: h = (31 * h + ord(c)) & 0xffffffff
d = pathlib.Path(sys.argv[2]) / "LYNX"; d.mkdir(parents=True); (d / "plugins.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<KNOWNPLUGINS>' + p + "</KNOWNPLUGINS>\n")
track = {"volume": 0.8, "pan": 0.0, "muted": False, "solo": False, "effects": []}
json.dump({"format": "lynx-project", "version": 1, "bpm": 120.0, "beatsPerBar": 4, "currentPattern": 0, "patterns": [{"name": "Pattern 1", "notes": []}], "automations": [], "playlist": [], "mode": "song",
    "mixer": [{"name": "Master", **track}, {"name": "Insert 1", **track}], "channels": [{"name": "Dragonfly", "instrument": "plugin", "volume": 0.78, "pan": 0.0, "muted": False, "mixer": 1,
    "plugin": {"id": f"{a['format']}-{a['name']}-{h:x}-{int(a['uniqueId'], 16):x}", "name": a["name"], "state": ""}}]}, open(sys.argv[3], "w"))
PY
fi
through=(); [[ -z "$wire" ]] || through=(xtrace -n -D ":$((n + 200))" -d ":$n" -o "$T/x.log" --)
LYNX_PROFILE_DIR="$T/p" LYNX_TEST_MODE=1 "${through[@]}" "$app" "${project[@]}" > "$O/app.log" 2>&1 & a=$!
phase() { [[ -z "$wire" ]] || echo "$1 $(wc -l < "$T/x.log")" >> "$O/phases.txt"; } # (where in the log each phase begins)
quiet() { local i; for ((i = 0; i < $2; i += 5)); do phase "$1-$i"; sleep 5; done; } # <phase> <seconds>: nobody touches anything
id=""; for i in {1..50}; do sleep 1; id="$(xdotool search --onlyvisible --name '^LYNX SHARE' 2> /dev/null | tail -n 1)"; [[ -z "$id" ]] || break; done; sleep 12
where() { xwininfo -id "$1" 2> /dev/null | awk '/Absolute upper-left X/{x=$4} /Absolute upper-left Y/{y=$4} /Width:/{w=$2} /Height:/{h=$2} END{print x + 0, y + 0, w + 0, h + 0}'; }
synth() { xdotool search --onlyvisible --name 'settings - Synth$|^Synth' 2> /dev/null | tail -n 1; }
hints() { # the frame and the wish for it; a frame that is told but no longer drawn (Muffin after devilspie2: it takes the window out of
    # its own one again, straight onto the desktop) counts as none
    local h top in; h="$(xprop -id "$1" _NET_FRAME_EXTENTS _MOTIF_WM_HINTS 2> /dev/null | sed 's/.*[=:] *//; s/, /,/g' | tr '\n' ' ')"
    top="$(cut -d, -f3 <<< "$h")"; in="$(xwininfo -id "$1" 2> /dev/null | awk '/Relative upper-left Y/{print $4}')"
    ! xwininfo -id "$1" -children 2> /dev/null | grep -q 'Parent window id:.*the root window' || in=0
    if [[ "$top" =~ ^[0-9]+$ && "$in" =~ ^[0-9]+$ ]] && ((in < top)); then echo "0,0,0,0 ${h#* }told:$top "; else echo "$h"; fi
}
note() { local w; w="$(synth)"; echo "$who ${wire:+wire-}$case $sc $1 $(where "$w") $(hints "$w")" >> "$OUT/places.txt"; }
open() { # Synth's button in the Channel rack
    local f; for f in "$sc" 1; do
        set -- $(where "$id"); xdotool mousemove $(($1 + 1425 * f / 2)) $(($2 + 568 * f / 2)); sleep 0.6; xdotool click 1
        for i in {1..15}; do sleep 0.2; [[ -z "$(synth)" ]] || { ui=$f; sleep 2; return 0; }; done
    done; return 1
}
press() { set -- $(where "$(synth)") "$1"; xdotool mousemove $(($1 + $5 * ui)) $(($2 + 22 * ui)); sleep 0.25; xdotool click 1; sleep 0.5; } # <x in points>
if [[ "$case" == fixed ]]; then
    mark() { echo "$who $case $sc $1 $(where "$w") $(hints "$w")" >> "$OUT/places.txt"; import -window root -resize 50% "$O/$1.jpg"; }
    xdotool windowactivate "$id"; sleep 1; set -- $(where "$id"); xdotool mousemove $(($1 + 712)) $(($2 + 163)); sleep 0.6; xdotool click 1; sleep 7 # (the plug-in's button in the Channel rack)
    w="$(xdotool search --onlyvisible --name '^Dragonfly' 2> /dev/null | tail -n 1)"; [[ -n "$w" ]] || { echo "$who $case: no window of the plug-in" >> "$OUT/told.txt"; import -window root "$O/none.png"; exit 0; }
    xdotool windowmove "$w" 500 200; sleep 3; mark placed-moved
    for k in 1 2 3 4; do xdotool windowmove "$w" 2000 60; sleep 6; mark "there$k-moved"; xdotool windowmove "$w" 500 200; sleep 6; mark "back$k-moved"; done
    kill -0 "$a" 2> /dev/null || echo "$who $case $sc gone 0 0 0 0" >> "$OUT/places.txt"; exit 0
fi
xdotool windowactivate "$id"; sleep 1
for x in 820 892 964 1036; do set -- $(where "$id"); xdotool mousemove $(($1 + x * sc)) $(($2 + 284 * sc)) click 1; sleep 0.3; done # (Synth's steps, so that its meters move)
if ! open; then echo "$who ${wire:+wire-}$case $sc none 0 0 0 0" >> "$OUT/places.txt"; import -window root "$O/none.png"; exit 0; fi
if [[ "$case" == default ]]; then wmctrl -i -r "$id" -b add,maximized_vert,maximized_horz; sleep 3; hints "$id" > "$O/main.txt"; wmctrl -i -a "$(synth)"; sleep 1; fi
note opened; import -window root "$O/opened.png"; xdotool windowmove "$(synth)" $((ox + 700 * sc)) $((480 * sc)); sleep 1.5; note moved
if [[ "$case" == helper || "$case" == restbare ]]; then xprop -id "$(synth)" -f _MOTIF_WM_HINTS 32c -set _MOTIF_WM_HINTS "0x2, 0x0, 0x2, 0x0, 0x0"; sleep 1.5; note bare; fi
if [[ "$case" == rest || "$case" == restbig || "$case" == restbare || "$case" == mixed ]]; then
    w="$(synth)"; away() { xdotool mousemove 1910 1190; sleep 1; }
    hover() { set -- $(where "$w"); for p in "48 351" "125 351" "202 351" "87 22" "132 22"; do xdotool mousemove $(($1 + ${p% *} * ui)) $(($2 + ${p#* } * ui)); sleep 0.4; done; away; sleep 1.5; }
    look() { import -window "$w" "$O/w-$1.png"; note "$1"; echo "$who $case $1 $(where "$id")" >> "$OUT/mains.txt"; } # (the place, and the whole window's picture)
    same() { # <step>: how many of its pixels differ from the picture before the rest
        local all bad was w0 h0 w1 h1; all="$(identify -format '%[fx:w*h]' "$O/w-before.png")"
        # (Muffin gives a window the title bar's height as well when it takes the title bar away: an empty strip below, gone with
        # LYNX's next size. Lower by that much and as wide: without the strip)
        read -r w0 h0 w1 h1 <<< "$(identify -format '%w %h ' "$O/w-before.png" "$O/w-$1.png")"; was="$O/w-before.png"
        if ((w0 == w1 && h0 > h1 && h0 - h1 <= 37)); then was="$T/cut.png"; convert "$O/w-before.png" -crop "${w1}x$h1+0+0" +repage "$was"; fi
        bad="$(compare -metric AE -fuzz 4% "$was" "$O/w-$1.png" null: 2>&1 | grep -oE '^[0-9.e+]+' | head -n 1)"
        echo "$who $case $sc $1 ${bad:-none} $all $(identify -format '%wx%h' "$O/w-before.png") $(identify -format '%wx%h' "$O/w-$1.png")" >> "$OUT/pictures.txt"
    }
    [[ "$case" != restbare ]] || { xprop -id "$id" -f _MOTIF_WM_HINTS 32c -set _MOTIF_WM_HINTS "0x2, 0x0, 0x2, 0x0, 0x0"; sleep 1; xdotool windowmove "$id" 100 50; sleep 1; wmctrl -i -a "$w"; sleep 1; } # (LYNX's main window too)
    away; hover; sleep 5; look before
    # (Muffin keeps a hidden window's content, openbox takes it off the screen; either way the mouse goes over it then: a new picture)
    xdotool windowminimize "$w"; sleep 5; hid="$(xwininfo -id "$w" | awk '/Map State/{print $3}') $(xprop -id "$w" WM_STATE | awk '/window state/{print $3}')"; wmctrl -i -a "$w"; sleep 2; look shown; same shown; hover; look unminimised; same unminimised
    xdotool windowminimize "$id"; sleep 5; wmctrl -i -a "$id"; sleep 1; wmctrl -i -a "$w"; sleep 2; hover; look main-unminimised; same main-unminimised
    wmctrl -s 1; sleep 5; there="$(xprop -root _NET_CURRENT_DESKTOP | awk '{print $3}')"; wmctrl -s 0; sleep 1; wmctrl -i -a "$w"; sleep 2; hover; look workspace; same workspace
    echo "$who $case: minimised it was $hid, the other workspace was number $there (1 wanted)" >> "$OUT/told.txt"
    # (a size of LYNX's own after a rest: another page and back)
    sleep 5; press 87; away; sleep 1; look page; sleep 5; press 42; away; sleep 1; look page-back; same page-back
    if [[ "$case" == mixed ]]; then
        fit() { ui=$(where "$w" | awk '{print ($3 > 1000 ? 2 : 1)}'); } # (how large the page is drawn there, whatever the monitor says)
        xdotool windowmove "$w" 2080 60; sleep 5; fit; note placed; hover; look there; press 87; sleep 1; fit; press 42; away; sleep 2; look there-clicked
        xdotool windowmove "$w" 700 480; sleep 5; fit; note placed; hover; look back-again; same back-again
    else
        export DBUS_SESSION_BUS_ADDRESS="$(cat "$T/bus")"
        for step in scaled2 scaled1 scaled2-again scaled1-again; do to="${step:6:1}"
            printf 'Gdk/WindowScalingFactor %s\nGdk/UnscaledDPI 98304\nXft/DPI %s\n' "$to" "$((98304 * to))" > "$T/xs"; kill -HUP "$xs"; gsettings set org.cinnamon.desktop.interface scaling-factor "$to"; sleep 6
            ui=$to; hover; look "$step"
        done
    fi
    import -window root "$O/end.png"; kill -0 "$a" 2> /dev/null || echo "$who $case $sc gone 0 0 0 0" >> "$OUT/places.txt"; exit 0
fi
if [[ "$case" == cross ]]; then
    mark() { echo "$who $case $sc $1 $(where "$2") $(hints "$2")" >> "$OUT/places.txt"; }
    over() { set -- $(where "$1"); for p in "2 2" "3 3"; do xdotool mousemove $(($1 + $3 / ${p% *})) $(($2 + $4 / ${p#* })); sleep 1; done; sleep 4; xdotool mousemove $(($1 + $3 / 2)) $(($2 + $4 / 2)); sleep 2; }
    across() { # <name> <window> <x> <y>: 5 s of rest each time, then the mouse over it (a picture made anew)
        local k; xdotool windowmove "$2" "$3" "$4"; sleep 3; mark "$1-moved" "$2"
        for k in 1 2 3 4; do
            xdotool windowmove "$2" 2080 60; sleep 5; mark "$1-there$k-moved" "$2"; over "$2"; mark "$1-there$k-hovered" "$2"; import -window "$2" "$O/w-$1-there$k.png"
            xdotool windowmove "$2" "$3" "$4"; sleep 5; mark "$1-back$k-moved" "$2"; over "$2"; mark "$1-back$k-hovered" "$2"; import -window "$2" "$O/w-$1-back$k.png"
        done
    }
    w="$(synth)"; across synth "$w" 700 480
    xdotool windowsize "$w" 900 695; sleep 2; across synthsized "$w" 700 480; xdotool windowclose "$w"; sleep 1; xdotool windowactivate "$id"; sleep 1; before="$(xdotool search --onlyvisible --name . 2> /dev/null | sort)"; xdotool key F10; sleep 4
    w="$(comm -13 <(echo "$before") <(xdotool search --onlyvisible --name . 2> /dev/null | sort) | tail -n 1)"; [[ -z "$w" ]] || { across settings "$w" 500 200; xdotool windowsize "$w" 860 700; sleep 2; across settingssized "$w" 500 200
        # (as small as it goes, on the monitor of 200 %: chosen, not only raised to it. It stays, and goes back as that)
        xdotool windowmove "$w" 2080 60; sleep 5; mark settingsleast-before-moved "$w"; xdotool windowsize "$w" 200 200; sleep 3; mark settingsleast-chosen-moved "$w"; over "$w"; mark settingsleast-there0-hovered "$w"
        for k in 1 2; do xdotool windowmove "$w" 500 200; sleep 5; mark "settingsleast-back$k-moved" "$w"; xdotool windowmove "$w" 2080 60; sleep 5; mark "settingsleast-there$k-moved" "$w"; done
        xdotool windowclose "$w"; sleep 1; }
    xdotool windowsize "$id" 1300 800; sleep 1; across main "$id" 100 60; import -window root "$O/end.png"; kill -0 "$a" 2> /dev/null || echo "$who $case $sc gone 0 0 0 0" >> "$OUT/places.txt"; exit 0
fi
if [[ "$case" == early ]]; then
    wmctrl -i -c "$(synth)"; sleep 1.5
    python3 -I "$(dirname "$0")/x11undecorate.py" "$OUT/early.txt" "$who $case $sc" 2> "$O/undecorate.log" & helpers+=($!)
    sleep 1; open; note early
fi
series() { # <times> <name>: the three buttons, one after the other each time, so that the page and its size really change
    local i; for ((i = 1; i <= $1; ++i)); do press 87; note "envelope$2$i"; press 132; note "misc$2$i"; press 42; note "plugin$2$i"; done
}
series 10 -; import -window root "$O/clicked.png"; xdotool windowmove "$(synth)" $((ox + 700 * sc)) $((480 * sc)); sleep 1.5; note placed # (0.1.35.1 is at the top edge by now)
printf 'synth 0x%08x main 0x%08x\n' "$(synth)" "$id" > "$O/ids.txt" # (now: a window opened again has another number)
quiet idle 60; note idle
# (3 s without a paint and JUCE throws the window's picture away; the next one, here under the mouse, sent its bounds again)
set -- $(where "$(synth)"); phase hover-0; for p in "48 351" "125 351" "202 351" "87 22" "132 22"; do xdotool mousemove $(($1 + ${p% *} * ui)) $(($2 + ${p#* } * ui)); sleep 0.4; done; sleep 1; note hover
xdotool windowactivate --sync "$id" key space; quiet playing 30; note playing; import -window root "$O/playing.png"
xdotool windowactivate --sync "$id" key space; quiet stopped 15; note stopped; phase clicks; wmctrl -i -a "$(synth)"; sleep 1
if [[ "$case" == helper ]]; then xprop -id "$(synth)" -f _MOTIF_WM_HINTS 32c -set _MOTIF_WM_HINTS "0x2, 0x0, 0x1, 0x0, 0x0"; sleep 1.5; note back; series 3 -back-; fi
xdotool windowmove "$(synth)" $((ox + 420 * sc)) $((380 * sc)); sleep 1.5; note user; series 3 -user-
for k in 1 2 3; do wmctrl -i -c "$(synth)"; sleep 1; open && note "reopened$k"; done; import -window root "$O/end.png"
if [[ "$case" == all || "$case" == devil || "$case" == off ]] && [[ -z "$wire" ]]; then # Settings, whose size LYNX keeps, opened and closed four times: does it grow by the title bar taken away?
    wmctrl -i -c "$(synth)"; sleep 1
    for k in 1 2 3 4; do
        xdotool windowactivate "$id"; sleep 1; before="$(xdotool search --onlyvisible --name . 2> /dev/null | sort)"; xdotool key F10; sleep 5
        w="$(comm -13 <(echo "$before") <(xdotool search --onlyvisible --name . 2> /dev/null | sort) | tail -n 1)"; [[ -n "$w" ]] || { echo "$who $case $sc: no Settings at opening $k" >> "$OUT/told.txt"; break; }
        echo "$who $case $sc settings$k-moved $(where "$w") $(hints "$w")" >> "$OUT/places.txt"; import -window root "$O/settings$k.png"; wmctrl -i -c "$w"; sleep 1.5
    done
    # (made a title bar taller by the user a second after it came up: that stays, and is kept. As tall as the screen: it stays so)
    openset() { xdotool windowactivate "$id"; sleep 1; before="$(xdotool search --onlyvisible --name . 2> /dev/null | sort)"; xdotool key F10; w=""; local i; for i in {1..50}; do w="$(comm -13 <(echo "$before") <(xdotool search --onlyvisible --name . 2> /dev/null | sort) | tail -n 1)"; [[ -z "$w" ]] || break; sleep 0.1; done; }
    told() { echo "$who $case $sc $1-moved $(where "$w") $(hints "$w")" >> "$OUT/places.txt"; }
    openset; sleep 1; told userset-before; set -- $(where "$w"); xdotool windowsize "$w" "$3" $(($4 + 37 * sc)); sleep 3; told userset-after; wmctrl -i -c "$w"; sleep 1.5
    openset; sleep 4; told userset-again; xdotool windowmove "$w" 500 0; sleep 1; xdotool windowsize "$w" $((760 * sc)) $((1200 * sc - 40 * sc)); sleep 2; told tall-set; wmctrl -i -c "$w"; sleep 1.5
    openset; sleep 4; told tall-again; import -window root "$O/tall.png"; wmctrl -i -c "$w"; sleep 1.5
fi
if [[ -n "$wire" ]]; then # what LYNX asked of its windows, by phase; the whole of it for reading
    awk 'FNR == NR { from[++k] = $2; name[k] = $1; next } { while (p < k && FNR > from[p + 1]) ++p; if (/Request.*(ConfigureWindow|MapWindow|UnmapWindow|WM_NORMAL_HINTS|_MOTIF_WM_HINTS|_NET_WM_STATE)|Event.*(ConfigureNotify|_NET_FRAME_EXTENTS)/) print (p ? name[p] : "before"), $0 }' "$O/phases.txt" "$T/x.log" > "$O/windows.txt"
    grep -E '^(idle|hover|playing|stopped)-[0-9]+ .*Request' "$O/windows.txt" > "$O/unasked.txt"; grep "ConfigureWindow window=$(awk '{print $2}' "$O/ids.txt")" "$O/unasked.txt" > "$O/synth.txt"; head -c 60000000 "$T/x.log" | gzip > "$O/x.txt.gz"
    echo "$who $case: $(grep -c ConfigureWindow "$O/unasked.txt") sizes or places asked for without a click ($(grep -c . "$O/unasked.txt") requests about windows); of Synth's window: $(cat "$O"/synth.txt | wc -l)" >> "$OUT/unasked.txt"
fi
[[ "$case" != devil ]] || pgrep -x devilspie2 > /dev/null || echo "$who $case $sc: devilspie2 is gone" | tee -a "$O/devilspie2.log"
kill -0 "$a" 2> /dev/null || echo "$who ${wire:+wire-}$case $sc gone 0 0 0 0" >> "$OUT/places.txt"
exit 0
