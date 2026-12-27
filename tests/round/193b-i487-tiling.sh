#!/usr/bin/env bash
# Issue #487: Muffin alone, no window manager, and two that tile every window (tests/round/193b-i487.sh), on a machine of its own
I487_RUNS="muffin:2 none:1 i3:1 sway:1" exec bash "$(dirname "$0")/193b-i487.sh"
