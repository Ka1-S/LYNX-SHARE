#!/usr/bin/env bash
# 1920 x 1080 at 100 %: every window of this build beside the build without the change: no size, no picture may differ.
# A live display (a meter's needle, a light) can stand still twice in one build and twice elsewhere in the other: a window whose
# picture alone differs is looked at again, up to two rounds more, and is the same only if the picture each build showed most often
# was seen in the other build too. A window whose picture changes within one build is compared by its size alone; the last line counts them.
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"
differing() { # <gate folder of round 1> [<of round 2> ...]: the windows whose picture differs in round 1 and is still not the same
    python3 -I - "$@" <<'P'
import collections, glob, re, sys
first = re.findall(r"^- LOOK (.*): pixels changed \(", open(sys.argv[1] + "/window-gate-100.md", encoding="utf-8").read(), re.M)
seen = {}
for folder in sys.argv[1:]:
    for build in ("head", "base"):
        for path in glob.glob(f"{folder}/{build}-100-*.tsv"):
            for line in open(path, encoding="utf-8"):
                cells = line.rstrip("\n").split("\t")
                if not line.startswith("#") and cells[-1] not in ("", "none"): # ("none": the picture could not be taken)
                    seen.setdefault((build, cells[0]), collections.Counter())[cells[-1]] += 1
def usual(build, name):
    pictures = seen.get((build, name), {})
    return {p for p, n in pictures.items() if n == max(pictures.values())}
for name in first:
    head, base = usual("head", name), usual("base", name)
    if not head or not base or not head <= set(seen[("base", name)]) or not base <= set(seen[("head", name)]):
        print(name)
P
}
[[ "${1:-}" != --differing ]] || { shift; differing "$@"; exit; }
Xvfb :121 -screen 0 1920x1080x24 -nolisten tcp > /dev/null 2>&1 & x=$!
sleep 2; DISPLAY=:121 openbox > /dev/null 2>&1 & wm=$!
sleep 2
DISPLAY=:121 xdotool mousemove 1919 1079 || { echo "FAIL no xdotool: the pointer would lie over the windows"; kill "$wm" "$x"; exit 1; }
rc=0; folders=(); left=
for round in 1 2 3; do
    folders+=("$OUT/gate$round")
    DISPLAY=:121 SCALES=100 RUNS=2 NO_INSTRUCTIONS=1 "$here/scripts/window-gate.sh" "$APP" "$BASE_APP" "$OUT/gate$round" > "$OUT/gate$round.log" 2>&1 || rc=1
    echo "=== round $round"; cat "$OUT/gate$round.log"
    grep -E "^- (FAIL|LOOK) .*(size |missing|opens nothing|new window)" "$OUT/gate$round/window-gate-100.md" && rc=1
    [[ $rc == 0 ]] && left="$(differing "${folders[@]}")" || { rc=1; break; }
    [[ -n "$left" ]] || break
    echo "=== the picture differs so far: ${left//$'\n'/, }"
done
kill "$wm" "$x" 2> /dev/null
echo "=== 1920 x 1080, 100 %, rounds: $round; windows compared: $(grep -vc '^#\|^window' "$OUT/gate1/head-100-1.tsv"); of these by size alone (picture changes by itself): $(grep -c '| animated |$' "$OUT/gate1/window-gate-100.md"); picture not the same: ${left:-none}"
[[ $rc == 0 && -z "$left" ]] && echo "ok" || { echo "FAIL"; exit 1; }
