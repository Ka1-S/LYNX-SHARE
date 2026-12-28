#!/usr/bin/env bash
# round 192c: the rule of scripts/window_gate.py for windows whose page has a fixed proportion, on the sizes that Windows gave at
# 1024 x 768 and 150 % (free: 667 x 441): what it accepts without a line in tests/window-sizes-expected.tsv, and what it must not
set -uo pipefail
here="$(cd "$(dirname "$0")/../.." && pwd)"; dir="$(mktemp -d)"; rc=0
trap 'rm -rf "$dir"' EXIT
row() { printf 'instrument %s\t%s\t%s\t1\t-1\t1\t-1\t-1\tnone\n' "$1" "$2" "$3"; }
head_line=$'window\twidth\theight\tfirst_ms\tfirst_instr\tsecond_ms\tsecond_instr\tpaint_instr\thash'
one() { # <what> <expected: 0 | text of the FAIL row> <window> <page w h> <old w h> <new w h> [<the page before w h> [<window it belongs to>]]
    { echo "$head_line"; [[ -z "${10:-}" ]] || printf '# page\tinstrument %s\t%s\t%s\t0\t0\t667\t441\n' "${12:-$3}" "${10}" "${11}"; row "$3" "$6" "$7"; } > "$dir/base.tsv"
    { echo "$head_line"; [[ "$4" == - ]] || printf '# page\tinstrument %s\t%s\t%s\t0\t0\t667\t441\n' "$3" "$4" "$5"; row "$3" "$8" "$9"; } > "$dir/head.tsv"
    local said code
    said="$(python3 "$here/scripts/window_gate.py" "$dir/out.md" --head "$dir/head.tsv" "$dir/head.tsv" --base "$dir/base.tsv" "$dir/base.tsv" --no-instructions --sizes "$here/tests/window-sizes-expected.tsv")"; code=$?
    if [[ "$2" == 0 ]]; then [[ $code == 0 ]]; else [[ $code == 1 ]] && grep -q -- "- FAIL instrument $3: .*$2" <<< "$said"; fi && echo "ok   $1" || { echo "FAIL $1"; echo "$said"; rc=1; }
}
one "3x Osc, larger than the screen before, now whole and in proportion: accepted" 0 "3x Osc" 716 550 716 550 574 441
one "Harmor, limited by the width: accepted" 0 "Harmor" 1216 578 1216 578 667 317
one "hat, the empty space gone: accepted by its line" 0 "hat" 491 182 683 182 491 182
one "Audio Clip as on 1920 x 1080 at 150 %, the page whole at its full size, only empty space gone: accepted" 0 "Audio Clip" 600 400 600 460 600 400
one "... the page cut below by a row of knobs: red" "empty beside the page" "Audio Clip" 600 400 600 460 600 340
one "... cut by 4 px: red" "empty beside the page" "Audio Clip" 600 400 600 460 600 396
one "... cut at the side: red" "empty beside the page" "Audio Clip" 600 400 600 460 560 400
one "... whole, but the old one was narrower than the page: red without a line" "expected?" "Audio Clip" 600 400 580 460 600 400
one "... whole, but the old one fitted the screen (the user had it larger): red without a line" "expected?" "Audio Clip" 600 400 640 430 600 400
one "... whole, the page the same as before: accepted" 0 "Audio Clip" 600 400 600 460 600 400 600 400
one "... whole, but the page itself lost a row of controls: red" "its page is not the one before" "Audio Clip" 600 400 600 460 600 400 600 456
one "... whole, but the baseline has pages and none for this window: red" "its page is not the one before" "Audio Clip" 600 400 600 460 600 400 445 255 "BooBass"
one "3x Osc in proportion, the page the same as before: accepted" 0 "3x Osc" 716 550 716 550 574 441 716 550
one "3x Osc in proportion, but its page lost its right side: red" "its page is not the one before" "3x Osc" 600 550 716 550 481 441 716 550
one "a window that did not change: accepted" 0 "BooBass" 445 255 445 255 445 255
one "3x Osc, each side cut alone (the head before the repair): red" "empty beside the page" "3x Osc" 716 550 716 550 667 441
one "Harmor, each side cut alone: red" "empty beside the page" "Harmor" 1216 578 1216 578 667 441
one "... also from a build that says nothing about its pages: red" "expected?" "3x Osc" - - 716 550 667 441
one "smaller than it has to be: red" "smaller than it has to be" "3x Osc" 716 550 716 550 500 384
one "a page drawn smaller although it fitted: red" "smaller than it has to be" "BooBass" 445 255 445 255 400 229
one "the old one fitted, the new one is larger: red without a line" "expected?" "BooBass" 445 255 400 229 445 255
one "a strip that was there before too: red" "empty beside the page" "3x Osc" 716 550 667 441 667 441
one "larger than the free screen: red" "larger than the free screen" "3x Osc" 716 550 716 550 716 550
# an effect's window: its own size, as alone in a fresh slot; its cost (paint of 1 M instructions in the baseline) at the baseline's size
effect() { # <what> <expected: 0 | text of the FAIL row> <old w h> <new w h> <own w h | - -> <own w h in the baseline | - -> <head at the baseline's size: w h paint | - - -> <paint at its new size>
    local said code told
    { echo "$head_line"; [[ "$9" == - ]] || printf '# own\teffect X\t%s\t%s\n' "$9" "${10}"; printf 'effect X\t%s\t%s\t1\t9\t1\t9\t1000000\taaa\n' "$3" "$4"; } > "$dir/base.tsv"
    { echo "$head_line"; [[ "${11}" == - ]] || printf '# atbase\teffect X\t%s\t%s\t1\t9\t1\t9\t%s\t%s\n' "${11}" "${12}" "${13}" "$([[ "${15:-}" == other ]] && echo bbb || echo aaa)"
      [[ "$7" == - ]] && echo $'# own\teffect Y\t1\t1' || printf '# own\teffect X\t%s\t%s\n' "$7" "$8"; printf 'effect X\t%s\t%s\t1\t9\t1\t9\t%s\tccc\n' "$5" "$6" "${14}"; } > "$dir/head.tsv"
    said="$(python3 "$here/scripts/window_gate.py" "$dir/out.md" --head "$dir/head.tsv" "$dir/head.tsv" --base "$dir/base.tsv" "$dir/base.tsv" --sizes "$here/tests/window-sizes-expected.tsv")"; code=$?
    [[ "${15:-}" == other ]] && told="LOOK effect X: pixels changed at $3 x $4 (aaa -> bbb)" || told="its own (alone in a fresh slot $7 x $8); size changed, cost compared at $3 x $4"
    if [[ "$2" == 0 ]]; then [[ $code == 0 ]] && grep -qF "$told" <<< "$said" && grep -qF "instructions compared in 1 of 1 (1 effects at the baseline's size)" <<< "$said"
    else [[ $code == 1 ]] && grep -q -- "- FAIL effect X: .*$2" <<< "$said"; fi && echo "ok   $1" || { echo "FAIL $1"; echo "$said"; rc=1; }
}
effect "an effect at its own size, before at another effect's, as dear as before at that size: accepted" 0 525 341 940 301 940 301 - - 525 341 1000000 9000000
effect "... dearer at the baseline's size: red" "paint_instr +800.0 % at 525 x 341" 525 341 940 301 940 301 - - 525 341 9000000 1000000
effect "... another picture at the baseline's size: named" 0 525 341 940 301 940 301 - - 525 341 1000000 1000000 other
effect "... not measured at the baseline's size: red" "its cost is not compared" 525 341 940 301 940 301 - - - - - 1000000
effect "... measured at another size than the baseline's: red" "its cost is not compared" 525 341 940 301 940 301 - - 500 341 1000000 1000000
effect "... a new size that is not its own: red" "alone in a fresh one 940 x 301" 525 341 940 310 940 301 - - 525 341 1000000 1000000
effect "... still the size of the effect before: red" "alone in a fresh one 940 x 301" 525 341 525 341 940 301 - - 525 341 1000000 1000000
effect "... without a size of its own in the report: red" "alone in a fresh one no size" 525 341 940 301 - - - - 525 341 1000000 1000000
effect "... its own size itself is another one than in the baseline: red without a line" "expected?" 940 301 900 301 900 301 940 301 525 341 1000000 1000000
effect "... own sizes in both builds: the cost at that size is compared" "paint_instr +800.0 % (" 940 301 940 301 940 301 940 301 525 341 1000000 9000000
effect "the first effect, its size as before, cheap only because it was opened a second time: red" "paint_instr +800.0 % (" 525 341 525 341 525 341 - - 525 341 9000000 1000000
# Windows counts no instructions: nothing to compare there, so the head's window at the baseline's size is only missed for its pixels
said="$({ echo "$head_line"; printf 'effect X\t525\t341\t1\t-1\t1\t-1\t-1\taaa\n'; } > "$dir/base.tsv"
    { echo "$head_line"; printf '# own\teffect X\t940\t301\n# atbase\teffect X\t500\t341\t1\t-1\t1\t-1\t-1\taaa\neffect X\t940\t301\t1\t-1\t1\t-1\t-1\tccc\n'; } > "$dir/head.tsv"
    python3 "$here/scripts/window_gate.py" "$dir/out.md" --head "$dir/head.tsv" "$dir/head.tsv" --base "$dir/base.tsv" "$dir/base.tsv" --no-instructions --sizes "$here/tests/window-sizes-expected.tsv")"; code=$?
[[ $code == 0 ]] && grep -qF "LOOK effect X: its pixels are not compared, the head did not open it at the baseline's 525 x 341" <<< "$said" && echo "ok   no instructions, not opened at the baseline's size: named" || { echo "FAIL no instructions"; echo "$said"; rc=1; }
# a call-out panel that closed by itself 250 ms after it opened (JUCE does that while another program is in front)
panel() { # <what> <expected: 0 | 1> <in front | not in front | - : the report does not say> <the size it had> <its size in the other run>
    local said code n="Options > Metronome volume (100% (0.0 dB))..."
    { echo "$head_line"; printf '%s\t210\t190\t1\t-1\t1\t-1\t-1\taaa\n' "$n"; } > "$dir/base.tsv"
    { echo "$head_line"; [[ "$3" == - ]] || printf '# closed by itself\t%s\t%s\t%s\t%s\n' "$n" "${4% *}" "${4#* }" "$3"; printf '%s\t0\t0\t1\t-1\t1\t-1\t-1\tnone\n' "$n"; } > "$dir/head.tsv"
    { echo "$head_line"; printf '%s\t%s\t%s\t1\t-1\t1\t-1\t-1\taaa\n' "$n" "${5% *}" "${5#* }"; } > "$dir/head2.tsv"
    said="$(python3 "$here/scripts/window_gate.py" "$dir/out.md" --head "$dir/head.tsv" "$dir/head2.tsv" --base "$dir/base.tsv" "$dir/base.tsv" --no-instructions --sizes "$here/tests/window-sizes-expected.tsv")"; code=$?
    [[ $code == "$2" ]] && { [[ $2 == 1 ]] && grep -qF -- "- FAIL $n: opens nothing now" <<< "$said" || grep -qF "closed by itself in one run" <<< "$said"; } && echo "ok   $1" || { echo "FAIL $1"; echo "$said"; rc=1; }
}
panel "a panel closed by itself while another program was in front, right in the other run: named" 0 "not in front" "210 190" "210 190"
panel "... LYNX was in front: red" 1 "in front" "210 190" "210 190"
panel "... the report does not say: red" 1 - "210 190" "210 190"
panel "... gone in the other run too: red" 1 "not in front" "210 190" "0 0"
panel "... it had another size: red" 1 "not in front" "180 190" "210 190"
# samewindows192c.sh: when a window whose picture differs counts as the same (one letter per run and build, - = no picture taken)
pictures() { # <what> <expected: same | red> <the head's runs> <the baseline's runs>
    local build runs k said; mkdir -p "$dir/gate"; echo "- LOOK effect X: pixels changed (a -> b)" > "$dir/gate/window-gate-100.md"
    for build in head base; do
        [[ $build == head ]] && runs="$3" || runs="$4"
        rm -f "$dir/gate/$build-100-"*.tsv
        for ((k = 0; k < ${#runs}; ++k)); do printf '%s\neffect X\t9\t9\t1\t-1\t1\t-1\t-1\t%s\n' "$head_line" "$(sed 's/-/none/' <<< "${runs:k:1}")" > "$dir/gate/$build-100-$k.tsv"; done
    done
    said="$(bash "$here/tests/round/samewindows192c.sh" --differing "$dir/gate")" || said="the judge did not run"
    [[ "$said" == "$([[ $2 == red ]] && echo "effect X")" ]] && echo "ok   $1" || { echo "FAIL $1: said '$said'"; rc=1; }
}
pictures "another picture in every run: red" red AAAA BBBB
pictures "a live display, both pictures seen in both builds: the same" same AAAB BBBA
pictures "one failed capture in each build is no common picture: red" red AA- BB-
pictures "one build without any picture: red" red -- BB
pictures "one state changed, the other caught once in each build: red" red AAAC BBBC
pictures "only the baseline's usual picture is seen in both: red" red AAAB BBBB
# the cost of an opening is compared only between two reports that count to the same end
cost() { # <what> <expected: 0 | text of the FAIL row> <head counts to> <base counts to> <head's count> <base's count>
    local n; for n in head base; do
        { [[ "$n" == head ]] && e="$3" i="$5" || { e="$4"; i="$6"; }; [[ -z "$e" ]] || printf '# counted to\t%s\n' "$e"; echo "$head_line"; printf 'effect Utility\t400\t300\t1\t%s\t1\t%s\t1\tnone\n' "$i" "$i"; } > "$dir/$n.tsv"
    done
    local said code
    said="$(python3 "$here/scripts/window_gate.py" "$dir/out.md" --head "$dir/head.tsv" "$dir/head.tsv" --base "$dir/base.tsv" "$dir/base.tsv" 2>&1)"; code=$?
    if [[ "$2" == 0 ]]; then [[ $code == 0 ]]; else [[ $code == 1 ]] && grep -q -- "- FAIL .*$2" <<< "$said"; fi && echo "ok   $1" || { echo "FAIL $1"; echo "$said" | head -5; rc=1; }
}
p="the end of the first paint"
cost "both count to the first paint, the same cost: accepted" 0 "$p" "$p" 20000000 20000000
cost "... 10 % more: red" "second_instr" "$p" "$p" 22000000 20000000
cost "one of them counts on through the checksum: red, no cost compared" "different ends" "$p" "" 20000000 20000000
cost "... on a machine without a counter: accepted" 0 "$p" "" -1 -1
exit $rc
