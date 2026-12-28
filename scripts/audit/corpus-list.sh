#!/usr/bin/env bash
# corpus-list.sh: (re)build the format corpus list read by corpus-pass.sh, one "fmt|path" line per file (round 190wi,
# from 190we's make_list.sh). Only local files are listed; nothing of the corpus is in the repository.
#   corpus-list.sh [--fl <FL Data folder>] [--work <work folder>] > list.txt
#   --help    this text
# Defaults: FL="/mnt/c/Program Files/Image-Line/FL Studio 2026/Data", WORK=$LYNX_WORK (the 190we profile "local":
# FL demo .flp, the 190ug .als list, .band / .blx / .flm / .dawproject / MIDI / tracker modules from earlier rounds).
set -u
FL="/mnt/c/Program Files/Image-Line/FL Studio 2026/Data"; W="${LYNX_WORK:-}"
while [[ $# -gt 0 ]]; do
  case "$1" in
    --fl) FL="$2"; shift 2 ;;
    --work) W="$2"; shift 2 ;;
    -h|--help) sed -n '2,8p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "corpus-list.sh: unknown argument $1" >&2; exit 2 ;;
  esac
done
[[ -d "$W" ]] || { echo "corpus-list: no work folder (${W:-not set}): give --work, or set LYNX_WORK" >&2; exit 2; }
[[ -d "$FL" ]] && find "$FL" -name "*.flp" | sort | sed 's/^/flp|/'
[[ -f "$W/ableton034_190ug/corpus/list-v2.txt" ]] && sed 's/^/als|/' "$W/ableton034_190ug/corpus/list-v2.txt"
[[ -d "$W/band190ic/samples" ]] && find "$W/band190ic/samples" -name "*.band" -prune | sort | sed 's/^/band|/'
[[ -f "$W/bandlab190jr/a1/jr/j-blx/Scratch Song.blx" ]] && echo "blx|$W/bandlab190jr/a1/jr/j-blx/Scratch Song.blx"
find "$W/flm188h/real" "$W/tutorials190pg/content" -name "*.flm" 2>/dev/null | sort | sed 's/^/flm|/'
find "$W/sk190/dp" "$W/q6_190sa/out/dp" -name "*.dawproject" 2>/dev/null | sort | sed 's/^/dawproject|/'
find "$W" -maxdepth 4 \( -name "*.mid" -o -name "*.midi" \) 2>/dev/null | sort | sed 's/^/mid|/'
find "$W/190nw/modules" -maxdepth 1 -type f \( -name "*.mod" -o -name "*.xm" -o -name "*.it" -o -name "*.s3m" \) 2>/dev/null | sort | sed 's/^/module|/'
exit 0
