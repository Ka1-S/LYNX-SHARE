#!/bin/bash
# Round 197c: the cloud-copy rows (tests/round/cloud197c.py) on a Mac, with real mouse and keys (macinput197c.py) against a
# local server. cloudmac197c.sh <this build's LYNX.app> <0.1.35.1's LYNX.app> <folder for the results>
# Needs PY: a python with aiohttp and pyobjc-framework-Quartz. (bash 3.2: the Mac's own)
set -uo pipefail
head_app="$(cd "$1" && pwd)/Contents/MacOS/LYNX"; base_app="$(cd "$2" && pwd)/Contents/MacOS/LYNX"; mkdir -p "$3"; out="$(cd "$3" && pwd)"
repo="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$repo" || exit 2; rc=0
export BASE_APP="$base_app" LYNX_NO_FL=1; unset LYNX_OFFLINE
echo "== base: rows (must be red)"
"$PY" tests/round/cloud197c.py rows "$base_app" "$out/base" && { echo "FAIL the base is green too"; rc=1; }
echo "== base: switch off"
"$PY" tests/round/cloud197c.py off "$base_app" "$out" base || rc=1
echo "== head: rows"
"$PY" tests/round/cloud197c.py rows "$head_app" "$out/head" || rc=1
echo "== head: switch off"
"$PY" tests/round/cloud197c.py off "$head_app" "$out" head || rc=1
echo "== 0.1.35.1 against this build, switch off"
"$PY" tests/round/cloud197c.py compare "$out" || rc=1
echo "== the in-app quit check (a child LYNX, a hanging server)"
LYNX_PROFILE_DIR="$out/quitcheck-profile" "$head_app" --cloudquit197ctest "$out/cloudquit197c.txt"; q=$?
cat "$out/cloudquit197c.txt" 2>/dev/null; [ $q = 0 ] || rc=1
[ $rc = 0 ] && echo "cloudmac197c.sh: OK"; exit $rc
