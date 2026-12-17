#!/usr/bin/env bash
# audit-plugcpu-vs-fl.sh (round 190wi, audit 0.1.35 protocol A §4.6 / §6, B §4.5): CPU per plugin instance, LYNX vs FL
# Studio, in exact CPU cycles on Windows (cyclemeter.exe, 190wa), in a quiet window. Top items only.
#
#   audit-plugcpu-vs-fl.sh <ITEM> --template <one-instance.flp> [--plugin NAME] [--instances 8] [--reps 3]
#       [--seconds 20] [--lynx-exe 'C:\…\LYNX.exe'] [--apps "lx fl"] [--round 190xx] [--root DIR] [--effect] [--run]
#   audit-plugcpu-vs-fl.sh --selftest
#
# Without --run (default) it only writes the two projects and prints the plan: x1.flp = the template (one instance of
# the plugin playing the measurement notes; e.g. the plugin's FL render test "Data/System/Render tests/<NAME>.flp" or
# the preset-bank template of audit-presetbank.py) and x<N>.flp = N instances playing the same notes (plugcpu_flp.py),
# into <root>/evidence/<D>/<ITEM>/plugcpu/. With --run, for each repetition and each app (interleaved) and each
# project: the GUI lock (+ the FL lock for FL, GUI first), the owner-idle gate, then audit-play.ps1: the project opens,
# Space is posted to its window, after the settle the process's cycles are counted for --seconds, the process is
# stopped by its own PID. LYNX starts only through coord-scripts\lynxgui-launch.ps1 (test mode, isolated profile).
# The whole run holds the quiet lock it creates ("<round> audit-plugcpu (expiry)", 30 min max; refused when another
# round holds one) so no other job runs beside the measurement.
# Per-instance cost = (cycles/s of x<N> − cycles/s of x1) / (N − 1): the app's own idle / UI cost cancels.
# Output: plugcpu/runs.jsonl, <ITEM>/plugcpu-summary.json (per app, LYNX / FL ratio, dimension-5 score: ≤ 0.5× FL → 10,
# ≤ 1× → 8, ≤ 1.5× → 6, else 4) and the card lines.
# Rules kept: FL audio stays FL Studio ASIO 44.1 kHz (never touched); nothing is recorded; no injected input (window
# messages to the app's own window only); one FL instance; the FL project's "save changes?" never appears (the process
# is stopped, as perf-vs-fl.ps1 does).
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../.." && pwd)"
PS=/mnt/c/Windows/System32/WindowsPowerShell/v1.0/powershell.exe
FL='C:\Program Files\Image-Line\FL Studio 2026\FL64.exe'
ROOT="${AUDIT035_ROOT:-/mnt/e/lynx-work/audit035}"
ITEM=""; TEMPLATE=""; PLUGIN=""; EFFECT=0; N=8; REPS=3; SECS=20; LYNX_EXE=""; APPS="lx fl"; ROUND=190wi; RUN=0; SELFTEST=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --template) TEMPLATE="$2"; shift 2 ;; --plugin) PLUGIN="$2"; shift 2 ;; --instances) N="$2"; shift 2 ;;
        --reps) REPS="$2"; shift 2 ;; --seconds) SECS="$2"; shift 2 ;; --lynx-exe) LYNX_EXE="$2"; shift 2 ;;
        --apps) APPS="$2"; shift 2 ;; --round) ROUND="$2"; shift 2 ;; --root) ROOT="$2"; shift 2 ;;
        --run) RUN=1; shift ;; --effect) EFFECT=1; shift ;; --selftest) SELFTEST=1; shift ;;
        -h|--help) sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        -*) echo "unknown option $1" >&2; exit 2 ;;
        *) ITEM="$1"; shift ;;
    esac
done

if (( SELFTEST )); then
    fails=0; checks=0; T=$(mktemp -d)
    ck () { checks=$((checks+1)); if eval "$1"; then :; else echo "  FAIL $2"; fails=$((fails+1)); fi; }
    python3 "$HERE/plugcpu_flp.py" --selftest > "$T/py.log" 2>&1; ck "[[ $? == 0 ]]" "plugcpu_flp.py --selftest"
    python3 -c "import sys; sys.path.insert(0, '$HERE'); import plugcpu_flp, flplib; flplib.write_file('$T/t.flp', plugcpu_flp.fixture())"
    out=$(AUDIT035_ROOT="$T/root" "$0" A-3xOsc --template "$T/t.flp" --plugin "3x Osc" --instances 4 2>&1); rc=$?
    ck "[[ $rc == 0 ]]" "dry run exit 0"
    ck "[[ -s '$T/root/evidence/A/A-3xOsc/plugcpu/x4.flp' && -s '$T/root/evidence/A/A-3xOsc/plugcpu/x1.flp' ]]" "x1 / x4 projects written"
    ck "[[ \"\$out\" == *'quiet lock'* && \"\$out\" == *cyclemeter* && \"\$out\" == *'lynxgui-launch'* && \"\$out\" == *'dry run'* ]]" "plan names the gates"
    ck "[[ \$(grep -c 'run lx x4 rep' <<< \"\$out\") == 3 && \$(grep -c 'run fl x1 rep' <<< \"\$out\") == 3 ]]" "plan lists 3 reps × apps × projects"
    out=$(AUDIT035_ROOT="$T/root" "$0" A-3xOsc --template "$T/t.flp" --run 2>&1); rc=$?
    ck "[[ $rc == 2 && \"\$out\" == *--lynx-exe* ]]" "--run without --lynx-exe is refused"
    $PS -NoProfile -ExecutionPolicy Bypass -File "$(wslpath -w "$HERE/audit-play.ps1")" -SelfTest > "$T/ps.log" 2>&1
    ck "grep -q PASS '$T/ps.log'" "audit-play.ps1 -SelfTest (window helper compiles, cyclemeter.exe present)"
    rm -rf "$T"
    echo "selftest audit-plugcpu-vs-fl: $([[ $fails == 0 ]] && echo PASS || echo FAIL) ($checks checks, $fails failures)"
    exit $(( fails > 0 ))
fi

[[ -n "$ITEM" && -n "$TEMPLATE" ]] || { echo "usage: $0 <ITEM> --template <one-instance.flp> [...] (--help)" >&2; exit 2; }
D="${ITEM%%-*}"; OUT="$ROOT/evidence/$D/$ITEM/plugcpu"; mkdir -p "$OUT"
cp -f "$TEMPLATE" "$OUT/x1.flp"
pargs=(make "$TEMPLATE" "$OUT/x$N.flp" --instances "$N"); [[ -n "$PLUGIN" ]] && pargs+=(--plugin "$PLUGIN"); (( EFFECT )) && pargs+=(--effect)
python3 "$HERE/plugcpu_flp.py" "${pargs[@]}" || { echo "could not make x$N.flp" >&2; exit 3; }

echo "plan for $ITEM ($N instances, $REPS reps, $SECS s counted per run, apps: $APPS):"
echo "  quiet lock ~/.cache/lynx-quiet.lock held by '$ROUND audit-plugcpu' for the whole run (≤ 30 min, refused if foreign)"
for r in $(seq 1 "$REPS"); do for a in $APPS; do for p in x1 "x$N"; do
    case $a in
        lx) echo "  run lx $p rep $r: GUI lock → idle gate → lynxgui-launch.ps1 (test mode, own profile) $p.flp → audit-play.ps1 -ProcId (Space, settle 8 s, cyclemeter $SECS s, stop own PID)" ;;
        fl) echo "  run fl $p rep $r: GUI lock → FL lock → no foreign FL64 → idle gate → audit-play.ps1 -Exe FL64.exe $p.flp (Space, settle 8 s, cyclemeter $SECS s, stop own PID)" ;;
    esac
done; done; done
echo "  then: plugcpu_flp.py summary $OUT/runs.jsonl --item $ITEM --instances $N --root $ROOT --card-lines"
if (( ! RUN )); then echo "dry run: nothing started (add --run)"; exit 0; fi

[[ -n "$LYNX_EXE" || "$APPS" != *lx* ]] || { echo "--run needs --lynx-exe 'C:\\…\\LYNX.exe' (a release-opt Windows build)" >&2; exit 2; }
Q=/home/kauan/.cache/lynx-quiet.lock
if [[ -f "$Q" ]] && ! grep -q -- "$ROUND audit-plugcpu" "$Q"; then
    exp=$(grep -o '([0-9]*)' "$Q" | tr -d '()'); [[ -n "$exp" && $(date +%s) -gt $exp ]] || { echo "REFUSED: another round holds the quiet lock: $(cat "$Q")" >&2; exit 4; }
fi
echo "$ROUND audit-plugcpu ($(( $(date +%s) + 1800 )))" > "$Q"; export LYNX_QUIET_OWNER=1
trap 'grep -q -- "$ROUND audit-plugcpu" "$Q" 2>/dev/null && rm -f /home/kauan/.cache/lynx-quiet.lock' EXIT
PLAY="$(wslpath -w "$HERE/audit-play.ps1")"; LAUNCH='E:\lynx-work\coord-scripts\lynxgui-launch.ps1'
idle () { local i; for i in $(seq 1 18); do $PS -NoProfile -ExecutionPolicy Bypass -File 'E:\lynx-work\watch\useridle.ps1' -Min 60 > /dev/null 2>&1 && return 0; sleep 10; done; return 5; }
one () { # app project rep
    local app=$1 p=$2 rep=$3 j
    j=$( (
        exec 8>~/.cache/lynx-wingui.lock; flock -w 3600 8 || { echo '{"error":"no gui lock"}'; exit 0; }
        if [[ $app == fl ]]; then exec 9>~/.cache/lynx-fl.lock; flock -w 3600 9 || { echo '{"error":"no fl lock"}'; exit 0; }
            n=$($PS -NoProfile -Command "@(Get-Process FL64 -ea 0).Count" | tr -d '\r'); [[ "$n" == 0 ]] || { echo '{"error":"foreign FL64 running"}'; exit 0; }; fi
        idle || { echo '{"error":"user active"}'; exit 0; }
        if [[ $app == fl ]]; then
            $PS -NoProfile -ExecutionPolicy Bypass -File "$PLAY" -App fl -Exe "$FL" -ArgLine "\"$(wslpath -w "$OUT/$p.flp")\"" -Title " - FL Studio" -Seconds "$SECS" < /dev/null 2>&1 | tr -d '\r' | grep '^{' | tail -1
        else
            prof="$(wslpath -w "$OUT")\\prof-$p-$rep"; pidf="$(wslpath -w "$OUT")\\lx.pid"
            $PS -NoProfile -ExecutionPolicy Bypass -File "$LAUNCH" -Round "$ROUND" -Exe "$LYNX_EXE" -Prof "$prof" -PidFile "$pidf" -GuiLockPid "$BASHPID" -ArgLine "\"$(wslpath -w "$OUT/$p.flp")\"" < /dev/null > "$OUT/launch.log" 2>&1
            pid=$(tr -dc '0-9' < "$OUT/lx.pid" 2>/dev/null)
            [[ -n "$pid" ]] || { echo "{\"error\":\"launch refused: $(tr -d '\r\n"' < "$OUT/launch.log" | cut -c1-120)\"}"; exit 0; }
            $PS -NoProfile -ExecutionPolicy Bypass -File "$PLAY" -App lx -ProcId "$pid" -Title "$p" -Seconds "$SECS" < /dev/null 2>&1 | tr -d '\r' | grep '^{' | tail -1
        fi
    ) )
    echo "{\"app\":\"$app\",\"project\":\"$p\",\"rep\":$rep,\"load1\":$(cut -d' ' -f1 /proc/loadavg),\"r\":${j:-null}}" >> "$OUT/runs.jsonl"
    echo "$app $p #$rep: ${j:0:200}"
}
for r in $(seq 1 "$REPS"); do for a in $APPS; do for p in x1 "x$N"; do one "$a" "$p" "$r"; done; done; done
python3 "$HERE/plugcpu_flp.py" summary "$OUT/runs.jsonl" --item "$ITEM" --instances "$N" --root "$ROOT" --card-lines
