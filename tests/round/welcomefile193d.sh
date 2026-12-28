#!/usr/bin/env bash
# 195o's find (round 193d): LYNX started with a project to open showed the first run's welcome card over it. Started as a user
# starts it (the program, with or without a project; no --demo), fresh profiles: tests/round/welcomefile193d.py. Red on the
# base (0.1.35.1: the card over the project in A2 and B1), green on the head (no card over a project; the card waits for the
# next plain start, A3 and B2, where it shows on both).
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
need=()
command -v tesseract > /dev/null || need+=(tesseract-ocr)
python3 -c 'import PIL' 2> /dev/null || need+=(python3-pil)
if (( ${#need[@]} )); then
    for i in 1 2 3; do sudo -n apt-get install -y -q "${need[@]}" > "$OUT/apt.log" 2>&1 && break
        sudo -n apt-get update -q >> "$OUT/apt.log" 2>&1; sleep 10; done
fi
[[ -n "${BASE_APP:-}" ]] || { echo "welcomefile193d: no base build (BASE_APP)"; exit 2; }
python3 "$here/tests/round/welcomefile193d.py" base "$BASE_APP" "$OUT/base"
python3 "$here/tests/round/welcomefile193d.py" head "$APP" "$OUT/head"
python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
r = {b: json.loads((out / b / "result.json").read_text()) for b in ("base", "head")}
shown = lambda s: any(m.startswith("welcome card shown") or m.startswith("welcome card asked") or m == "setup wizard shown" for m in s["marks"])
waits = lambda s: any("waits" in m for m in s["marks"])
ok, red = True, True
for b in ("base", "head"):
    for e in r[b]["errors"]:
        print(f"{b}: error: {e}"); ok = False
    for tag in ("A1", "A2", "A3", "B1", "B2"):
        s = r[b]["starts"].get(tag)
        if not s:
            print(f"{b} {tag}: no start"); ok = False; continue
        print(f"{b} {tag} ({'with the project' if s['file'] else 'plain'}): trace {s['marks']}; card on the screen {s['cardSeen']}; running {s['running']}")
    st = r[b]["starts"]
    if any(t not in st for t in ("A1", "A2", "A3", "B1", "B2")):
        continue
    over = [t for t in ("A2", "B1") if shown(st[t]) or st[t]["cardSeen"]]
    later = [t for t in ("A3", "B2") if not (shown(st[t]) and st[t]["cardSeen"])]
    if b == "base":
        red = bool(over)
        print(f"base: the card over the project in {over or 'none'}")
    else:
        if over:
            ok = False; print(f"head: WRONG, the card over the project in {over}")
        if not all(waits(st[t]) for t in ("A2", "B1")):
            ok = False; print("head: WRONG, a start with the project does not say the card waits")
        if later:
            ok = False; print(f"head: WRONG, the card did not come at the next plain start in {later}")
    if not shown(st["A1"]):
        ok = False; print(f"{b}: A1 showed no card (the test's own start)")
print("the base is red, as it should be" if red else "the base is not red"); ok = ok and red
print("welcomefile193d=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
