#!/usr/bin/env bash
# Round 196h (QUEUE-0.1.37 Q12): closing the window of a CLAP plug-in whose gui.hide waits for the host's main thread (as one run
# through yabridge can) must not hold LYNX (ci-round-linux.sh tests/round/clapclose196h.sh, with LYNX_CI_BASE for R5; 0.1.35.1 is
# downloaded). Real input on openbox (tools/clapclose196h.py). Red before: the window stays ~5 s (the test plug-in gives up then;
# a bridged one waits for ever).
set -u -o pipefail
mkdir -p "$TMPDIR/plugins" "$TMPDIR/old"
cc -shared -fPIC -O2 -Ithird_party/clap/include tools/testplugin/lynx_test_child.c -o "$TMPDIR/plugins/LYNX Test Child.clap" -ldl -lpthread || exit 2
curl -fsSL -o "$TMPDIR/old.tar.gz" https://github.com/Ka1-S/LYNX-SHARE/releases/download/v0.1.35.1-beta/LYNX-0.1.35.1-beta-linux-x86_64.tar.gz \
    && tar -C "$TMPDIR/old" -xzf "$TMPDIR/old.tar.gz"
OLD="$(find "$TMPDIR/old" -type f -name LYNX -perm -u+x | head -n 1)"
for pair in "old $OLD" "base ${BASE_APP:-}" "head $APP"; do
    read -r tag app <<< "$pair"
    [ -n "$app" ] && [ -x "$app" ] || { echo "$tag: no app" | tee -a "$OUT/summary.txt"; continue; }
    timeout 600 python3 tools/clapclose196h.py --app "$app" --plugins "$TMPDIR/plugins" --out "$OUT" --tag "$tag" > "$OUT/$tag.log" 2>&1
    echo "$tag: exit $?" | tee -a "$OUT/summary.txt"
done
python3 - "$OUT" <<'PY' | tee -a "$OUT/summary.txt"
import json, sys, os
out = sys.argv[1]; bad = 0
for tag in ("old", "base", "head"):
    p = os.path.join(out, tag + ".json")
    if not os.path.exists(p):
        print(tag, "no results"); bad |= tag == "head"; continue
    for r in json.load(open(p))[1:]:
        ms, says = r.get("window gone after ms"), r.get("plugin says", [])
        ok = ms is not None and ms < 1500 and not any(l.startswith("hide=FAIL") for l in says)
        print("%-5s %-4s window gone after %s ms; plug-in: %s %s" % (tag, r["case"], ms, "; ".join(says), r.get("error", "")))
        if tag == "head" and r["case"] == "own" and not ok: bad = 1  # (a bridged plug-in runs in LYNX's own process; the separate one is shown only)
print("clapclose196h:", "OK" if not bad else "FAIL")
sys.exit(bad)
PY
