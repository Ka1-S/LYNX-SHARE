#!/usr/bin/env bash
# round 192c: Toxic Biohazard's partial repaints photographed 20 times at 150 % (two pixels differed once in three runs)
set -uo pipefail
python3 -c "import numpy, PIL" 2>/dev/null || python3 -m pip install --quiet --break-system-packages numpy pillow
SEAM_PAGES="Toxic Biohazard" SEAM_TIMES=20 timeout 1700 python3 -B tests/round/pages192c_seams.py "$APP" "$OUT/seams" 150
