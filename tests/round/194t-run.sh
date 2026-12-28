#!/usr/bin/env bash
# Round 194t: one scenario of tests/round/sweep194t.py on one build, on a fresh private profile.
#   194t-run.sh <scenario> <app> <name>      in round-linux.yml's check environment (DISPLAY, OUT, TMPDIR); exit: the scenario's
# The scenario's pictures, its report and LYNX's log go to $OUT/<scenario>/<name>/.
set -uo pipefail
sc="$1" app="$2" name="$3"
here="$(cd "$(dirname "$0")" && pwd)"
d="$OUT/$sc/$name" p="$TMPDIR/p194t-$sc-$name"; rm -rf -- "${p:?}"; mkdir -p "$d" "$p/home/.config" "$p/tmp"
export LYNX_PROFILE_DIR="$p" HOME="$p/home" XDG_CONFIG_HOME="$p/home/.config" SWEEP_HOME="$p/home"
python3 "$here/sweep194t.py" prepare "$sc" "$p" || exit 2
open=(); [[ -f "$p/LYNX/open.lynx" ]] && open=("$p/LYNX/open.lynx")
TMPDIR="$p/tmp" "$app" "${open[@]}" --demo > "$d/app.log" 2>&1 & pid=$!
for _ in $(seq 90); do [[ -f "$p/LYNX/control/connection.json" ]] && break; sleep 1; done
sleep 3
SWEEP_PID=$pid timeout 600 python3 "$here/sweep194t.py" "$sc" "$d" > "$d/report.txt" 2>&1; rc=$?
kill -0 "$pid" 2> /dev/null || { echo "FAIL LYNX has ended (crash or quit)" >> "$d/report.txt"; rc=1; }
kill "$pid" 2> /dev/null; sleep 2; kill -9 "$pid" 2> /dev/null; wait "$pid" 2> /dev/null
sed "s/^/  [$name] /" "$d/report.txt"
exit "$rc"
