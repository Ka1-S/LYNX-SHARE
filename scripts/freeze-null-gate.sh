#!/usr/bin/env bash
# freeze-null-gate.sh: the freeze null gate of a release (round 190wr, audit W2 GAP-D-freeze-01: 0.1.33 shipped a freeze
# whose frozen mix of FL Studio's "Ookay - Thief" demo nulled at -2.5 dB against the live render, after -94.6 dB in
# 0.1.32, and no gate ran `--freezetest` on a real project). Each project is frozen by the app's own check
# (`LYNX --freezetest <prefix> <project>`: every instrument channel frozen, the song rendered frozen and live) and the
# report's "null frozen vs live" line must be at or below GATE dB, with frozen and live of the same length.
#
# usage: scripts/freeze-null-gate.sh <LYNX binary> [results dir]
# env:
#   PROJECTS="thief latebus"   which projects (or paths to an .flp / .als / .lynx); "name:dB" sets that project's gate
#   GATE=-90                    the null a project must reach (dB) when it has no gate of its own. Late Bus has -87:
#                               it measured -87.9 dB in 0.1.32 as on main in 0.1.35 (worst sample against the peak, through its
#                               Master's three limiters), so the gate holds it there and catches a regression
#   FL_ROOT                     FL Studio's install folder (Thief, and LYNX_FL_INSTALL unless set); default:
#                               C:\Program Files\Image-Line\FL Studio 2026
#   TMO=1800                    seconds per project (Thief takes about 2 minutes, then the report's later checks run on:
#                               the app is stopped as soon as the null line is written)
# Needs a display for the app (DISPLAY, e.g. a private Xvfb). Exit 0 = every project passed.
set -u
APP=${1:?usage: freeze-null-gate.sh <LYNX binary> [results dir]}
OUT=${2:-$(mktemp -d "${TMPDIR:-/tmp}/freeze-null-gate.XXXXXX")}
GATE=${GATE:--90}
TMO=${TMO:-1800}
FL_ROOT=${FL_ROOT:-"/mnt/c/Program Files/Image-Line/FL Studio 2026"}
REPO=$(cd "$(dirname "$0")/.." && pwd)
# (Thief's samples and FL's native plugin data come from the FL install: without it the song renders differently, -86 dB)
export LYNX_FL_INSTALL="${LYNX_FL_INSTALL:-$FL_ROOT}"
mkdir -p "$OUT"

project_path() {
    case "$1" in
        thief) echo "$FL_ROOT/Data/Demo projects/Demo songs/Ookay - Thief.flp" ;;
        latebus) echo "$REPO/resources/demos/LYNX Demo - Late Bus.lynx" ;;
        *) echo "$1" ;;
    esac
}

failed=0
for spec in ${PROJECTS:-thief latebus:-87}; do
    p=${spec%%:*}
    gate=$GATE
    [ "$spec" != "$p" ] && gate=${spec#*:}
    path=$(project_path "$p")
    name=$(basename "$path" | tr -c 'A-Za-z0-9\n' '_')
    if [ ! -f "$path" ]; then
        echo "SKIP $p: no file at $path"
        failed=1
        continue
    fi
    report="$OUT/$name-report.txt"
    "$APP" --freezetest "$OUT/$name" "$path" > "$OUT/$name.out" 2>&1 &
    pid=$!
    line=""
    for _ in $(seq 1 "$TMO"); do
        line=$(grep -m1 "null frozen vs live" "$report" 2>/dev/null)
        [ -n "$line" ] && break
        kill -0 $pid 2>/dev/null || break
        sleep 1
    done
    kill $pid 2>/dev/null
    wait $pid 2>/dev/null; rc=$?
    if [ $rc -ge 128 ] && [ $rc != 143 ]; then # (143: ended by the line above)
        echo "FAIL $p: LYNX crashed, exit code $rc (see $OUT/$name.out)"
        failed=1
        continue
    fi
    if [ -z "$line" ]; then
        echo "FAIL $p: no null line (see $OUT/$name.out)"
        failed=1
        continue
    fi
    # "null frozen vs live: -94.6 dB (peak 1.0000, 10541983 / 10541983 samples)"
    db=$(sed -E 's/.*live: (-?[0-9.]+|-?inf) dB.*/\1/' <<< "$line")
    lengths=$(sed -nE 's/.*, ([0-9]+) \/ ([0-9]+) samples.*/\1 \2/p' <<< "$line")
    set -- $lengths
    if [ "${1:-x}" != "${2:-y}" ] || ! awk -v d="$db" -v g="$gate" 'BEGIN { exit ! (d == "-inf" || d + 0 <= g + 0) }'; then
        echo "FAIL $p: $line (gate $gate dB, equal lengths)"
        failed=1
    else
        echo "PASS $p: $line (gate $gate dB)"
    fi
done
[ $failed -eq 0 ] && echo "Freeze null gate: passed" || echo "Freeze null gate: FAILED"
exit $failed
