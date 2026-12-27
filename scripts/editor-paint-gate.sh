#!/usr/bin/env bash
# editor-paint-gate.sh: the plugin editors' paint gate (round 190zy-C). Every native plugin editor (each effect on an insert,
# each instrument's channel window: the editors `LYNX --editorshots` makes) is painted PAINTS times off screen; its median cost
# per paint (the message thread's instructions where the CPU counter can be read, and its CPU time) is compared with a stored
# baseline (scripts/editor_paint_gate.py says how: instructions within INSTR_TOL, or on a runner without the counter the CPU
# time over the run's machine factor within TIME_TOL). Editors that fail are painted again (RETRIES runs of those editors
# only) and the lowest figure counts before the gate fails. An editor whose size changed fails until the baseline is
# written again. Mirrors scripts/perf-gate.sh (CI: .github/workflows/tests.yml, Linux, after the Text-fit gate).
#
# usage: scripts/editor-paint-gate.sh [--update] <LYNX> [results dir]
#   (default)  measure, compare with $BASELINE; exit 1 on a regression (report: <results dir>/report.txt). Without a baseline
#              file: measures RUNS (3) times into <results dir>/baseline-new.tsv and exits 2 (commit that file after a look)
#   --update   measure RUNS times (default 2) and write $BASELINE from the lowest figures (after a reviewed change; commit it
#              with the reason). The integration that lowers the editors' costs re-baselines with --update.
# env:
#   BASELINE=tests/editor-paint-baseline-ci-ubuntu.tsv   PAINTS=15   RETRIES=2   RUNS (update: 2; no baseline yet: 3)
#   INSTR_TOL=1 (%)  INSTR_FLOOR=20000  TIME_TOL=25 (%)  TIME_FLOOR_US=60  MIN_US=150   (scripts/editor_paint_gate.py)
#   RUN="..."   a prefix for each app run (CI runs the whole script inside xvfb-run instead: the editors need a display)
#   LYNX_FL_INSTALL / LYNX_NO_FL   as the app reads them (CI has no FL Studio; a baseline is only valid for the same setup)
set -u
UPDATE=0; [ "${1:-}" = --update ] && { UPDATE=1; shift; }
[ $# -ge 1 ] || { sed -n 2,22p "$0" >&2; exit 2; }
APP=$1
ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${2:-$ROOT/build-editorpaint/$(date +%Y%m%d-%H%M%S)}
BASELINE=${BASELINE:-$ROOT/tests/editor-paint-baseline-ci-ubuntu.tsv}
PAINTS=${PAINTS:-15}; RETRIES=${RETRIES:-2}
read -r -a PREFIX <<< "${RUN:-}"
[ -x "$APP" ] || { echo "editor-paint-gate: not an executable: $APP" >&2; exit 2; }
mkdir -p "$OUT" || exit 2
PY="$ROOT/scripts/editor_paint_gate.py"

# one --editorshots run into $OUT/<name> (optional: --only a,b); prints the paint.tsv path
shots () {
  local name=$1; shift
  local dir=$OUT/$name; rm -rf "$dir" "$OUT/profile-$name"; mkdir -p "$dir"
  env LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$OUT/profile-$name" XDG_CONFIG_HOME="$OUT/xdg-$name" LYNX_EDITORSHOT_PAINTS="$PAINTS" \
    timeout 3600 "${PREFIX[@]}" "$APP" --editorshots "$dir" "$@" > "$OUT/$name.log" 2>&1
  local rc=$?
  rm -rf "$OUT/profile-$name"
  "$ROOT/scripts/ended.sh" "$rc" "editor-paint-gate: run $name" >&2 || return 1
  [ -s "$dir/paint.tsv" ] || { echo "editor-paint-gate: run $name made no paint.tsv (rc $rc; see $OUT/$name.log)" >&2; return 1; }
  echo "$dir/paint.tsv"
}

machine () { grep -m1 'model name' /proc/cpuinfo 2> /dev/null | cut -d: -f2- | sed 's/^ *//'; }

if [ $UPDATE = 1 ]; then
  files=()
  for r in $(seq 1 "${RUNS:-2}"); do f=$(shots "update-$r") || exit 1; files+=("$f"); done
  BASELINE_NOTE="$(date -u +%F) $(git -C "$ROOT" rev-parse --short=10 HEAD 2> /dev/null) on $(machine) ($(uname -s)), PAINTS=$PAINTS, ${#files[@]} runs" \
    python3 "$PY" update "$BASELINE" "${files[@]}"
  exit $?
fi

if [ ! -f "$BASELINE" ]; then
  # (no baseline yet, e.g. a new runner image's first run: one is measured into the results dir, to be reviewed and committed)
  files=()
  for r in $(seq 1 "${RUNS:-3}"); do f=$(shots "update-$r") || exit 2; files+=("$f"); done
  BASELINE_NOTE="$(date -u +%F) $(git -C "$ROOT" rev-parse --short=10 HEAD 2> /dev/null) on $(machine) ($(uname -s)), PAINTS=$PAINTS, ${#files[@]} runs" \
    python3 "$PY" update "$OUT/baseline-new.tsv" "${files[@]}"
  echo "editor-paint-gate: no baseline $BASELINE: measured one into $OUT/baseline-new.tsv (review it, then commit it there)" >&2
  exit 2
fi
files=(); f=$(shots run-1) || exit 1; files+=("$f")
for r in $(seq 1 "$RETRIES"); do
  again=$(python3 "$PY" retry "$BASELINE" "${files[@]}")
  [ -z "$again" ] && break
  # (--only takes the editors' names as slugs: the paint.tsv slug without its kind, "fx-" / "inst-")
  only=$(echo "$again" | tr ',' '\n' | sed 's/^[a-z]*-//' | sort -u | paste -sd, -)
  echo "editor-paint gate: measuring again ($r/$RETRIES): $again"
  f=$(shots "retry-$r" --only "$only") || break
  files+=("$f")
done
python3 "$PY" compare "$BASELINE" "${files[@]}" | tee "$OUT/report.txt"
exit "${PIPESTATUS[0]}"
