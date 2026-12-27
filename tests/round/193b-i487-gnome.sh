#!/usr/bin/env bash
# Issue #487: GNOME Shell and Mutter (tests/round/193b-i487.sh), on a machine of its own
I487_RUNS="gnome-shell:1 gnome-shell:2 mutter:2" exec bash "$(dirname "$0")/193b-i487.sh"
