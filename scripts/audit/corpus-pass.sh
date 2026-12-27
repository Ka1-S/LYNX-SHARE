#!/usr/bin/env bash
# corpus-pass.sh: one import pass over a corpus list with LYNX --convert190rm <in> <scratch>/cur.lynx (round 190wi, from
# 190we's corpus_pass.sh + conv1.sh). Serial, headless (no DISPLAY), own profile, LYNX_TEST_MODE=1, nice 10, quietwait
# before each item, a timeout per file. One TSV row per file:
#   fmt  rc  result  wall_s  rss_mb  openMs  missing  n_unsupported  n_notrepro  n_dropped  classes  path
# (classes: with CLASSES=1, the class counts of LYNX --projectjson on the saved .lynx, "k=n,k=n"; else empty)
#
# usage: corpus-pass.sh <list.txt> <results.tsv>
#   env APP=<LYNX binary> (default: the rollup034 Linux build), SCRATCH=<dir> (default /home/kauan/lynx-scratch190wi/corpus),
#       REPORTS=<dir> (keep each convert report as NNN-fmt.txt), TMO=<s per file, 240>, CLASSES=1,
#       FL_INSTALL=<FL folder for FL's data>, QUIETWAIT=<script> (default $LYNX_WORK/coord-scripts/quietwait.sh; "" = none)
#   --help    this text
# Resumable: rows already in <results.tsv> (same path) are skipped; "<results.tsv>.done" is written at the end.
set -u
case "${1:-}" in -h|--help|"") sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;; esac
LIST=$1; R=$2
APP=${APP:-/home/kauan/projetos/lynx-wt/rollup034/build-linux/LYNX_artefacts/Release/LYNX}
SCR=${SCRATCH:-/home/kauan/lynx-scratch190wi/corpus}
QW=${QUIETWAIT-${LYNX_WORK:+$LYNX_WORK/coord-scripts/quietwait.sh}}
mkdir -p "$SCR/out" "$SCR/home" "$SCR/cfg" "$SCR/prof"
[[ -n "${REPORTS:-}" ]] && mkdir -p "$REPORTS"
[[ -x "$APP" ]] || { echo "corpus-pass.sh: APP not executable: $APP" >&2; exit 2; }
if [[ ! -s "$R" ]]; then
  printf 'fmt\trc\tresult\twall_s\trss_mb\topenMs\tmissing\tn_unsupported\tn_notrepro\tn_dropped\tclasses\tpath\n' > "$R"
fi
LDP=""
for d in /home/kauan/opt/linux-devroot/usr/lib/x86_64-linux-gnu /home/kauan/opt/r161b/root/usr/lib/x86_64-linux-gnu; do
  [[ -d "$d" ]] && LDP="$LDP${LDP:+:}$d"
done
cnt() { grep -E "^import.$1=" "$2" 2>/dev/null | cut -d= -f2- | grep -o ' x[0-9]*' | tr -d ' x' | paste -sd+ | bc 2>/dev/null; }
i=0
while IFS='|' read -r -u 3 fmt path; do
  i=$((i+1))
  [[ -z "$path" ]] && continue
  if cut -f12 "$R" | grep -qxF -- "$path"; then continue; fi
  [[ -n "$QW" && -x "$QW" ]] && "$QW"
  out="$SCR/out/cur.lynx"
  find "$SCR/out" -maxdepth 1 -name 'cur.lynx*' -delete
  ( export HOME="$SCR/home" XDG_CONFIG_HOME="$SCR/cfg" LYNX_PROFILE_DIR="$SCR/prof" LYNX_TEST_MODE=1
    export LYNX_FL_INSTALL="${FL_INSTALL:-/mnt/c/Program Files/Image-Line/FL Studio 2026}"
    [[ -n "$LDP" ]] && export LD_LIBRARY_PATH="$LDP${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    unset DISPLAY WAYLAND_DISPLAY
    /usr/bin/time -f "wall=%e rss_kb=%M" -o "$out.time" timeout "${TMO:-240}" nice -n 10 "$APP" --convert190rm "$path" "$out" > "$out.stdout" 2>&1
    echo "rc=$?" > "$out.rc" )
  rc=$(grep -o 'rc=[0-9]*' "$out.rc" 2>/dev/null | cut -d= -f2)
  rep="$out.rep"; tr -d '\r' < "$out.txt" > "$rep" 2>/dev/null || : > "$rep"   # (a CR in a report field must not end the TSV row)
  res=$(grep -E '^result=' "$rep" 2>/dev/null | tail -1 | cut -c8- | tr '\t' ' ' | cut -c1-80); [[ -z "$res" ]] && res="NO_REPORT"
  wall=$(grep -o 'wall=[0-9.]*' "$out.time" 2>/dev/null | cut -d= -f2); rss=$(grep -o 'rss_kb=[0-9]*' "$out.time" 2>/dev/null | cut -d= -f2); rss=$(( ${rss:-0} / 1024 ))
  om=$(grep -E '^timing.openMs=' "$rep" 2>/dev/null | cut -d= -f2); ms=$(grep -E '^import.missingSamples=' "$rep" 2>/dev/null | cut -d= -f2)
  classes=""
  if [[ "${CLASSES:-0}" == 1 && "$res" == OK && -f "$out" ]]; then
    ( export HOME="$SCR/home" XDG_CONFIG_HOME="$SCR/cfg" LYNX_PROFILE_DIR="$SCR/prof" LYNX_TEST_MODE=1
      [[ -n "$LDP" ]] && export LD_LIBRARY_PATH="$LDP${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
      unset DISPLAY WAYLAND_DISPLAY
      timeout "${TMO:-240}" nice -n 10 "$APP" --projectjson "$out" "$out.json" > /dev/null 2>&1 )
    classes=$(grep -E '^classes=' "$out.json.txt" 2>/dev/null | cut -d= -f2- | tr ' ' ',' | tr -d '\t')
  fi
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$fmt" "$rc" "$res" "$wall" "$rss" "$om" "$ms" "$(cnt unsupported "$rep")" "$(cnt notReproduced "$rep")" "$(cnt droppedEffects "$rep")" "$classes" "$path" >> "$R"
  [[ -n "${REPORTS:-}" ]] && cp "$out.txt" "$REPORTS/$(printf %03d $i)-$fmt.txt" 2>/dev/null
done 3< "$LIST"
find "$SCR/out" -maxdepth 1 -name 'cur.lynx*' -delete
echo DONE > "$R.done"
