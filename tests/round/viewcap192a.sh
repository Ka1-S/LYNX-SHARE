#!/usr/bin/env bash
# Round 192a (#567): no plug-in's window grows without end, whatever its view asks for, in the real LYNX by mouse and keys (for
# tools/ci-round-linux.sh; the rows: tests/round/viewcap192a.py). Builds: 0.1.35.1 as published, LYNX_CI_BASE, this tree.
set -uo pipefail
. tests/round/testviews192a.sh
WORK="$work" python3 tests/round/viewcap192a.py
