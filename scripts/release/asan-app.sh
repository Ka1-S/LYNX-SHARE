#!/usr/bin/env bash
# The app's own checks in an AddressSanitizer + UBSan build (round 192d, from round 191o's local step; RELEASE-CHECKLIST "ASan
# app self-test once per RC": a self-test menu callback wrote into dead stack, and only the x86_64 release build died of it).
#
#   scripts/release/asan-app.sh <LYNX, a sanitizer build> <results folder>
#
# Runs --selftest, --opentest and --showcase one after the other with stack-use-after-return on, no FL Studio, a home and
# profile of their own; needs a display. Reports of the helper processes are read too (tests/sanitizers/child_stderr.c).
# Fails on: any AddressSanitizer report but those of the processes --faulttest crashes on purpose; an undefined-behaviour
# report in LYNX's own sources (src/; third-party and JUCE lines are listed); a part that does not end by itself with its
# result; a self-test check that is red here, apart from the two a sanitizer build cannot pass (fault_report and
# stab190rp test LYNX's own crash handler, whose signals the sanitizer takes).
# Last line: "asan app: passed". env: TMO (seconds per part, default 9000); GROUP=<k>/<n>: only group k (from 0) of the
# self-test's checks (--selftest-group; whole, it took an hour on the PC of round 191o), and the other two parts with k = 0
set -uo pipefail
repo="$(cd "$(dirname "$0")/../.." && pwd)"
app="$(realpath "$1")"; mkdir -p "$2"; out="$(realpath "$2")"
[[ -x "$app" ]] || { echo "asan-app: no LYNX at $1" >&2; exit 2; }
for f in "$out"/san.* "$out"/err.*; do [[ -e "$f" ]] && { echo "asan-app: $out holds an older run" >&2; exit 2; }; done
gcc -shared -fPIC -O1 -o "$out/child_stderr.so" "$repo/tests/sanitizers/child_stderr.c" || exit 2
mkdir -p "$out/home" "$out/profile"
ulimit -s 1048576 2> /dev/null || ulimit -s "$(ulimit -H -s)" 2> /dev/null || true # (the main thread's frames grow under ASan)
export HOME="$out/home" XDG_CONFIG_HOME="$out/home/.config" LYNX_PROFILE_DIR="$out/profile" LYNX_NO_FL=1 LYNX_SAN_ERR="$out/err"
unset WAYLAND_DISPLAY
export ASAN_OPTIONS="verify_asan_link_order=0:log_path=$out/san:detect_leaks=0:abort_on_error=0:halt_on_error=0:detect_stack_use_after_return=1:suppressions=$repo/tests/sanitizers/asan.supp"
export UBSAN_OPTIONS="print_stacktrace=1:halt_on_error=0:suppressions=$repo/tests/sanitizers/ubsan.supp"
bad=0
part() { # <name> <needs "result=OK" in this file, or -> <arguments...>
    local name="$1" report="$2" rc; shift 2
    LD_PRELOAD="$out/child_stderr.so" timeout -k 30 "${TMO:-9000}" "$app" "$@" > "$out/$name.out" 2>&1; rc=$?
    echo "$name: exit $rc $(date +%H:%M)"
    if [[ "$name" == selftest ]]; then
        local red; red="$(grep -aoE '^[A-Za-z0-9_.]+=(ERROR|FAIL)' "$out/selftest.txt" 2> /dev/null | cut -d= -f1 | grep -vxE 'result|fault_report|stab190rp' | sort | tr '\n' ' ')"
        [[ -n "$red" ]] && { echo "selftest: red checks: $red"; bad=1; }
        # (result= is written last: without it the run did not get to its end; 1 is the exit code of a red self-test)
        grep -aq '^result=' "$out/selftest.txt" 2> /dev/null && [[ $rc -le 1 ]] || { echo "selftest: did not get to its end"; bad=1; }
    else
        [[ $rc == 0 ]] || bad=1
        [[ "$report" == - ]] || grep -aq '^result=OK' "$report" 2> /dev/null || { echo "$name: no result=OK"; bad=1; }
    fi
}
group=(); [[ -n "${GROUP:-}" ]] && group=(--selftest-group "$GROUP" --selftest-plan "$repo/tests/selftest-plan.txt")
part selftest "$out/selftest.txt" --selftest "$out/selftest.txt" "$out/demo.lynx" "${group[@]}"
if [[ "${GROUP:-0/1}" == 0/* ]]; then
    part opentest "$out/opentest.txt" --opentest "$out/opentest.txt"
    part showcase - --showcase "$out/Demo.lynx"
    [[ -s "$out/Demo.lynx" ]] || { echo "showcase: wrote no project"; bad=1; }
fi
real=0; meant=0; : > "$out/reports.txt"
for f in "$out"/san.*; do
    [[ -f "$f" ]] && grep -aq 'ERROR: AddressSanitizer' "$f" || continue
    if head -n 1 "$out/err.${f##*.}" 2> /dev/null | grep -aq -- '^ARGS .* --faulttest '; then meant=$((meant + 1)); continue; fi
    real=$((real + 1)); { echo "== $f"; cat "$f"; } >> "$out/reports.txt"
done
own=0
# (san.* too: a clang build writes the undefined-behaviour reports to the sanitizer's log, GCC's to the program's own output)
for f in "$out"/*.out "$out"/err.* "$out"/san.*; do
    [[ -f "$f" ]] || continue
    head -n 1 "$out/err.${f##*.}" 2> /dev/null | grep -aq -- '^ARGS .* --faulttest ' && continue
    grep -aE 'runtime error:' "$f" | sed -E 's/0x[0-9a-f]+/X/g'
done | sort | uniq -c | sort -rn > "$out/undefined.txt"
own="$(grep -vE '/(third_party|modules)/' "$out/undefined.txt" | grep -cE '(^|[ /])src/' || true)"
grep -vE '/(third_party|modules)/' "$out/undefined.txt" | head -n 40
grep -a -m1 -h SUMMARY "$out/reports.txt" | head -n 20
echo "AddressSanitizer reports: $real (and $meant processes that --faulttest crashes on purpose); undefined behaviour in src/: $own places, elsewhere $(( $(wc -l < "$out/undefined.txt") - own ))"
[[ $real == 0 && $own == 0 ]] || bad=1
[[ $bad == 0 ]] && echo "asan app: passed" || echo "asan app: FAILED"
exit $bad
