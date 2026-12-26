#!/usr/bin/env bash
# The gates' own test (round 192a): a stand-in for LYNX that writes a complete, good report and then ends normally, with a
# segmentation fault (139) or with abort (134). Every gate that starts LYNX must be green for the first and red for the others; a
# baseline that ends so is only said. No LYNX, no display and no window manager is needed.
#
#   scripts/release/ended-gates-test.sh [gate...]     exit 0: all as wanted
set -uo pipefail
cd "$(dirname "$(readlink -f "$0")")/../.." || exit 2
t="$(mktemp -d)"; trap 'kill $(jobs -p) 2> /dev/null; [ -n "$t" ] && rm -rf -- "$t"' EXIT
mkdir -p "$t/bin"
cat > "$t/LYNX-0" << 'APP'
#!/usr/bin/env bash
last() { local n="${0##*-}"; case "$n" in 139) kill -SEGV $$ ;; 134) kill -ABRT $$ ;; esac; exit 0; }
case "${1:-}" in
    --windowgate190xq) printf 'window\twidth\theight\tfirst_ms\tsecond_ms\tfirst_instr\tsecond_instr\tpaint_instr\thash\neq\t300\t200\t1\t1\t9000000\t9000000\t9000000\tab12\n' > "$2" ;;
    --paintbench) printf 'open: 1 s, working set 100.0 MB\nmixer, whole frame: instructions median 5000000, frames 5000000 5000000, pixels ab12\nresult=OK\n' > "$3" ;;
    --editorshots) printf 'slug\twidth\theight\tinstructions_median\tpaints\tcpu_us_median\nfx-eq\t300\t200\t900000\t15\t200\n' > "$2/paint.tsv" ;;
    --export) printf 'the same render' > "$3" ;;
    --freezetest) printf 'null frozen vs live: -94.6 dB (peak 1.0000, 1000 / 1000 samples)\n' > "$2-report.txt" ;;
    --round190zpatest) printf 'a=OK\nresult=OK\nround190zpA=OK\n' > "$2" ;; # (its report's name has a capital: selftest-ci.sh's Korean font check)
    --*test) printf 'a=OK\nresult=OK\n%s=OK\n' "$(c="${1#--}"; echo "${c%test}")" > "$2" ;;
    --*) printf 'a=OK\nresult=OK\n' > "$2" ;;
    *) exec sleep 60 ;; # (a usual start: the profile gate ends it)
esac
last
APP
printf '#!/usr/bin/env bash\nwhile [[ "${1:-}" == -* ]]; do [[ "$1" == -n ]] && shift; shift; done\n"$@"; exit $?\n' > "$t/bin/xvfb-run"
printf '#!/usr/bin/env bash\nexec sleep 600\n' > "$t/bin/Xvfb"; cp "$t/bin/Xvfb" "$t/bin/xauth"; cp "$t/bin/Xvfb" "$t/bin/openbox"
cp "$t/LYNX-0" "$t/LYNX-139"; cp "$t/LYNX-0" "$t/LYNX-134"; chmod +x "$t"/LYNX-* "$t"/bin/*
export PATH="$t/bin:$PATH" DISPLAY=:9 XVFB="$t/bin/Xvfb" OPENBOX="$t/bin/openbox"
printf 'x' > "$t/song.lynx"
printf 'slug\twidth\theight\tinstructions_median\tpaints\tcpu_us_median\nfx-eq\t300\t200\t900000\t15\t200\n' > "$t/editors.tsv"
printf 'repo\tresources/demos/LYNX Demo - Sunrise.lynx\n' > "$t/list.tsv"
printf '%s LYNX Demo - Sunrise.lynx\n' "$(printf 'the same render' | md5sum | cut -c1-12)" > "$t/gold.txt"

gate() { # <gate> <code of LYNX> <code of the baseline>
    local app="$t/LYNX-$2" old="$t/LYNX-$3" out="$t/$1-$2-$3"
    case "$1" in
        window) SCALES=100 RUNS=2 scripts/window-gate.sh "$app" "$old" "$out" ;;
        paint) PROJECTS="$t/song.lynx" scripts/paint-gate.sh "$old" "$app" "$out" ;;
        editor-paint) BASELINE="$t/editors.tsv" scripts/editor-paint-gate.sh "$app" "$out" ;;
        gold) scripts/gold-gate.sh "$app" "$out" --list "$t/list.tsv" --baseline "$t/gold.txt" ;;
        freeze) PROJECTS="$t/song.lynx" scripts/freeze-null-gate.sh "$app" "$out" ;;
        profile) scripts/profile-matrix.sh --app "$app" --out "$out" --only fresh --wait 1 ;;
        selftest-ci) scripts/selftest-ci.sh "$app" "$out" ;;
        selftest-wm) scripts/selftest-wm.sh "$app" "$out" 9871 ;;
        ciself) scripts/release/ciself.sh "$app" "$out" 9872 ;;
    esac
}
bad=0
try() { # <gate> <LYNX's code> <baseline's code> <green | red>
    local log="$t/$1-$2-$3.log" got=red said=""
    gate "$1" "$2" "$3" > "$log" 2>&1 && got=green
    if [[ $3 != 0 ]]; then grep -q "baseline ended with exit code $3" "$log" && said=", the baseline's crash is said" || got="$got, silent about the baseline"; fi
    if [[ $got == "$4" ]]; then echo "ok    $1: LYNX ends with $2, baseline with $3: $got$said"
    else echo "FAIL  $1: LYNX ends with $2, baseline with $3: $got, wanted $4"; tail -n 15 "$log" | sed 's/^/      /'; bad=1; fi
}
[[ $# -gt 0 ]] || set -- window paint editor-paint gold freeze profile selftest-ci selftest-wm ciself
for g in "$@"; do
    try "$g" 0 0 green; try "$g" 139 0 red; try "$g" 134 0 red
    case "$g" in window | paint) try "$g" 0 139 green; try "$g" 0 134 green ;; esac
done
[[ $bad == 0 ]] && echo "ended gates: OK" || echo "ended gates: FAILED"
exit $bad
