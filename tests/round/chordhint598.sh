#!/usr/bin/env bash
# Issue #598 (round 193d), by a user's own input: the Chord helper opened from the menu bar (Tools > Chord helper..., real
# xdotool clicks, the entry found by OCR) with no chord selected, in the Pattern, Clip-launch and Simple layouts. Its header
# must read the hint "Select a chord in the Piano roll: two or more notes that play together" whole, with no "Key" or "Mode"
# drawn over it. Red on the base (0.1.35.1 / R5 draw both names over the hint), green on the head. Set-up (profile, layout)
# by files and --demo operations: tests/round/chordhint598.py. Pictures: $OUT/<base|head>/<layout>-3-header.png.
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
need=()
command -v tesseract > /dev/null || need+=(tesseract-ocr)
command -v xwininfo > /dev/null || need+=(x11-utils)
python3 -c 'import PIL' 2> /dev/null || need+=(python3-pil)
if (( ${#need[@]} )); then
    for i in 1 2 3; do sudo -n apt-get install -y -q "${need[@]}" > "$OUT/apt.log" 2>&1 && break
        sudo -n apt-get update -q >> "$OUT/apt.log" 2>&1; sleep 10; done
fi
command -v tesseract > /dev/null && command -v xwininfo > /dev/null || { echo "chordhint598: no tesseract / xwininfo"; exit 2; }
[[ -n "${BASE_APP:-}" ]] || { echo "chordhint598: no base build (BASE_APP)"; exit 2; }
python3 "$here/tests/round/chordhint598.py" base "$BASE_APP" "$OUT/base"
python3 "$here/tests/round/chordhint598.py" head "$APP" "$OUT/head"
python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
r = {b: json.loads((out / b / "result.json").read_text()) for b in ("base", "head")}
ok, red = True, True
for b in ("base", "head"):
    for e in r[b]["errors"]:
        print(f"{b}: error: {e}"); ok = False
    for layout in ("pattern", "clipLaunch", "simple"):
        row = r[b]["layouts"].get(layout, {})
        if "error" in row or "whole" not in row:
            print(f"{b} {layout}: not read ({row.get('error', 'no row')})"); ok = False
            if b == "base": red = False
            continue
        print(f"{b} {layout}: header {row['header']!r}; against the hint {row['hintRatio']} (whole at 0.93 or more); Key/Mode words {row['keyOrModeSeen']}")
        if b == "head" and not row["whole"]:
            ok = False; print(f"  <- WRONG: the head's hint is not whole")
        if b == "base" and row["whole"]:
            red = False
# (192d) with a chord selected both names stand beside their chips, on the base and on the head
for b in ("base", "head"):
    c = r[b].get("chord") or {}
    if "namesShown" not in c:
        print(f"{b} with a chord: not read ({c.get('error', 'no row')})"); ok = False; continue
    print(f"{b} with a chord: header {c['header']!r}; Key/Mode words {c['keyOrModeSeen']}")
    if not c["namesShown"]:
        ok = False; print("  <- WRONG: Key and Mode should be shown with a chord")
# (coordinator) F7: whose window had the keyboard, did F7 open the Piano roll, did F9 open the Mixer in the same state
for b in ("base", "head"):
    c = r[b].get("chord") or {}
    f = c.get("focus") or {}
    print(f"{b} F7: keyboard focus on X window {f.get('window')} '{f.get('name')}' of pid {f.get('pid')} (LYNX is {f.get('lynxPid')});"
          f" F7 opened the Piano roll: {c.get('f7OpenedPianoRoll')}; F9 then: {c.get('f9')}; opened by: {c.get('pianoRollBy', 'F7')}")
print("the base is red, as it should be" if red else "the base is not red"); ok = ok and red
print("chordhint598=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
