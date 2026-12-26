#!/usr/bin/env bash
# The plugin editors as this platform draws them, one PNG each, with the renderer probe and the stepper test (rounds 170c, 192d).
#
#   scripts/editor-pictures.sh <LYNX binary> <output folder>
#
# Red: a part that crashes, hangs or does not get to its end; a picture of tests/editor-pictures.txt that is missing or empty; a value
# stepper that does not work. Warning only: a drawing difference the renderer probe finds, a picture the list does not know yet.
set -uo pipefail
bin="$1"; mkdir -p "$2" && out="$(cd "$2" && pwd)" || exit 2
list="$(cd "$(dirname "$0")/.." && pwd)/tests/editor-pictures.txt"
run=(); [[ "$(uname -s)" == Linux ]] && run=(xvfb-run -a)
bad=0
red() { echo "::error::editor pictures: $*"; bad=1; }
part() { # <name> <seconds> <arguments...>
    local name="$1" limit="$2" rc=0; shift 2
    perl -e 'alarm shift; exec @ARGV' "$limit" ${run[@]+"${run[@]}"} "$bin" "$@" || rc=$?
    [[ $rc == 0 ]] || red "$name ended with exit code $rc (142: over $limit s, 128 and more: a crash)"
}
rm -f "$out/gfxprobe.txt" "$out/steppertest.txt"
part "the renderer probe" 300 --gfxprobe "$out/gfxprobe.txt"
cat "$out/gfxprobe.txt"
if ! grep -q '^result=' "$out/gfxprobe.txt"; then red "the renderer probe wrote no result"
elif ! grep -q '^result=OK' "$out/gfxprobe.txt"; then echo "::warning::editor pictures: the renderer draws outside a shape (gfxprobe.txt)"; fi
part "the stepper test" 600 --steppertest "$out/steppertest.txt"
tail -n 3 "$out/steppertest.txt"
grep -q '^result=OK' "$out/steppertest.txt" || { grep -a ': FAIL' "$out/steppertest.txt" | head -n 20; red "the stepper test did not say result=OK"; }
part "the pictures" 1200 --plugui "$out"
# (a PNG of an editor has 3 KB and more; under 1 KB nothing was drawn)
have="$(find "$out" -maxdepth 1 -name '*.png' -size +1k -exec basename {} .png \; | tr 'A-Z' 'a-z' | LC_ALL=C sort -u)"
want="$(grep -v '^#' "$list" | LC_ALL=C sort -u)"
while IFS= read -r p; do [[ -z "$p" ]] || red "no picture of \"$p\""; done <<< "$(LC_ALL=C comm -23 <(echo "$want") <(echo "$have"))"
while IFS= read -r p; do [[ -z "$p" ]] || echo "::warning::editor pictures: \"$p\" is new, add it to tests/editor-pictures.txt"; done <<< "$(LC_ALL=C comm -13 <(echo "$want") <(echo "$have"))"
echo "editor pictures: $(grep -c . <<< "$have") drawn, $(grep -c . <<< "$want") expected"
[[ $bad == 0 ]] && echo "editor pictures: OK" || echo "editor pictures: FAILED"
exit $bad
