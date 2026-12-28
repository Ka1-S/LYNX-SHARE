#!/usr/bin/env bash
# Round 194t, group "discord" of the real-use sweep (tests/round/194t-claims.sh runs it; one GitHub machine).
SWEEP_SCENARIOS="569 569slow knob_playing tempo_display notes_cut_tempo notes_cut_volume slow_prep sandbox_slow track_lock alt_wheel_burst" exec bash "$(dirname "$0")/194t-claims.sh"
