#!/usr/bin/env bash
# round 192c: the rule of scripts/window_gate.py for windows whose page has a fixed proportion, on the sizes that Windows gave at
# 1024 x 768 and 150 % (free: 667 x 441): what it accepts without a line in tests/window-sizes-expected.tsv, and what it must not
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"; dir="$(mktemp -d)"; rc=0
trap 'rm -rf "$dir"' EXIT
row() { printf 'instrument %s\t%s\t%s\t1\t-1\t1\t-1\t-1\tnone\n' "$1" "$2" "$3"; }
head_line=$'window\twidth\theight\tfirst_ms\tfirst_instr\tsecond_ms\tsecond_instr\tpaint_instr\thash'
one() { # <what> <expected: 0 | text of the FAIL row> <window> <page w h> <old w h> <new w h>
    { echo "$head_line"; row "$3" "$6" "$7"; } > "$dir/base.tsv"
    { echo "$head_line"; [[ "$4" == - ]] || printf '# page\tinstrument %s\t%s\t%s\t0\t0\t667\t441\n' "$3" "$4" "$5"; row "$3" "$8" "$9"; } > "$dir/head.tsv"
    local said code
    said="$(python3 "$here/scripts/window_gate.py" "$dir/out.md" --head "$dir/head.tsv" "$dir/head.tsv" --base "$dir/base.tsv" "$dir/base.tsv" --no-instructions --sizes "$here/tests/window-sizes-expected.tsv")"; code=$?
    if [[ "$2" == 0 ]]; then [[ $code == 0 ]]; else [[ $code == 1 ]] && grep -q -- "- FAIL instrument $3: .*$2" <<< "$said"; fi && echo "ok   $1" || { echo "FAIL $1"; echo "$said"; rc=1; }
}
one "3x Osc, larger than the screen before, now whole and in proportion: accepted" 0 "3x Osc" 716 550 716 550 574 441
one "Harmor, limited by the width: accepted" 0 "Harmor" 1216 578 1216 578 667 317
one "hat, the empty space gone: accepted by its line" 0 "hat" 491 182 683 182 491 182
one "a window that did not change: accepted" 0 "BooBass" 445 255 445 255 445 255
one "3x Osc, each side cut alone (the head before the repair): red" "empty beside the page" "3x Osc" 716 550 716 550 667 441
one "Harmor, each side cut alone: red" "empty beside the page" "Harmor" 1216 578 1216 578 667 441
one "... also from a build that says nothing about its pages: red" "expected?" "3x Osc" - - 716 550 667 441
one "smaller than it has to be: red" "smaller than it has to be" "3x Osc" 716 550 716 550 500 384
one "a page drawn smaller although it fitted: red" "smaller than it has to be" "BooBass" 445 255 445 255 400 229
one "the old one fitted, the new one is larger: red without a line" "expected?" "BooBass" 445 255 400 229 445 255
one "a strip that was there before too: red" "empty beside the page" "3x Osc" 716 550 667 441 667 441
one "larger than the free screen: red" "larger than the free screen" "3x Osc" 716 550 716 550 716 550
exit $rc
