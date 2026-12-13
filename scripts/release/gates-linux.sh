#!/usr/bin/env bash
# A rollup's Linux gates in one run (round 190yh: the rollups' gates, in the repository; audit L-releaseProcess "rollup gate
# scripts live outside the repo"). One heavy job at a time, each after QUIETWAIT when it is set:
#   1. the unit suite (scripts/run-tests.sh -j 3 <lynx_tests> [FL data folder]);
#   2. the self-test the CI way (ciself.sh);
#   3. the gold renders (scripts/gold-gate.sh, round 190xq, when this checkout has it);
#   4. the corpus import gate with a scratch of its own (corpus-gate.sh), when CORPUS_LIST is set;
#   5. the RAM bit-flip guard (flipcheck.sh) and the translation checks (i18n.sh).
#
#   scripts/release/gates-linux.sh <build folder> <output folder>
# env: FL_DATA (FL Studio's Data folder for the suite's FL tests), FL_DIR (for the gold gate), CORPUS_LIST, QUIETWAIT,
#      APP_LD_LIBRARY_PATH, DISPLAY_NUMBER (ciself's display, default 183)
# Prints one line per gate and "gates-linux: PASS" or "FAIL (<gates>)"; the logs are in the output folder.
set -u
b="$(realpath "$1")"; out="$(mkdir -p "$2" && realpath "$2")"
here="$(cd "$(dirname "$0")" && pwd)"; repo="$(cd "$here/../.." && pwd)"
app="$b/LYNX_artefacts/Release/LYNX"
failed=()
gate() { # <name> <command...>
    local name="$1"; shift
    [ -n "${QUIETWAIT:-}" ] && "$QUIETWAIT"
    if "$@" > "$out/$name.log" 2>&1; then echo "$name: PASS ($(tail -1 "$out/$name.log"))"; else echo "$name: FAIL ($(tail -1 "$out/$name.log"))"; failed+=("$name"); fi
}
cd "$repo" || exit 2
gate suite env LYNX_TEST_LOGS="$out/suite-shards" scripts/run-tests.sh -j 3 "$b/lynx_tests" ${FL_DATA:+"$FL_DATA"}
gate ciself "$here/ciself.sh" "$app" "$out/ciself" "${DISPLAY_NUMBER:-183}"
[ -x scripts/gold-gate.sh ] && gate gold env ${FL_DIR:+FL_DIR="$FL_DIR"} scripts/gold-gate.sh "$app" "$out/gold"
[ -n "${CORPUS_LIST:-}" ] && gate corpus "$here/corpus-gate.sh" --list "$CORPUS_LIST" --app "$app" --out "$out/corpus"
gate flipcheck "$here/flipcheck.sh" "$repo"
gate i18n "$here/i18n.sh"
if [ ${#failed[@]} -eq 0 ]; then echo "gates-linux: PASS"; else echo "gates-linux: FAIL (${failed[*]})"; exit 1; fi
