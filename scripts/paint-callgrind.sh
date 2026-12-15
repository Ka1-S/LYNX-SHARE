#!/usr/bin/env bash
# paint-callgrind.sh (round 190tz, queue item 108): tells a paint-gate cell's growth from allocator noise. Runs one view of one
# project under callgrind for two LYNX builds (the gate's own --paintbench, every frame kind in the gate's order, so the caches are
# in the same state), keeps the asked frame kind alone (a dump after each measure's sort), and compares the self cost per object
# and per function plus the allocation call counts. LYNX's own code (with JUCE and HarfBuzz, linked into the binary) is
# deterministic under callgrind to a few hundred instructions; glibc's malloc internals are not (heap state: the same binary
# against itself moved a playhead column by +0.96 %). scripts/paint-gate.sh --confirm-callgrind runs this for each failing cell.
# usage: scripts/paint-callgrind.sh <LYNX before> <LYNX after> <thief|patience|exoplanet|file> <view> <whole|cached|column> <out dir>
# env: DISPLAY (a private Xvfb), VG (valgrind, default `valgrind`), OWN_LIMIT=0.05 (% of own self cost),
#      QUIETWAIT (a command run before each build's run, e.g. a wait for another job's quiet window), FL_ROOT, LIVE_DEMO
# verdict: NOISE when the binary's own self cost moved <= OWN_LIMIT % and malloc/realloc/calloc/new counts are equal; else
# REAL GROWTH (own code dearer by more than OWN_LIMIT %) or REAL CHANGE (the code path changed, not dearer).
# Round 190za: a build with --paintbench's markers (lynx_paintbench_frame, lynx_paintbench_measured: src/Main.cpp) is collected
# in its measured frames alone (no warm-up frame, no bookkeeping) with one dump per measure, LTO or not. An older build falls
# back to the measure lambda's toggle, which an LTO build inlines; either way a dump that collected (almost) nothing stops the
# tool with an error instead of a verdict. Under valgrind a frame runs ~50x slower, so a paint path that reads the clock can
# take another branch than in the native run (PlaylistComponent::PlayheadCache's 300 ms "large repaint" rule: big200's desktop
# playhead column is ~6.1M instructions here, 3.3M natively): the hardware counts of paint-gate.sh say how much, this tool where.
set -u
[ $# -ge 6 ] || { sed -n 2,18p "$0" >&2; exit 2; }
B=$1; A=$2; P=$3; V=$4; K=$5; O=$6; mkdir -p "$O" || exit 2
VG=${VG:-valgrind}; HERE=$(cd "$(dirname "$0")" && pwd)
FL_ROOT=${FL_ROOT:-"/mnt/c/Program Files/Image-Line/FL Studio 2026"}
LIVE_DEMO=${LIVE_DEMO:-"/mnt/c/ProgramData/Ableton/Live 12 Trial/Resources/Core Library/Lessons/Demo Songs/Chuck Sutton - Patience (Live 12 Suite Demo).als"}
case $P in
  thief) P="$FL_ROOT/Data/Demo projects/Demo songs/Ookay - Thief.flp" ;;
  exoplanet) P="$FL_ROOT/Data/Demo projects/Demo songs/Eric Kauffmann & NrgMind - Exoplanet.flp" ;;
  patience) P="$LIVE_DEMO" ;;
esac
case $K in whole) k=0 ;; cached) k=1 ;; column) k=2 ;; *) echo "frame kind: whole|cached|column" >&2; exit 2 ;; esac
FRAMES=${FRAMES:-20}
# (one method for both sides, so that the dumps hold the same work: the markers when both builds have them, else the lambda)
if nm "$B" 2> /dev/null | grep -q ' lynx_paintbench_frame$' && nm "$A" 2> /dev/null | grep -q ' lynx_paintbench_frame$'; then
  how=(--toggle-collect=lynx_paintbench_frame --dump-after=lynx_paintbench_measured); d=$((k + 1))
else # (a build before round 190za: the measure lambda, two sorts per measure, warm-up frames and bookkeeping included; on an LTO build it collects nothing, caught below)
  how=(--toggle-collect='*runPaintBench*lambda(juce::String const&, int)*' --dump-after='void std::__sort<__gnu_cxx::__normal_iterator<double*,*')
  d=$((2 * k + 1)); echo "paint-callgrind: a build without the 190za markers: the measure lambda's toggle on both sides"
fi
for side in before after; do
  app=$B; [ $side = after ] && app=$A
  [ -n "${QUIETWAIT:-}" ] && $QUIETWAIT
  rm -rf "$O/prof-$side" "$O/cg-$side.out"*
  env LYNX_TEST_MODE=1 LYNX_PROFILE_DIR="$O/prof-$side" XDG_CONFIG_HOME="$O/xdg-$side" LYNX_PAINTBENCH_FRAMES=$FRAMES LYNX_PAINTBENCH_FRAMES_OUT=1 LYNX_PAINTBENCH_VIEWS="$V" \
    timeout 1800 nice -n 10 "$VG" --tool=callgrind --collect-atstart=no "${how[@]}" \
    --callgrind-out-file="$O/cg-$side.out" "$app" --paintbench "$P" "$O/paint-$side.txt" > "$O/cg-$side.log" 2>&1
  [ -f "$O/cg-$side.out.$d" ] || { echo "paint-callgrind: $side gave no dump $d (see $O/cg-$side.log)" >&2; exit 2; }
  # (self-check: a toggle that never fired leaves a dump of a few hundred instructions: no verdict from that)
  got=$(sed -n 's/^summary: *\([0-9]*\).*/\1/p; s/^totals: *\([0-9]*\).*/\1/p' "$O/cg-$side.out.$d" | head -1)
  if [ "${got:-0}" -lt $((FRAMES * 10000)) ]; then
    echo "paint-callgrind: $side collected ${got:-0} instructions in dump $d (< 10,000 a frame): its toggle did not fire (an LTO build without the 190za markers?)" >&2
    exit 3
  fi
  cp "$O/cg-$side.out.$d" "$O/cg-$side.kind"
done
python3 "$HERE/paint_cgself.py" "$O/cg-before.kind" "$O/cg-after.kind" 15 | tee "$O/diff.txt"
python3 - "$HERE" "$O/cg-before.kind" "$O/cg-after.kind" "${OWN_LIMIT:-0.05}" <<'PY' | tee -a "$O/diff.txt"
import sys; sys.path.insert(0, sys.argv[1]); import paint_cgself as cgself
a, ca, oa = cgself.parse(sys.argv[2]); b, cb, ob = cgself.parse(sys.argv[3]); lim = float(sys.argv[4])
own = lambda s, o: sum(v for f, v in s.items() if cgself.short(o.get(f)) == 'LYNX')
oa_, ob_ = own(a, oa), own(b, ob); d = 100.0 * (ob_ - oa_) / max(1, oa_)
same = all(ca[k] == cb[k] for k in ('malloc', 'realloc', 'calloc', 'operator new(unsigned long)', 'operator new[](unsigned long)'))
ta, tb = sum(a.values()), sum(b.values())
print(f"verdict: {'NOISE' if abs(d) <= lim and same else ('REAL GROWTH' if d > lim else 'REAL CHANGE')} (own code {d:+.4f} %, allocation calls {'equal' if same else 'DIFFERENT'}, all {100.0*(tb-ta)/max(1,ta):+.3f} %)")
PY
