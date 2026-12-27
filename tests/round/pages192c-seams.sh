#!/usr/bin/env bash
# round 192c: partial repaints on the screen, photographed at four scales
set -uo pipefail
python3 -c "import numpy, PIL" 2>/dev/null || python3 -m pip install --quiet --break-system-packages numpy pillow
timeout 1700 python3 -B tests/round/pages192c_seams.py "$APP" "$OUT/seams" 100 125 150 175
