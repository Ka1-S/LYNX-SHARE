#!/usr/bin/env bash
# Round 193d (PR #602 by FKHR26): the first start's welcome card, its setup row (Language, Sound: + Test, the plugin count), in
# en, de, pt-BR, ru and pl at 100, 150 and 200 %, as a user sees it: tests/round/welcomerow602.py on 0.1.35.1 (the release), the
# base (BASE_APP: R6 without the even gaps) and the head. Rows: 0.1.35.1 cuts a word somewhere (red); the base and the head
# show every word whole and inside the card; the base's gaps are uneven somewhere (red) and the head's between the row's parts are even (16 px at 100 %, within 3 px).
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
for i in 1 2 3; do sudo -n apt-get install -y -q tesseract-ocr tesseract-ocr-deu tesseract-ocr-por tesseract-ocr-rus tesseract-ocr-pol > "$OUT/apt.log" 2>&1 && break; sudo -n apt-get update -q >> "$OUT/apt.log" 2>&1; sleep 10; done
command -v tesseract > /dev/null || { echo "welcomerow602: no tesseract"; exit 2; }
[[ -n "${BASE_APP:-}" ]] || { echo "welcomerow602: no base build (BASE_APP)"; exit 2; }
rel="$OUT/rel"; mkdir -p "$rel/dl"
gh release download v0.1.35.1-beta --repo Ka1-S/LYNX-SHARE --pattern '*-linux-x86_64.tar.gz' --dir "$rel/dl" > /dev/null 2>&1 && tar -xzf "$rel"/dl/*.tar.gz -C "$rel"
REL_APP="$(find "$rel" -name LYNX -type f -perm -u+x | head -n 1)"
[[ -n "$REL_APP" ]] || { echo "welcomerow602: 0.1.35.1 not downloaded"; exit 2; }
python3 "$here/tests/round/welcomerow602.py" 0.1.35.1 "$REL_APP" "$OUT/0.1.35.1"
python3 "$here/tests/round/welcomerow602.py" base "$BASE_APP" "$OUT/base"
python3 "$here/tests/round/welcomerow602.py" head "$APP" "$OUT/head"
python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
ok, release_cut, base_uneven = True, False, False
for b in ("0.1.35.1", "base", "head"):
    cases = json.loads((out / b / "result.json").read_text())["cases"]
    for case, c in cases.items():
        whole = c.get("cardShown") and c.get("soundSeen") and c.get("languageWhole") and c.get("testWhole") and c.get("pluginsWhole") and not c.get("ellipsis")
        good = whole and c.get("inside")
        scale = int(case.rsplit("-", 1)[1])
        gaps = c.get("gaps") or []
        even = bool(gaps) and max(gaps) - min(gaps) <= 3 * scale // 100
        print(f"{b} {case}: {'whole' if whole else 'NOT whole'}, {'inside' if c.get('inside') else 'NOT inside'}; gaps {gaps} ({'even' if even else 'uneven'}); words {c.get('rowWords')}")
        if b == "0.1.35.1" and not whole:
            release_cut = True
        if b in ("base", "head") and not good:
            ok = False
        if b == "head" and not even:
            ok = False
        if b == "base" and gaps and not even:
            base_uneven = True
print("0.1.35.1 cuts a word: " + ("yes (red, as it should be)" if release_cut else "NO"))
print("the base's gaps are uneven somewhere: " + ("yes (red, as it should be)" if base_uneven else "NO"))
ok = ok and release_cut and base_uneven
print("welcomerow602=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
