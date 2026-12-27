#!/usr/bin/env bash
# corpus-gate.sh: the corpus import gate (G.md §5, L-corpusGate; round 190wi from 190we's corpus pass).
# Opens every file of a corpus list headless with LYNX --convert190rm (open as File › Open, save .lynx, read back),
# compares with the stored baseline tests/corpus/baseline-<profile>.tsv (paths and statuses only; the files stay local)
# and FAILS on: a file that loaded before and fails now, a new save-back failure, a new failing file, or a silent drop
# (with CLASSES=1: a project class count fell while the import report listed nothing more). ~25 min, <= 1.2 GB (190we).
#
# usage: corpus-gate.sh [--profile local] [--list list.txt] [--out DIR] [--app LYNX] [--classes] [--update-baseline]
#        corpus-gate.sh --selftest | --help
#   --profile P        baseline tests/corpus/baseline-P.tsv (default "local": the 190we corpus of 306 files)
#   --list FILE        the "fmt|path" list (default: scripts/audit/corpus-list.sh output, written to OUT/list.txt)
#   --out DIR          results folder (default $LYNX_WORK/audit035/evidence/L/corpus-<date>)
#   --app FILE         LYNX binary (default APP env or the rollup034 Linux build)
#   --classes          also count the project classes with LYNX --projectjson (silent-drop check; needs that route)
#   --update-baseline  write the baseline from this run instead of gating (review the diff before committing it)
# Outputs: OUT/results.tsv (corpus-pass.sh rows), OUT/summary.txt (+ G card lines), OUT/gate.json, exit 0 = PASS.
set -u
HERE=$(cd "$(dirname "$0")" && pwd); REPO=$(cd "$HERE/../.." && pwd)
PROFILE=local; LIST=""; OUT=""; UPDATE=0
while [[ $# -gt 0 ]]; do
  case "$1" in
    --profile) PROFILE=$2; shift 2 ;;
    --list) LIST=$2; shift 2 ;;
    --out) OUT=$2; shift 2 ;;
    --app) export APP=$2; shift 2 ;;
    --classes) export CLASSES=1; shift ;;
    --update-baseline) UPDATE=1; shift ;;
    --selftest) SELFTEST=1; shift ;;
    -h|--help) sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "corpus-gate.sh: unknown argument $1" >&2; exit 2 ;;
  esac
done

if [[ "${SELFTEST:-0}" == 1 ]]; then
  T=$(mktemp -d "${AUDIT_SELFTEST_TMP:-${TMPDIR:-/tmp}}/selftest-corpus-gate-XXXXXX")
  # a stub LYNX: --convert190rm writes the report the real route writes; the file's first word decides the result
  cat > "$T/LYNX" <<'STUB'
#!/usr/bin/env bash
[[ "$1" == --convert190rm ]] || exit 3
w=$(head -c 20 "$2")
case "$w" in
  ok*) printf 'import.notReproduced=\nimport.droppedEffects=\nimport.missingSamples=0\ntiming.openMs=1.5\nresult=OK\n' > "$3.txt"; echo x > "$3"; exit 0 ;;
  saveback*) printf 'result=ERROR the saved file could not be read back correctly: x\n' > "$3.txt"; exit 1 ;;
  *) exit 139 ;;
esac
STUB
  chmod +x "$T/LYNX"
  printf 'ok\n' > "$T/a.flp"; printf 'ok\n' > "$T/b.als"; printf 'ok\n' > "$T/c.mid"
  printf 'flp|%s\nals|%s\nmid|%s\n' "$T/a.flp" "$T/b.als" "$T/c.mid" > "$T/list.txt"
  fails=0
  APP="$T/LYNX" SCRATCH="$T/scr" QUIETWAIT="" "$HERE/corpus-pass.sh" "$T/list.txt" "$T/r1.tsv" > /dev/null 2>&1
  python3 "$HERE/corpus-summary.py" baseline "$T/r1.tsv" "$T/base.tsv" > /dev/null
  [[ $(grep -c $'\tOK\t' "$T/base.tsv") == 3 ]] || { echo "  FAIL baseline has 3 OK rows"; fails=$((fails+1)); }
  python3 "$HERE/corpus-summary.py" gate "$T/base.tsv" "$T/r1.tsv" > /dev/null || { echo "  FAIL identical run passes"; fails=$((fails+1)); }
  printf 'saveback\n' > "$T/b.als"; printf 'crash\n' > "$T/c.mid"
  APP="$T/LYNX" SCRATCH="$T/scr" QUIETWAIT="" "$HERE/corpus-pass.sh" "$T/list.txt" "$T/r2.tsv" > /dev/null 2>&1
  g=$(python3 "$HERE/corpus-summary.py" gate "$T/base.tsv" "$T/r2.tsv"); grc=$?
  [[ $grc == 1 ]] || { echo "  FAIL regressions fail the gate"; fails=$((fails+1)); }
  echo "$g" | grep -q 'regression	OK→SAVEBACK' || { echo "  FAIL save-back regression listed"; fails=$((fails+1)); }
  echo "$g" | grep -q 'regression	OK→FAIL' || { echo "  FAIL crash regression listed"; fails=$((fails+1)); }
  [[ $(awk -F'\t' '$12 ~ /c.mid$/ {print $2}' "$T/r2.tsv") == 139 ]] || { echo "  FAIL crash rc kept"; fails=$((fails+1)); }
  APP="$T/LYNX" SCRATCH="$T/scr" QUIETWAIT="" "$HERE/corpus-pass.sh" "$T/list.txt" "$T/r2.tsv" > /dev/null 2>&1
  [[ $(wc -l < "$T/r2.tsv") == 4 ]] || { echo "  FAIL resume skips done rows"; fails=$((fails+1)); }
  find "$T" -mindepth 1 -delete; rmdir "$T"
  if [[ $fails == 0 ]]; then echo "selftest corpus-gate: PASS (7 checks, 0 failures)"; exit 0; fi
  echo "selftest corpus-gate: FAIL (7 checks, $fails failures)"; exit 1
fi

[[ -n "$OUT" || -n "${LYNX_WORK:-}" ]] || { echo "corpus-gate: give --out, or set LYNX_WORK to the work folder" >&2; exit 2; }
OUT=${OUT:-$LYNX_WORK/audit035/evidence/L/corpus-$(date +%F)}
mkdir -p "$OUT"
BASE="$REPO/tests/corpus/baseline-$PROFILE.tsv"
if [[ -z "$LIST" ]]; then LIST="$OUT/list.txt"; "$HERE/corpus-list.sh" > "$LIST" || exit 2; fi
echo "corpus-gate: $(wc -l < "$LIST") files, profile $PROFILE, results in $OUT"
REPORTS="$OUT/reports" "$HERE/corpus-pass.sh" "$LIST" "$OUT/results.tsv" || exit 2
build=$(cat "${APP:-/home/kauan/projetos/lynx-wt/rollup034/build-linux/LYNX_artefacts/Release/LYNX}.commit" 2>/dev/null | cut -c1-10)
python3 "$HERE/corpus-summary.py" summary "$OUT/results.tsv" --card-lines ${build:+--build "$build"} --json "$OUT/summary.json" > "$OUT/summary.txt"
cat "$OUT/summary.txt"
if [[ $UPDATE == 1 ]]; then
  python3 "$HERE/corpus-summary.py" baseline "$OUT/results.tsv" "$BASE"; exit 0
fi
[[ -f "$BASE" ]] || { echo "corpus-gate: no baseline $BASE (run with --update-baseline once)" >&2; exit 2; }
python3 "$HERE/corpus-summary.py" gate "$BASE" "$OUT/results.tsv" --json "$OUT/gate.json"
