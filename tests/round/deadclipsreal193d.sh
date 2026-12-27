#!/usr/bin/env bash
# Round 193d (wip/193d-deadclips), by a user's own input: a real right click (xdotool, from outside LYNX) on Facet EQ's band 1
# Attack, Release, SC Low and Gain in the open editor, on the base and on the head. The menu's entries are read from its
# picture by OCR (tesseract), not from LYNX. The base offers "Create automation clip" (and the other automation entries) for
# Attack, Release and SC Low; the head offers none of them there and keeps "Create automation clip" for Gain. Then a real drag
# on Attack and the key of "Automation for last tweaked parameter": the head's hint says "not for this control", the base's
# does not. Set-up (profile, project, the editor opened and moved) by files and --demo operations: tests/round/deadclipsreal193d.py.
# Pictures: $OUT/<base|head>/menu-<control>.png (the screen with the menu), menu-<control>-crop.png (the menu), hint-*.png.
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
command -v tesseract > /dev/null && command -v xwininfo > /dev/null || { echo "deadclipsreal193d: no tesseract / xwininfo"; tail "$OUT/apt.log"; exit 2; }
echo "screen: $(xdpyinfo 2> /dev/null | grep -m1 dimensions)"; tesseract --version 2>&1 | head -1
[[ -n "${BASE_APP:-}" ]] || { echo "deadclipsreal193d: no base build (BASE_APP)"; exit 2; }
python3 "$here/tests/round/deadclipsreal193d.py" base "$BASE_APP" "$OUT/base"
python3 "$here/tests/round/deadclipsreal193d.py" head "$APP" "$OUT/head"
python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
r = {b: json.loads((out / b / "result.json").read_text()) for b in ("base", "head")}
dead = ["Attack", "Release", "SC Low"]
gone = ["Edit events in the pattern", "Edit events in new window", "Create automation clip", "Link to internal controller", "Modulate with"]
must = ["Create automation clip", "Edit events in the pattern", "Edit events in new window"]
ok, base_red = True, True
for b in ("base", "head"):
    for e in r[b]["errors"]:
        print(f"{b}: error: {e}"); ok = False
    for ctl in dead + ["Gain"]:
        c = r[b]["controls"].get(ctl, {})
        ent = c.get("entries")
        if ent is None:
            print(f"{b} {ctl}: no menu read"); ok = False; base_red = base_red and b != "base"; continue
        shown = [e for e in gone if ent[e]]
        line = f"{b} {ctl}: offers {', '.join(shown) if shown else 'no automation entry'} (caption seen: {c.get('captionSeen')}, menu by {c.get('menuFoundBy', '?').split(':')[0]})"
        if ctl in dead:
            if b == "base" and not all(ent[e] for e in must):
                base_red = False; line += "  <- the base should offer them"
            if b == "head" and shown:
                ok = False; line += "  <- WRONG"
        else:
            if not ent["Create automation clip"]:
                ok = False if b == "head" else ok; line += "  <- WRONG: Gain has to offer Create automation clip"
                if b == "base": base_red = False
        print(line)
for b in ("base", "head"):
    t = r[b].get("lastTweaked") or []
    last = t[-1] if t else {}
    print(f"{b} key after a drag on Attack: hint {last.get('hint') or '(none read)'!r}, 'not for this' seen: {last.get('notForThisControl')}"
          f" ({last.get('attempt', 'not done')}), automation clips it made: {r[b].get('automationsAfterKey')}")
hk = (r["head"].get("lastTweaked") or [{}])[-1]
bk = (r["base"].get("lastTweaked") or [{}])[-1]
if hk.get("notForThisControl") is not True or not hk.get("automationHint") or hk.get("clipsMade"):
    print("head: the key did not say 'not for this control', or it made a clip"); ok = False
if bk.get("notForThisControl") is not False or bk.get("automationHint") or not bk.get("clipsMade"):
    print("base: the key's answer was not something else (it said 'not for this', or made no clip)"); base_red = False
if not base_red:
    print("the base is not red"); ok = False
else:
    print("the base is red, as it should be")
print("deadclipsreal193d=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
