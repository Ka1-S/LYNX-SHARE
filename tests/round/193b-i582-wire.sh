#!/usr/bin/env bash
# Issue #582: what LYNX asks for by itself; the title bar gone before the window is on the screen (tests/round/193b-i582.sh), on a machine of its own
I582_RUNS="wire-listed:1 wire-devil:1 wire-off:1 early:1 early:2" exec bash "$(dirname "$0")/193b-i582.sh"
