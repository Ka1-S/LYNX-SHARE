#!/usr/bin/env bash
# perf-gate.sh: the big-project performance gate (round perfgate190id, community slice B12; docs/RELEASE.md step 2b).
#
# Measures, headless, on heavy projects: the audio engine's CPU per block size (64 / 128 / 256, one thread; also the
# instructions retired where the CPU counters can be read), the project's import / first build / rebuild (an edit's
# new snapshot) and the peak memory (tools/perfbench); with the app: .lynx save and load times (--perfgen), the open
# time and memory and the paint cost per frame of every main view (--paintbench, off screen), and optionally the full
# start-up with the project (--opentime, a window: Xvfb). Then compares with a stored baseline (tests/perf/) and fails
# on any regression past its threshold (scripts/perf_gate.py; cells that fail are measured once more first, and the
# best run counts).
#
# Projects: the synthetic ones of core/PerfProjects.h (synth100, inserts50, stream, big200, automation; generated, the
# same bytes every time) and, with FL=1, FL Studio's demo songs Thief and Exoplanet plus Live's Patience from the
# local installs (never committed). CI runs the synthetic ones (.github/workflows/tests.yml, profile ci-ubuntu).
#
# usage: scripts/perf-gate.sh [compare|update|measure|ab|lto] [results dir]
#   compare (default)  measure, then compare with tests/perf/baseline-$PROFILE.json; exit 1 on a regression
#   update             measure twice and write the baseline (after a reviewed, intended change: commit it with a reason)
#   measure            measure only (results.json)
#   ab                 (rollup 0.1.31 step 5, round 190ok's proposal) the bench cells of main's perfbench (BASE_PERFBENCH=path)
#                      and this one, measured alternately in this session, ROUNDS (>= 5, default 5) rounds (main, new, new,
#                      main, ...), a calibration before and after each side's run; perf_gate.py ab compares median with
#                      median (summary-ab.md): how a wall-clock failure of compare is confirmed or dismissed.
#                      (round 193r) Three sides now: base, new and base2, a byte-identical copy of BASE_PERFBENCH, in rotating
#                      order, ROUNDS >= 5 (default 5; ROUNDS=7 for a release gate). Each row is judged against the base / base2 difference: "regression"
#                      only outside that A/A noise, "within noise" otherwise; an A/A past a metric's limit ends INCONCLUSIVE,
#                      exit 3 (the machine was not steady: rerun on a steady runner). BASE_LYNX_APP + LYNX_APP: the app's cells too.
#   lto                (round 191c) the release gate against 0.1.34 with link-time optimisation on BOTH sides, as the shipped
#                      app is built: `ab` with BASE_PERFBENCH = 0.1.34's perfbench and PERFBENCH = this checkout's, each
#                      built by scripts/perf-lto-build.sh with -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=ON (when missing or stale;
#                      LTO_BUILD=0: never built here, both must exist). The instruction cells (instr_per_sample, edit_instr)
#                      must be LOWER than 0.1.34's (PERF_GATE_AB_STRICT=1); summary-ab.md gives every cell's margin.
#                      0.1.34's plain perfbench (the gate's old reference) is not comparable: GCC inlines differently with
#                      LTO (round 191b: 0.1.35's automation@128 was 2 % under it without LTO and 1.4 % over it with LTO).
#                      env: LTO_BASE_REF (default v0.1.34-beta), LTO_BASE_PERFBENCH / LTO_PERFBENCH (the two binaries;
#                      default $LTO_WORK/perfbench-<ref>-lto and $LTO_WORK/perfbench-head-lto), LTO_WORK and the rest of
#                      perf-lto-build.sh's
# env:
#   PROFILE=local         baseline name (local = this machine; ci-ubuntu = GitHub's ubuntu-24.04 runners)
#   PERFBENCH=path        tools/perfbench build (default: build-linux/perfbench, then build/perfbench)
#   LYNX_APP=path         the app (default: build-linux/LYNX_artefacts/Release/LYNX, then build/...); APP=0: skip it
#   OPENTIME=1            also --opentime (opens a window: needs DISPLAY, xvfb-run, or XVFB=<Xvfb binary>)
#   FL=1                  also FL's Thief / Exoplanet and Live's Patience (FL_ROOT, LIVE_DEMO)
#   PARTS=save            only the .lynx save and load cells (a minute; docs/RELEASE.md step 2b wants all)
#   PARTS=bench / app     (round 193r) only perfbench's cells / only the app's (BLOCKS="" falls back to the default list)
#   BASE_LYNX_APP=path    (ab, round 193r) the base's app: its cells are measured on base, base2 and new (LYNX_APP)
#   BLOCKS="64 128 256"   SCENARIOS="synth100 inserts50 stream big200 automation"   SECONDS_AUDIO=4   REPS=3
#   CORES=7-11            pin the measurements (taskset); LOAD_MAX=6 / LOAD_WAIT=1800: wait for a quiet machine (local)
set -u
cd "$(dirname "$0")/.."
ROOT=$PWD
mode=${1:-compare}
# (keep OUT on a local disk: the generated projects' audio is read from there, and a network or WSL-mounted Windows
# drive turns the open times into file-system times)
OUT=${2:-$ROOT/build-perfgate/$(date +%Y%m%d-%H%M%S)}
PROFILE=${PROFILE:-local}
BASELINE=${BASELINE:-$ROOT/tests/perf/baseline-$PROFILE.json}
BLOCKS=${BLOCKS:-"64 128 256"}
SCENARIOS=${SCENARIOS:-"synth100 inserts50 stream big200 automation"}
SECONDS_AUDIO=${SECONDS_AUDIO:-4}
REPS=${REPS:-3}
LOAD_MAX=${LOAD_MAX:-}
LOAD_WAIT=${LOAD_WAIT:-1800}
FL_ROOT=${FL_ROOT:-"/mnt/c/Program Files/Image-Line/FL Studio 2026"}
LIVE_DEMO=${LIVE_DEMO:-"/mnt/c/ProgramData/Ableton/Live 12 Trial/Resources/Core Library/Lessons/Demo Songs/Chuck Sutton - Patience (Live 12 Suite Demo).als"}
first () { for f in "$@"; do [ -x "$f" ] && { echo "$f"; return; }; done; }
PERFBENCH=${PERFBENCH:-$(first build-linux/perfbench build/perfbench)}
# (lto: both perfbenches are built further down, scripts/perf-lto-build.sh)
[ "$mode" = lto ] || { [ -n "$PERFBENCH" ] && [ -x "$PERFBENCH" ]; } || { echo "perf-gate: no perfbench (build the 'perfbench' target, or set PERFBENCH)" >&2; exit 2; }
if [ "${APP:-1}" != 0 ]; then LYNX_APP=${LYNX_APP:-$(first build-linux/LYNX_artefacts/Release/LYNX build/LYNX_artefacts/Release/LYNX)}; else LYNX_APP=; fi
mkdir -p "$OUT"
PIN=(); [ -n "${CORES:-}" ] && PIN=(taskset -c "$CORES")

# FL demo songs (local only, never committed)
declare -A FLP=([thief]="$FL_ROOT/Data/Demo projects/Demo songs/Ookay - Thief.flp" [exoplanet]="$FL_ROOT/Data/Demo projects/Demo songs/Eric Kauffmann & NrgMind - Exoplanet.flp")
EXTRA=()
if [ "${FL:-0}" = 1 ]; then
  for k in thief exoplanet; do [ -f "${FLP[$k]}" ] && EXTRA+=("$k") || echo "perf-gate: FL demo $k not found, skipped" >&2; done
  [ -f "$LIVE_DEMO" ] && EXTRA+=(patience) || echo "perf-gate: Live demo not found, skipped" >&2
fi
scenario_arg () { case $1 in thief|exoplanet) echo "flp:${FLP[$1]}";; patience) echo "als:$LIVE_DEMO";; *) echo "$1";; esac; }
project_file () { case $1 in thief|exoplanet) echo "${FLP[$1]}";; patience) echo "$LIVE_DEMO";; *) echo "$OUT/projects/$1.lynx";; esac; }

quiet () { # wait for a quiet machine (local runs: other jobs skew the numbers); logs the load
  [ -z "$LOAD_MAX" ] && return 0
  local t=0
  while awk "BEGIN{exit !($(cut -d' ' -f1 /proc/loadavg) >= $LOAD_MAX)}"; do
    [ $t -ge "$LOAD_WAIT" ] && { echo "perf-gate: load still $(cut -d' ' -f1 /proc/loadavg) after ${LOAD_WAIT}s, measuring anyway" >&2; return 0; }
    sleep 15; t=$((t + 15))
  done
}

# the app's commands: a private Xvfb when there is no display and XVFB names one; else xvfb-run
XPID=
APP_PROFILE=$OUT/profile
PRE=() # (more environment for app_run)
app_run () { # report-producing app command (timeout 15 min), in the profile $APP_PROFILE
  local app_env=("${PRE[@]}" env LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$APP_PROFILE" XDG_CONFIG_HOME="$OUT/xdg")
  if [ -n "${DISPLAY:-}" ]; then timeout 900 "${app_env[@]}" "${PIN[@]}" "$LYNX_APP" "$@"
  elif command -v xvfb-run > /dev/null; then timeout 900 "${app_env[@]}" xvfb-run -a "${PIN[@]}" "$LYNX_APP" "$@"
  else timeout 900 "${app_env[@]}" "${PIN[@]}" "$LYNX_APP" "$@"; fi
}
if [ -n "$LYNX_APP" ] && [ -z "${DISPLAY:-}" ] && [ -n "${XVFB:-}" ]; then
  d=$((90 + RANDOM % 9)); "$XVFB" ":$d" -screen 0 1920x1080x24 -nolisten tcp > "$OUT/xvfb.log" 2>&1 & XPID=$!
  export DISPLAY=":$d"; sleep 2
fi
cleanup () {
  [ -s "$OUT/warning.txt" ] && [ "${GITHUB_ACTIONS:-}" = true ] && echo "::warning title=Performance gate::$(cat "$OUT/warning.txt")"
  [ -n "$XPID" ] && kill "$XPID" 2> /dev/null
  if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then for f in "${TOP:-$OUT}/summary.md" "${TOP:-$OUT}/summary-ab.md"; do [ -f "$f" ] && cat "$f" >> "$GITHUB_STEP_SUMMARY"; done; fi
  return 0
}
trap cleanup EXIT

# (round 190yy, 190ys' decision 2) every binary is measured from the same page-cache state: its pages are written back and
# dropped once before the first run (posix_fadvise DONTNEED; no root needed), and the first app command (perfgen) reads
# back what an open touches. A just-written binary (CI builds, then measures) still had all its pages cached, and its
# open working set read ~8 MB higher than the same file's after a cold start (more of the code mapped per fault)
evict () { [ -n "${1:-}" ] && [ -f "$1" ] && python3 - "$1" <<'PY' || true
import os, sys
if not hasattr(os, "posix_fadvise"):  # (Windows, macOS: no page-cache advice; the cells start as they are)
    sys.exit(0)
fd = os.open(sys.argv[1], os.O_RDONLY)
try:
    os.fsync(fd)
    os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
finally:
    os.close(fd)
PY
}
[ -n "$PERFBENCH" ] && evict "$PERFBENCH"; [ -n "$LYNX_APP" ] && evict "$LYNX_APP"; [ -n "${BASE_PERFBENCH:-}" ] && evict "$BASE_PERFBENCH"

# (round 191h-C, perf-xos.yml: macOS has no /proc/cpuinfo nor nproc; Git Bash on Windows has both, its model name padded
# with spaces, trimmed here: Linux's has none)
cpu_name () { grep -m1 'model name' /proc/cpuinfo 2> /dev/null | cut -d: -f2 | sed 's/^ //; s/ *$//' || true; [ -r /proc/cpuinfo ] || sysctl -n machdep.cpu.brand_string 2> /dev/null || true; }
threads_n () { nproc 2> /dev/null || sysctl -n hw.ncpu 2> /dev/null || echo '?'; }
loadavg () { [ -r /proc/loadavg ] && cut -d' ' -f1 /proc/loadavg || sysctl -n vm.loadavg 2> /dev/null | tr -d '{}' | awk '{print $1}'; }
{ echo "$(uname -sm), $(cpu_name), $(threads_n) threads, $(git rev-parse --short HEAD 2> /dev/null)"; } > "$OUT/machine.txt"

calibrate () { quiet; "${PIN[@]}" "$PERFBENCH" calibrate > "$OUT/calib-$1.txt" 2>&1; } # (gated as the cells: the times are divided by it)
bench () { # cell (scenario@block) run
  local s=${1%@*} b=${1#*@} extra=()
  quiet
  echo "load $(loadavg)" > "$OUT/bench-$1-$2.txt"
  timeout 1200 "${PIN[@]}" "$PERFBENCH" "$(scenario_arg "$s")" --block "$b" --seconds "$SECONDS_AUDIO" --reps "$REPS" --gate "${extra[@]}" >> "$OUT/bench-$1-$2.txt" 2>&1 \
    || echo "perf-gate: perfbench $1 failed (exit $?)" | tee -a "$OUT/errors.txt" >&2
}
paint () { # project run
  quiet
  # (a fresh profile each time: a second open would find the first one's stream cache and measure no decoding)
  APP_PROFILE=$OUT/profile-paint-$1-$2 LYNX_PAINTBENCH_FRAMES=${PAINT_FRAMES:-20} app_run --paintbench "$(project_file "$1")" "$OUT/paint-$1-$2.txt" > "$OUT/paint-$1-$2.log" 2>&1
  grep -q '^result=OK' "$OUT/paint-$1-$2.txt" 2> /dev/null || echo "perf-gate: paintbench $1 failed" | tee -a "$OUT/errors.txt" >&2
}
opentime () { # project run (a window)
  quiet
  # (a fresh profile each time, as a first start: a device saved by the run before could be opened differently)
  APP_PROFILE=$OUT/profile-open-$1-$2 app_run --opentime "$(project_file "$1")" "$OUT/open-$1-$2.txt" 3 > "$OUT/open-$1-$2.log" 2>&1
  grep -q '^result=OK' "$OUT/open-$1-$2.txt" 2> /dev/null || echo "perf-gate: opentime $1 failed" | tee -a "$OUT/errors.txt" >&2
}
# (round 192d) .lynx save and load. A save waits for the disk's sync, and that wait is the disk's, not LYNX's: the gate went red on
# branches that never touched saving. Both times are taken in a folder in memory; what a save asks of the disk, the write and sync calls,
# is counted by a small library loaded into the program (tests/perf/save_io.c). The time on the disk and the wait in it stay in the
# report.
save_load () { # run
  quiet
  local with=(env LYNX_SAVE_IO="$OUT/projects") mem=
  if [ "$(uname -s)" = Linux ]; then
    [ -f "$OUT/save_io.so" ] || "${CC:-cc}" -std=c11 -O1 -shared -fPIC -o "$OUT/save_io.so" tests/perf/save_io.c -ldl 2> "$OUT/save_io.log" \
      || echo "perf-gate: tests/perf/save_io.c did not build (save_io.log)" | tee -a "$OUT/errors.txt" >&2
    [ -f "$OUT/save_io.so" ] && with+=(LD_PRELOAD="$OUT/save_io.so")
    [ -d /dev/shm ] && mem=$(mktemp -d /dev/shm/lynx-perf-gate.XXXXXX) && with+=(LYNX_PERFGEN_MEMORY="$mem")
  fi
  PRE=("${with[@]}")
  app_run --perfgen "$OUT/projects" "$OUT/perfgen-$1.txt" "$(echo $SCENARIOS | tr ' ' ,)" > "$OUT/perfgen-$1.log" 2>&1
  PRE=()
  [ -n "$mem" ] && rm -rf -- "$mem"
  grep -q '^result=OK' "$OUT/perfgen-$1.txt" 2> /dev/null || echo "perf-gate: perfgen failed" | tee -a "$OUT/errors.txt" >&2
}
projects () { local p; for p in $SCENARIOS; do echo "$p"; done; for p in "${EXTRA[@]}"; do echo "$p"; done; }

measure_all () { # run number
  local n=$1 s b p
  calibrate "$n-a"
  case ${PARTS:-all} in save|app) ;; *) for s in $(projects); do for b in $BLOCKS; do echo "== bench $s@$b #$n"; bench "$s@$b" "$n"; done; done ;; esac
  if [ -n "$LYNX_APP" ] && [ "${PARTS:-all}" != bench ]; then
    echo "== perfgen #$n"; save_load "$n"
    [ "${PARTS:-all}" = save ] || for p in $(projects); do echo "== paint $p #$n"; paint "$p" "$n"; done
    if [ "${OPENTIME:-0}" = 1 ]; then for p in $(projects); do echo "== opentime $p #$n"; opentime "$p" "$n"; done; fi
  fi
  calibrate "$n-b"
}

retry_cells () { # run number; the cells perf_gate.py listed
  local n=$1 c
  calibrate "$n-a"
  while read -r c; do
    case $c in
      bench:*) echo "== retry bench ${c#bench:}"; bench "${c#bench:}" "$n" ;;
      paint:*) echo "== retry paint ${c#paint:}"; paint "${c#paint:}" "$n" ;;
      perfgen) echo "== retry perfgen"; save_load "$n" ;;
      open:*) echo "== retry opentime ${c#open:}"; opentime "${c#open:}" "$n" ;;
    esac
  done < "$OUT/retry.txt"
  calibrate "$n-b"
}

echo "perf-gate: $mode, profile $PROFILE, results in $OUT; perfbench $([ "$mode" = lto ] && echo "(the two LTO builds, below)" || echo "$PERFBENCH"); app ${LYNX_APP:-none}; extra: ${EXTRA[*]:-none}"
case $mode in
  measure) measure_all 1; python3 scripts/perf_gate.py collect "$OUT" > /dev/null; echo "perf-gate: $OUT/results.json" ;;
  update) measure_all 1; measure_all 2; mkdir -p "$(dirname "$BASELINE")"; python3 scripts/perf_gate.py update "$OUT" "$BASELINE" ;;
  compare)
    if [ ! -f "$BASELINE" ]; then # (a new profile: nothing to compare with; the run becomes a candidate baseline)
      measure_all 1; python3 scripts/perf_gate.py update "$OUT" "$OUT/baseline-candidate.json" > /dev/null
      echo "::warning::perf-gate: no baseline $BASELINE: nothing compared; candidate in $OUT/baseline-candidate.json (commit it as the baseline after a review)"
      exit 0
    fi
    measure_all 1
    python3 scripts/perf_gate.py compare "$OUT" "$BASELINE" > /dev/null && { cat "$OUT/summary.md"; exit 0; }
    for n in $(seq 2 $((1 + ${RETRIES:-2}))); do # (failing cells again: a busy moment on a shared runner is not a regression)
      echo "perf-gate: measuring again: $(tr '\n' ' ' < "$OUT/retry.txt")"
      retry_cells "$n"
      python3 scripts/perf_gate.py compare "$OUT" "$BASELINE" > /dev/null && { cat "$OUT/summary.md"; exit 0; }
    done
    cat "$OUT/summary.md"; exit 1 ;;
  ab|lto)
    if [ "$mode" = lto ]; then
      LTO_WORK=${LTO_WORK:-$ROOT/build-perf-lto}; export LTO_WORK
      LTO_BASE_REF=${LTO_BASE_REF:-v0.1.34-beta}
      BASE_PERFBENCH=${LTO_BASE_PERFBENCH:-$LTO_WORK/perfbench-$LTO_BASE_REF-lto}
      PERFBENCH=${LTO_PERFBENCH:-$LTO_WORK/perfbench-head-lto}
      if [ "${LTO_BUILD:-1}" != 0 ]; then
        scripts/perf-lto-build.sh "$LTO_BASE_REF" "$BASE_PERFBENCH" || exit 2
        scripts/perf-lto-build.sh HEAD "$PERFBENCH" || exit 2
      fi
      [ -x "$PERFBENCH" ] || { echo "perf-gate: lto: no LTO perfbench of this checkout at $PERFBENCH" >&2; exit 2; }
      export PERF_GATE_AB_STRICT=${PERF_GATE_AB_STRICT:-1} PERF_GATE_AB_BASE="${PERF_GATE_AB_BASE:-$LTO_BASE_REF (LTO)}" PERF_GATE_AB_NEW="${PERF_GATE_AB_NEW:-$(git rev-parse --short HEAD) (LTO)}"
      for f in "$BASE_PERFBENCH" "$PERFBENCH"; do echo "perf-gate: lto: $f: $(cat "$f.stamp" 2> /dev/null || echo 'no stamp')"; done | tee "$OUT/lto-binaries.txt"
      evict "$BASE_PERFBENCH"; evict "$PERFBENCH"
    fi
    [ -n "${BASE_PERFBENCH:-}" ] && [ -x "$BASE_PERFBENCH" ] || { echo "perf-gate: ab needs BASE_PERFBENCH (main's perfbench)" >&2; exit 2; }
    # (round 193r) a third side, base2: a byte-identical copy of the base binaries under another path, in rotating order with
    # the other two; perf_gate.py ab judges every row against the base / base2 difference (the machine's own noise) and ends
    # INCONCLUSIVE (exit 3) when that pair differs past a metric's limit. ROUNDS (>= 5, default 7) rounds of three sides.
    # With BASE_LYNX_APP (the base's app) and LYNX_APP, each side also measures the app's cells (.lynx save / load, the open
    # time and memory and the paint per view, with OPENTIME=1 the start-up): base and base2 the base's app, new LYNX_APP.
    # PARTS=bench: perfbench's cells only; PARTS=app: the app's only.
    # (192d's reading) 5 rounds of three sides for routine runs (the Tests workflow's LTO job), ROUNDS=7 for a release gate
    # (docs/RELEASE.md step 2b)
    ROUNDS=${ROUNDS:-5}; [ "$ROUNDS" -lt 5 ] && ROUNDS=5
    TOP=$OUT; NEW_PERFBENCH=$PERFBENCH; NEW_APP=$LYNX_APP
    ext=""; case $BASE_PERFBENCH in *.exe) ext=.exe ;; esac
    BASE2_PERFBENCH=$TOP/base2-perfbench$ext; cp "$BASE_PERFBENCH" "$BASE2_PERFBENCH" && chmod +x "$BASE2_PERFBENCH" || exit 2
    BASE_APP_AB=; BASE2_APP=
    if [ -n "$NEW_APP" ] && [ -n "${BASE_LYNX_APP:-}" ] && [ "${PARTS:-all}" != bench ]; then
      BASE_APP_AB=$BASE_LYNX_APP
      # (192d's reading) base2 runs a byte-identical COPY of the base app, beside it in its own folder (it finds its data there),
      # so its first run reads a binary the disk has not cached, as the new app's does; on Linux every app is also evicted from
      # the page cache before each of its runs (evict, below), so no side starts warm
      appext=""; case $BASE_LYNX_APP in *.exe) appext=.exe ;; esac
      BASE2_APP=${BASE_LYNX_APP%.exe}-aa$appext
      cp "$BASE_LYNX_APP" "$BASE2_APP" && chmod +x "$BASE2_APP" || exit 2
    fi
    side () { # side (base|base2|new) run number
      OUT=$TOP/$1; mkdir -p "$OUT"; cp "$TOP/machine.txt" "$OUT/machine.txt"
      case $1 in base) PERFBENCH=$BASE_PERFBENCH; LYNX_APP=$BASE_APP_AB ;; base2) PERFBENCH=$BASE2_PERFBENCH; LYNX_APP=$BASE2_APP ;;
                 *) PERFBENCH=$NEW_PERFBENCH; LYNX_APP=$NEW_APP; [ -n "$BASE_APP_AB" ] || LYNX_APP= ;; esac
      [ -n "$LYNX_APP" ] && evict "$LYNX_APP"
      calibrate "$2-a"
      if [ "${PARTS:-all}" != app ]; then
        for s in $(projects); do for b in $BLOCKS; do echo "== ab $1 bench $s@$b #$2"; bench "$s@$b" "$2"; done; done
      fi
      if [ -n "$LYNX_APP" ]; then
        echo "== ab $1 perfgen #$2"; save_load "$2"
        for p in $(projects); do echo "== ab $1 paint $p #$2"; paint "$p" "$2"; done
        if [ "${OPENTIME:-0}" = 1 ]; then for p in $(projects); do echo "== ab $1 opentime $p #$2"; opentime "$p" "$2"; done; fi
      fi
      calibrate "$2-b"
      OUT=$TOP; PERFBENCH=$NEW_PERFBENCH; LYNX_APP=$NEW_APP
    }
    for n in $(seq 1 "$ROUNDS"); do
      case $((n % 3)) in
        1) side base "$n"; side new "$n"; side base2 "$n" ;;
        2) side new "$n"; side base2 "$n"; side base "$n" ;;
        0) side base2 "$n"; side base "$n"; side new "$n" ;;
      esac
    done
    python3 scripts/perf_gate.py ab "$TOP" > /dev/null; rc=$?
    cat "$TOP/summary-ab.md"; exit $rc ;;
  *) echo "usage: $0 [compare|update|measure|ab|lto] [results dir]" >&2; exit 2 ;;
esac
