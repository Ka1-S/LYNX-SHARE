#!/usr/bin/env bash
# Round 193d: where a real mouse wheel scrolls Settings' General page (xdotool button 5 on a 7 x 8 grid), on the base and the
# head. A probe first (facts, pictures $OUT/<base|head>/page-marked.png: green = the page scrolled, red = it stood still);
# it becomes the red test of the fix: every point scrolls, except over a control that uses the wheel itself.
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
python3 -c 'import PIL' 2> /dev/null || sudo -n apt-get install -y -q python3-pil > "$OUT/apt.log" 2>&1
[[ -n "${BASE_APP:-}" ]] || { echo "setwheel193d: no base build (BASE_APP)"; exit 2; }
python3 "$here/tests/round/setwheel193d.py" base "$BASE_APP" "$OUT/base"
python3 "$here/tests/round/setwheel193d.py" head "$APP" "$OUT/head"
python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
for b in ("base", "head"):
    r = json.loads((out / b / "result.json").read_text())
    for e in r["errors"]:
        print(f"{b}: error: {e}")
    pts = r["points"]
    still = [p for p in pts if not p["moved"]]
    print(f"{b}: {len(pts) - len(still)} of {len(pts)} points scroll the page")
    for p in still:
        print(f"  {b} still at {p['x']},{p['y']}")
print("setwheel193d=PROBE")
PY
