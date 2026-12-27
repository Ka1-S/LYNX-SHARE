#!/usr/bin/env bash
# Round 192a: LYNX closed by Alt+F4 while the disk is slow (each fsync takes 1.5 s longer): no window of it stays on the screen, and
# every settings file is written whole (for tools/ci-round-linux.sh; the rows: tests/round/closeslow192a.py). Builds: 0.1.35.1 as
# published, LYNX_CI_BASE, this tree.
set -uo pipefail
. tests/round/testviews192a.sh
cc -shared -fPIC -O2 tests/round/slowfsync192a.c -o "$work/slowfsync.so" -ldl || exit 2
WORK="$work" python3 tests/round/closeslow192a.py
