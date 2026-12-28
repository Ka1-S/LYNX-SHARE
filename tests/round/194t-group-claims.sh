#!/usr/bin/env bash
# Round 194t, group "claims" of the real-use sweep (tests/round/194t-claims.sh runs it; one GitHub machine).
SWEEP_SCENARIOS="505 558 558range 561 561s150 573 563 563key 182 294 296 551 554" exec bash "$(dirname "$0")/194t-claims.sh"
