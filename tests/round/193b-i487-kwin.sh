#!/usr/bin/env bash
# Issue #487: KWin (tests/round/193b-i487.sh), on a machine of its own
I487_RUNS="kwin:1 kwin:2" exec bash "$(dirname "$0")/193b-i487.sh"
