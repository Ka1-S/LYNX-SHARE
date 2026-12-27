#!/usr/bin/env bash
# Issue #582: without the extension, and as it is installed (tests/round/193b-i582.sh), on a machine of its own
I582_RUNS="default:1 off:1 off:2 theme-x:1" exec bash "$(dirname "$0")/193b-i582.sh"
