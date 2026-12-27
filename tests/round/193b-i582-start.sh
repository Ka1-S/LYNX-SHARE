#!/usr/bin/env bash
# Issue #582: the start, two monitors, LYNX's own window check (tests/round/193b-i582.sh), on a machine of its own
I582_RUNS="check:1 two:1 start:1 startbare:1" exec bash "$(dirname "$0")/193b-i582.sh"
