#!/usr/bin/env bash
# Round 194t, group "batch2" of the real-use sweep (tests/round/194t-claims.sh runs it; one GitHub machine).
SWEEP_SCENARIOS="566 552 565 565snap 572 560 574 564 557" exec bash "$(dirname "$0")/194t-claims.sh"
