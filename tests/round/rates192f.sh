#!/usr/bin/env bash
# Round 192f (#577): the rates self-test (--rates192ftest, src/engine/RealtimeRates192fTest.cpp): a real-time export on a stand-in
# device at 44.1 to 384 kHz carries the device's rate (the file's header, length and pitch read back), and offline renders asked
# for 352.8 / 384 kHz write 192 kHz files (the Export window's job, stems, Consolidate, Freeze). The head must say OK; the base's
# result is printed only (a base before the offline cap expects 384 kHz files there).
set -uo pipefail
run() { # <who> <app>
    local d="$OUT/rates-$1" p="$TMPDIR/rates-$1"; mkdir -p "$d" "$p/home" "$p/tmp"
    LYNX_PROFILE_DIR="$p" HOME="$p/home" TMPDIR="$p/tmp" timeout 900 "$2" --rates192ftest "$d/report.txt" "$d/files" > "$d/app.log" 2>&1
    local rc=$?; tail -n 1 "$d/report.txt" 2> /dev/null || echo "(no report)"; rm -rf "$d/files"; return $rc
}
rc=0
if [[ -n "${BASE_APP:-}" ]]; then echo "== base (printed only)"; run base "$BASE_APP"; fi
echo "== head"; run head "$APP" || rc=1
[[ $rc == 0 ]] && echo "rates192f.sh: OK"; exit $rc
