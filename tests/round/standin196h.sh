#!/usr/bin/env bash
# Round 196h: a plug-in in a separate process opens its window fully on the screen and never under LYNX's stand-in window
# (ci-round-linux.sh tests/round/standin196h.sh with LYNX_CI_BASE for R5; 0.1.35.1 is downloaded). openbox, a real click on the
# channel button, the X server's stacking order (tools/standin196h.py). At 100, 150 and 200 % (LYNX_UI_SCALE).
set -u -o pipefail
mkdir -p "$TMPDIR/plugins" "$TMPDIR/old"
cc -shared -fPIC -O2 -DLYNX_TEST_VIEW -Ithird_party/clap/include tools/testplugin/lynx_test_child.c -o "$TMPDIR/plugins/LYNX Test Child.clap" -ldl -lpthread || exit 2
curl -fsSL -o "$TMPDIR/old.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz \
    && tar -C "$TMPDIR/old" -xzf "$TMPDIR/old.tar.gz"
OLD="$(find "$TMPDIR/old" -type f -name LYNX -perm -u+x | head -n 1)"
for build in "old $OLD" "base ${BASE_APP:-}" "head $APP"; do
    read -r name app <<< "$build"
    [ -n "$app" ] && [ -x "$app" ] || { echo "$name: no app" | tee -a "$OUT/summary.txt"; continue; }
    for scale in 100 150 200; do
        timeout 300 python3 tools/standin196h.py --app "$app" --plugins "$TMPDIR/plugins" --out "$OUT" --tag "$name-$scale" --scale "$scale" > "$OUT/$name-$scale.log" 2>&1
        echo "$name-$scale: exit $?" | tee -a "$OUT/summary.txt"
    done
done
python3 - "$OUT" <<'PY' | tee -a "$OUT/summary.txt"
import json, os, sys
out = sys.argv[1]; bad = 0
for name in ("old", "base", "head"):
    for scale in (100, 150, 200):
        p = os.path.join(out, "%s-%d.json" % (name, scale))
        if not os.path.exists(p):
            print(name, scale, "no results"); bad |= name == "head"; continue
        r = json.load(open(p))
        ok = (r.get("stand-in over the window at open") is False and r.get("stand-in over the window after a click on the stand-in") is False
              and r.get("window on the screen") is True)
        print("%-5s %3d %%  stand-in over the plug-in's window: at open %s, after a click on the stand-in %s; window on the screen %s; opened by %s %s"
              % (name, scale, r.get("stand-in over the window at open"), r.get("stand-in over the window after a click on the stand-in"),
                 r.get("window on the screen"), r.get("opened by"), r.get("error", "")))
        if name == "head" and not ok: bad = 1
print("standin196h:", "OK" if not bad else "FAIL")
sys.exit(bad)
PY
