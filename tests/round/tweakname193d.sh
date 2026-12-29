#!/usr/bin/env bash
# Round 193d: the Last tweaked read-out after a user's own drag (xdotool) on Facet EQ's band 1 Attack, a hidden parameter with
# a control of its own, in all 15 languages, on the base and on the head (tests/round/tweakname193d.py, from deadclipsreal193d).
# Red on the base (0.1.35.1: "Insert 1 - Param 151", cut to "Insert 1 - Para..."), green on the head: the control's own name
# ("1 Attack") and the caption whole. OCR reads the Latin and Cyrillic languages; ja, ko, zh-Hans and zh-Hant are pictures
# ($OUT/<build>-<lang>/readout.png), looked at by hand.
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
need=()
command -v tesseract > /dev/null || need+=(tesseract-ocr)
[[ -e /usr/share/tesseract-ocr/5/tessdata/rus.traineddata || -e /usr/share/tesseract-ocr/4.00/tessdata/rus.traineddata ]] || need+=(tesseract-ocr-rus)
command -v xwininfo > /dev/null || need+=(x11-utils)
python3 -c 'import PIL' 2> /dev/null || need+=(python3-pil)
if (( ${#need[@]} )); then
    for i in 1 2 3; do sudo -n apt-get install -y -q "${need[@]}" > "$OUT/apt.log" 2>&1 && break
        sudo -n apt-get update -q >> "$OUT/apt.log" 2>&1; sleep 10; done
fi
[[ -n "${BASE_APP:-}" ]] || { echo "tweakname193d: no base build (BASE_APP)"; exit 2; }
langs=(en de es fr id it ja ko nl pl pt-BR ru tr zh-Hans zh-Hant)
for l in "${langs[@]}"; do
    python3 "$here/tests/round/tweakname193d.py" "base-$l" "$BASE_APP" "$OUT/base-$l" "$l" > "$OUT/base-$l.log" 2>&1
    python3 "$here/tests/round/tweakname193d.py" "head-$l" "$APP" "$OUT/head-$l" "$l" > "$OUT/head-$l.log" 2>&1
done
# (round 193d, the coordinator: before/after pictures of the read-out at 200 % too) the same at a 200 % interface scale
big=(en de ja pl pt-BR)
for l in "${big[@]}"; do
    LYNX_UI_SCALE=200 python3 "$here/tests/round/tweakname193d.py" "base-$l-200" "$BASE_APP" "$OUT/base-$l-200" "$l" > "$OUT/base-$l-200.log" 2>&1
    LYNX_UI_SCALE=200 python3 "$here/tests/round/tweakname193d.py" "head-$l-200" "$APP" "$OUT/head-$l-200" "$l" > "$OUT/head-$l-200.log" 2>&1
done
python3 - "$OUT" "$here" "${langs[@]}" "${big[@]/%/-200}" << 'PY'
import json, re, sys
from pathlib import Path
out, here, langs = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3:]
def caption(lang):
    if lang == "en":
        return "LAST TWEAKED"
    for line in (here / "resources/i18n" / f"{lang}.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r'"LAST TWEAKED" = "(.*)"', line)
        if m:
            return m.group(1)
    return "?"
import unicodedata
# (accents off: OCR reads "ULTIMO AJUSTADO" for "ÚLTIMO AJUSTADO", "MODIFIE" for "MODIFIÉ"; run 52419162032)
norm = lambda s: re.sub(r"\W", "", "".join(c for c in unicodedata.normalize("NFKD", s.lower()) if not unicodedata.combining(c)))
ok, red = True, False
for case in langs:
    lang = case[:-4] if case.endswith("-200") else case
    for b in ("base", "head"):
        try:
            r = json.loads((out / f"{b}-{case}" / "result.json").read_text())
        except Exception as e:
            print(f"{b} {case}: not read ({e})"); ok = False; continue
        text = r.get("readout", "")
        ocrable = lang not in ("ja", "ko", "zh-Hans", "zh-Hant")
        name = "1attack" in norm(text)
        param = "param" in norm(text) or "парам" in norm(text)
        cap = norm(caption(lang)) in norm(text)
        line = f"{b} {case}: read-out {text[:90]!r}"
        if ocrable:
            line += f" | the control's name: {name}; 'Param': {param}; caption whole ({caption(lang)}): {cap}"
            if b == "head" and not (name and not param and cap):
                ok = False; line += "  <- WRONG"
            if b == "base" and param and not name:
                red = True
        else:
            line += " | (picture only)"
        print(line)
# (coordinator) French at this width: 0.1.35.1 hides the read-out (its row is 12 px short of the 396 px rule); the head shows it whole
try:
    fb = json.loads((out / "base-fr" / "result.json").read_text()).get("readout", "")
    fh = json.loads((out / "head-fr" / "result.json").read_text()).get("readout", "")
    cfr = norm(caption("fr"))
    print(f"fr: base read-out {'shown' if cfr in norm(fb) else 'missing'}; head {'shown, whole' if cfr in norm(fh) and '1attack' in norm(fh) else 'NOT shown whole'}")
    if cfr in norm(fh) and "1attack" in norm(fh) and cfr not in norm(fb):
        red = True
    elif not (cfr in norm(fh) and "1attack" in norm(fh)):
        ok = False
except Exception as e:
    print(f"fr: not read ({e})"); ok = False
print("the base is red, as it should be" if red else "the base is not red"); ok = ok and red
print("tweakname193d=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
