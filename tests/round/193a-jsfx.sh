#!/usr/bin/env bash
# Round 193a (#568): the JSFX format's own test, on this build and (when LYNX_CI_BASE asked for it) on the base one.
set -u
run() { # <name> <app>
    mkdir -p "$OUT/$1"
    timeout 600 "$2" --jsfxtest "$OUT/$1" > "$OUT/$1/log.txt" 2>&1
    echo "$1: exit $? $(cat "$OUT/$1/report.txt" 2> /dev/null)" | tee -a "$OUT/summary.txt"
}
[[ -z "${BASE_APP:-}" ]] || run base "$BASE_APP"
run head "$APP"
grep -q '^jsfx190pj=OK' "$OUT/head/report.txt"
