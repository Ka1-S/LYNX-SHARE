#!/usr/bin/env bash
# Issue #582: the title bar taken away by devilspie2 and by the extension from every window (tests/round/193b-i582.sh), on a machine of its own
I582_RUNS="devil:1 all:1 devil:2 all:2" exec bash "$(dirname "$0")/193b-i582.sh"
