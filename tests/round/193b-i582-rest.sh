#!/usr/bin/env bash
# Issue #582: windows at rest, the desktop's scale changed, two monitors of two scales (tests/round/193b-i582.sh), on a machine of its own
I582_RUNS="rest:1 restbare:1 mixed:1 cross:1" exec bash "$(dirname "$0")/193b-i582.sh"
