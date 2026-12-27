#!/usr/bin/env bash
# Round 193d: the sweep over every control of LYNX's own plugins in an AddressSanitizer build ($APP), after a "free(): invalid
# pointer" when it reached LYNX Tune. Three processes side by side: everything in the crash's order, VFX Sequencer alone, the rest.
set -uo pipefail
sudo sysctl -w vm.mmap_rnd_bits=28 || true
sudo apt-get install -y -q llvm-18 > /dev/null 2>&1
export ASAN_SYMBOLIZER_PATH=/usr/bin/llvm-symbolizer-18
ulimit -s 1048576 2> /dev/null || ulimit -s "$(ulimit -H -s)" || true
"$APP" --tweaksweep193d "$OUT/names.txt" @list > "$OUT/list.log" 2>&1; wc -l "$OUT/names.txt" || exit 1
one() { # <tag> <names, or nothing for all>
    local tag="$1"; shift
    ASAN_OPTIONS="log_path=$OUT/san-$tag:detect_leaks=0:abort_on_error=0:halt_on_error=0:detect_stack_use_after_return=1:suppressions=$PWD/tests/sanitizers/asan.supp" \
        timeout -k 30 14000 "$APP" --tweaksweep193d "$OUT/$tag.tsv" "$@" > "$OUT/$tag.log" 2>&1
    echo "$tag: exit $?, last plugin: $(cat "$OUT/$tag-now.txt") $(date +%H:%M)"
}
one rest "$(grep -v '^VFX Sequencer$' "$OUT/names.txt" | grep . | paste -sd,)" &
one sequencer "VFX Sequencer,LYNX Tune" &
one all & # (the crash's own order)
wait
grep -ah -A 14 'ERROR: AddressSanitizer' "$OUT"/san-* | head -200
echo "reports: $(grep -ahc 'ERROR: AddressSanitizer' "$OUT"/san-* 2> /dev/null | paste -sd+ | bc)"
! ls "$OUT"/san-* > /dev/null 2>&1
