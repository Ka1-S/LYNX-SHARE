#!/usr/bin/env bash
# Issue #582: the title bar taken away by the extension from LYNX's windows, and by hand under Muffin alone (tests/round/193b-i582.sh), on a machine of its own
I582_RUNS="listed:1 helper:1 listed:2 helper:2" exec bash "$(dirname "$0")/193b-i582.sh"
