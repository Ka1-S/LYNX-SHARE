#!/usr/bin/env bash
# Round 193d (197d's Windows pictures): with the first start's welcome card up, Alt+F4 and the window's close button quit LYNX,
# and Esc skips the card, by real X input: tests/round/welcomequit193d.py, on the base (0.1.35.1) and the head. On Linux the
# window manager (openbox) may close the window itself on Alt+F4, so the base may be green here; the Windows rows decide.
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
command -v xprop > /dev/null || { for i in 1 2 3; do sudo -n apt-get install -y -q x11-utils > "$OUT/apt.log" 2>&1 && break; sudo -n apt-get update -q >> "$OUT/apt.log" 2>&1; sleep 10; done; }
[[ -n "${BASE_APP:-}" ]] || { echo "welcomequit193d: no base build (BASE_APP)"; exit 2; }
python3 "$here/tests/round/welcomequit193d.py" base "$BASE_APP" "$OUT/base"
python3 "$here/tests/round/welcomequit193d.py" head "$APP" "$OUT/head"
python3 - "$OUT" << 'PY'
import json, sys
from pathlib import Path
out = Path(sys.argv[1])
ok = True
for b in ("base", "head"):
    r = json.loads((out / b / "result.json").read_text())["cases"]
    for case in ("altf4", "close", "esc", "second"):
        c = r.get(case, {})
        if case == "second":  # (192d) without the card: Alt+F4 quits once, with one save question for a changed project
            good = (c.get("noChangeExit") == 0 and c.get("changed") is True and c.get("alive1") and c.get("asked1")
                    and c.get("windowsAsked", 0) - c.get("windowsBefore", 0) <= 1 and c.get("aliveAfterCancel") and not c.get("askedAfterCancel")
                    and c.get("asked2") and c.get("exit") == 0 and c.get("crashFiles") == 0)
        elif case == "esc":
            good = c.get("cardShown") and c.get("running") and c.get("choice") == "skip"
        else:
            good = c.get("cardShown") and c.get("exit") == 0 and c.get("crashFiles") == 0
        print(f"{b} {case}: {'ok' if good else 'NOT'} {c}")
        if b == "head" and not good:
            ok = False
print("welcomequit193d=" + ("OK" if ok else "FAIL"))
sys.exit(0 if ok else 1)
PY
