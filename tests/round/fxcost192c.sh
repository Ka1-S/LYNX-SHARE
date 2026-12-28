#!/usr/bin/env bash
# Throwaway (round 192c): what every effect's window costs in instructions, this build against 0.1.35.1, both built by the same job and counted by
# callgrind (GitHub's machines have no counter). The base is 0.1.35.1 with only the window gate and its counter changed. Two comparisons:
#   A  each effect at the size it had in 0.1.35.1 (that of the effect before it), opened in 0.1.35.1's order
#   B  each effect at its own size
# env SCALE; RUNS (2)
set -uo pipefail
scale="${SCALE:-100}"; rc=0
command -v valgrind > /dev/null || { sudo apt-get update -q > /dev/null 2>&1; sudo apt-get install -y -q valgrind xdotool > "$OUT/apt.txt" 2>&1; }
command -v valgrind > /dev/null || { echo "valgrind: skipped, because it could not be installed" | tee "$OUT/skipped.txt"; exit 1; }
xdotool mousemove 2559 1439
for who in head base; do
    app="$APP"; [[ $who == head ]] || app="$BASE_APP"
    printf '#!/usr/bin/env bash\nexport LYNX_GATE_NO_MENUS=1 LYNX_CALLGRIND="%s/cg.%s"\nexec valgrind --tool=callgrind --separate-threads=yes --callgrind-out-file="$LYNX_CALLGRIND" "%s" "$@"\n' "$TMPDIR" "$who" "$app" > "$TMPDIR/$who.sh"
    chmod +x "$TMPDIR/$who.sh"
done
SCALES="$scale" RUNS="${RUNS:-2}" TMO=4500 scripts/window-gate.sh "$TMPDIR/head.sh" "$TMPDIR/base.sh" "$OUT/gate" > "$OUT/gate.log" 2>&1
tail -n 3 "$OUT"/gate/{head,base}-"$scale"-*.out; grep -a "^window-gate:" "$OUT/gate.log"
heads=(); own=(); before=()
for k in $(seq "${RUNS:-2}"); do
    grep -q "^# windows" "$OUT/gate/head-$scale-$k.tsv" && grep -q "^# windows" "$OUT/gate/base-$scale-$k.tsv" || { echo "FAIL run $k did not reach its end"; rc=1; continue; }
    heads+=("$OUT/gate/head-$scale-$k.tsv"); own+=("$OUT/gate/base-$scale-$k.tsv"); before+=("$OUT/gate/before-$scale-$k.tsv")
    # 0.1.35.1 as it is: its first pass alone
    grep -v "^effect \|^# own" "$OUT/gate/base-$scale-$k.tsv" | sed 's/^# atbase\t//' > "$OUT/gate/before-$scale-$k.tsv"
done
[[ ${#heads[@]} -gt 0 ]] || { echo "FAIL nothing measured"; exit 1; }
echo "=== A. at 0.1.35.1's size"; python3 scripts/window_gate.py "$OUT/A-$scale.md" --head "${heads[@]}" --base "${before[@]}" --label "A $scale %" || rc=1
echo "=== B. at its own size"; python3 scripts/window_gate.py "$OUT/B-$scale.md" --head "${heads[@]}" --base "${own[@]}" --label "B $scale %" || rc=1
exit $rc
