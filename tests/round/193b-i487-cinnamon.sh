#!/usr/bin/env bash
# Issue #487: Cinnamon and Muffin (tests/round/193b-i487.sh), on a machine of its own
I487_RUNS="cinnamon:1 cinnamon:2 muffin:2" exec bash "$(dirname "$0")/193b-i487.sh"
