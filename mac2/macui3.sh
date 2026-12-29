#!/bin/bash
# Round 193d, throw-away, issue #322 (option A, the hint strip): the released 0.1.35.1 against this build on a real Mac, the
# menus in the Mac menu bar (the default), Pattern and Simple, windows 820, 1024, 1100, 1280 and 1440 px wide.
#   panels: the toolbar's panels, found in the picture of its band as the runs of columns that hold something other than the
#           band's colour; their places must be the same as 0.1.35.1's at each width (the meters' values may differ)
#   hint:   OCR of the hint at 1024 and 820 (this build: in the strip under the toolbar) must read whole
#   pictures of everything, the strip with the "Remote control active" banner above it (both show with --demo)
# macui3.sh <this build's app>
set -u; export LC_ALL=en_US.UTF-8; . "$(dirname "$0")/lib.sh"; exec > >(tee "$out/macui3.log") 2>&1
sw_vers; fetch 0.1.35.1; clang -o "$W/box" mac2/box.c -framework ApplicationServices || exit 1
python3 -m pip install --quiet --user --break-system-packages pillow 2>&1 | tail -1 || true
brew list tesseract > /dev/null 2>&1 || brew install tesseract > /dev/null 2>&1 || echo "(no tesseract)"
# a screen wide enough for 1440 px: the runner's virtual display is 1024 x 768 unless it takes a larger mode
brew list displayplacer > /dev/null 2>&1 || brew install jakehilborn/jakehilborn/displayplacer > /dev/null 2>&1 || true
if command -v displayplacer > /dev/null; then
  displayplacer list | sed -n '1,40p'
  id=$(displayplacer list | sed -n 's/^Persistent screen id: //p' | head -1)
  for res in 1920x1080 1680x1050 1600x900 1440x900; do displayplacer "id:$id res:$res" > /dev/null 2>&1 && break; done
fi
system_profiler SPDisplaysDataType | grep -i resolution
one() { # <name> <app> <width>
  local name=$1 width=$3 d="$out/$1-$3"; mkdir -p "$d"
  stop; rm -rf "$S" "$A"*; mkdir -p "$S"; ditto "$2" "$A"; cp mac2/profile/* "$S/"
  printf '0 25 %s 700\n' "$width" > "$S/main-window.txt"
  /usr/bin/open -n "$A" --args --demo; sleep 25; /usr/bin/osascript -e 'tell application id "com.ka1-s.lynx" to activate'; sleep 2
  "$W/box" key 53; sleep 2
  for style in pattern simple; do
    BOX="$W/box" PYTHONPATH="$here" python3 -c 'import sys, real; print(real.call("ui.layout", style=sys.argv[1]))' "$style"; sleep 3
    "$W/box" scroll 1700 900 0; sleep 0.8 # (the mouse outside the window: the idle hint, "Point at anything for help", in both builds)
    screencapture -x "$d/$style-full.png"
    BOX="$W/box" PYTHONPATH="$here" python3 - "$d/$style-full.png" "$d/$style.json" "$name" "$width" "$style" << 'PY'
import json, re, subprocess, sys, real
from PIL import Image, ImageOps
pic, outp, name, width, style = sys.argv[1:6]
win = real.call("ui.window").get("screen") or {}
img = Image.open(pic).convert("RGB")
# (the picture is in pixels, the places in points: the desktop's width in points from the Finder)
pts = subprocess.run(["/usr/bin/osascript", "-e", 'tell application "Finder" to get bounds of window of desktop'], capture_output=True, text=True).stdout
try:
    scale = img.width / float(pts.split(",")[2])
except Exception:
    scale = 1.0
p = real.to_screen(win.get("x", 0), win.get("y", 0)) or (0, 25)
# the toolbar band: from the window's top below its title, 80 points high; its colour is the band's most common one
x0, y0 = int(p[0] * scale), int((p[1]) * scale)
band = img.crop((x0, y0, x0 + int(int(width) * scale), y0 + int(78 * scale)))
bg = max(band.getcolors(band.width * band.height), key=lambda c: c[0])[1]
cols = []
for x in range(band.width):
    n = sum(1 for y in range(band.height) if sum(abs(a - b) for a, b in zip(band.getpixel((x, y)), bg)) > 40)
    cols.append(n)
segs, start = [], None
for x, n in enumerate(cols + [0]):
    if n > 0 and start is None:
        start = x
    if n == 0 and start is not None:
        if x - start >= int(6 * scale):
            segs.append([round(start / scale), round(x / scale)])
        start = None
band.save(pic.replace("-full.png", "-band.png"))
# the hint: in this build at a narrow width, the strip under the toolbar (and the banner); OCR of the area under the band
ocr = ""
try:
    area = img.crop((x0, y0, x0 + int(int(width) * scale), y0 + int(150 * scale)))
    g = ImageOps.autocontrast(ImageOps.invert(ImageOps.grayscale(area))).resize((area.width * 2, area.height * 2))
    g.save(pic.replace("-full.png", "-ocr.png"))
    ocr = " ".join(subprocess.run(["tesseract", pic.replace("-full.png", "-ocr.png"), "stdout", "--psm", "6"], capture_output=True, text=True).stdout.split())
except Exception as e:
    ocr = f"(no OCR: {e})"
json.dump({"segments": segs, "ocr": ocr, "window": win}, open(outp, "w"))
print(f"  {name} {width} {style}: window {win.get('width')} pt wide; {len(segs)} panel runs; OCR: {ocr[:200]}")
PY
  done
  stop
}
for w in 820 1024 1100 1280 1440; do one 0.1.35.1 "$W/0.1.35.1.app" $w; one this-build "$1" $w; done
# (192d) a passing hint and a resize by the mouse: Pattern at 1440, a plug-in scan started (set-up), the window's bottom right
# corner dragged 30 pt in and back out by real mouse events while "Scanning for plugins..." shows; the strip must not appear
passing() { # <name> <app>
  local name=$1 d="$out/$1-passing"; mkdir -p "$d"
  stop; rm -rf "$S" "$A"*; mkdir -p "$S"; ditto "$2" "$A"; cp mac2/profile/* "$S/"
  printf '0 25 1440 700\n' > "$S/main-window.txt"
  /usr/bin/open -n "$A" --args --demo; sleep 25; /usr/bin/osascript -e 'tell application id "com.ka1-s.lynx" to activate'; sleep 2
  "$W/box" key 53; sleep 2
  BOX="$W/box" PYTHONPATH="$here" python3 -c 'import real; print(real.call("ui.layout", style="pattern")); print(real.call("plugin.scan"))'; sleep 0.5
  "$W/box" scroll 1700 900 0; screencapture -x "$d/1-scan.png"
  "$W/box" drag 1439 724 1409 724; sleep 0.8; "$W/box" drag 1409 724 1439 724; sleep 1.2
  "$W/box" scroll 1700 900 0; screencapture -x "$d/2-resized.png"
  BOX="$W/box" PYTHONPATH="$here" python3 -c 'import real; print("scan:", real.call("plugin.scan", status=True)); print("window:", real.call("ui.window").get("screen"))'
  sleep 20; screencapture -x "$d/3-later.png"
  stop
}
passing 0.1.35.1 "$W/0.1.35.1.app"; passing this-build "$1"
python3 - "$out" << 'PY'
import sys
from pathlib import Path
from PIL import Image, ImageChops
out = Path(sys.argv[1])
def under(p):  # the area under the banner (a strip shows there), against the same area of 0.1.35.1's picture
    return Image.open(p).convert("RGB").crop((0, 145, 1440, 200))
for pic in ("1-scan", "2-resized", "3-later"):
    a, b = under(out / f"0.1.35.1-passing/{pic}.png"), under(out / f"this-build-passing/{pic}.png")
    n = sum(1 for v in ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v > 40 else 0).getdata() if v)
    print(f"RESULT passing {pic}: under the banner {n} px differ from 0.1.35.1 -> {'no strip' if n <= 200 else 'STRIP'}")
PY
python3 - "$out" << 'PY'
import json, re, sys
from pathlib import Path
out = Path(sys.argv[1])
hint = "Pointatanythingforhelp"
from PIL import Image, ImageChops
def differ(pa, pb, box):
    a = Image.open(pa).convert("RGB").crop(box); b = Image.open(pb).convert("RGB").crop(box)
    d = ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v > 40 else 0)
    return sum(1 for v in d.getdata() if v), d.getbbox()
norm = lambda t: re.sub(r"[^a-z]", "", t.lower())
whole = lambda t: "pointatanythingforhelp" in norm(t) and "playstop" in norm(t)  # (the idle hint, its first words and its last)
for w in (820, 1024, 1100, 1280, 1440):
    for style in ("pattern", "simple"):
        pa, pb = out / f"0.1.35.1-{w}" / f"{style}-full.png", out / f"this-build-{w}" / f"{style}-full.png"
        try:
            ja = json.load(open(out / f"0.1.35.1-{w}" / f"{style}.json")); jb = json.load(open(out / f"this-build-{w}" / f"{style}.json"))
        except Exception as e:
            print(f"RESULT {style} {w}: not read ({e})"); continue
        wa, wb = whole(ja["ocr"]), whole(jb["ocr"])
        n, where = differ(pa, pb, (40, 53, w, 128))   # the toolbar band right of the hint column: the panels
        m, wm = differ(pa, pb, (0, 25, w, 200))       # the window's whole top: toolbar, banner, strip
        st, _ = differ(pa, pb, (0, 145, w, 200))      # (192d) under the banner: a strip there in this build only
        print(f"STRIP {style} {w}: {'yes' if st > 200 else 'no'} ({st} px differ under the banner)")
        if wa:
            ok = wb and m == 0
            print(f"RESULT {style} {w}: 0.1.35.1's hint whole; this build's whole: {wb}; the top differs in {m} px {wm or ''} -> {'ok' if ok else 'FAIL'}")
        else:
            ok = wb and n == 0
            print(f"RESULT {style} {w}: 0.1.35.1's hint cut; this build's whole (strip): {wb}; the panels differ in {n} px {where or ''} -> {'ok' if ok else 'FAIL'}")
PY
echo; echo "== all"; grep '^RESULT' "$out/macui3.log"
