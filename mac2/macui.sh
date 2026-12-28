#!/bin/bash
# Round 193d, throw-away: issues #322 and #598 on a real Mac, the released 0.1.35.1 against this build, real keys and clicks.
#   #322: the hint bar with the menus in the Mac menu bar (the default), in the Pattern and the Simple layout: pictures of the
#         toolbar's left end, and the hint bar's width read from the picture (its box against the toolbar's colour)
#   #598: the Chord helper with no chord: opened from the Mac menu bar (a real click on "Tools", the entry chosen by typing its
#         first letters, as macOS menus allow, then Return); the picture of its header
# macui.sh <this build's app>
set -u; export LC_ALL=en_US.UTF-8; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/macui.log") 2>&1
sw_vers; fetch 0.1.35.1; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
python3 -m pip install --quiet --user --break-system-packages pillow 2>&1 | tail -1 || true
one() { # <name> <app> [window width]
  local name=$1 d="$out/$1" width=${3:-1024}; mkdir -p "$d"
  stop; rm -rf "$S" "$A"*; mkdir -p "$S"; ditto "$2" "$A"; cp mac2/profile/* "$S/"
  printf '0 25 %s 700\n' "$width" > "$S/main-window.txt" # (a window, not full screen: the Mac menu bar stays in the pictures)
  /usr/bin/open -n "$A" --args --demo; sleep 25; /usr/bin/osascript -e 'tell application id "com.ka1-s.lynx" to activate'; sleep 2
  "$W/box" key 53; sleep 2 # (Esc: the Start page keeps the current project)
  for style in pattern simple; do
    BOX="$W/box" PYTHONPATH="$here" python3 -c 'import sys, real; print(real.call("ui.layout", style=sys.argv[1]))' "$style"; sleep 3
    screencapture -x "$d/$style-full.png"; screencapture -x -R 0,25,620,110 "$d/$style-left.png"
    # (coordinator's row: the toolbar's controls that show, by their IDs (ui.list), inside the toolbar's band)
    BOX="$W/box" PYTHONPATH="$here" python3 - "$d/$style-toolbar.json" << 'PY'
import json, sys, real
win = real.call("ui.window").get("screen") or {}
top = win.get("y", 0)
ids = sorted({c.get("id") for c in real.call("ui.list", limit=2000).get("controls", [])
              if (c.get("screen") or {}).get("y", 9999) < top + 110 and (c.get("screen") or {}).get("width", 0) > 0})
json.dump(ids, open(sys.argv[1], "w"))
print("  toolbar controls showing:", len(ids))
PY
    python3 - "$d/$style-left.png" "$name $style" << 'PY'
import sys
from PIL import Image
img = Image.open(sys.argv[1]).convert("RGB")
# the hint bar: the widest run of one colour on a row of its box, other than the toolbar's own colour (the left end's
# most common colour), on each row of the picture; the widest such run is the box's width, in the picture's pixels
w, h = img.size
bg = max(img.getcolors(w * h), key=lambda c: c[0])[1]
best = (0, 0, 0)
for y in range(h):
    run, start, prev = 0, 0, None
    for x in range(w):
        p = img.getpixel((x, y))
        if p == prev and p != bg and sum(p) < 600:
            run += 1
        else:
            if prev is not None and run > best[0]:
                best = (run, start, y)
            run, start, prev = 1, x, p
    if run > best[0]:
        best = (run, start, y)
scale = 2 if w >= 1200 else 1
print(f"RESULT hint {sys.argv[2]}: the widest box on the toolbar's left end is {best[0] // scale} pt wide (from x {best[1] // scale}, row {best[2] // scale})")
PY
  done
  # #598: Pattern layout, the Chord helper from the Mac menu bar's Tools menu
  BOX="$W/box" PYTHONPATH="$here" python3 -c 'import real; print(real.call("ui.layout", style="pattern"))'; sleep 3
  x=$(BOX="$W/box" PYTHONPATH="$here" python3 - << 'PY'
import real
a = real.call("ui.find", target="menu:Tools")
print(a.get("found", False))
PY
)
  echo "  (the in-window Tools found: $x; with the menus in the Mac menu bar the click goes to the Mac menu bar instead)"
  "$W/box" click 493 11; sleep 1.5; screencapture -x "$d/598-1-tools.png"
  "$W/box" type "Chord helper"; sleep 0.8; screencapture -x "$d/598-2-typed.png"; "$W/box" key 36; sleep 3
  screencapture -x "$d/598-3-helper.png"
  BOX="$W/box" PYTHONPATH="$here" python3 - "$d" << 'PY'
import sys, subprocess, real
a = real.call("ui.find", target="window:chordHelper")
r = (a.get("control") or {}).get("screen") if a.get("found", True) else None
print("RESULT chord helper " + sys.argv[1].split("/")[-1] + ": " + ("open at " + str(r) if r else "NOT open"))
if r:
    p = real.to_screen(r["x"], r["y"])
    if p:
        subprocess.run(["/usr/sbin/screencapture", "-x", "-R", f"{p[0]},{p[1]},{min(r['width'], 900)},70", sys.argv[1] + "/598-4-header.png"])
PY
  stop
}
one 0.1.35.1 "$W/0.1.35.1.app"
one this-build "$1"
# (192d) a narrower window, where 0.1.35.1's hint bar shrank most
one 0.1.35.1-820 "$W/0.1.35.1.app" 820
one this-build-820 "$1" 820
python3 - "$out" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
for width in ("", "-820"):
    for style in ("pattern", "simple"):
        try:
            old = set(json.load(open(out / f"0.1.35.1{width}" / f"{style}-toolbar.json")))
            new = set(json.load(open(out / f"this-build{width}" / f"{style}-toolbar.json")))
        except Exception as e:
            print(f"RESULT panels {style} {width or '-1024'}: not read ({e})"); continue
        verdict = "ok" if not (old - new) else "FAIL"
        print(f"RESULT panels {style} {(width or '-1024')[1:]} px: 0.1.35.1 {len(old)}, this build {len(new)} toolbar controls; "
              f"missing here: {sorted(old - new) or 'none'}; new here: {sorted(new - old) or 'none'} -> {verdict}")
PY
echo; echo "== all"; grep '^RESULT' "$out/macui.log"
