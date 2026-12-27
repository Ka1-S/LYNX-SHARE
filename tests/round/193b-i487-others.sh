#!/usr/bin/env bash
# Issue #487: xfwm4 and openbox (tests/round/193b-i487.sh), on a machine of its own
I487_RUNS="xfwm4:1 xfwm4:2 openbox:1 openbox:2" exec bash "$(dirname "$0")/193b-i487.sh"
