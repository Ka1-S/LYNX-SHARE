#!/usr/bin/env bash
# The self-test as the Tests job runs it (round 192d): tests.yml and "tools/ci-round-linux.sh selftest" both call this file, so a
# red means the same in both.
#
#   scripts/selftest-ci.sh <LYNX binary> <output folder>
#
# Linux: three groups at once, each on a bare Xvfb of its own and in settings, temp and profile folders of its own; macOS: one
# process (why: tests.yml). No LYNX_TEST_MODE, not offline (round190xa and round190xc download from a server they start on this
# machine), FL Studio's folder as LYNX finds it: what the caller's shell set of these is taken away.
# Reports: <output folder>/selftest-<k>/selftest.txt. Exit: 0 every group says result=OK and ended without a crash, 1 not, 77 it
# could not run here (last line "skipped, because ...").
# Linux (round 192a): a group that still runs after SELFTEST_STACKS_AFTER seconds (1800: twice what a green one takes) leaves the stacks of its threads in
# selftest-<k>/stacks.txt and is ended.
set -uo pipefail
bin="$1"; mkdir -p "$2" || exit 2; out="$(cd "$2" && pwd)"
[[ -x "$bin" ]] || { echo "selftest-ci: no LYNX at $bin" >&2; exit 2; }
unset LYNX_OFFLINE LYNX_NO_FL LYNX_TEST_MODE LYNX_UI_SCALE WAYLAND_DISPLAY
n=1; linux=""
if [[ "$(uname -s)" == Linux ]]; then
    n=3; linux=1
    for tool in xvfb-run Xvfb xauth; do
        command -v "$tool" > /dev/null || { echo "skipped, because $tool is not installed"; exit 77; }
    done
fi
pids=(); watchers=()
for k in $(seq 0 $((n - 1))); do
    # (a display number each: two `xvfb-run -a` started together can pick the same one)
    run=(); [[ -n "$linux" ]] && run=(xvfb-run -n $((91 + k)))
    d="$out/selftest-$k"; mkdir -p "$d/home" "$d/cfg" "$d/prof" "$d/tmp"; rm -f "$d/selftest.txt"
    HOME="$d/home" XDG_CONFIG_HOME="$d/cfg" LYNX_PROFILE_DIR="$d/prof" TMPDIR="$d/tmp" \
        ${run[@]+"${run[@]}"} "$bin" --selftest "$d/selftest.txt" "$d/selftest-demo.lynx" --selftest-group "$k/$n" \
        --selftest-plan tests/selftest-plan.txt > "$d/run.out" 2>&1 &
    pids+=($!)
    scripts/hung-stacks.sh "${SELFTEST_STACKS_AFTER:-1800}" "$bin" "$d/home" "$d/stacks.txt" & watchers+=($!)
done
codes=()
for p in "${pids[@]}"; do rc=0; wait "$p" || rc=$?; codes+=("$rc"); done
for p in "${watchers[@]}"; do kill "$p" 2> /dev/null; wait "$p" 2> /dev/null; done
ok=0
for k in $(seq 0 $((n - 1))); do
    r="$out/selftest-$k/selftest.txt"
    echo "::group::selftest group $k/$n"; cat "$r" || tail -n 50 "$out/selftest-$k/run.out"; echo "::endgroup::"
    grep -aE '^(selftest_group=|selftest_layout_left_by=|result=)' "$r" || true
    grep -aE '^[A-Za-z0-9_]+=(ERROR|FAIL)' "$r" | cut -c1-600
    # (a group that crashed after it wrote its report is red too)
    scripts/ended.sh "${codes[$k]}" "selftest group $k/$n" && grep -q '^result=OK' "$r" && ok=$((ok + 1))
done
# Korean, Japanese and Chinese where Linux has no good font for them (round 192f)
if [[ -n "$linux" ]]; then
    d="$out/selftest-fonts"; mkdir -p "$d/home" "$d/cfg" "$d/prof" "$d/tmp"
    HOME="$d/home" XDG_CONFIG_HOME="$d/cfg" LYNX_PROFILE_DIR="$d/prof" TMPDIR="$d/tmp" APP="$(cd "$(dirname "$bin")" && pwd)/$(basename "$bin")" OUT="$d" \
        xvfb-run -n 95 tests/round/koreanfont192f.sh
    case $? in 0) ;; 77) echo "::warning::koreanfont192f could not run" ;; *) echo "koreanfont192f=FAILED"; ok=0 ;; esac
fi
if [[ $ok == "$n" ]]; then echo "selftest-ci: OK"; else echo "selftest-ci: FAILED ($ok of $n groups OK)"; exit 1; fi
