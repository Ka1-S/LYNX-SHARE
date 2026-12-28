#!/usr/bin/env bash
# The core suite as a Windows program (round 196t, QUEUE-0.1.37 line 282), in Git's bash on a Windows runner:
#   scripts/run-core-tests-windows.sh <lynx_tests.exe> <out folder>
# scripts/run-tests.sh with one shard per core (its serial tests alone afterwards, as everywhere); the whole output is
# <out>/suite.txt, the shards' logs <out>/shards/. Red: a failed check, a crashed shard or no "N checks, 0 failures" line.
set -uo pipefail
bin="$1"; out="$2"; mkdir -p "$out"
[[ -f "$bin" ]] || { echo "::error::no $bin (built with LYNX_BUILD_CORE_TESTS=1?)"; exit 1; }
start=$(date +%s)
LYNX_TEST_LOGS="$out/shards" scripts/run-tests.sh -j "$(nproc 2> /dev/null || echo 4)" "$bin" > "$out/suite.txt" 2>&1
rc=$?
echo "core tests (Windows): exit $rc after $(( $(date +%s) - start )) s"
grep -E "FAILED|crash" "$out/suite.txt" | head -80
tail -n 3 "$out/suite.txt"
{ echo "### Core tests (Windows)"; echo '```'; grep -E "FAILED" "$out/suite.txt" | head -40; tail -n 1 "$out/suite.txt"; echo "$(( $(date +%s) - start )) s"; echo '```'; } >> "${GITHUB_STEP_SUMMARY:-/dev/null}"
grep -qE '^[1-9][0-9]* checks, 0 failures' "$out/suite.txt" && [[ $rc == 0 ]]
