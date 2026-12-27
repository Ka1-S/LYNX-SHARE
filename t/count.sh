#!/bin/bash
# count.sh <LYNX with --editcost192e> <project> <out folder>: callgrind counts each engine->editSong (edit + publishSong) by itself: collecting only inside it, one dump a call
set -uo pipefail
app=$1; project=$2; to=$3; mkdir -p "$to/home"; F='lynx::AudioEngine::editSong(std::function<void (lynx::Song&)> const&, bool)'
env -u DISPLAY -u WAYLAND_DISPLAY -u PULSE_SERVER HOME="$to/home" XDG_RUNTIME_DIR="$to/home" XDG_CONFIG_HOME="$to/home/.config" LYNX_PROFILE_DIR="$to/home/profile" TMPDIR="$to/home" LYNX_OFFLINE=1 LYNX_NO_FL=1 \
    ${VALGRIND:-valgrind} --tool=callgrind --collect-atstart=no --toggle-collect="$F" --dump-before="$F" --callgrind-out-file="$to/cg" ${CGMORE:-} "$app" --editcost192e "$project" "$to/report.txt" > "$to/log.txt" 2>&1
echo "exit $?"
